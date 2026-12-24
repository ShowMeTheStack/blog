---
title: "Attacks on Textbook RSA and OAEP"
slug: "attacks-on-textbook-rsa-and-oaep"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why the bare formula c = m^e mod N is not an encryption scheme: determinism, malleability, shared moduli, small exponents, Bleichenbacher's padding oracle and timing leaks, each shown on a toy key. Then OAEP, the padding that repairs RSA, with its security proof in the random oracle model."
tags: [cryptography, rsa, textbook-rsa, common-modulus, hastad, wiener, bleichenbacher, padding-oracle, timing-attacks, blinding, oaep, random-oracle-model]
series: "cryptography"
series_order: 32
teaches: [crypto-textbook-rsa-attacks, crypto-common-modulus-attack, crypto-low-exponent-attacks, crypto-wiener-attack, crypto-pkcs1-v15-padding, crypto-bleichenbacher-oracle, crypto-rsa-timing-and-blinding, crypto-rsa-oaep]
mentions: [crypto-random-oracle-model, ind-cpa, ind-cca2, chinese-remainder-theorem, continued-fractions, lattice-reduction, coppersmith-method, boneh-durfee, montgomery-ladder, bellcore-fault-attack, cramer-shoup, tls-1-3, hybrid-encryption]
prerequisites: [rsa]
merged_from: []
---

The [previous chapter](/rsa) built RSA: pick primes $p$ and $q$, publish $N = pq$ and an exponent $e$, and keep $d$ with $ed \equiv 1 \pmod{\varphi(N)}$. Encryption is $c = m^e \bmod N$ and decryption is $m = c^d \bmod N$. Used exactly like that, with the message number fed straight into the formula, the scheme is called **textbook RSA**, and it is not safe to use.

Nothing in this chapter factors $N$. Every attack works around the trapdoor: it uses the algebra of the formula, a careless choice of parameters, or something the running code lets slip. Each is shown on a toy key small enough to follow by hand. The second half builds OAEP, the padding that turns the RSA function into an encryption scheme with a security proof, and looks at how that proof works and where it stops.

