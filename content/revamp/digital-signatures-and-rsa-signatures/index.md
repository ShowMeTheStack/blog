---
title: "Digital Signatures and RSA Signatures"
slug: "digital-signatures-and-rsa-signatures"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a digital signature promises that a MAC cannot, how unforgeability is defined, why textbook RSA signatures can be forged, and how hashing repairs them: RSA-FDH and its loose proof, RSA-PSS and its tight one, PKCS #1 v1.5 signatures with Bleichenbacher's forgery, and RSA key sizes."
tags: [cryptography, digital-signatures, euf-cma, suf-cma, non-repudiation, rsa, rsa-fdh, rsa-pss, pkcs1, bleichenbacher]
series: "cryptography"
series_order: 37
teaches: [crypto-signature-syntax, crypto-non-repudiation, crypto-signature-euf-cma, crypto-signature-suf-cma, crypto-weak-signature-notions, crypto-signature-applications, crypto-hash-then-sign, crypto-textbook-rsa-signatures, crypto-rsa-signature-forgeries, crypto-rsa-fdh, crypto-fdh-security-proof, crypto-rsa-pss, crypto-pkcs1-v15-signatures, crypto-bleichenbacher-signature-forgery, crypto-rsa-signature-key-sizes]
mentions: [macs-and-hmac, x509-certificates, certificate-chains, shattered-sha1-collision, mgf1, random-oracle-model, coron-fdh-bound, tls-1-3, eidas, hardware-security-modules, blockchain-malleability]
prerequisites: [rsa, attacks-on-textbook-rsa-and-oaep, macs-and-hmac, indistinguishability-and-unforgeability, reduction-proofs, hash-functions-and-merkle-damgard]
merged_from: []
---

A MAC tag convinces Bob that a message came from someone who holds the key he shares with Alice. A digital signature convinces anyone at all, and it does so without a shared secret: Alice signs with a private key that only she holds, and everyone checks the result with her public key. Diffie and Hellman described the idea in 1976, and the first construction appeared in the 1978 paper by Rivest, Shamir and Adleman, whose title begins "A Method for Obtaining Digital Signatures". Signatures now protect software updates, the keys of websites and the transactions on blockchains.

This chapter first pins down what a signature must guarantee and how that guarantee is stated as a game. It then builds RSA signatures: the bare formula, three ways to forge it, and the hashed and padded schemes that are deployed, namely RSA-FDH, RSA-PSS and PKCS #1 v1.5.

