---
title: "The RSA Cryptosystem"
slug: "rsa"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why shared secret keys do not scale, how key pairs and trapdoor functions solve the problem, what IND-CPA and IND-CCA2 security mean for public-key encryption, and RSA in full: key generation, encryption, CRT decryption, key sizes and the assumption it rests on."
tags: [cryptography, public-key-encryption, rsa, key-distribution, ind-cpa, ind-cca2, rsa-crt, factoring]
series: "cryptography"
series_order: 31
teaches: [crypto-pairwise-key-count, crypto-key-distribution-centre, crypto-trapdoor-one-way-function, crypto-pke-ind-cpa, crypto-randomised-encryption, crypto-ind-cca2, crypto-rsa-key-generation, crypto-rsa-prime-requirements, crypto-textbook-rsa, crypto-rsa-public-exponent, crypto-multi-prime-rsa, crypto-factoring-records, crypto-shared-prime-keys, crypto-rsa-assumption, crypto-strong-rsa-assumption]
mentions: [kerberos, diffie-hellman, elgamal, gchq-non-secret-encryption, cramer-shoup, fujisaki-okamoto, ml-kem, oaep, bleichenbacher-attack, fermat-factoring, batch-gcd, general-number-field-sieve, bellcore-fault-attack, shor-algorithm, crypto-rsa-correctness, crypto-rsa-crt, crypto-carmichael-lambda]
prerequisites: [modular-arithmetic, gcd-and-modular-inverses, euler-fermat-and-the-crt, primality-testing-and-factoring, probability-for-cryptographers, security-games, combining-encryption-and-authentication]
merged_from: []
---

Every tool in the series so far, from stream ciphers to authenticated encryption, starts from a secret key that both ends already hold. This chapter asks where that key comes from. Counting the keys a large organisation would need shows why sharing them in advance does not scale, and the answer found in the 1970s, a key pair whose public half can be printed in a directory, leads straight to RSA.

The first half sets up public-key encryption: key pairs, trapdoor functions, and what security means when everyone can encrypt. The second half builds RSA completely, from choosing the primes to the fast decryption real libraries use, the key sizes in use today and what is known about its security.