**Prerequisites:** [the RSA cryptosystem](/rsa), the [extended Euclidean algorithm](/gcd-and-modular-inverses#extended), [solving congruences with the CRT](/euler-fermat-and-the-crt#crt-solve), and the IND-CPA and IND-CCA games from [indistinguishability](/indistinguishability-and-unforgeability).

## Three kinds of attack {#taxonomy}

The attacks fall into three groups, according to what they exploit.

1. **Structural** attacks use nothing but the formula $c = m^e \bmod N$. Encryption is deterministic, it turns products of messages into products of ciphertexts, and two users who share a modulus can be attacked together.
2. **Mathematical** attacks use parameters that are too small or too regular: a small public exponent with a small or partly known message, or a small private exponent.
3. **Implementation** attacks use the running code: an error message that says whether a decrypted block was well formed, the time a decryption takes, or a fault injected while it runs.

![Three columns. Structural, labelled "uses the formula, fixed by padding", holds deterministic encryption, multiplicative homomorphism and one modulus shared by two exponents. Mathematical, labelled "uses weak parameters, fixed by sound key generation", holds small e with cube roots and Hastad's attack, Coppersmith's small roots, and small d with Wiener's attack. Implementation, labelled "uses the running code, fixed by careful engineering", holds the padding oracle of Bleichenbacher, timing of the exponentiation, and faults such as the Bellcore attack.](figures/taxonomy.svg)

*Figure 1. The attacks on RSA encryption sorted by what they exploit, with the kind of fix each group needs.*

Each group needs a different fix. Padding removes the structure, sound key generation removes the weak parameters, and careful engineering removes the leaks. The fault attacks belong with the hardware and are treated in [fault attacks on RSA and ECC](/fault-attacks-on-rsa-and-ecc).

## Determinism and small message spaces {#determinism}

Textbook RSA has no randomness, so the same message always gives the same ciphertext. Recall the IND-CPA game: the adversary chooses two messages $m_0$ and $m_1$, the challenger encrypts one of them, and the adversary must say which. Against textbook RSA the adversary encrypts $m_0$ itself with the public key and compares the result with the challenge. If they match, the challenge hides $m_0$, and otherwise it hides $m_1$. The adversary wins with probability 1, where guessing would win with probability 1/2. No deterministic public-key scheme can be IND-CPA secure, because the public key lets anyone run the encryption.

The same idea becomes a practical attack whenever the message has few possible values. A vote that is "yes" or "no", a three-digit PIN or a 32-bit account number can each be encrypted in every possible form ahead of time. The attacker builds an *encrypted lookup table*, sees a ciphertext, and reads the message off the table. Encrypting a PIN with RSA protects it no better than writing it on the envelope, since there are only a thousand envelopes to try.

Even when the message space is large, the formula leaks relations between messages.

- **Fixed points.** $0^e = 0$ and $1^e = 1$, and for odd $e$ also $(N-1)^e \equiv N-1$, so these messages encrypt to themselves.
- **Products.** If $m_1 m_2 \equiv m_3 \pmod N$, then $c_1 c_2 \equiv c_3$. An observer who sees three ciphertexts can test this relation without decrypting anything.
- **The Jacobi symbol.** For odd $e$, the ciphertext has the same Jacobi symbol modulo $N$ as the message. The Jacobi symbol is a value $+1$ or $-1$ that anyone can compute from a number and $N$ alone, so one bit of information about $m$ can be read from $c$ by anyone.

> [!DEEPER] Going deeper
> The Jacobi symbol $\left(\frac{a}{N}\right)$ is a value in $\{-1, 0, 1\}$ that can be computed quickly from $a$ and $N$ alone, without the factors, by an algorithm much like Euclid's. It is multiplicative in $a$, so
>
> $$\left(\frac{c}{N}\right) = \left(\frac{m^e}{N}\right) = \left(\frac{m}{N}\right)^e = \left(\frac{m}{N}\right),$$
>
> where the last step uses that $e$ is odd and the symbol is $\pm 1$ when $\gcd(m, N) = 1$. Half of the units modulo $N$ have symbol $+1$, so the leak splits the message space in two. The leak is one bit per message, but IND-CPA security requires that no efficient adversary learns anything about the plaintext, so even this single bit rules out the definition. The next sections show how much a single bit can be worth.

## Malleability: multiplying ciphertexts {#malleability}

RSA is **multiplicatively homomorphic**:

$$c_1 c_2 = m_1^e m_2^e = (m_1 m_2)^e \pmod N.$$

The product of two ciphertexts is a ciphertext of the product of the messages, and anyone can form it. Picture a sealed-bid auction where each bidder sends $c = \text{bid}^e \bmod N$ to the auctioneer. A rival who intercepts a bid multiplies it by $2^e \bmod N$ and forwards the result. The auctioneer decrypts $2 \cdot \text{bid}$, and the rival never learned the bid. Encryption that lets an attacker change the plaintext in a predictable way is called **malleable**; the symmetric version of the problem appears in [counter mode](/counter-mode-and-malleability).

The program below runs the attacks so far on the toy key $p = 61$, $q = 53$, $e = 17$, so $N = 3233$. Like every program in this chapter it is a toy for learning; real systems use a vetted cryptographic library.

```python title="leaks.py"
# Textbook RSA on a toy key, for learning only; real systems use a vetted library.
p, q, e = 61, 53, 17
N = p * q
d = pow(e, -1, (p - 1) * (q - 1))
enc = lambda m: pow(m, e, N)
dec = lambda c: pow(c, d, N)

# The IND-CPA game: the adversary encrypts both candidates itself.
m0, m1 = 1000, 2000
challenge = enc(m1)                          # the challenger secretly chose m1
print("challenge is m1:", enc(m1) == challenge, " is m0:", enc(m0) == challenge)

# A small message space: a table of every possible three-digit PIN.
table = {enc(pin): pin for pin in range(1000)}
print("PIN behind ciphertext", enc(741), "is", table[enc(741)])

# Fixed points and products survive encryption.
print("Enc(0) =", enc(0), " Enc(1) =", enc(1), " Enc(N-1) =", enc(N - 1))
print("Enc(12)*Enc(34) == Enc(408):", enc(12) * enc(34) % N == enc(408))

# Doubling a sealed bid without reading it.
bid = 1200
c = enc(bid)
c2 = c * enc(2) % N                          # multiply by 2^e mod N
print("sealed bid", c, "-> forged", c2, "which decrypts to", dec(c2))
```

```text output-of="leaks"
challenge is m1: True  is m0: False
PIN behind ciphertext 264 is 741
Enc(0) = 0  Enc(1) = 1  Enc(N-1) = 3232
Enc(12)*Enc(34) == Enc(408): True
sealed bid 2406 -> forged 2713 which decrypts to 2400
```

The table of a thousand PINs takes a fraction of a second to build, and the forged bid 2713 decrypts to exactly twice 1200. Malleability also lets an attacker who can query a decryption service steer what gets decrypted, and the [padding-oracle attack](#bleichenbacher) later in this chapter is built on exactly that.

<Quiz id="q1" />

## One modulus, two exponents {#common-modulus}

Generating primes is slow, so an organisation might be tempted to generate one modulus $N$ and hand each employee a different pair $(e_i, d_i)$. Suppose the same message $m$ is then sent to two employees whose exponents $e_1$ and $e_2$ are coprime. An eavesdropper sees

$$c_1 = m^{e_1} \bmod N, \qquad c_2 = m^{e_2} \bmod N.$$

The extended Euclidean algorithm gives integers $a$ and $b$ with $a e_1 + b e_2 = 1$, and then

$$c_1^{a}\, c_2^{b} \equiv m^{a e_1 + b e_2} = m \pmod N.$$

One of $a$ and $b$ is negative, and a negative power means a power of the modular inverse, which exists whenever $\gcd(c_1, N) = 1$. Everything here takes polynomial time, and no private key is involved.

Take $N = 3233$ with $e_1 = 7$ and $e_2 = 11$. Euclid gives $(-3) \cdot 7 + 2 \cdot 11 = 1$, so $a = -3$ and $b = 2$, and the message is $m = (c_1^{-1})^3 c_2^2 \bmod N$. For the message 1999 the two ciphertexts are $c_1 = 1389$ and $c_2 = 1965$. The inverse of $c_1$ is 135, and $135^3 \cdot 1965^2 \bmod 3233$ is 1999 again.

<details><summary>Full program: the common modulus attack, with its output</summary>

```python title="common_modulus.py"
# The common modulus attack on a toy modulus, for learning only.
N, e1, e2 = 3233, 7, 11                     # one modulus, two public exponents
m = 1999                                    # the message both users receive
c1, c2 = pow(m, e1, N), pow(m, e2, N)
print("c1 =", c1, " c2 =", c2)


def egcd(a, b):                             # returns (g, x, y) with a*x + b*y = g
    if b == 0:
        return a, 1, 0
    g, x, y = egcd(b, a % b)
    return g, y, x - (a // b) * y


g, a, b = egcd(e1, e2)
print(f"({a})*{e1} + ({b})*{e2} = {g}")
inv = pow(c1, -1, N)                        # a < 0, so use the inverse of c1
print("c1^-1 mod N =", inv)
recovered = pow(inv, -a, N) * pow(c2, b, N) % N
print("recovered m =", recovered)
```

```text output-of="common_modulus"
c1 = 1389  c2 = 1965
(-3)*7 + (2)*11 = 1
c1^-1 mod N = 135
recovered m = 1999
```

</details>

The lessons reach beyond this one trick. Every user needs a modulus of their own. Worse, anyone who holds one valid pair $(e, d)$ for a modulus can factor it, so in a shared-modulus system every employee can compute every colleague's private key. The same reasoning says that whoever generates your key pair can read your messages: keys should be generated by their owner or by a party the owner trusts completely.

<Quiz id="q2" />

## Small public exponents {#small-e}

Encryption costs one modular multiplication per bit of $e$ plus one per 1 bit, so a small $e$ makes it fast, and $e = 3$ was once popular. Two conditions come with it. First, $e = 3$ is a valid exponent only if $\gcd(3, \varphi(N)) = 1$, which means neither prime may be $\equiv 1 \pmod 3$. Second, small $e$ makes three attacks possible.

**A small message.** If $m < N^{1/3}$, then $m^3 < N$ and the reduction modulo $N$ never happens. The ciphertext is the integer $m^3$, and an ordinary integer cube root returns $m$. A 128-bit AES key encrypted with textbook RSA, $e = 3$ and a 2048-bit modulus is recovered this way instantly.

**Håstad's broadcast attack.** Johan Håstad observed in 1985 that sending one message to several recipients is enough, even when $m$ is large. Suppose three recipients have moduli $N_1, N_2, N_3$, all with $e = 3$, and receive $c_i = m^3 \bmod N_i$. The moduli are pairwise coprime (otherwise a gcd would factor them), so the Chinese remainder theorem combines the three congruences into one value $x \equiv m^3 \pmod{N_1 N_2 N_3}$. Since $m$ is smaller than each $N_i$, $m^3 < N_1 N_2 N_3$, so $x$ is exactly $m^3$ as an integer and its cube root is $m$. In general, $e$ recipients with the same exponent $e$ suffice.

A toy version uses the primes 5, 11, 17, 23, 29 and 41, none of which is $\equiv 1 \pmod 3$, so $e = 3$ is valid for each modulus.

<details><summary>Full program: Håstad's attack on three toy moduli, with its output</summary>

```python title="hastad.py"
# Hastad's broadcast attack with e = 3 on toy moduli, for learning only.
from math import prod

primes = [(5, 11), (17, 23), (29, 41)]
print("no prime is 1 mod 3:", all(p % 3 == 2 for pair in primes for p in pair))
moduli = [p * q for p, q in primes]


def icbrt(n):                               # integer cube root (Newton's method)
    x = 1 << (n.bit_length() // 3 + 1)
    while True:
        y = (2 * x + n // (x * x)) // 3
        if y >= x:
            return x
        x = y


m = 42                                      # one message, three recipients
cs = [pow(m, 3, n) for n in moduli]
print("moduli:", moduli, " ciphertexts:", cs)
M = prod(moduli)
x = sum(c * (M // n) * pow(M // n, -1, n) for c, n in zip(cs, moduli)) % M
print("CRT gives", x, "modulo", M)
r = icbrt(x)
print("integer cube root:", r, " check:", r**3 == x)
```

```text output-of="hastad"
no prime is 1 mod 3: True
moduli: [55, 391, 1189]  ciphertexts: [3, 189, 370]
CRT gives 74088 modulo 25569445
integer cube root: 42  check: True
```

</details>

Each ciphertext alone reveals little (3, 189 and 370 look unrelated), but together they pin down $42^3 = 74088$, far below the combined modulus $55 \cdot 391 \cdot 1189 = 25569445$.

A natural repair is to give each recipient a slightly different message, say $a_i m + b_i$ with public constants. This does not help. Håstad showed that known linear paddings can still be undone given enough recipients, and Coppersmith's method, described next, needs only $e$ recipients. What does help is padding that is random and different for every encryption.

**Coppersmith's small roots.** Don Coppersmith proved in 1997 that every root $x_0$ with $|x_0| < N^{1/e}$ of a monic integer polynomial $f$ of degree $e$ modulo $N$ can be found in polynomial time, by lattice basis reduction. For RSA with $e = 3$, suppose the attacker knows most of the message: $m = m_0 + x$ with a known header $m_0$ (a fixed preamble such as "the session key is:") and an unknown short tail $x$. Then $x$ is a small root of

$$f(x) = (m_0 + x)^3 - c \pmod N,$$

and it can be found whenever $|x| < N^{1/3}$. In terms of bits, knowing a fraction $1 - 1/e$ of the message is enough to find the rest. Messages with long predictable headers, which is the shape of several early padding formats, are exposed this way.

> [!DEEPER] Going deeper
> Coppersmith's method builds polynomials that share the root $x_0$ modulo $N^h$ for some $h$: multiples $N^{h-i} x^j f(x)^i$. Their coefficient vectors, scaled by powers of the bound $X$ on $|x_0|$, span a lattice. Lattice basis reduction (LLL) finds a short vector in it, which is a polynomial $g$ with small coefficients and $g(x_0) \equiv 0 \pmod{N^h}$. When the coefficients are small enough, $|g(x_0)| < N^h$, so the congruence is an equation over the integers and $x_0$ is a root of $g$ in the ordinary sense, found by standard root-finding. The bound $N^{1/e}$ is where this balance just works out.

<Quiz id="q3" />

## Small private exponents: Wiener's attack {#small-d}

Decryption costs about one multiplication per bit of $d$, so a small $d$ would make decryption fast, which is attractive for a slow device. Michael Wiener showed in 1990 that this is unsafe, because $d$ can be recovered from the public key whenever

$$d < \tfrac{1}{3} N^{1/4}$$

and the primes satisfy $q < p < 2q$.

The idea is that the public key contains a close approximation of a fraction built from the secret. Write $ed - k\varphi(N) = 1$ for some integer $k$. Dividing by $d\varphi(N)$ gives

$$\frac{e}{\varphi(N)} - \frac{k}{d} = \frac{1}{d\,\varphi(N)},$$

so $k/d$ is extremely close to $e/\varphi(N)$. The attacker does not know $\varphi(N)$, but $N - \varphi(N) = p + q - 1$ is tiny compared with $N$, so $e/N$ is nearly as good. A classical theorem about continued fractions says that any fraction this close to a number appears among the **convergents** of that number's continued fraction. The attacker expands $e/N$, and for each convergent $k/d$ guesses $\varphi(N) = (ed - 1)/k$. A right guess gives $p + q = N - \varphi(N) + 1$, and then $p$ and $q$ are the roots of $x^2 - (p+q)x + N$.

Take $N = 68461$ and $e = 27173$. The continued fraction of $e/N$ starts $[0; 2, 1, 1, 12, \dots]$, with convergents $0/1$, $1/2$, $1/3$ and $2/5$. The convergent $2/5$ gives $\varphi(N) = (27173 \cdot 5 - 1)/2 = 67932$, so $p + q = 530$. The quadratic $x^2 - 530x + 68461$ has discriminant $7056 = 84^2$ and roots 307 and 223, which multiply to $N$. The private exponent was $d = 5$, below the bound $\tfrac{1}{3} N^{1/4} \approx 5.39$.

The program repeats the toy example and then attacks a 1024-bit key whose $d$ has 250 bits. It needs a helper that generates toy primes with the Miller-Rabin test from [primality testing](/primality-testing-and-factoring), shown in full below the output.

```python title="wiener.py"
import random
from math import gcd, isqrt, log2
from rsakey import random_prime
def wiener(e, N):                           # test each convergent k/d of e/N
    h0, h1, k0, k1, a, b, tried = 0, 1, 1, 0, e, N, 0
    while b:
        t, a, b = a // b, b, a % b
        h0, h1, k0, k1 = h1, t * h1 + h0, k1, t * k1 + k0
        k, d, tried = h1, k1, tried + 1
        if k and (e * d - 1) % k == 0:
            s = N - (e * d - 1) // k + 1    # p + q, if k/d is right
            r = isqrt(max(s * s - 4 * N, 0))
            if r * r == s * s - 4 * N:
                return d, (s + r) // 2, (s - r) // 2, tried

print("toy key (d, p, q, convergents tried):", wiener(27173, 68461))
rng = random.Random(2026)
p, q = random_prime(512, rng), random_prime(512, rng)
N, phi = p * q, (p - 1) * (q - 1)
d = rng.getrandbits(250) | (1 << 249) | 1   # a 250-bit private exponent
while gcd(d, phi) != 1: d += 2
found = wiener(pow(d, -1, phi), N)
print(f"{N.bit_length()}-bit N, Wiener bound 2^{log2(N) / 4 - log2(3):.1f}")
print("d bits:", d.bit_length(), " recovered:", found[0] == d,
      " factors N:", found[1] * found[2] == N, " tried:", found[3])
```

```text output-of="wiener"
toy key (d, p, q, convergents tried): (5, 307, 223, 4)
1024-bit N, Wiener bound 2^254.3
d bits: 250  recovered: True  factors N: True  tried: 152
```

<details><summary>Full program: the toy key generator used by several programs</summary>

```python title="rsakey.py"
# Toy RSA key generation for this chapter's programs, for learning only.
# Real systems use a vetted library and a cryptographic random source.
SMALL = [p for p in range(3, 1000, 2) if all(p % q for q in range(3, p, 2))]


def is_probable_prime(n, rng, rounds=40):        # Miller-Rabin
    if n < 1000:
        return n == 2 or n in SMALL
    if n % 2 == 0 or any(n % p == 0 for p in SMALL):
        return False
    d, s = n - 1, 0
    while d % 2 == 0:
        d, s = d // 2, s + 1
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


def random_prime(bits, rng, e=65537):            # top two bits set, gcd(e, p - 1) = 1
    while True:
        n = rng.getrandbits(bits) | (3 << (bits - 2)) | 1
        if (n - 1) % e and is_probable_prime(n, rng):
            return n


def make_key(bits, rng, e=65537):                # returns N, e, d, p, q
    p = random_prime(bits // 2, rng, e)
    q = random_prime(bits // 2, rng, e)
    d = pow(e, -1, (p - 1) * (q - 1))
    return p * q, e, d, p, q


if __name__ == "__main__":
    import random
    rng = random.Random(1)
    print("2^127 - 1 prime:", is_probable_prime(2**127 - 1, rng))
    print("561 prime:", is_probable_prime(561, rng))
    N, e, d, p, q = make_key(512, rng)
    print("512-bit key works:", N.bit_length(), pow(pow(42, e, N), d, N) == 42)
```

</details>

Wiener's bound is not the end of the story. Boneh and Durfee pushed it in 2000 to $d < N^{0.292}$ with lattice methods, and there are related **partial key exposure** attacks: with $e = 65537$ and a 2048-bit modulus, an attacker who learns a quarter of the bits of $d$ (512 bits, for example from a side channel) can compute the rest. The rule is simple: never choose a small $d$. Fast decryption comes safely from the [CRT](/euler-fermat-and-the-crt#rsa-crt), which keeps $d$ full size.

> [!DEEPER] Going deeper
> Legendre's theorem says that if $|x - k/d| < 1/(2d^2)$, then $k/d$ is a convergent of $x$. For Wiener's attack, $x = e/N$. Since $ed - k\varphi(N) = 1$ and $N - \varphi(N) = p + q - 1 < 3\sqrt{N}$ when $q < p < 2q$,
>
> $$\left|\frac{e}{N} - \frac{k}{d}\right| = \frac{|ed - kN|}{dN} = \frac{|1 - k(N - \varphi(N))|}{dN} < \frac{3k\sqrt{N}}{dN}.$$
>
> Because $e < \varphi(N)$, also $k < d$, so the right side is below $3/\sqrt{N}$. With $d < \tfrac{1}{3}N^{1/4}$ we have $3d^2 < \tfrac{1}{3}\sqrt{N}$, hence $3/\sqrt{N} < 1/(3d^2) < 1/(2d^2)$, and Legendre's condition holds. The number of convergents is about the number of bits of $N$, so the search is fast.

<Quiz id="q4" />

## PKCS #1 v1.5 padding {#pkcs1-v15}

The structural attacks all come from feeding the message straight into the formula. The obvious fix is to wrap the message in a format that adds randomness before encrypting. The first widely deployed format, published in 1993 as PKCS #1 version 1.5, builds a block of $k$ bytes, where $k$ is the byte length of $N$:

$$\texttt{00}\;\|\;\texttt{02}\;\|\;\text{PS}\;\|\;\texttt{00}\;\|\;M.$$

PS is a string of at least 8 random nonzero bytes, and the zero byte after it marks where the message starts. The block is read as a number and encrypted with the RSA function. The random bytes make encryption probabilistic, so the IND-CPA distinguisher and the lookup table fail, and they also break the arithmetic relations between messages.

For a 2048-bit key, $k = 256$, and a message of $|M|$ bytes gets $256 - 3 - |M|$ bytes of padding. The minimum of 8 padding bytes caps the message at 245 bytes.

![Two byte layouts of a 256-byte block. The upper one, PKCS #1 v1.5, is the byte 00, the byte 02, at least 8 random nonzero bytes, a 00 byte, and a message of at most 245 bytes. The lower one, OAEP with SHA-256, is a 00 byte, a 32-byte masked seed and a 223-byte masked data block; the data block before masking is a 32-byte label hash, zero bytes, the byte 01 and a message of at most 190 bytes.](figures/padding-layouts.svg)

*Figure 2. The two RSA encryption formats of PKCS #1 for a 2048-bit key. OAEP, the lower layout, is the subject of the second half of this chapter.*

On decryption, the receiver checks the format: the block must begin with 00 02, and a 00 must follow the padding. It is tempting to think that the random padding settles the matter. The next section shows that the check itself, if anyone can see its outcome, gives the plaintext away.

## Bleichenbacher's padding oracle {#bleichenbacher}

In 1998 Daniel Bleichenbacher showed how to decrypt any PKCS #1 v1.5 ciphertext using a server that only answers one question: did this ciphertext decrypt to a correctly padded block? Such a server is called a **padding oracle**. SSL servers of the time were oracles by accident, because they sent a different error for bad padding than for other failures, or took a different amount of time.

Let $B = 2^{8(k-2)}$. A correctly padded block starts with the bytes 00 02, so as a number it lies in the interval $[2B, 3B)$. The attacker holds a target ciphertext $c$ of an unknown, correctly padded block $m$. Malleability lets the attacker choose a number $s$ and send

$$c' = c \cdot s^e \bmod N,$$

which decrypts to $ms \bmod N$. If the server says "valid", the attacker learns that $2B \le ms - rN < 3B$ for some integer $r$. That pins $m$ to the interval

$$\frac{2B + rN}{s} \le m < \frac{3B + rN}{s}.$$

![An attacker on the left sends c prime equal to c times s to the e modulo N to a server on the right, which holds d and replies only valid or invalid. Below, a number line from 0 to N with the band from 2B to 3B shaded. Three bars under it show the set of possible m: the whole band at the start, a narrower piece after the first accepted s, a much narrower one after more, and finally a single point, the message m.](figures/bleichenbacher.svg)

*Figure 3. The padding oracle. Each accepted multiplier s cuts the interval that must contain m, until one value is left.*

The attack starts from $[2B, 3B - 1]$ and repeats two steps. It searches upwards for a multiplier $s$ that the server accepts, then intersects the current interval with the ones that answer allows. Once a single interval remains, the search can pick $s$ so that each accepted query roughly halves it, and the interval shrinks to the single value $m$. The core of the toy attack, against a server with a 512-bit key, is the oracle and the narrowing step:

```python id="bb-core"
def oracle(c):                               # the server: "is the padding valid?"
    global queries
    queries += 1
    x = pow(c, d, N).to_bytes(k, "big")
    return x[:2] == b"\x00\x02" and 0 not in x[2:10] and 0 in x[10:]

def ceil_div(a, b):
    return -(-a // b)

def narrow(M, s):                            # keep the m in M with m*s mod N in [2B, 3B)
    out = []
    for a, b in M:
        for r in range(ceil_div(a * s - 3 * B + 1, N), (b * s - 2 * B) // N + 1):
            lo, hi = max(a, ceil_div(2 * B + r * N, s)), min(b, (3 * B - 1 + r * N) // s)
            if lo <= hi:
                out.append((lo, hi))
    return sorted(set(out))
```

```text output-of="bleichenbacher"
modulus bits: 512  bytes k: 64
recovered: True b'attack at dawn'
oracle queries: 6727  rounds: 479
```

The oracle checks the format exactly as described: 00 02, eight nonzero bytes, then a 00 somewhere. With $k = 64$, the starting interval has width $B = 2^{496}$, so about 496 halvings are needed, and the run used 479 rounds and 6727 queries in all. In general the number of queries grows like $(\log N)^2$, polynomial in the key length. For a 2048-bit key and the stricter checks of real servers it comes to about a million.

<details><summary>Full program: Bleichenbacher's attack on a toy server</summary>

```python title="bleichenbacher.py"
# Bleichenbacher's padding-oracle attack on a toy 512-bit key, for learning only.
import random
from rsakey import make_key

rng = random.Random(1998)
N, e, d, p, q = make_key(512, rng)
k = (N.bit_length() + 7) // 8                # modulus length in bytes
B = 2 ** (8 * (k - 2))

def pad_v15(msg):                            # 00 02 | nonzero random bytes | 00 | msg
    ps = bytes(rng.randrange(1, 256) for _ in range(k - 3 - len(msg)))
    return int.from_bytes(b"\x00\x02" + ps + b"\x00" + msg, "big")

queries = 0

def oracle(c):                               # the server: "is the padding valid?"
    global queries
    queries += 1
    x = pow(c, d, N).to_bytes(k, "big")
    return x[:2] == b"\x00\x02" and 0 not in x[2:10] and 0 in x[10:]

def ceil_div(a, b):
    return -(-a // b)

def narrow(M, s):                            # keep the m in M with m*s mod N in [2B, 3B)
    out = []
    for a, b in M:
        for r in range(ceil_div(a * s - 3 * B + 1, N), (b * s - 2 * B) // N + 1):
            lo, hi = max(a, ceil_div(2 * B + r * N, s)), min(b, (3 * B - 1 + r * N) // s)
            if lo <= hi:
                out.append((lo, hi))
    return sorted(set(out))

def next_s(M, s, c):                         # find the next s that the oracle accepts
    if len(M) > 1 or s == 0:                 # steps 2a and 2b: walk upwards
        s = max(s + 1, ceil_div(N, 3 * B))
        while not oracle(c * pow(s, e, N) % N):
            s += 1
        return s
    a, b = M[0]                              # step 2c: one interval left
    r = ceil_div(2 * (b * s - 2 * B), N)
    while True:
        for s in range(ceil_div(2 * B + r * N, b), (3 * B - 1 + r * N) // a + 1):
            if oracle(c * pow(s, e, N) % N):
                return s
        r += 1

secret = pad_v15(b"attack at dawn")
c = pow(secret, e, N)                        # the intercepted ciphertext
M, s, rounds = [(2 * B, 3 * B - 1)], 0, 0
while not (len(M) == 1 and M[0][0] == M[0][1]):
    s = next_s(M, s, c)
    M = narrow(M, s)
    rounds += 1
m = M[0][0]
print("modulus bits:", N.bit_length(), " bytes k:", k)
print("recovered:", m == secret, m.to_bytes(k, "big")[-14:])
print("oracle queries:", queries, " rounds:", rounds)
```

</details>

The fix adopted at the time was to make the server behave identically for every failure: on bad padding, continue with a random value in place of the decrypted one, and fail later in the handshake as for any other error. That fix is fragile. In 2017, 19 years after the original paper, the ROBOT study (Return Of Bleichenbacher's Oracle Threat) found working oracles in TLS implementations used by Facebook, Cisco and F5, among others, created by small differences in error codes, connection resets or timing.

Two lessons carry over to every scheme. Any leak about a decryption, even one bit per query, can be enough to decrypt completely. And malleability is what lets an attacker turn that bit into information about a message it chose to attack. OAEP is designed to remove both.

<Quiz id="q5" />

## Timing and other side channels {#timing}

The plain way to compute $c^d \bmod N$ is square-and-multiply: walk through the bits of $d$, square at every bit, and multiply by $c$ at every 1 bit. The work therefore depends on the secret bits. In 1996 Paul Kocher showed that this is measurable. An attacker who times many decryptions of known ciphertexts, with microsecond resolution, can recover the bits of $d$ one at a time. Each guess about the next bit predicts which decryptions should take longer, and the right guess is the one that matches the measurements. The number of timings needed grows only in proportion to the key length, and the attack works against any code whose running time depends on the key.

There are two standard defences, and real libraries use both.

1. **Constant-time exponentiation.** The **Montgomery ladder** keeps two values and performs one multiplication and one squaring for every bit, whatever its value. Fixed-window methods also give a fixed sequence of operations. A constant operation count is only the beginning: constant-time code must also avoid branches and memory addresses that depend on secret bits, which is why it is written with care in C or assembly.
2. **Blinding.** Pick a fresh random $r$ with $\gcd(r, N) = 1$ and decrypt $c' = c\, r^e \bmod N$ instead of $c$. The result is $m' = (c r^e)^d = m r$, and $m = m' r^{-1} \bmod N$. The exponentiation now works on a value the attacker neither knows nor controls, so timings no longer line up with chosen inputs. OpenSSL has blinded RSA by default since 2003.

The program counts the operations of both exponentiations on the toy key and then checks that blinding gives the right answer.

<details><summary>Full program: operation counts and blinding on the toy key, with its output</summary>

```python title="timing.py"
# Counting the work in RSA decryption on the toy key, for learning only.
import random
N, e, d = 3233, 17, 2753

def square_and_multiply(c, d):              # multiplies only for 1 bits
    x, ops = 1, 0
    for bit in bin(d)[2:]:
        x, ops = x * x % N, ops + 1
        if bit == "1":
            x, ops = x * c % N, ops + 1
    return x, ops

def ladder(c, d):                           # one multiply and one square per bit
    r, ops = [1, c], 0
    for bit in map(int, bin(d)[2:]):
        r[1 - bit] = r[0] * r[1] % N
        r[bit] = r[bit] * r[bit] % N
        ops += 2
    return r[0], ops
for dd in (2048, 2753, 4095):               # three 12-bit exponents
    print(f"d = {dd} = {dd:b}: square-and-multiply {square_and_multiply(5, dd)[1]} ops,"
          f" ladder {ladder(5, dd)[1]} ops")
c, r = 2790, random.Random(7).randrange(2, N)   # blinding: decrypt c * r^e instead
print("plain:", ladder(c, d)[0], " r =", r, " blinded:",
      ladder(c * pow(r, e, N) % N, d)[0] * pow(r, -1, N) % N)
```

```text output-of="timing"
d = 2048 = 100000000000: square-and-multiply 13 ops, ladder 24 ops
d = 2753 = 101011000001: square-and-multiply 17 ops, ladder 24 ops
d = 4095 = 111111111111: square-and-multiply 24 ops, ladder 24 ops
plain: 65  r = 1328  blinded: 65
```

</details>

Three 12-bit exponents, 2048, 2753 and 4095, cost 13, 17 and 24 operations with square-and-multiply: 12 squarings plus one multiplication for each 1 bit. The ladder costs 24 for all three. Blinding the ciphertext 2790 with $r = 1328$ still decrypts to 65. The ladder in this program still indexes a list with the secret bit, which a cache attack could observe; that is the kind of detail Python cannot control.

Time is not the only channel. A device's power consumption and its electromagnetic emanation also follow the operations it performs, and on a smart card an attacker can measure both directly. Such devices need blinding of the message and of the exponent, and masking of intermediate values. The hardware side of these attacks, and the faults that make a single wrong CRT decryption reveal the factors, are covered in [fault attacks on RSA and ECC](/fault-attacks-on-rsa-and-ecc).

<Quiz id="q6" />

## OAEP: mixing message and randomness in two Feistel rounds {#oaep}

PKCS #1 v1.5 added randomness but left two problems: an attacker can construct ciphertexts that decrypt to well-formed blocks without knowing what is inside them, and malleability survives. Bellare and Rogaway's **Optimal Asymmetric Encryption Padding** (OAEP, 1994) attacks both. It mixes the message and a random string through two rounds of a [Feistel-like network](/feistel-networks-and-des) before the RSA function is applied, so that changing any bit of a ciphertext scrambles the whole decrypted block.

> [!DEFINITION] OAEP
> Let the RSA block have $n$ bits and fix two parameters $k_0$ and $k_1$. Two hash functions are used,
>
> $$G: \{0,1\}^{k_0} \to \{0,1\}^{n-k_0}, \qquad H: \{0,1\}^{n-k_0} \to \{0,1\}^{k_0}.$$
>
> A message has $n - k_0 - k_1$ bits. To encrypt $m$, choose a random $r$ of $k_0$ bits and compute
>
> $$
> \begin{aligned}
> s &= (m \,\|\, 0^{k_1}) \oplus G(r),\\
> t &= r \oplus H(s),\\
> c &= (s \,\|\, t)^e \bmod N.
> \end{aligned}
> $$
>
> To decrypt, compute $s \,\|\, t = c^d \bmod N$, then $r = t \oplus H(s)$ and $m \,\|\, z = s \oplus G(r)$. If $z$ is not $k_1$ zero bits, reject the ciphertext (output $\bot$); otherwise output $m$.

![A two-round Feistel diagram. At the top, the left input is the message followed by zeros and the right input is the random string r. In round one, r goes through G and the result is XORed into the left branch, giving s. In round two, s goes through H and the result is XORed into the right branch, giving t. At the bottom, s and t are concatenated and fed to the RSA function, c equals s concatenated with t, to the power e, modulo N.](figures/oaep-feistel.svg)

*Figure 4. OAEP. The randomness r masks the message through G, and the masked message s masks r through H.*

Each piece has a job.

- **The randomness $r$** makes encryption probabilistic. The same message encrypts to a different block every time.
- **$G$** stretches the short $r$ into a mask as long as the message block. This is mask generation, and $s$ looks random unless one knows $r$.
- **$H$** locks $r$ to $s$. To recover $r$ from $t$ one needs $H(s)$, so one needs all of $s$, and $s$ is hidden inside the RSA function. To unmask the message one then needs $r$. This two-way dependence means a decryptor learns nothing unless it has the whole preimage $s \,\|\, t$.
- **The zero block $0^{k_1}$** is redundancy. A ciphertext that was not produced by encrypting a known message decrypts to a block whose last $k_1$ bits are essentially random, so it passes the check with probability about $2^{-k_1}$. Producing a valid ciphertext therefore requires knowing its plaintext, a property called **plaintext awareness**, and that is what defeats chosen-ciphertext attacks such as Bleichenbacher's.

## OAEP as standardised {#oaep-standard}

OAEP is standardised in PKCS #1 version 2.2, published as RFC 8017. The standard uses one hash function, usually SHA-256, for both $G$ and $H$, by way of a **mask generation function**. MGF1 hashes its input followed by a 32-bit counter, for the counter values 0, 1, 2 and so on, and concatenates the digests until it has enough bytes:

$$\begin{aligned}\text{MGF1}(x,\ell) = {}&\text{the first } \ell \text{ bytes of}\\ &\text{Hash}(x\|0)\,\|\,\text{Hash}(x\|1)\,\|\,\cdots\end{aligned}$$

The standard's encoded block, for a modulus of $k$ bytes and a hash of $h$ bytes, is

$$\texttt{00} \;\|\; \text{maskedSeed} \;\|\; \text{maskedDB},$$

where the data block DB is $\text{lHash} \,\|\, \text{PS} \,\|\, \texttt{01} \,\|\, M$ and PS is a run of zero bytes. The random seed of $h$ bytes plays the part of $r$, maskedDB plays $s$ and maskedSeed plays $t$. The leading bytes lHash, PS and 01 play the part of the zero block: a decryptor checks all of them. lHash is the hash of a **label** $L$, an optional string bound to the ciphertext (empty by default). A ciphertext made under one label fails to decrypt under another, which separates uses of the same key, such as payroll records and audit logs.

The data block has $k - h - 1$ bytes and must hold lHash, the 01 byte and the message, so the longest message is

$$k - 2h - 2 = 256 - 64 - 2 = 190 \text{ bytes}$$

for a 2048-bit key with SHA-256.

```python id="oaep-core"
def mgf1(seed, length):                      # hash seed || counter until long enough
    out = b"".join(H(seed + i.to_bytes(4, "big")).digest()
                   for i in range((length + HLEN - 1) // HLEN))
    return out[:length]

xor = lambda a, b: bytes(x ^ y for x, y in zip(a, b))

def oaep_encode(msg, k, seed, label=b""):
    if len(msg) > k - 2 * HLEN - 2:
        raise ValueError("message too long")
    db = H(label).digest() + bytes(k - len(msg) - 2 * HLEN - 2) + b"\x01" + msg
    masked_db = xor(db, mgf1(seed, k - HLEN - 1))          # the s half
    masked_seed = xor(seed, mgf1(masked_db, HLEN))         # the t half
    return b"\x00" + masked_seed + masked_db

def oaep_decode(em, k, label=b""):
    y, masked_seed, masked_db = em[0], em[1:1 + HLEN], em[1 + HLEN:]
    seed = xor(masked_seed, mgf1(masked_db, HLEN))
    db = xor(masked_db, mgf1(seed, k - HLEN - 1))
    rest = db[HLEN:].lstrip(b"\x00")
    if y != 0 or db[:HLEN] != H(label).digest() or rest[:1] != b"\x01":
        raise ValueError("decryption error")             # one error for every failure
    return rest[1:]
```

The full program wraps these functions around a 2048-bit toy key, checks SHA-256 of the empty label against NIST's published test vector, and tries the cases that matter.

```text output-of="oaep"
SHA-256 of the empty label: e3b0c44298fc1c14 ...
modulus bytes k: 256  longest message: 190 bytes
same message, same ciphertext? False
both decrypt: True
one flipped ciphertext bit: decryption error
wrong label: decryption error
190 bytes: True
191 bytes: message too long
```

<details><summary>Full program: RSA-OAEP with SHA-256 on a toy 2048-bit key</summary>

```python title="oaep.py"
# RSA-OAEP with SHA-256 and MGF1 as in PKCS #1 v2.2 (RFC 8017), for learning only.
# Real systems use a vetted library; the seeded generator below only makes the run repeatable.
import hashlib
import random
from rsakey import make_key

H, HLEN = hashlib.sha256, 32

def mgf1(seed, length):                      # hash seed || counter until long enough
    out = b"".join(H(seed + i.to_bytes(4, "big")).digest()
                   for i in range((length + HLEN - 1) // HLEN))
    return out[:length]

xor = lambda a, b: bytes(x ^ y for x, y in zip(a, b))

def oaep_encode(msg, k, seed, label=b""):
    if len(msg) > k - 2 * HLEN - 2:
        raise ValueError("message too long")
    db = H(label).digest() + bytes(k - len(msg) - 2 * HLEN - 2) + b"\x01" + msg
    masked_db = xor(db, mgf1(seed, k - HLEN - 1))          # the s half
    masked_seed = xor(seed, mgf1(masked_db, HLEN))         # the t half
    return b"\x00" + masked_seed + masked_db

def oaep_decode(em, k, label=b""):
    y, masked_seed, masked_db = em[0], em[1:1 + HLEN], em[1 + HLEN:]
    seed = xor(masked_seed, mgf1(masked_db, HLEN))
    db = xor(masked_db, mgf1(seed, k - HLEN - 1))
    rest = db[HLEN:].lstrip(b"\x00")
    if y != 0 or db[:HLEN] != H(label).digest() or rest[:1] != b"\x01":
        raise ValueError("decryption error")             # one error for every failure
    return rest[1:]

rng = random.Random(1994)
N, e, d, p, q = make_key(2048, rng)
k = (N.bit_length() + 7) // 8
print("SHA-256 of the empty label:", H(b"").hexdigest()[:16], "...")
assert H(b"").hexdigest() == ("e3b0c44298fc1c149afbf4c8996fb924"
                              "27ae41e4649b934ca495991b7852b855")   # NIST test vector, empty message

def encrypt(msg, label=b""):
    em = oaep_encode(msg, k, rng.randbytes(HLEN), label)
    return pow(int.from_bytes(em, "big"), e, N)

def decrypt(c, label=b""):
    try:
        return oaep_decode(pow(c, d, N).to_bytes(k, "big"), k, label)
    except ValueError as err:
        return str(err)

print("modulus bytes k:", k, " longest message:", k - 2 * HLEN - 2, "bytes")
msg = b"meet at the north gate at noon"
c1, c2 = encrypt(msg), encrypt(msg)
print("same message, same ciphertext?", c1 == c2)
print("both decrypt:", decrypt(c1) == msg and decrypt(c2) == msg)
print("one flipped ciphertext bit:", decrypt(c1 ^ (1 << 1000)))
print("wrong label:", decrypt(encrypt(msg, b"payroll"), b"audit"))
print("190 bytes:", decrypt(encrypt(bytes(190))) == bytes(190))
try:
    encrypt(bytes(191))
except ValueError as err:
    print("191 bytes:", err)
```

</details>

Notice that `oaep_decode` raises the same error whether the first byte, the label hash or the separator is wrong. A decoder that reported these failures differently, or took measurably different times for them, would hand the attacker a new oracle, and attacks of exactly this kind against careless OAEP decoders have been published. The toy decoder is not constant time; a real one must be.

<Quiz id="q7" />

## Why OAEP is secure: the random oracle model {#rom}

The proof for OAEP uses the random oracle model from [applications of hash functions](/applications-of-hash-functions#random-oracle) and treats $G$ and $H$ as **random oracles**. As a reminder, a random oracle is an idealised hash function. Anyone in the proof, the adversary included, can send it inputs. On a new input it returns a fresh uniformly random output, and on a repeated input it returns the same output as before. Proofs in this **random oracle model** (ROM) let the reduction watch and answer every hash query.

> [!THEOREM] RSA-OAEP (Fujisaki, Okamoto, Pointcheval and Stern, 2004)
> If the RSA function is hard to invert (the RSA assumption) and $G$ and $H$ are random oracles, then RSA-OAEP is IND-CCA2 secure.

The intuition follows the roles above. The reduction is given an RSA instance $y$ to invert, and it runs the adversary with the challenge ciphertext $y$. It plays both oracles itself and records every query. When the adversary asks for a decryption of some $c$, the reduction looks through the recorded queries for a pair that encrypts to $c$ and passes the zero check. If it finds one, it answers with that message, without the private key. If it finds none, the adversary never queried $G$ at the right $r$, so the redundancy bits of $c$ are random from its point of view, and the reduction can safely answer $\bot$. To learn anything about the challenge message, the adversary must query $H$ at the challenge's $s$, and that query hands the reduction part of the RSA preimage of $y$. For RSA, part of the preimage is enough to compute all of it, so a successful adversary would let the reduction [invert RSA](/reduction-proofs).

A proof in the random oracle model is an argument about an idealisation. SHA-256 is a fixed public function and not a random oracle, and there are contrived schemes that are secure in the model and insecure with every real hash. Schemes with proofs in the standard model, such as Cramer-Shoup encryption, exist but are less efficient. No attack on RSA-OAEP with SHA-256 exploits the gap, and it is regarded as secure in practice.

> [!DEEPER] Going deeper
> OAEP's proof history shows that security proofs can be wrong for years. Bellare and Rogaway's 1994 paper argued chosen-ciphertext security, but its argument in effect covered only the weaker non-adaptive notion (IND-CCA1), where the adversary stops asking decryption questions once it sees the challenge. In 2001 Victor Shoup showed that the claimed IND-CCA2 proof could not work as written: relative to a specially built one-way permutation, OAEP is not IND-CCA2 secure. He also gave a variant, OAEP+. In the same year Fujisaki, Okamoto, Pointcheval and Stern proved that OAEP itself is IND-CCA2 secure for the RSA function specifically, using the fact that recovering part of an RSA preimage lets one recover all of it. Their reduction is looser, meaning it turns an attack on OAEP into a slower algorithm for inverting RSA, and the journal version appeared in 2004.

<Quiz id="q8" />

## Choosing RSA encryption today {#practice}

The parameters in use today are these.

| Parameter | Typical choice |
|---|---|
| Modulus $N$ | 2048 to 4096 bits; 2048 is the minimum |
| Hash for $G$ and $H$ | SHA-256, through MGF1 |
| Randomness $k_0$ | 256 bits (one SHA-256 output) |
| Longest message, 2048-bit key | $k - 2h - 2 = 190$ bytes |

A limit of 190 bytes is enough for a symmetric key and little else. Real systems therefore encrypt a fresh symmetric key with RSA and the data with that key, the pattern called [hybrid encryption](/elgamal-and-hybrid-encryption).

The two formats of PKCS #1 compare as follows.

| | PKCS #1 v1.5 | OAEP |
|---|---|---|
| Published | 1993 | 1994 (proof settled in 2004) |
| Security | no proof; broken by Bleichenbacher's attack | IND-CCA2 in the random oracle model |
| Randomness | random nonzero padding bytes | seed mixed in by hashing |
| Check on decryption | prefix 00 02 and a 00 separator | label hash, zeros and 01, all masked |
| Status | deprecated for new designs | the current standard |

PKCS #1 v1.5 survives in legacy and embedded systems for backward compatibility. TLS 1.3, published in 2018, removed RSA key transport altogether and establishes keys with Diffie-Hellman, while earlier TLS releases and plenty of protocols outside the web still accept v1.5. A new design should use OAEP, or better, a key-encapsulation mechanism inside a hybrid scheme, and should never reuse a key for both formats.

To check the length rule on your own, work out the longest message that RSA-OAEP with SHA-512 can carry under a 4096-bit key.

> [!SOLUTION] Show solution
> 1. A 4096-bit modulus has $k = 4096/8 = 512$ bytes.
> 2. SHA-512 has $h = 64$ bytes.
> 3. The limit is $k - 2h - 2 = 512 - 128 - 2 = 382$ bytes.