**Prerequisites:** [RSA](/rsa) and its [key generation](/rsa#keygen), the [attacks on textbook RSA](/attacks-on-textbook-rsa-and-oaep) including [the random oracle model](/attacks-on-textbook-rsa-and-oaep#rom) and the mask generation function [MGF1](/attacks-on-textbook-rsa-and-oaep#oaep-standard), [MACs](/macs-and-hmac) and their [forgery game](/macs-and-hmac#euf-cma), [reduction proofs](/reduction-proofs), and [collision resistance](/hash-functions-and-merkle-damgard).

## What a MAC cannot prove {#mac-limit}

Suppose Alice and Bob share a MAC key $K$. Alice sends `pay Bob 100` with a valid tag, and Bob is satisfied, because he knows he did not make the tag himself. A month later Bob shows a judge the message `pay Bob 1000` with a valid tag. The judge cannot decide who wrote it. Both parties hold $K$, so either could have computed any tag, and checking the tag requires $K$, which would let the judge forge tags too. A MAC tag is convincing only to someone who holds the key and knows that they did not create it.

A signature scheme breaks the symmetry between the two ends. It uses two keys: a **signing key** $sk$, kept by Alice alone, and a **verification key** $pk$, which she publishes. Anyone with $pk$ can check a signature, but creating one requires $sk$. A valid signature therefore points to the one party that could have made it. This gives authentication together with **non-repudiation**: the signer cannot credibly deny having signed. Neither side needs a secret shared in advance; the verifier only needs an authentic copy of $pk$.

![Two panels. Top, labelled "MAC: one shared key K": Alice and Bob each hold K, and an arrow carries m and a tag from Alice to Bob. Text below says both can compute tags, so a judge cannot tell which of them made one. Bottom, labelled "Signature: a key pair": Alice holds sk and an arrow carries m and sigma to a box for Bob, a judge or anyone holding pk, who can only verify. Text below says only Alice can sign and anyone with pk can verify.](figures/mac-vs-signature.svg)

*Figure 1. With a MAC both ends hold the same key; with a signature only the signer holds the signing key.*

**Why a signature must depend on the message.** A handwritten signature looks roughly the same on every document. That works on paper because the ink is bound to the page, imitating a hand takes skill, and an expert can examine the strokes. A digital document is a string of bits. Any fixed pattern can be copied from one file into another, and the copy leaves no trace. There is also no notion of the signer being physically present. A digital signature must therefore be computed from the message itself. The signature on `pay Alice 100` must look unrelated to the signature on `pay Alice 1000000`, and nobody without $sk$ may be able to turn one into the other.

## Three algorithms and correctness {#syntax}

A signature scheme has the same shape as a MAC with the key split in two.

> [!DEFINITION] Digital signature scheme
> A signature scheme consists of three algorithms, each running in probabilistic polynomial time:
> - $\mathsf{KeyGen}(1^\lambda)$ outputs a key pair $(pk, sk)$, where $\lambda$ is the security parameter.
> - $\mathsf{Sign}(sk, m)$ outputs a signature $\sigma$ on a message $m \in \{0,1\}^*$. It may use randomness.
> - $\mathsf{Vrfy}(pk, m, \sigma)$ outputs 1 (accept) or 0 (reject). It is deterministic.
>
> **Correctness:** $\mathsf{Vrfy}(pk, m, \mathsf{Sign}(sk, m)) = 1$ for every key pair that $\mathsf{KeyGen}$ can output and every message $m$.

The difference from a MAC sits in the first line. A MAC uses one key $k$ for both tagging and verifying, so anyone able to verify is also able to tag. Here the verifying key reveals nothing that helps sign, which is the source of non-repudiation.

> [!DEFINITION] Non-repudiation
> A scheme gives non-repudiation when a valid signature under $pk$ convinces a third party that the holder of the matching $sk$ produced it, so that the signer cannot credibly deny it.

Two mistakes about non-repudiation are common. The first is to expect it from a MAC, where the receiver could always have made the tag. The second is to forget that it rests on an assumption about the key: the [applications section](#applications) returns to what happens when $sk$ leaks.

<Quiz id="q1" />

## Unforgeability under chosen-message attack {#euf-cma}

What should "secure" mean for a signature? A real attacker sees many signatures over a key's lifetime, and it can often get the signer to sign messages of its own choosing: a certificate authority signs requests that customers submit, and a build server signs whatever code is pushed to it. The definition therefore gives the adversary a signing oracle and asks it to produce a valid signature on any message it never submitted. It is the [MAC forgery game](/macs-and-hmac#euf-cma) with one change: the adversary also receives the public key.

> [!DEFINITION] EUF-CMA for signatures
> 1. The challenger runs $\mathsf{KeyGen}(1^\lambda)$ to get $(pk, sk)$, gives $pk$ to the adversary $\mathcal{A}$ and sets $Q$ to the empty set.
> 2. $\mathcal{A}$ adaptively chooses messages $m$ and receives $\sigma = \mathsf{Sign}(sk, m)$; each $m$ is added to $Q$.
> 3. $\mathcal{A}$ outputs a pair $(m^*, \sigma^*)$ and wins if $\mathsf{Vrfy}(pk, m^*, \sigma^*) = 1$ and $m^* \notin Q$.
>
> We call the scheme EUF-CMA secure when every efficient $\mathcal{A}$ wins with negligible probability.

![A sequence diagram: the challenger's line runs down the left side and adversary A's line down the right side. The challenger gets pk and sk from KeyGen and sends pk. Inside a dashed frame labelled "repeat as often as A likes", A sends a message m of its choice, the challenger replies with sigma = Sign(sk, m) and adds m to the set Q. Finally A sends a forgery (m*, sigma*). A box at the bottom reads: A wins if Vrfy(pk, m*, sigma*) = 1 and m* is not in Q.](figures/euf-cma.svg)

*Figure 2. The EUF-CMA game. Signatures on chosen messages are free; the forgery must be on a message that was never signed.*

"Existential" means that any new message counts, including one that is meaningless. The adversary does not have to forge on a message chosen in advance. This is a deliberate strength: the designer of a scheme cannot predict which strings will matter in some future protocol, so the definition demands that none of them can be forged.

**No verification oracle.** The game gives the adversary no oracle that answers "is this signature valid?", and none is needed. The adversary holds $pk$ and can run $\mathsf{Vrfy}$ itself, so such an oracle would add nothing. In the MAC game the situation differs. Verifying a tag needs the secret key, so an oracle that answers "valid or not" hands the adversary information it could not compute alone, and some MAC definitions include one for that reason.

**Strong unforgeability.** EUF-CMA does not count a fresh signature on a message that was already signed. **SUF-CMA** does. The challenger records the set $Q'$ of message and signature pairs it returned, and the adversary wins with any valid $(m^*, \sigma^*) \notin Q'$. A scheme that is EUF-CMA but not SUF-CMA is **malleable**: from one valid signature on $m$, an attacker can make a different valid signature on the same $m$. The message is unchanged, so this sounds harmless, but it matters wherever the signature itself is used as data. Blockchains name a transaction by the hash of its bytes, signature included, and a mauled signature changes that name while the payment stays valid, which confuses any software that tracks payments by name. A scheme in which every message has exactly one valid signature, such as RSA-FDH later in this chapter, gets strong unforgeability from ordinary unforgeability for free.

**Weaker notions.** Three weaker goals appear in the literature, each giving the adversary less freedom:

- **Universal unforgeability (UUF-CMA):** after key generation the challenger picks a target message, and the adversary must forge a signature on that target.
- **Selective unforgeability:** the adversary names its target before $pk$ even exists.
- **No-message attack:** the adversary gets only $pk$, with no signing oracle at all.

The notions form a chain. SUF-CMA implies EUF-CMA, and EUF-CMA implies each of the three weaker notions, and the implications are strict. The weak notions are used mainly in theory and as stepping stones inside proofs. Deployed schemes aim for EUF-CMA or SUF-CMA, and the textbook RSA scheme below fails even the weakest existential goal, since it can be forged with no signing queries at all.

<Quiz id="q2" />

## Where signatures are used {#applications}

Signatures appear wherever someone must check a message without sharing a secret with its author:

- **Software.** Operating-system updates, Linux package managers such as apt and app stores sign what they distribute, and the installer refuses anything that does not verify. Package ecosystems such as npm and PyPI, the index behind pip, attach signatures or signed attestations to packages.
- **Websites.** An X.509 certificate is a signed statement that a public key belongs to a domain name. In a TLS handshake the server presents a chain of such certificates and also signs the handshake transcript, which proves that it holds the private key.
- **Money and mail.** Bitcoin transactions are authorised by ECDSA or Schnorr signatures, and S/MIME and PGP sign email.
- **Law.** Electronic signatures have legal standing under the eIDAS regulation in the European Union and the ESIGN Act in the United States.

**Trust in the public key.** A signature proves only that the holder of the matching $sk$ signed, so the verifier must know that $pk$ really belongs to the claimed signer. On the web this comes from a chain of trust. A root key that ships with the browser or operating system signs intermediate X.509 certificates, and those sign the end-entity certificates of servers. A later chapter on public-key infrastructure builds this chain. A valid signature under a public key you have no reason to trust proves nothing about who signed.

**Control of the key.** Non-repudiation assumes that only the signer could use $sk$. If the key is stolen, leaked or shared with a colleague, anyone holding a copy could have produced the signature, and non-repudiation is lost. This is why signing keys live in protected storage such as smart cards and hardware security modules, why there are mechanisms to revoke a key, and why eIDAS requires a qualified electronic signature to be made with a qualified signature creation device, a piece of hardware that holds the key.

**Signatures as commitments.** In practice a scheme signs a hash $H(m)$ of the message (the [hash-then-sign](#fdh) approach below). If someone can find two messages $m_1 \ne m_2$ with $H(m_1) = H(m_2)$, then any signature on $m_1$ verifies for $m_2$ as well. An attacker could prepare a harmless contract and a harmful one with the same hash, get the harmless one signed and later present the other. A signature is a binding commitment only as long as the hash is collision resistant. In 2017 the SHAttered team published the first SHA-1 collision, two different PDF files with the same digest, and it is the reason new signatures use SHA-256 or a stronger hash.

<Quiz id="q3" />

## Textbook RSA signatures {#textbook}

RSA gives a signature scheme by swapping the roles of the two exponents. With a key $(N, e, d)$ from [RSA key generation](/rsa#keygen), the signer applies the private exponent and anyone can undo it with the public one:

$$
\begin{aligned}
\sigma &= m^d \bmod N, \\
\text{accept iff } \sigma^e &\equiv m \pmod N.
\end{aligned}
$$

Correctness is the argument that makes [RSA decryption work](/rsa#correctness): $\sigma^e = (m^d)^e = m^{ed} \equiv m \pmod N$.

**A small example.** Take $p = 11$ and $q = 13$, so $N = 143$ and $\varphi(N) = 10 \cdot 12 = 120$. With $e = 7$ the private exponent is $d = 103$, because $7 \cdot 103 = 721 = 6 \cdot 120 + 1$. To sign $m = 9$, square repeatedly modulo 143:

$$
\begin{aligned}
9^2 &= 81, \\
9^4 &= 81^2 = 6561 \equiv 126, \\
9^8 &= 126^2 = 15876 \equiv 3, \\
9^{16} &= 3^2 = 9.
\end{aligned}
$$

Since $9^{16} \equiv 9$ and 9 is invertible modulo 143, $9^{15} \equiv 1$, and the exponent can be reduced modulo 15. Then $103 = 6 \cdot 15 + 13$ gives

$$
\begin{aligned}
\sigma = 9^{103} &\equiv 9^{13} = 9^8 \cdot 9^4 \cdot 9 \\
&\equiv 3 \cdot 126 \cdot 9 = 3402 \equiv 113.
\end{aligned}
$$

To verify, compute $113^7$ modulo 143:

$$
\begin{aligned}
113^2 &= 12769 \equiv 42, \\
113^4 &\equiv 42^2 = 1764 \equiv 48, \\
113^7 &= 113^4 \cdot 113^2 \cdot 113 \\
&\equiv 48 \cdot 42 \cdot 113 = 227808 \equiv 9.
\end{aligned}
$$

The result is the message, so the signature $\sigma = 113$ verifies.

## Three ways to forge a textbook signature {#forgeries}

Textbook RSA signatures are insecure for the same reason textbook RSA encryption is [malleable](/attacks-on-textbook-rsa-and-oaep#malleability): the map $m \mapsto m^d$ has too much algebraic structure. Three attacks show it, each on the toy key above.

**1. Existential forgery with no queries.** Pick any $\sigma$ and compute $m = \sigma^e \bmod N$. The pair $(m, \sigma)$ verifies by construction. With $\sigma = 2$ the message is $2^7 = 128$. The forger does not control which message it gets, but EUF-CMA counts any new message, so the scheme is broken. In a protocol where numbers such as amounts or nonces are signed directly, a random-looking $m$ may also be meaningful.

**2. Multiplying signatures.** If $\sigma_1$ signs $m_1$ and $\sigma_2$ signs $m_2$, then

$$
(\sigma_1 \sigma_2)^e = \sigma_1^e \, \sigma_2^e \equiv m_1 m_2 \pmod N,
$$

so $\sigma_1 \sigma_2 \bmod N$ is a valid signature on $m_1 m_2 \bmod N$. To get a signature on 42, the attacker asks for signatures on 6 and 7. The signer returns 7 and 123, and $7 \cdot 123 = 861 = 6 \cdot 143 + 3$, so 3 is a valid signature on 42, a message the signer never saw.

**3. Blinding.** Suppose the signer refuses to sign one particular message $m$, for instance because it is on a blacklist. The attacker picks a random $r \in \mathbb{Z}_N^*$ and asks for a signature on $m' = m\, r^e \bmod N$. The signer returns $\sigma' = (m r^e)^d = m^d r$, and the attacker divides by $r$ to get $\sigma = \sigma' r^{-1} = m^d$. With $m = 42$ and $r = 2$ the signer is asked to sign $42 \cdot 128 \bmod 143 = 85$, a number that looks unrelated to 42, and the result is again the signature 3.

The program below signs 9 and runs all three attacks. Like every program in this chapter it is a toy for learning; real systems use a vetted library.

```python title="toy_sign.py"
# Textbook RSA signatures and three forgeries on the toy key N = 143.
# A toy for learning; real systems use a vetted library and padded RSA.
p, q, e = 11, 13, 7
N, phi = p * q, (p - 1) * (q - 1)
d = pow(e, -1, phi)


def sign(m):
    return pow(m, d, N)


def verify(m, s):
    return pow(s, e, N) == m % N


print("d =", d, "  sign(9) =", sign(9), "  verify:", verify(9, sign(9)))

s = 2                                    # 1. choose the signature first
print("existential:", (pow(s, e, N), s), verify(pow(s, e, N), s))

s = sign(6) * sign(7) % N                # 2. multiply two signatures
print("product:", sign(6), "*", sign(7), "->", s, verify(42, s))

r = 2                                    # 3. blind the forbidden message 42
blinded = 42 * pow(r, e, N) % N
s = sign(blinded) * pow(r, -1, N) % N
print("blinding: signer saw", blinded, "-> signature on 42:", s, verify(42, s))
```

```text output-of="toy_sign"
d = 103   sign(9) = 113   verify: True
existential: (128, 2) True
product: 7 * 123 -> 3 True
blinding: signer saw 85 -> signature on 42: 3 True
```

<Quiz id="q4" />

## Hash, then sign: RSA-FDH {#fdh}

The repair is to sign a hash of the message instead of the message. Every practical RSA signature follows the same pipeline:

$$
m \to H(m) \to \text{encode} \to (\cdot)^d \bmod N \to \sigma .
$$

The hash does two jobs. It lets the scheme sign messages of any length, since RSA itself only signs numbers below $N$. More importantly, it destroys the algebra that the attacks used. A decent hash has no multiplicative structure, $H(m_1 m_2) \ne H(m_1) H(m_2)$, so multiplying two signatures gives a signature on nothing useful. The existential forgery fails too: a forger who picks $\sigma$ gets the value $y = \sigma^e \bmod N$, and to use it, it would need a message with $H(m) = y$, which means inverting the hash.

> [!DEFINITION] RSA-FDH (full-domain hash)
> Let $H : \{0,1\}^* \to \mathbb{Z}_N^*$ be a hash function whose outputs cover the whole group. Then
> $$\sigma = H(m)^d \bmod N, \qquad \text{accept iff } \sigma^e \equiv H(m) \pmod N.$$

Bellare and Rogaway proposed the scheme in 1993. The words **full domain** carry the weight of the definition. The security proof needs $H(m)$ to behave like a uniform element of all of $\mathbb{Z}_N^*$, while SHA-256 returns only 256 bits. For a 3072-bit modulus, $N \ge 2^{3071}$, so the outputs of SHA-256 alone reach at most a fraction $2^{256}/2^{3071} = 2^{-2815}$ of the group. One simple way to fill the domain is to stretch the digest with MGF1 to the length of the modulus and reduce modulo $N$, which the program does. The padding schemes used in practice handle the same problem in their own ways.

```python title="fdh.py"
# RSA-FDH: hash the message onto all of Z_N, then apply the private key.
# A toy for learning; real systems use a vetted library (and RSA-PSS).
from sigkit import keygen, mgf1

N, e, d = keygen(2048, 65537, seed=37)
k = (N.bit_length() + 7) // 8                # 256 bytes


def H(m):                                    # SHA-256 stretched to k bytes
    return int.from_bytes(mgf1(m, k), "big") % N


def sign(m):
    return pow(H(m), d, N)


def verify(m, s):
    return pow(s, e, N) == H(m)


s6, s7 = sign(b"6"), sign(b"7")
print("modulus bits:", N.bit_length(), " H(6) bits:", H(b"6").bit_length())
print("genuine signatures verify:", verify(b"6", s6), verify(b"7", s7))
print("s6 * s7 verifies on 42:", verify(b"42", s6 * s7 % N))
print("H(6) * H(7) == H(42):", H(b"6") * H(b"7") % N == H(b"42"))
```

```text output-of="fdh"
modulus bits: 2048  H(6) bits: 2046
genuine signatures verify: True True
s6 * s7 verifies on 42: False
H(6) * H(7) == H(42): False
```

The hash value of the one-character message `6` is a 2046-bit number, as large as a random element of $\mathbb{Z}_N$ typically is. The product of the two genuine signatures no longer verifies on `42`.

<details><summary>Full program: the helper module used by the 2048-bit programs</summary>

```python title="sigkit.py"
# sigkit.py: helpers for this chapter's toy RSA signature programs.
# For learning only; real keys come from a vetted library and a secure generator.
import hashlib
import random


def sha256(data):
    return hashlib.sha256(data).digest()


# Published test vector (FIPS 180-2, Appendix B.1): SHA-256 of "abc".
assert sha256(b"abc").hex() == (
    "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")


def is_probable_prime(n, rng, rounds=40):       # Miller-Rabin
    for p in (2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37):
        if n % p == 0:
            return n == p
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


def prime(bits, e, rng):
    while True:                                  # top two bits set, odd
        p = rng.getrandbits(bits) | (3 << (bits - 2)) | 1
        if p % e != 1 and is_probable_prime(p, rng):   # gcd(e, p - 1) = 1
            return p


def keygen(bits, e, seed):
    """A seeded toy key pair (N, e, d) with an exactly `bits`-bit modulus."""
    rng = random.Random(seed)
    p = prime(bits // 2, e, rng)
    q = prime(bits // 2, e, rng)
    while q == p:
        q = prime(bits // 2, e, rng)
    n = p * q
    return n, e, pow(e, -1, (p - 1) * (q - 1))


def mgf1(seed, length):                          # RFC 8017, Appendix B.2.1
    out = b""
    for counter in range((length + 31) // 32):
        out += sha256(seed + counter.to_bytes(4, "big"))
    return out[:length]


def iroot(n, r):                                 # floor of the r-th root of n
    x = 1 << (n.bit_length() // r + 1)
    while True:
        y = ((r - 1) * x + n // x ** (r - 1)) // r
        if y >= x:
            return x
        x = y


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def pss_verify(n, e, m, s, slen=32):            # RFC 8017, Section 9.1.2
    embits = n.bit_length() - 1
    k = (embits + 7) // 8
    if not 0 <= s < n:
        return False
    em = pow(s, e, n).to_bytes(k, "big")
    top = 0xFF >> (8 * k - embits)               # bits of byte 0 that may be set
    if em[-1] != 0xBC or em[0] & ~top & 0xFF:
        return False
    masked, h = em[:k - 33], em[k - 33:-1]
    db = xor(masked, mgf1(h, k - 33))
    db = bytes([db[0] & top]) + db[1:]
    ps = k - slen - 34                           # number of zero bytes before 0x01
    if db[:ps] != bytes(ps) or db[ps] != 1:
        return False
    salt = db[ps + 1:]
    return h == sha256(bytes(8) + sha256(m) + salt)
```

</details>

## How strong RSA-FDH is {#fdh-proof}

Hashing stops the three attacks, but stopping known attacks is weaker than a proof. RSA-FDH has a proof in the [random oracle model](/attacks-on-textbook-rsa-and-oaep#rom), and the way the proof works explains the design of the scheme that replaced it.

> [!THEOREM] Security of RSA-FDH
> If the [RSA assumption](/rsa#assumption) holds and $H$ is modelled as a random oracle, RSA-FDH is EUF-CMA secure. Concretely, and ignoring small terms, a forger that makes $q_H$ hash queries and succeeds with probability $\epsilon_{\mathcal{A}}$ yields an algorithm that inverts RSA with probability
> $$\epsilon_{\mathrm{RSA}} \ge \epsilon_{\mathcal{A}} / q_H .$$

The proof is a [reduction](/reduction-proofs). An algorithm $\mathcal{B}$ receives an RSA instance $(N, e, y)$ and wants $y^d \bmod N$. It runs the forger $\mathcal{A}$ with $pk = (N, e)$ and plays the random oracle itself, as Figure 3 shows.

![Three stacked boxes. The RSA challenger at the top, which wants y^d mod N, sends (N, e, y) to Reduction B. B guesses the hash query i* the forgery uses, answers query i* with H(m) = y, answers other hash queries with H(m) = r^e mod N, answers Sign(m) with that r, and outputs sigma* = y^d if m* is query i*. Arrows link B with Forger A at the bottom: pk and replies go down, queries and the forgery (m*, sigma*) come up. A line at the bottom reads: B wins when its guess is right, 1 chance in q_H.](figures/fdh-reduction.svg)

*Figure 3. The FDH reduction plants the RSA challenge in one hash answer and knows the signatures of all the others.*

1. Before starting, $\mathcal{B}$ guesses an index $i^*$ between 1 and $q_H$: its bet on which hash query concerns the message that $\mathcal{A}$ will forge.
2. For the hash query number $i^*$, it answers $H(m) = y$.
3. For every other hash query, it picks a fresh random $r$ and answers $H(m) = r^e \bmod N$. Since $x \mapsto x^e$ is a permutation of $\mathbb{Z}_N^*$, these answers are uniformly distributed, as a random oracle's should be.
4. When $\mathcal{A}$ asks for a signature on such a message, $\mathcal{B}$ answers with $r$, which is correct because $r^e = H(m)$. If $\mathcal{A}$ asks for a signature on the message of query $i^*$, the guess was wrong and $\mathcal{B}$ gives up.
5. When $\mathcal{A}$ outputs a forgery $(m^*, \sigma^*)$ and $m^*$ is the message of query $i^*$, then $(\sigma^*)^e \equiv y$, so $\sigma^* = y^d$, and $\mathcal{B}$ has inverted RSA.

We may assume that $\mathcal{A}$ queries $H(m^*)$ before it outputs its forgery, since a forger that does not can be changed into one that does at the cost of one extra query. The guess is right with probability $1/q_H$, which gives the bound in the theorem.

**The cost of guessing.** A bound that loses a factor $q_H$ is called **loose**, and here the loss is large. Hash queries are offline computation, which an attacker performs on its own hardware, so $q_H = 2^{60}$ is a realistic budget. The theorem then only promises $\epsilon_{\mathrm{RSA}} \ge \epsilon_{\mathcal{A}} / 2^{60}$. To be sure of 128-bit security for the signatures, the RSA problem would have to offer $128 + 60 = 188$ bits of security, close to the 192-bit level for which NIST lists a 7680-bit modulus.

Jean-Sébastien Coron improved the analysis in 2000. His reduction plants $y$ in many hash answers at once, each with a well-chosen probability, and its loss is about the number of signing queries $q_S$ instead of $q_H$. Signatures must be obtained from the signer, so $q_S$ is far smaller than $q_H$, but a signer that issues $2^{30}$ signatures still costs the proof about 30 bits. The proof is better, though still not tight.

<Quiz id="q5" />

## RSA-PSS: a salt makes the proof tight {#pss}

Bellare and Rogaway's Probabilistic Signature Scheme of 1996, RSA-PSS, adds one ingredient to hash-then-sign: a fresh random **salt** for every signature. Signing becomes randomised, and the security proof becomes **tight**: an adversary that forges with probability $\epsilon_{\mathcal{A}}$ yields an RSA inverter with probability close to $\epsilon_{\mathcal{A}}$.

The salt removes the guessing step from the reduction. When $\mathcal{A}$ asks for a signature, the signer, played by $\mathcal{B}$, chooses the salt. It can therefore program the hash at exactly that message and salt with an answer $r^e$ whose signature it knows. The hash queries that $\mathcal{A}$ makes on its own use salts that $\mathcal{A}$ picked, and $\mathcal{B}$ answers all of them with values $y \cdot r^e$, each containing the challenge. A forgery on a new message must use one of these points, so $(\sigma^*)^e \equiv y \, r^e$, and $\sigma^* / r = y^d$. Every forgery solves the RSA instance, with no bet on which one. The practical consequence concerns key size: for PSS, a modulus with 128-bit RSA security gives 128-bit signature security directly, and a 3072-bit modulus suffices.

**The encoding.** PKCS #1 specifies how PSS turns a message into an encoded block $EM$ of the modulus length. With SHA-256, a 32-byte salt and a 2048-bit modulus, $EM$ has 256 bytes:

1. Hash the message: $mHash = H(m)$, 32 bytes.
2. Draw a random 32-byte salt and hash $M' = 0^{64} \,\|\, mHash \,\|\, salt$, that is 8 zero bytes, the message hash and the salt, 72 bytes in all. The result is $h = H(M')$.
3. Form the data block $DB = PS \,\|\, \mathtt{01} \,\|\, salt$, where $PS$ is 190 zero bytes, so that $DB$ has 223 bytes.
4. Mask it: $maskedDB = DB \oplus \mathrm{MGF1}(h, 223)$, and set the top bit to 0 so that the encoded number is smaller than $N$.
5. Output $EM = maskedDB \,\|\, h \,\|\, \mathtt{BC}$, which is $223 + 32 + 1 = 256$ bytes, and sign it: $\sigma = EM^d \bmod N$.

![The PSS encoding in three rows. Top: M-prime made of 8 zero bytes, mHash of 32 bytes and the salt of 32 bytes, with an arrow down to the box h = Hash(M-prime). Middle: DB of 223 bytes, made of PS (190 zeros), the byte 01 and the salt. An arrow labelled XOR MGF1(h) leads down to the bottom row, and an arrow from h feeds the mask and continues to the bottom row. Bottom: maskedDB of 223 bytes, h of 32 bytes and the trailer BC. Text below: EM is 223 + 32 + 1 = 256 bytes and sigma = EM^d mod N; the top bit of EM is set to 0, so EM < N.](figures/pss-encoding.svg)

*Figure 4. The PSS encoded block for a 2048-bit key with SHA-256 and a 32-byte salt.*

Each part has a job. The value $h$ binds the message hash and the salt together. The masked block carries the salt, hidden under a mask that only $h$ can regenerate, together with a run of zeros and the byte 01 that the verifier checks. The trailer byte BC is a fixed marker that lets a verifier reject garbage cheaply. Verification runs the steps backwards: compute $\sigma^e \bmod N$, check BC and the zero top bit, regenerate the mask from $h$ and unmask, check the zeros and the 01 byte, read the salt, recompute $h$ from $m$ and the salt, and compare.

```python title="pss.py"
# RSA-PSS (RFC 8017, EMSA-PSS) with SHA-256 and a 32-byte salt.
# A toy for learning; real systems use a vetted library.
import random
from sigkit import keygen, mgf1, sha256, xor, pss_verify

N, e, d = keygen(2048, 65537, seed=37)
embits = N.bit_length() - 1
k = (embits + 7) // 8                        # 256 bytes
rng = random.Random(1)                       # real salts come from os.urandom


def pss_sign(m, slen=32):
    salt = rng.randbytes(slen)
    h = sha256(bytes(8) + sha256(m) + salt)
    db = bytes(k - slen - 34) + b"\x01" + salt
    masked = xor(db, mgf1(h, k - 33))
    masked = bytes([masked[0] & (0xFF >> (8 * k - embits))]) + masked[1:]
    em = masked + h + b"\xbc"
    return pow(int.from_bytes(em, "big"), d, N), len(masked), len(db) - slen - 1


m = b"pay Alice 100"
s1, mlen, zeros = pss_sign(m)
s2, _, _ = pss_sign(m)
print("maskedDB", mlen, "bytes, of which", zeros, "zero bytes of padding")
print("same message, new salt, new signature:", s1 != s2)
print("verify:", pss_verify(N, e, m, s1), pss_verify(N, e, m, s2))
print("verify on 'pay Alice 1000000':", pss_verify(N, e, b"pay Alice 1000000", s1))
```

```text output-of="pss"
maskedDB 223 bytes, of which 190 zero bytes of padding
same message, new salt, new signature: True
verify: True True
verify on 'pay Alice 1000000': False
```

Signing the same message twice gives two different signatures, and both verify. The verification routine is in the helper module above.

**PSS in practice.** PSS became the recommended RSA signature in PKCS #1 v2.1 and in the IEEE P1363 standards, and it is part of PKCS #1 v2.2, published as RFC 8017. Deployments pair it with SHA-256 or SHA-384, use MGF1 with the same hash, and set the salt length equal to the hash length, 32 bytes for SHA-256. SHA-1 should not be used in new deployments. A salt of length 0 is allowed and makes PSS deterministic, which helps where good randomness is not available or where repeatable output is wanted, but the tight proof is lost and the bound falls back to an FDH-style one.

<Quiz id="q6" />

## PKCS #1 v1.5 signatures and Bleichenbacher's forgery {#pkcs1-v15}

The older RSA signature format, from PKCS #1 v1.5, is still the most widely deployed. Its encoded block is

$$
EM = \mathtt{00} \,\|\, \mathtt{01} \,\|\, \mathtt{FF} \cdots \mathtt{FF} \,\|\, \mathtt{00} \,\|\, T,
$$

where $T$, called the DigestInfo, is a short DER encoding that names the hash algorithm, followed by the hash value. For SHA-256 the name takes 19 bytes and the hash 32, so $T$ has 51 bytes, and in a 2048-bit block the run of FF bytes is $256 - 51 - 3 = 202$ bytes long. The format looks like the [v1.5 encryption padding](/attacks-on-textbook-rsa-and-oaep#pkcs1-v15), with fixed FF bytes in place of random ones. It is deterministic, and it lacks a tight security proof, but no practical attack on the scheme itself is known when verifiers are implemented carefully. Bleichenbacher's 1998 [padding oracle](/attacks-on-textbook-rsa-and-oaep#bleichenbacher) attacked the encryption format; the danger for signatures lies in sloppy verifiers.

**Bleichenbacher's 2006 forgery.** In 2006 Daniel Bleichenbacher showed that several verifiers parsed the block instead of checking it. They read 00 01, skipped the FF bytes, expected 00, then read the DigestInfo and the hash and compared the hash, and they never checked that the hash ended the block. Whatever followed it was ignored. With the public exponent $e = 3$, which some keys used, a forger can exploit this without $d$:

1. Build the prefix that the verifier checks: 00 01, a few FF bytes, 00 and $T$ for the message to be forged. With 8 FF bytes the prefix is $2 + 8 + 1 + 51 = 62$ bytes, which leaves 194 bytes free in a 256-byte block.
2. Let $X$ be the prefix followed by 194 zero bytes, read as an integer, and set $s = \lfloor X^{1/3} \rfloor + 1$, the smallest integer whose cube exceeds $X$.
3. Write $a = s - 1$. Then $s^3 - X \le (a + 1)^3 - a^3 = 3a^2 + 3a + 1$. The number $a$ has 678 bits, so the difference is below $2^{1358}$, which fits easily in the 194 free bytes, 1552 bits. The cube $s^3$ therefore starts with exactly the prefix, followed by junk.
4. Since $s^3 < N$, verification computes $s^3$ with no reduction modulo $N$, and the lax verifier accepts $s$.

The attack hit some versions of OpenSSL and of Firefox's cryptographic library. The lesson is that verification must check every byte of the encoding. The robust method, which is the one RFC 8017 specifies, is to rebuild the expected block from the message and compare the two blocks in full. The program builds a lax and a strict verifier and forges against both.

```python title="v15_forge.py"
# Bleichenbacher's 2006 forgery against a lax PKCS #1 v1.5 verifier, e = 3.
# A toy for learning; real systems use a vetted library.
from sigkit import keygen, sha256, iroot

N, e, d = keygen(2048, 3, seed=6)
k = 256
SHA256_ID = bytes.fromhex("3031300d060960864801650304020105000420")


def encode(m):              # 00 01 FF ... FF 00, then DigestInfo
    t = SHA256_ID + sha256(m)
    return b"\x00\x01" + b"\xff" * (k - len(t) - 3) + b"\x00" + t


def strict(m, s):          # rebuild the whole encoding, compare every byte
    return pow(s, e, N).to_bytes(k, "big") == encode(m)


def lax(m, s):             # checks the start and the hash, ignores the rest
    em = pow(s, e, N).to_bytes(k, "big")
    body = em[2:].lstrip(b"\xff")           # skip the FF bytes, however many
    t = b"\x00" + SHA256_ID + sha256(m)
    return em[:2] == b"\x00\x01" and body[:len(t)] == t


m = b"pay Mallory 1000000"
prefix = b"\x00\x01" + b"\xff" * 8 + b"\x00" + SHA256_ID + sha256(m)
junk = k - len(prefix)
s = iroot(int.from_bytes(prefix, "big") << (8 * junk), 3) + 1
print("prefix", len(prefix), "bytes, junk", junk, "bytes, s^3 < N:", s ** 3 < N)
good = pow(int.from_bytes(encode(m), "big"), d, N)
print("genuine signature, lax and strict:", lax(m, good), strict(m, good))
print("lax verifier accepts:", lax(m, s), "  strict verifier accepts:", strict(m, s))
```

```text output-of="v15_forge"
prefix 62 bytes, junk 194 bytes, s^3 < N: True
genuine signature, lax and strict: True True
lax verifier accepts: True   strict verifier accepts: False
```

The forger did not use $d$, and it used $N$ only to check that $s^3$ is smaller. The attack needs a small exponent: with $e = 65537$ the power $s^e$ would wrap around $N$ many times and the prefix would be lost, and the attack is one more argument for the usual choice $e = 65537$.

> [!DEEPER] Going deeper
> Signing hardware has a second classic failure. RSA signers usually compute $m^d$ with the Chinese remainder theorem, one half modulo $p$ and one modulo $q$. If a fault corrupts one half, a single wrong signature $\hat\sigma$ reveals a factor of $N$ as $\gcd(\hat\sigma^e - m, N)$. The defence is to verify each signature before releasing it, which costs one public-key operation. The hardware-security chapter on [fault attacks on RSA and ECC](/fault-attacks-on-rsa-and-ecc) covers how such faults are induced and how devices detect them.

<Quiz id="q7" />

## Choosing an RSA signature today {#key-sizes}

Key sizes for RSA signatures have grown with factoring records, and the standards now agree on a few points:

- **1024 bits**, about 80-bit security, has been disallowed for signature generation since 2014.
- **2048 bits**, about 112-bit security, is the minimum in most standards. NIST accepts 112-bit security through 2030, and the CA/Browser Forum's baseline rules require at least 2048-bit RSA for public X.509 certificates.
- **3072 bits**, about 128-bit security, is the choice for new keys that must stay secure for a long time.
- **4096 bits** sits between the 128-bit and 192-bit levels. Some certificate authorities use it for their root keys, and so do many PGP users. Private-key operations grow roughly with the cube of the modulus length, so signing takes about $(4096/3072)^3 \approx 2.4$ times as long as with 3072 bits.

The two padding schemes compare as follows.

| Property | RSA-PSS | v1.5 signatures |
|---|---|---|
| Each signature uses fresh randomness | yes, the salt | no |
| Same message, same signature | only with a zero-length salt | always |
| Proof with a tight reduction | yes | no |
| Usable for TLS 1.3 handshake signatures | yes | no |
| Published attacks | none known on the scheme | forgeries on lax verifiers (Bleichenbacher, 2006) |
| Current specification | RFC 8017, which is PKCS #1 v2.2 | the same RFC, kept for compatibility |

New applications should use PSS. PKCS #1 v1.5 remains for TLS 1.2, for signatures inside X.509 certificates, where TLS 1.3 still accepts it, and for other legacy systems.

**An exercise.** A signer uses RSA-FDH with a 3072-bit modulus and expects attackers to spend at most $2^{64}$ hash evaluations. How much security does the loose bound guarantee for the signatures, if 3072-bit RSA offers 128 bits?

> [!SOLUTION] Show solution
> 1. Take the RSA assumption at 3072 bits in concrete form: an inverter that runs in time $T$ succeeds with probability at most about $T / 2^{128}$.
> 2. The reduction runs in about the forger's time $T$ and succeeds with probability $\epsilon_{\mathcal{A}} / q_H = \epsilon_{\mathcal{A}} / 2^{64}$. It is an RSA inverter, so
>
> $$\frac{\epsilon_{\mathcal{A}}}{2^{64}} \le \frac{T}{2^{128}}, \qquad \epsilon_{\mathcal{A}} \le \frac{T}{2^{64}} .$$
>
> 3. A forger with time $T$ may therefore succeed with probability up to $T / 2^{64}$, which is 64-bit security: the proof alone guarantees only $128 - 64 = 64$ bits.
> 4. Coron's analysis, which loses only about the number of signing queries, or the tight proof of PSS recovers most or all of the 128 bits, which is one reason the tight scheme is preferred.

<Quiz id="q8" />

The [next chapter](/schnorr-dsa-and-ecdsa) builds signatures on the discrete logarithm problem instead: Schnorr signatures, DSA and ECDSA, where the randomness in each signature is a secret that must not repeat.