**Prerequisites:** [square-and-multiply](/modular-arithmetic#modexp), [modular inverses](/gcd-and-modular-inverses#inverse), [Euler's theorem and the CRT](/euler-fermat-and-the-crt), [Miller-Rabin and prime generation](/primality-testing-and-factoring#generating-primes), [negligible functions](/probability-for-cryptographers#negligible) and [security games](/security-games).

## Too many shared keys {#key-count}

Stream ciphers, block ciphers, MACs and authenticated encryption all assume that the two parties hold the same key before they start. For two people that takes one meeting. In a group where anyone may need to talk privately with anyone else, each pair needs its own key, and the number of pairs among $n$ people is

$$
\binom{n}{2} = \frac{n(n-1)}{2}.
$$

Six people need 15 keys. A company of 1,000 employees needs $1000 \cdot 999 / 2 = 499{,}500$, nearly half a million, and an army of 10,000 needs $49{,}995{,}000$, about $5 \times 10^7$. Each person stores $n - 1$ keys, so the total grows with the square of the group.

![Left: six users A to F on a hexagon with a line between every pair, 15 lines in all, labelled 15 keys, one per pair. Right: the same six users, each joined by one line to a directory box in the middle, labelled 6 public keys listed.](figures/key-count.svg)

*Figure 1. Six users. Pairwise secret keys need 15 keys, each held by two people; key pairs need six, with the public halves in an open directory.*

The count is only part of the trouble. When someone joins, $n - 1$ new keys must be made and delivered, one for each colleague. When a laptop is stolen, every key on it must be replaced, and the replacements have to travel over a secure channel, which may be exactly what the theft destroyed. Beneath both sits a circle: sending a key securely needs a secure channel, and a secure channel needs a key. This is the **key distribution problem** that the [opening chapter](/what-cryptography-does#public-key) described.

**A key distribution centre.** A common compromise gives each user one long-term key shared with a trusted server, the key distribution centre (KDC). When Alice wants to talk to Bob, the KDC makes a fresh session key and sends it to both, encrypted under their long-term keys. Storage drops to one key per user. The cost moves elsewhere: the KDC must be online for every new session, it holds every user's key, so one break-in exposes every channel, and every user must trust it without reservation. Kerberos, the login protocol of most corporate Windows networks, works this way. The circle remains as well, since each long-term key had to reach the KDC securely in the first place.

<Quiz id="q1" />

## Key pairs and trapdoor functions {#trapdoors}

In 1976 Whitfield Diffie and Martin Hellman proposed a different arrangement in their paper "New Directions in Cryptography". Each user generates a **key pair** $(pk, sk)$. The public key $pk$ is published; the secret key $sk$ stays with its owner. Anyone can encrypt to Bob with his public key, and only his secret key decrypts. A network of $n$ users then needs $n$ key pairs instead of about $n^2/2$ shared keys, and the public halves may travel over any channel, because a copy helps no eavesdropper.

Public keys still need protection of another kind. If Mallory replaces Bob's directory entry with her own public key, Alice will encrypt to Mallory. A public key needs authenticity, so that Alice knows it belongs to Bob, but no secrecy. A later chapter on public-key infrastructure shows how signed statements that bind a name to a key provide that authenticity.

Encryption with $pk$ must be easy for everyone, and undoing it must be hard for everyone except the holder of $sk$. The object that makes this possible has a name.

> [!DEFINITION] Trapdoor one-way function
> A function $f$ is a **trapdoor one-way function** if $f(x)$ is easy to compute, recovering $x$ from $f(x)$ is infeasible for anyone who knows only the description of $f$, and recovering $x$ is easy for anyone who also holds a secret value $t$, the **trapdoor**. A trapdoor function that is a bijection of its domain is a **trapdoor permutation**.

Diffie and Hellman conjectured that such functions exist without having one. Ron Rivest, Adi Shamir and Leonard Adleman at MIT found the first in 1977, and their paper appeared in Communications of the ACM in 1978. RSA's trapdoor is knowledge of the prime factors of the modulus: raising to a power modulo $N$ is easy, taking roots modulo $N$ appears hard, and knowing the prime factors of $N$ makes it easy. ElGamal encryption, two chapters on, uses the [discrete logarithm](/groups-for-cryptography#dlp) as its hard problem instead.

The public story had a secret prologue. At GCHQ, the British signals intelligence agency, James Ellis, Clifford Cocks and Malcolm Williamson worked out the same ideas between 1969 and 1973. Cocks's construction of 1973 is essentially RSA, four years before MIT. The work stayed classified until 1997.

The discovery changed who could use cryptography. Before 1976 secure communication belonged mostly to governments and armies, which moved keys by courier, codebook and dedicated line. Key pairs let two strangers set up a private channel without ever meeting, and HTTPS, encrypted email and secure messaging all depend on that.

## Public-key encryption and its security {#pke}

> [!DEFINITION] Public-key encryption
> A public-key encryption scheme has three algorithms.
> - $\mathrm{KeyGen}(1^\lambda) \to (pk, sk)$ takes the security parameter $\lambda$ and outputs a key pair.
> - $\mathrm{Enc}(pk, m) \to c$ encrypts a message with the public key, possibly using random coins.
> - $\mathrm{Dec}(sk, c) \to m$ or $\bot$ decrypts, returning $\bot$ for a ciphertext it rejects.
>
> **Correctness:** $\mathrm{Dec}(sk, \mathrm{Enc}(pk, m)) = m$ for every key pair and every message $m$.

Security is defined by a game, as in the [security-games chapter](/security-games), with one change that the setting forces. In the symmetric game the adversary needed an encryption oracle to obtain ciphertexts of its choice. Here it holds $pk$ and can encrypt whatever it likes, so the oracle adds nothing and is left out. A public-key scheme therefore faces chosen-plaintext attacks from the moment its key is published, and IND-CPA security is the minimum to ask for.

> [!DEFINITION] IND-CPA for public-key encryption
> 1. The challenger runs $\mathrm{KeyGen}$, keeps $sk$, picks a hidden bit $b$ and gives $pk$ to the adversary.
> 2. The adversary chooses two messages $m_0, m_1$ of equal length.
> 3. The challenger returns $c^* = \mathrm{Enc}(pk, m_b)$.
> 4. The adversary outputs a guess $b'$ and wins if $b' = b$.
>
> We call the scheme IND-CPA secure when, for each efficient adversary, $\bigl|\Pr[b' = b] - \tfrac12\bigr|$ is [negligible](/probability-for-cryptographers#negligible) in $\lambda$.

![Two columns, the challenger holding sk and b on the left and the adversary holding only pk on the right, with time running down. Arrows in turn: pk from challenger to adversary; two messages m0, m1 back; c star equal to Enc of pk and m b forward; a guess b prime back. A note at the bottom: the adversary wins if b prime equals b.](figures/ind-cpa.svg)

*Figure 2. Playing IND-CPA against a public-key scheme. No oracle appears, because the adversary can encrypt with pk itself.*

**Encryption must be randomised.** Suppose $\mathrm{Enc}$ is deterministic, so that a message always gives the same ciphertext. The adversary computes $\mathrm{Enc}(pk, m_0)$ itself and compares the result with $c^*$: if they match, $b = 0$, and otherwise $b = 1$. It wins every game. Textbook RSA, the bare formula $c = m^e \bmod N$ that this chapter builds, is deterministic and loses in exactly this way. The program plays the game a thousand times with the toy key of a later section. Like every program in this chapter, it is a toy for learning; real systems use a vetted library.

```python title="ind_cpa_det.py"
# The IND-CPA game played against textbook RSA, which is deterministic.
# A toy for learning; real systems use a vetted library and padded RSA.
import random

N, E = 3233, 17                        # the public key is all the adversary needs
rng = random.Random(7)                 # seeded, so the run can be repeated


def enc(m):                            # same message in, same ciphertext out
    return pow(m, E, N)


def adversary(m0, m1, c_star):         # encrypt m0 itself and compare
    return 0 if enc(m0) == c_star else 1


games, wins = 1000, 0
for _ in range(games):
    m0, m1 = rng.sample(range(2, N), 2)
    b = rng.randrange(2)               # the challenger's hidden bit
    wins += adversary(m0, m1, enc((m0, m1)[b])) == b
print(f"won {wins} of {games} games; advantage {wins / games - 0.5:.3f}")
```

```text output-of="ind_cpa_det"
won 1000 of 1000 games; advantage 0.500
```

An advantage of 0.5 is the largest possible, since the adversary is never wrong. Outside the game the same weakness lets anyone who can list the likely messages ("yes" or "no", a salary from a short list) test each guess against an intercepted ciphertext. A secure scheme mixes fresh random coins into every encryption, so that one message has an astronomical number of possible ciphertexts.

<Quiz id="q2" />

## Chosen-ciphertext attacks {#cca}

IND-CPA ignores something every server does: it decrypts what it receives and reacts. A server that answers "padding error" to some ciphertexts and "OK" to others is a decryption oracle that leaks a little with every reply. In 1998 Daniel Bleichenbacher used such replies from SSL servers to decrypt an RSA ciphertext, and the [next chapter](/attacks-on-textbook-rsa-and-oaep) takes his attack apart. The stronger notion hands the adversary this power from the start.

> [!DEFINITION] IND-CCA2
> The IND-CPA game with a decryption oracle added: before and after it receives $c^*$, the adversary may submit any ciphertext $c \ne c^*$ and learn $\mathrm{Dec}(sk, c)$. Security again means a negligible advantage.

The only forbidden query is the challenge itself, whose decryption would end the game at once. An IND-CCA2 scheme must make every modified ciphertext useless, which in practice means that tampering produces either $\bot$ or a message unrelated to the original. Schemes reach this level in three main ways: RSA with OAEP padding (the next chapter), the Cramer-Shoup scheme, which adds structure to ElGamal so that malformed ciphertexts are rejected, and the Fujisaki-Okamoto transform, a generic conversion that lattice schemes such as ML-KEM use.

| Scheme | CPA | CCA2 | Basis |
|---|---|---|---|
| Textbook RSA | no | no | RSA |
| RSA-OAEP | yes | yes | RSA, ROM |
| ElGamal | yes | no | DDH |
| Cramer-Shoup | yes | yes | DDH |
| ML-KEM | yes | yes | MLWE, FO |

ElGamal shows why the two notions differ. Its ciphertexts are malleable: multiplying one component by a known factor multiplies the decrypted message by the same factor. A decryption query on such a modified challenge, which the IND-CCA2 game allows, reveals the message. The last column names the assumptions: the RSA problem of this chapter, the random-oracle model (ROM) for the hash functions inside OAEP, decisional Diffie-Hellman (DDH), and module learning with errors (MLWE) combined with the Fujisaki-Okamoto (FO) transform. Each is introduced with the scheme that needs it.

<Quiz id="q3" />

## Generating an RSA key {#keygen}

> [!DEFINITION] RSA key generation
> For a modulus of $k$ bits (the key size, such as 2048):
> 1. Choose two random primes $p$ and $q$ of about $k/2$ bits each, independently.
> 2. Compute the modulus $N = pq$ and $\varphi(N) = (p-1)(q-1)$.
> 3. Choose a public exponent $e > 1$ with $\gcd(e, \varphi(N)) = 1$.
> 4. Compute the private exponent $d = e^{-1} \bmod \varphi(N)$ with the [extended Euclidean algorithm](/gcd-and-modular-inverses#extended).
> 5. Publish $pk = (N, e)$ and keep $sk = (N, d)$, usually together with $p$ and $q$ for the [faster decryption](#crt) below.

**The toy key.** Take $p = 61$ and $q = 53$. Then $N = 61 \cdot 53 = 3233$ and $\varphi(N) = 60 \cdot 52 = 3120$. The exponent $e = 17$ is prime and does not divide 3120, so it is coprime to it. Its inverse is $d = 2753$, because $17 \cdot 2753 = 46801 = 15 \cdot 3120 + 1$. So $pk = (3233, 17)$, and the owner keeps $sk = (3233, 2753)$. Encrypting $m = 65$ gives $65^{17} \bmod 3233 = 2790$, and $2790^{2753} \bmod 3233 = 65$ brings it back.

![A key generation box at the top holding p = 61, q = 53, e = 17. A blue arrow labelled pk = (3233, 17) runs down to an Enc box on the left that computes m to the e mod N; an orange arrow labelled sk = (3233, 2753) runs down to a Dec box on the right that computes c to the d mod N. The message m = 65 enters Enc from below, c = 2790 passes from Enc to Dec, and m = 65 leaves Dec.](figures/rsa-flow.svg)

*Figure 3. Textbook RSA with the toy key. The public key goes to whoever encrypts, the secret key stays with whoever decrypts.*

**Euler or Carmichael.** The 1978 paper defines $d$ modulo $\varphi(N)$. Any $d$ with $ed \equiv 1$ modulo the [Carmichael function](/euler-fermat-and-the-crt#lambda) $\lambda(N) = \operatorname{lcm}(p-1, q-1)$ works equally well, because $m^{\lambda(N)} \equiv 1 \pmod N$ for every unit $m$. Since $\lambda(N)$ divides $\varphi(N)$ and is usually much smaller, it gives a smaller $d$ and slightly faster decryption, and most modern implementations use it. For the toy key, $\lambda(3233) = \operatorname{lcm}(60, 52) = 780$ and $17^{-1} \bmod 780 = 413$.

<Quiz id="q4" />

## The primes behind the key {#primes}

The whole key rests on $p$ and $q$ staying secret, and three requirements follow from that.

**Size.** Each prime has about half the bits of $N$, so a 2048-bit key uses two 1024-bit primes. Implementations set the top two bits of each prime, which makes the product exactly $k$ bits long. The NIST signature standard FIPS 186-5 states the same condition as $p, q \ge \sqrt{2} \cdot 2^{k/2 - 1}$. It also demands $|p - q| > 2^{k/2 - 100}$, which leads to the next requirement.

**Distance.** The primes must not be close to each other. If they are, both lie near $\sqrt N$, and Fermat's factoring method finds them. It writes $N = a^2 - b^2 = (a - b)(a + b)$ and tries $a = \lceil \sqrt N \rceil, \lceil \sqrt N \rceil + 1, \dots$ until $a^2 - N$ is a perfect square. The right value is $a = (p + q)/2$, which exceeds $\sqrt N$ by about

$$
\frac{(q - p)^2}{8 \sqrt N},
$$

so the number of steps grows with the square of the gap. A short program (in the box below its output) builds 2048-bit moduli from primes $2^{500}$ to $2^{522}$ apart and runs the method on each:

```text output-of="fermat_close"
q - p about 2^500: p and q found at step 1
q - p about 2^514: p and q found at step 3
q - p about 2^518: p and q found at step 522
q - p about 2^522: p and q found at step 133610
```

<details><summary>Full program: Fermat's method on close primes</summary>

```python title="fermat_close.py"
# Fermat's method factors N = p*q quickly when p and q are close together.
# A toy for learning: it shows why the two primes must be drawn independently.
import math
from rsakit import next_prime, rng


def fermat(N):                         # find a with a^2 - N a perfect square
    a, steps = math.isqrt(N - 1) + 1, 1
    while True:
        b = math.isqrt(a * a - N)
        if b * b == a * a - N:
            return a - b, a + b, steps
        a, steps = a + 1, steps + 1


start = rng.getrandbits(1024) | (3 << 1022)
for gap in (500, 514, 518, 522):
    p = next_prime(start)
    q = next_prime(start + (1 << gap))
    f1, f2, steps = fermat(p * q)
    assert (f1, f2) == (p, q)
    print(f"q - p about 2^{gap}: p and q found at step {steps}")
```

</details>

Four more bits of gap multiply the work by $2^8 = 256$, as the formula predicts. Two independent random 1024-bit primes with their top two bits set typically differ by about $2^{1020}$ (the key generated below has a 1021-bit difference), which puts the right $a$ some $2^{1014}$ steps away. The danger is a generator that takes $q$ as the next prime after $p$, or derives both from one random starting point.

**Unpredictability.** The primes must come from a cryptographically secure random generator. A weak generator produces primes that an attacker can guess, or that other devices repeat, and the section on [shared primes](#shared-primes) shows what that did on the real internet.

**How a prime is found.** Generation follows the [recipe of the primality chapter](/primality-testing-and-factoring#generating-primes): draw a random odd number of the right size, discard it if a prime below a few thousand divides it, otherwise run Miller-Rabin, and repeat until a candidate passes. By the prime number theorem, about one odd number in $(b \ln 2)/2 \approx 0.347\,b$ near $2^b$ is prime, so a 1024-bit prime takes about 355 candidates on average. Most of them fail the cheap trial division, and only the survivors cost an exponentiation.

**Strong primes.** Older standards asked for *strong primes*, where $p - 1$ and $p + 1$ each have a large prime factor, to defeat Pollard's $p - 1$ method and Williams's $p + 1$ method. For random primes of 1024 bits and more those methods have a negligible chance of success, and the number field sieve, which ignores the structure of $p - 1$, is the real threat. FIPS 186-5 asks only for random primes of the right size.

The helper module below does all of this with a seeded generator, so its output can be reproduced. The short program uses it to make a 2048-bit key and then measures the number of candidates per prime.

```python title="keygen.py"
# Generate a 2048-bit RSA key with the toy helpers, then test it.
import math
from rsakit import gen_prime, keygen, rng

N, e, d, p, q = keygen(2048)
print(f"N: {N.bit_length()} bits; p: {p.bit_length()} bits; q: {q.bit_length()} bits")
print(f"e = {e}; d: {d.bit_length()} bits")
assert e * d % math.lcm(p - 1, q - 1) == 1
m = rng.randrange(2, N)
print("decrypts correctly:", pow(pow(m, e, N), d, N) == m)
print(f"|p - q| has {abs(p - q).bit_length()} bits")

draws = [gen_prime(512)[1] for _ in range(200)]
print(f"512-bit primes: {sum(draws) / len(draws):.1f} candidates on average")
print(f"estimate 512 ln(2) / 2 = {512 * math.log(2) / 2:.1f}")
```

```text output-of="keygen"
N: 2048 bits; p: 1024 bits; q: 1024 bits
e = 65537; d: 2046 bits
decrypts correctly: True
|p - q| has 1021 bits
512-bit primes: 168.2 candidates on average
estimate 512 ln(2) / 2 = 177.4
```

<details><summary>Full program: the helper module</summary>

```python title="rsakit.py"
# rsakit.py: helpers for this chapter's toy RSA programs. For learning only;
# real keys come from a vetted library and a cryptographically secure generator.
import math
import random

rng = random.Random(2026)             # seeded, so every run gives the same keys
SMALL = [p for p in range(3, 2000) if all(p % f for f in range(3, math.isqrt(p) + 1, 2))]


def probable_prime(n, rounds=40):     # trial division, then Miller-Rabin
    if any(n % p == 0 for p in SMALL):
        return n in SMALL
    s, d = 0, n - 1
    while d % 2 == 0:
        s, d = s + 1, d // 2
    for _ in range(rounds):
        x = pow(rng.randrange(2, n - 1), d, n)
        if x in (1, n - 1):
            continue
        for _ in range(s - 1):
            x = x * x % n
            if x == n - 1:
                break
        else:
            return False
    return True


def gen_prime(bits, r=rng):           # returns the prime and the candidates drawn
    tries = 0
    while True:
        tries += 1
        n = r.getrandbits(bits) | (3 << (bits - 2)) | 1    # top two bits and odd
        if probable_prime(n):
            return n, tries


def next_prime(n):
    n |= 1
    while not probable_prime(n):
        n += 2
    return n


def keygen(bits, e=65537, r=rng):     # N of exactly `bits` bits, d modulo lambda(N)
    while True:
        p, _ = gen_prime(bits // 2, r)
        q, _ = gen_prime(bits // 2, r)
        lam = math.lcm(p - 1, q - 1)
        if p != q and math.gcd(e, lam) == 1:
            return p * q, e, pow(e, -1, lam), p, q


# self-test against known values: 2^521 - 1 is a Mersenne prime, 2^523 - 1 is not
assert probable_prime(2**521 - 1) and not probable_prime(2**523 - 1)
```

</details>

The private exponent, computed modulo $\lambda(N)$, is almost as long as $N$, and the two primes differ by a number of 1021 bits, as independent draws should. Over 200 fresh 512-bit primes the generator drew 168.2 candidates per prime against the estimate of 177.4. The count for a single prime varies a great deal, with a standard deviation about as large as its mean, so an average over 200 primes is expected to land within about 25 of the estimate, two standard errors.

## Encrypting and decrypting {#textbook}

> [!DEFINITION] Textbook RSA
> $\mathrm{Enc}((N, e), m) = m^e \bmod N$ and $\mathrm{Dec}((N, d), c) = c^d \bmod N$, for messages $0 \le m < N$.

The map $m \mapsto m^e \bmod N$ is a permutation of $\{0, 1, \dots, N - 1\}$, and $d$ is its trapdoor. Each direction is one modular exponentiation, computed by [square-and-multiply](/modular-arithmetic#modexp): read the exponent's bits from the most significant, square at every bit after the first, and multiply by the base when the bit is 1. An exponent of $t$ bits costs $t - 1$ squarings plus one multiplication for each 1 bit after the leading one, so $O(\log e)$ modular multiplications, each costing $O((\log N)^2)$ bit operations with schoolbook arithmetic.

Encrypt $m = 123$ with the toy key. In binary $17 = 10001_2$, so start from 123 and square four times, multiplying once after the last square:

| Bit | Operation | Value mod 3233 |
|---|---|---|
| 1 | start | 123 |
| 0 | $123^2 = 15129$ | 2197 |
| 0 | $2197^2 = 4826809$ | 3173 |
| 0 | $3173^2 = 10067929$ | 367 |
| 1 | $367^2 = 134689$ | 2136 |
| | $2136 \cdot 123 = 262728$ | 855 |

The ciphertext is $c = 855$, and $855^{2753} \bmod 3233 = 123$ recovers the message.

**Choosing $e$.** The speed of encryption depends on $e$ alone. The standard choice is $e = 65537 = 2^{16} + 1$, whose 17 bits contain two 1s, so encryption costs 16 squarings and one multiplication. The smallest possible exponent, $e = 3$, costs one squaring and one multiplication, but small exponents invite attacks on short messages and on one message sent to several recipients, which the [next chapter](/attacks-on-textbook-rsa-and-oaep) works through. 65537 is small enough to be fast and large enough to resist those attacks, and practically every library uses it by default.

**Decryption is the slow direction.** The private exponent is about as long as $N$ and looks random. For a 2048-bit key, decryption therefore takes about 2048 squarings and, with half the bits set, about 1024 multiplications, all on 2048-bit numbers. That is about 180 times as many multiplications as encryption with 65537.

<Quiz id="q5" />

## Why decryption returns the message {#correctness}

> [!THEOREM] Correctness of RSA
> If $ed \equiv 1 \pmod{\varphi(N)}$, then $(m^e)^d \equiv m \pmod N$ for every integer $m$ with $0 \le m < N$, including messages that share a factor with $N$.

The [Euler-Fermat chapter](/euler-fermat-and-the-crt#rsa) proves this in detail. The argument is short enough to recall here.

> [!PROOF]
> Write $ed = 1 + t\,\varphi(N)$ with an integer $t \ge 0$.
>
> **Case 1, $\gcd(m, N) = 1$.** Euler's theorem gives $m^{\varphi(N)} \equiv 1$, so $m^{ed} = m \cdot \bigl(m^{\varphi(N)}\bigr)^t \equiv m \pmod N$.
>
> **Case 2, $m$ shares a factor with $N$.** For $m = 0$ there is nothing to prove. Otherwise $m < N$, so exactly one of the primes divides $m$; say $p$. Modulo $p$, both $m^{ed}$ and $m$ are 0. Modulo $q$, $m$ is a unit and $ed = 1 + t(p-1)(q-1)$, so Fermat's little theorem gives $m^{ed} = m \cdot \bigl(m^{q-1}\bigr)^{t(p-1)} \equiv m$. A number congruent to $m$ modulo $p$ and modulo $q$ is congruent to $m$ modulo $pq = N$, by the [Chinese remainder theorem](/euler-fermat-and-the-crt#crt).

Case 2 almost never arises for a random message. The residues divisible by $p$ or $q$ make up a fraction $1/p + 1/q - 1/N$ of all residues, about $2^{-k/2 + 1}$ for a $k$-bit key, or $2^{-1023}$ at 2048 bits. If it ever did arise, $\gcd(m, N)$ would hand over a prime factor, so the case matters for the proof and for nothing else.

## Decrypting faster with the CRT {#crt}

Real implementations decrypt modulo $p$ and modulo $q$ separately and combine the two halves, as the [CRT chapter](/euler-fermat-and-the-crt#rsa-crt) explains. The secret key stores $d_p = d \bmod (p - 1)$, $d_q = d \bmod (q - 1)$ and $q_{\mathrm{inv}} = q^{-1} \bmod p$, and decryption computes

$$
\begin{aligned}
m_p &= c^{d_p} \bmod p,\\
m_q &= c^{d_q} \bmod q,\\
m &= m_q + q \bigl(q_{\mathrm{inv}} (m_p - m_q) \bmod p\bigr).
\end{aligned}
$$

Reducing the exponents is allowed because, by Fermat's little theorem, exponents modulo $p$ only matter modulo $p - 1$. For the toy key $d_p = 53$, $d_q = 49$ and $q_{\mathrm{inv}} = 38$. The ciphertext 2790 gives $m_p = 4$ and $m_q = 12$, then $38 \cdot (4 - 12) \bmod 61 = 1$, and $m = 12 + 53 \cdot 1 = 65$.

**Why about four times faster.** Each half uses an exponent of half the length on numbers of half the length. Halving the exponent halves the number of multiplications, and with schoolbook arithmetic a multiplication of half-length numbers costs a quarter as much. One half is therefore $2 \cdot 4 = 8$ times cheaper than the full exponentiation, and two halves leave a factor of 4. For a 2048-bit key, direct decryption costs about 2048 squarings and 1024 multiplications of 2048-bit numbers; each half needs about 1024 squarings and 512 multiplications, on numbers of 1024 bits.

> [!REALRUN] On a real machine
> Pure Python on an x86-64 Linux machine, timing 50 decryptions with one 2048-bit toy key:
>
> ```python title="crt_timing.py"
> # Time 2048-bit decryption with and without the CRT (toy key, for learning).
> import time
> from rsakit import keygen, rng
>
> N, e, d, p, q = keygen(2048)
> dp, dq, qinv = d % (p - 1), d % (q - 1), pow(q, -1, p)
> cs = [pow(rng.randrange(2, N), e, N) for _ in range(50)]
>
>
> def clock(f):
>     t = time.perf_counter()
>     for c in cs:
>         f(c)
>     return (time.perf_counter() - t) / len(cs) * 1000
>
>
> def crt(c):
>     mp, mq = pow(c, dp, p), pow(c, dq, q)
>     return mq + q * (qinv * (mp - mq) % p)
>
>
> assert all(crt(c) == pow(c, d, N) for c in cs)
> plain, fast = clock(lambda c: pow(c, d, N)), clock(crt)
> print(f"c^d mod N: {plain:.2f} ms;  CRT: {fast:.2f} ms;  ratio {plain / fast:.1f}")
> ```
>
> ```text output-of="crt_timing"
> c^d mod N: 14.06 ms;  CRT: 3.93 ms;  ratio 3.6
> ```
>
> The measured ratio comes close to the predicted 4. Python's integer arithmetic adds a fixed cost to every operation, which weighs more on the smaller half-size numbers.

**A fault that factors $N$.** The split has a dangerous side, found by Boneh, DeMillo and Lipton at Bellcore in 1997. Suppose a glitch corrupts one half, say $m_q$, while $m_p$ is right. The combined result $\hat m$ is then correct modulo $p$ and wrong modulo $q$, so $\hat m^e - c$ is divisible by $p$ but not by $q$, and

$$
\gcd(\hat m^e - c, N) = p .
$$

One faulty decryption is enough, and so is one faulty signature, where the same CRT formula computes $\sigma = m^d$ and $\gcd(\hat\sigma^e - m, N) = p$. The defence is to check the result before releasing it, by computing $\hat m^e \bmod N$ and comparing it with $c$. With $e = 65537$ the check costs 17 multiplications, and every serious implementation performs it.

```python title="crt_fault.py"
# RSA-CRT decryption, one simulated fault, and the check that stops it.
# A toy for learning; real systems use a vetted, hardened library.
from math import gcd
from rsakit import keygen, rng

N, e, d, p, q = keygen(2048)
dp, dq, qinv = d % (p - 1), d % (q - 1), pow(q, -1, p)


def decrypt_crt(c, fault=False):
    mp, mq = pow(c, dp, p), pow(c, dq, q)
    if fault:
        mq ^= 1 << 100                 # one flipped bit in the mod-q half
    return mq + q * (qinv * (mp - mq) % p)


m = rng.randrange(2, N)
c = pow(m, e, N)
print("CRT result equals c^d mod N:", decrypt_crt(c) == pow(c, d, N) == m)
bad = decrypt_crt(c, fault=True)
print("faulty result passes the check m^e = c:", pow(bad, e, N) == c)
print("gcd(bad^e - c, N) == p:", gcd(pow(bad, e, N) - c, N) == p)
```

```text output-of="crt_fault"
CRT result equals c^d mod N: True
faulty result passes the check m^e = c: False
gcd(bad^e - c, N) == p: True
```

How faults are induced in real chips, and the subtler ways a check can fail, belong to the hardware chapter on [fault attacks on RSA](/fault-attacks-on-rsa-and-ecc#bellcore).

<Quiz id="q6" />

## How large the modulus must be {#key-sizes}

The best classical attack on a well-generated key is to factor $N$ with the [general number field sieve](/primality-testing-and-factoring#best-algorithms), whose running time is

$$
\begin{aligned}
&L_N\bigl[\tfrac13, (64/9)^{1/3}\bigr]\\
&= \exp\bigl(c\,(\ln N)^{1/3}(\ln \ln N)^{2/3}\bigr),\\
&c = 1.923 + o(1).
\end{aligned}
$$

This is subexponential: it grows faster than any polynomial in the bit length of $N$ and slower than any exponential. Because the bit length enters through a cube root, doubling the key adds much less than double the security. Without its $o(1)$ term the formula gives about $2^{87}$ operations at 1024 bits and $2^{117}$ at 2048 bits. That is why RSA keys run to thousands of bits while symmetric keys of 128 to 256 bits suffice. The usual equivalences (NIST for 1024 to 3072, the common estimate for 4096):

| Bits | Security | Status |
|---|---|---|
| 1024 | about 80 | disallowed 2014 |
| 2048 | 112 | minimum |
| 3072 | 128 | recommended |
| 4096 | about 140 | long-lived keys |

**The factoring records** show the same slow climb. The RSA Factoring Challenge published moduli of growing size, and these are milestones in their fall, with approximate efforts (yr is a year on one processor or core):

| Number (year) | Bits | Effort |
|---|---|---|
| RSA-100 (1991) | 330 | few days |
| RSA-155 (1999) | 512 | 8000 MIPS-yr |
| RSA-200 (2005) | 663 | 75 CPU-yr |
| RSA-768 (2009) | 768 | 2000 core-yr |
| RSA-250 (2020) | 829 | 2700 core-yr |

From the 512-bit record of 1999 to the 829-bit record of 2020 the reach grew by about 15 bits a year. A 1024-bit modulus is within reach of a well-resourced state, 2048 bits should resist classical attacks for decades, and a large quantum computer running [Shor's algorithm](/primality-testing-and-factoring#shor) would break any size.

**More than two primes.** Multi-prime RSA uses $N = p_1 p_2 \cdots p_r$ with $r \ge 3$. CRT decryption then works with $r$ exponents and moduli of $k/r$ bits each. With schoolbook arithmetic each part costs $(k/r)^3$ and all of them together $k^3/r^2$, against $k^3/4$ for two primes, so the gain over two-prime CRT is about $r^2/4$, or $9/4$ for three primes. The price is security: for the same $N$ the primes are smaller, and the elliptic curve method, whose cost depends on the size of the smallest factor, gains on them. A 4096-bit modulus is sometimes built from three primes of about 1365 bits, still far beyond that method's reach.

## Shared primes on the internet {#shared-primes}

In 2012 two teams, Arjen Lenstra and colleagues and Nadia Heninger and colleagues, collected millions of RSA public keys from TLS and SSH servers and computed greatest common divisors between them. If two moduli share a prime, one gcd reveals it and both keys are broken, with no factoring at all. About 0.2% of the keys shared a prime with another key. Most came from embedded devices such as routers and firewalls, which generated their keys soon after first boot, before their random generators had collected any entropy. Devices that booted into the same state produced the same first prime, and small timing differences later made the second primes differ. The weakness was in how the devices generated their keys, and the same algorithm run with a good random source would have produced safe keys.

Comparing every pair of millions of keys is too slow, so the teams used a batch GCD built on a product tree, which runs in nearly linear time in the number of keys. A short program (in the box below) uses plain pairwise gcds on twelve simulated devices whose generator has only six possible boot states:

```text output-of="shared_primes"
66 pairs checked; 9 of 12 moduli factored
```

<details><summary>Full program: twelve devices with a weak generator</summary>

```python title="shared_primes.py"
# Devices that boot with almost no entropy share primes; one gcd breaks both keys.
# A toy for learning: 12 devices, 1024-bit moduli, a seeded "weak" generator.
import random
from math import gcd
from rsakit import gen_prime

boot = random.Random(1)
keys = []
for device in range(12):
    p, _ = gen_prime(512, random.Random(boot.randrange(6)))   # 6 boot states
    q, _ = gen_prime(512, random.Random(1000 + device))       # entropy arrives later
    keys.append(p * q)

broken = set()
for i in range(len(keys)):
    for j in range(i + 1, len(keys)):
        g = gcd(keys[i], keys[j])
        if g > 1:
            assert keys[i] % g == 0 and g.bit_length() == 512
            broken |= {i, j}
pairs = len(keys) * (len(keys) - 1) // 2
print(f"{pairs} pairs checked; {len(broken)} of {len(keys)} moduli factored")
```

</details>

Every device whose boot state was repeated lost its key; the other three kept theirs only because no other device happened to start in the same state.

## The RSA assumption {#assumption}

> [!DEFINITION] The RSA assumption
> For $(N, e)$ produced by $\mathrm{KeyGen}$ and $m$ drawn uniformly from $\mathbb{Z}_N^*$, every efficient adversary $\mathcal{A}$ satisfies
> $$\Pr\bigl[\mathcal{A}(N, e, m^e \bmod N) = m\bigr] \le \mathrm{negl}(\lambda).$$
> The task the adversary faces, taking $e$-th roots modulo $N$ without the trapdoor, is the **RSA problem**.

Under this assumption the RSA map is a trapdoor permutation. The assumption covers a random message and promises only that the whole message cannot be recovered. It says nothing about short or structured messages, or about partial information such as one bit, and that gap is why textbook RSA fails the [IND-CPA game](#pke). The next chapter exploits it.

**How the problems relate.** Figure 4 collects what is known. Factoring $N$ gives $\varphi(N) = (p - 1)(q - 1)$ at once, and $\varphi(N)$ gives $d$ by one inverse. In the other direction, $\varphi(N)$ gives back $p$ and $q$ as the roots of a quadratic, as the [totient section](/euler-fermat-and-the-crt#rsa-totient) shows, and $d$ also factors $N$: $ed - 1$ is a multiple of $\lambda(N)$, and a randomised search for a square root of 1 other than $\pm 1$, the same idea as in Miller-Rabin, turns it into a factor quickly. Computing $d$ is therefore equivalent to factoring. What remains open is whether someone could take $e$-th roots without computing $d$ at all. Taking $e$-th roots is known to be as hard as factoring only for algorithms restricted to generic ring operations. A shortcut is widely considered unlikely, but nobody has ruled one out.

![Four boxes. At the top, factor N. Below it, compute phi of N on the left and compute d on the right, each joined to factor N by a double-headed arrow labelled both ways. At the bottom, the RSA problem, e-th roots mod N. A solid arrow labelled decrypt runs from compute d to the RSA problem, and a dashed arrow labelled open runs from the RSA problem up to factor N.](figures/reductions.svg)

*Figure 4. Factoring, the totient and the private exponent are equivalent; whether an e-th-root algorithm would yield the factors is open (dashed).*

**Strong RSA.** A bolder assumption lets the adversary choose the exponent: given $N$ and a random $c$, find any pair $(m, e)$ with $e > 1$ and $m^e \equiv c \pmod N$. The adversary has more freedom, so the strong RSA assumption claims more than the RSA assumption. Some signature schemes and cryptographic accumulators rely on it in their security proofs.

**What cannot be proved.** The RSA assumption cannot be proved from first principles; a proof would, among other things, settle that P differs from NP. It also fails against a quantum adversary, since Shor's algorithm of 1994 factors in polynomial time on a large quantum computer. RSA is not a post-quantum scheme.

<Quiz id="q7" />

## A pair of keys with a common factor {#exercise}

Two devices published the public keys $(N_1, e) = (3233, 17)$ and $(N_2, e) = (4331, 17)$. Find both private exponents, taking each modulo $\varphi$.

> [!SOLUTION] Show solution
> 1. Euclid's algorithm on the two moduli:
>    $$
>    \begin{aligned}
>    4331 &= 1 \cdot 3233 + 1098,\\
>    3233 &= 2 \cdot 1098 + 1037,\\
>    1098 &= 1 \cdot 1037 + 61,\\
>    1037 &= 17 \cdot 61 + 0,
>    \end{aligned}
>    $$
>    so $\gcd(N_1, N_2) = 61$.
> 2. Divide: $N_1 = 61 \cdot 53$ and $N_2 = 61 \cdot 71$.
> 3. For $N_1$, $\varphi(N_1) = 60 \cdot 52 = 3120$ and $d_1 = 2753$, the toy key of this chapter.
> 4. For $N_2$, $\varphi(N_2) = 60 \cdot 70 = 4200$. Since $4200 = 247 \cdot 17 + 1$, we have $17 \cdot (-247) \equiv 1 \pmod{4200}$, so
>    $$d_2 = 4200 - 247 = 3953.$$
> 5. Check: $17 \cdot 3953 = 67201 = 16 \cdot 4200 + 1$.

Both keys were sound RSA keys with a flaw in how they were made. The [next chapter](/attacks-on-textbook-rsa-and-oaep) turns to flaws in the bare encryption formula itself, with perfectly generated keys, and to OAEP, the padding that repairs them.
