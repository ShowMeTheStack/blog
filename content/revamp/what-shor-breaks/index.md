---
title: "What Shor's Algorithm Breaks in Today's Cryptography"
slug: "what-shor-breaks"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why only keys are secret in modern cryptography, how the key gets from one side to the other, and how Shor's algorithm turns the public key of RSA, Diffie-Hellman and elliptic-curve systems into the secret key while ciphers and hashes are only weakened."
tags: [quantum-computing, cryptography, rsa, diffie-hellman, elliptic-curves, ecdsa, tls, kem, shor, post-quantum]
series: "quantum-computing"
series_order: 28
teaches: [qc-cryptographic-goals, qc-quantum-threat-to-keys, qc-kem-and-hybrid-encryption, qc-tls-quantum-exposure, qc-post-quantum-security, qc-shor-breaks-rsa, qc-shor-breaks-diffie-hellman, qc-shor-breaks-elliptic-curves, qc-quantum-scoreboard, qc-abelian-hidden-subgroup-cryptography]
mentions: [qc-shor-algorithm, qc-order-finding, qc-grover-search, qc-crqc, harvest-now-decrypt-later, rsa, diffie-hellman, ecdsa, one-time-pad, ind-cpa, ind-cca, euf-cma]
prerequisites: [shors-algorithm, what-quantum-computers-cannot-do]
merged_from: []
---

The [previous chapter](/what-quantum-computers-cannot-do#crqc) asked when a code-breaking quantum computer might exist. This chapter asks what it would break. It computes secret keys from public keys, which is fatal for RSA, Diffie-Hellman modulo a prime and elliptic curves, the public-key families behind almost every secure connection, while ciphers such as AES and hashes such as SHA-256 are only weakened.

Each classical tool is recalled briefly with a link to its cryptography chapter, and the effort goes into where [Shor's algorithm](/shors-algorithm) enters. The toy programs are for learning; real systems use a vetted library.

## Four goals and one public algorithm {#goals}

Cryptography is the engineering of communication against an adversary. Alice sends, Bob receives, and Eve can read everything on the channel and can also change it. There are four goals ([recap](/what-cryptography-does#four-goals)):

- **Confidentiality**: Eve sees every ciphertext and learns nothing about the content.
- **Integrity**: if a message is changed in transit, Bob notices.
- **Authentication**: Bob can be confident that the claimed sender really sent it.
- **Non-repudiation**: the sender cannot later deny having sent it, which gives a digital signature legal meaning.

Confidentiality alone is close to useless. If Eve can alter ciphertexts undetected, she can feed Bob modified messages and learn from his reactions, and most practical attacks live in the way the goals are combined.

In 1883 Auguste Kerckhoffs stated the rule every modern design follows: a system must stay secure when everything except the key is public. An algorithm ends up in standards documents, in silicon and in billions of products, so a leaked specification or a chip taken apart in a lab would expose every user at once. A key is short, belongs to one user and is easy to replace. Every algorithm in this series, the post-quantum ones included, is public, so a quantum attack can only aim at keys, and Shor's algorithm computes a secret key from the matching public key.

## Why a large key space is not enough {#classical-ciphers}

Caesar's cipher adds a fixed shift $k$ to each letter modulo 26 (with $k = 3$, HELLO becomes KHOOR). Its 26 keys, about $2^{4.7}$, fall to **brute force**: Eve tries them all and keeps the output that reads as English. Brute force costs the size of the key space, and $2^{128}$ keys or more put it beyond any classical computer. Vigenère's cipher shifts each letter by the matching letter of a repeated keyword; with LEMON, ATTACKATDAWN becomes LXFOPVEFRNHR. Five keyword letters allow $26^5 \approx 1.2 \times 10^7$ keys, twenty allow about $2^{94}$, and the cipher was called *le chiffre indéchiffrable* for three centuries. It fell in the nineteenth century to frequency analysis, which ignores the key space. English text is about 12.5% E, 9.3% T and 0.09% Z, and a Caesar shift only slides this histogram sideways. With keyword length $L$, every $L$-th letter shares a shift, so Eve finds $L$ statistically, splits the text into $L$ streams and solves $L$ Caesar ciphers: about $26L$ trials where brute force needs $26^L$ ([the attack](/secret-writing-and-the-security-mindset#vigenere)). A large key space is necessary and far from sufficient: ciphers fall when ciphertexts leak plaintext structure, and the [modern definitions](#security) forbid every such leak.

The limit of Vigenère is the **one-time pad**: a uniformly random key as long as the message, used once, with $c = m \oplus k$ and $m = c \oplus k$. Shannon proved in 1949 that it has **perfect secrecy**: for every message distribution, every $m$ and every $c$ that can occur, $\Pr[M = m \mid C = c] = \Pr[M = m]$. The proof never mentions Eve's computing power, so a quantum computer is no help against the pad. Shannon also proved the price, that perfect secrecy needs at least as many keys as messages. Anyone who can deliver such a key secretly could deliver the message the same way, and a pad used twice leaks $m_1 \oplus m_2$, usually enough to recover both ([pad reuse](/perfect-secrecy-and-stream-ciphers#reuse)). Practice therefore uses a short key with computational security (the symmetric toolkit) and a public-key method to agree on that key over an open channel. The second half is what a quantum computer threatens.

> [!DEEPER] Going deeper: the two proofs about the pad
> **The pad is perfectly secret.** Fix $n$-bit strings $m$ and $c$. Exactly one key, $k = m \oplus c$, turns $m$ into $c$, so $\Pr[C = c \mid M = m] = 2^{-n}$ whatever $m$ is, and $\Pr[C = c] = \sum_{m'} 2^{-n} \Pr[M = m'] = 2^{-n}$. Bayes' rule gives
>
> $$
> \begin{aligned}
> \Pr[M = m \mid C = c] &= \frac{2^{-n}\,\Pr[M = m]}{2^{-n}}\\
> &= \Pr[M = m].
> \end{aligned}
> $$
>
> **Shannon's bound** $|\mathcal K| \ge |\mathcal M|$. Take a uniform message and a ciphertext $c$ of positive probability. Perfect secrecy keeps every message possible given $c$, so each $m$ has a key $k_m$ encrypting it to $c$. Two messages cannot share a key, since decrypting $c$ under it would have to give both. The $k_m$ are distinct, so the key set is at least as large as the message set.

<Quiz id="q1" />

## Short keys and the symmetric toolkit {#symmetric}

With a shared key of 128 or 256 bits, four tools protect traffic. A **stream cipher** stretches the key into a pseudorandom keystream XORed with the message; AES, a **block cipher**, permutes 128-bit blocks under the key, and a mode of operation chains the blocks. A **hash function** takes no key and maps any input to a fixed digest, such as 256 bits; it is cheap to evaluate and infeasible to run backwards or to collide, so the digest serves as a compact fingerprint of a large file. A **MAC** computes a tag from key and message, which Bob recomputes and compares. **AEAD** (authenticated encryption with associated data) combines cipher and MAC; protocols mostly use AES-GCM or ChaCha20-Poly1305.

A short key protecting gigabytes escapes Shannon's bound only computationally: the keystream is far from random, but no efficient algorithm can tell, so AES is secure without being perfectly secret. Encryption without authentication lets Eve flip ciphertext bits and use Bob as an oracle. A MAC gives integrity and authentication between the key holders and no non-repudiation, since Bob could have computed the tag himself. Every one of these tools presumes the key is already shared; what Grover's search does to them is the [next chapter's](/symmetric-cryptography-under-grover) subject.

## Public keys and key encapsulation {#public-key}

Diffie and Hellman published the answer in 1976, and Ralph Merkle found the idea independently. Bob makes a **key pair**, a public key $\mathit{pk}_B$ that he publishes and a secret key $\mathit{sk}_B$ that he keeps (Figure 1). Alice sends a fresh symmetric key encrypted to $\mathit{pk}_B$, and from then on both use AES. Run backwards, the pair gives a **digital signature**: made with $\mathit{sk}_B$, checked with $\mathit{pk}_B$. Only Bob could have made it, which is why software updates, legal documents and digital certificates are signed.

![Two panels. Top, symmetric: Alice and Bob each hold the same key k, which had to be delivered secretly in advance, and Alice sends c = Enc_k(m). Bottom, public key: Bob keeps the secret key sk_B and publishes pk_B to everyone, and Alice sends c = Enc_pkB(m).](figures/two-settings.svg)

*Figure 1. Symmetric and public-key encryption. Only the public-key side works without a secret delivered in advance.*

The usual picture, an open padlock anyone can close and only Bob can open, misleads in one way: $\mathit{pk}_B$ is computed from $\mathit{sk}_B$, so the public key determines the secret key, and some computation always recovers it. The only protection is that this computation takes impossibly long, and Shor's algorithm brings it within reach for RSA, Diffie-Hellman and elliptic curves, the systems behind almost all public-key traffic today.

The post-quantum standards define a **key encapsulation mechanism** (KEM) in place of general public-key encryption ([KEMs](/elgamal-and-hybrid-encryption#kem)).

> [!DEFINITION] Key encapsulation mechanism
> - $\mathsf{KeyGen}() \to (\mathit{pk}, \mathit{sk})$, randomised;
> - $\mathsf{Encaps}(\mathit{pk}) \to (\mathit{ct}, K)$, randomised, with a shared secret $K$ of, say, 256 bits;
> - $\mathsf{Decaps}(\mathit{sk}, \mathit{ct}) \to K$, deterministic.
>
> **Correctness**: Decaps returns the same $K$ except with a tiny probability $\delta$; for ML-KEM, $\delta \le 2^{-138}$.

Encaps takes no message: the algorithm generates the shared secret, and Alice only needs a random key that Bob also obtains. Eve sees just $\mathit{pk}$ and $\mathit{ct}$. **Hybrid encryption** then computes $(\mathit{ct}, K) \gets \mathsf{Encaps}(\mathit{pk}_B)$ and $c \gets \mathsf{AEAD.Enc}_K(m)$ and sends $(\mathit{ct}, c)$. The public-key step runs once per connection on a few hundred bytes and the bulk data goes symmetric, so a post-quantum KEM can afford bigger keys and more computation than X25519, today's elliptic-curve Diffie-Hellman key exchange, needs. FIPS 203 prefixes the three names with ML-KEM, as in ML-KEM.Encaps.

> [!DEEPER] Going deeper: notation in papers
> Papers write $\mathsf{KeyGen}(1^\lambda)$, passing the security parameter $\lambda$ in unary. It only exists so that running times can be expressed in $\lambda$, and readers may skip it. An algorithm returning $\bot$ rejects its input.

<Quiz id="q2" />

<Quiz id="q3" />

## Where Shor lands in a TLS handshake {#tls}

A public key is only a number, and if Eve substitutes her own, Alice encrypts to Eve. A **certificate**, signed by a certificate authority (CA), binds a public key to a name such as example.org; browsers carry the root authorities' keys, and the chains of signatures from roots to servers form the **public-key infrastructure** (PKI) ([certificates and PKI](/certificates-and-pki)).

In a TLS 1.3 handshake (Figure 2), ClientHello offers ciphers and a **key share** $\mathit{pk}_C$, and ServerHello picks a cipher and returns $\mathit{pk}_S$. Both sides derive keys and encrypt everything after: the server's TLS certificate chain, CertificateVerify (a signature over the transcript), and Finished (a MAC over the transcript) in both directions. Application data then flows under an AEAD.

![Message ladder of a TLS 1.3 handshake: key shares in ClientHello and ServerHello, then the server certificate, CertificateVerify and Finished messages, the client's Finished, and application data. Side boxes: Shor breaks the key exchange (record now, decrypt later), Shor forges the signatures (live impersonation), Grover only weakens the AEAD.](figures/tls-handshake.svg)

*Figure 2. A TLS 1.3 handshake and the three places a quantum attacker can aim.*

In late 2026 web key exchange is usually X25519 (curve Diffie-Hellman) paired with ML-KEM, and in the ML-KEM half the server answers with an encapsulation ciphertext. Signatures from servers and CAs remain RSA or elliptic-curve signatures (ECDSA): ML-DSA and the other post-quantum signatures have not yet reached publicly trusted TLS certificates.

Shor breaks two of the three parts, with different timing. A broken key exchange gives Eve the traffic keys of every handshake she has stored, so traffic captured today becomes readable once a large machine exists: **harvest now, decrypt later** (HNDL), which a later chapter treats in full. Forged signatures let Eve impersonate a server only in real time after the machine exists, since a signature matters only while the handshake runs. Grover's search merely weakens the AEAD, and doubling the key length restores it. The post-quantum transition replaces the two broken parts, key exchange first.

<Quiz id="q4" />

## What "secure" means against a quantum adversary {#security}

Modern cryptography models the adversary $\mathcal A$ as an algorithm with a running-time bound and defines security as a game $\mathcal A$ cannot win ([security games](/security-games#game)). **Asymptotic** security, the language of theorems, says every polynomial-time adversary succeeds with negligible probability, below $1/\lambda^c$ for every constant $c$ once the security parameter $\lambda$ is large. **Concrete** security, the language of parameter tables and NIST's security categories, bounds the success probability $\epsilon$ of any adversary running in time $t$; "128-bit security" means $t/\epsilon \gtrsim 2^{128}$. At $10^{18}$ operations a second, one exascale machine needs $2^{128}/10^{18} \approx 3.4 \times 10^{20}$ seconds for $2^{128}$ operations, about $10^{13}$ years or 800 times the age of the universe.

A quantum computer only widens the class of adversaries: **post-quantum security** means the games stay hard for adversaries in quantum polynomial time (QPT), the analogue of probabilistic polynomial time (PPT).

In the **IND-CPA** game ([in full](/indistinguishability-and-unforgeability#ind-cpa)) the challenger picks a key $k$ and a secret bit $b$. The adversary asks for encryptions of messages it chooses, submits two equal-length messages $m_0, m_1$, receives $c^* = \mathsf{Enc}_k(m_b)$, asks more, and guesses $b'$. Its **advantage** is $|2\Pr[b' = b] - 1|$, which is 0 for guessing and 1 for a perfect attack. Because the adversary picks $m_0$ and $m_1$, any leak is fatal: if one plaintext bit leaks, it chooses messages that differ there. Vigenère loses to $m_0 = \mathtt{AAAA}\ldots$ against $m_1 = \mathtt{ABCD}\ldots$, since the first ciphertext repeats with the keyword's period. The equal lengths stop the ciphertext length from giving the answer away.

**Deterministic encryption always loses.** The adversary obtains $c_0 = \mathsf{Enc}_k(m_0)$, submits $(m_0, m_1)$, and answers 0 exactly when $c^* = c_0$. If $b = 0$ the challenge is $c_0$; if $b = 1$ it differs, since distinct plaintexts have distinct ciphertexts. The adversary always wins, with advantage 1, and a twice-used one-time pad is deterministic in this sense. Secure encryption must be randomised, Encaps is randomised, and a scheme that runs short of good randomness is broken.

**IND-CCA** adds a decryption oracle that refuses only $c^*$. A KEM needs it, because Eve can send Bob ciphertexts of her own and watch his reactions; the natural lattice scheme is only IND-CPA, and a transform lifts it to IND-CCA (the ML-KEM chapters). **EUF-CMA**, for signatures, lets the adversary obtain signatures on chosen messages and counts a win when it signs a message it never asked about.

> [!DEEPER] Going deeper: reading a security theorem
> A typical KEM theorem reads
>
> $$
> \mathrm{Adv}^{\mathrm{IND\text{-}CCA}}(\mathcal A) \le 2\,\mathrm{Adv}^{P}(\mathcal B) + q_H\,2^{-\lambda},
> $$
>
> where $P$ is the hard problem, $\mathcal B$ runs in about the time of $\mathcal A$, and $q_H$ counts $\mathcal A$'s hash queries. Read it as a construction: any KEM breaker yields a solver $\mathcal B$ for $P$. The factor 2 and the term $q_H 2^{-\lambda}$ are the reduction's **loss**, paid for with larger parameters.

Bad randomness loses these games before they start. In 2006 a patch to Debian's OpenSSL package removed nearly all entropy from key generation; until the mistake surfaced in 2008, the process ID was the only varying input, which allowed roughly thirty thousand distinct keys per key type and size. Sony's PlayStation 3 lost its signing key in 2010 because a value that must be fresh for each signature never changed ([the arithmetic](#ecdsa)). Post-quantum schemes can be even more sensitive to randomness quality.

<Quiz id="q5" />

## RSA and the four-step quantum attack {#rsa}

RSA lives in $\mathbb Z_n = \{0, \dots, n-1\}$ ([Euler, Fermat and the CRT](/euler-fermat-and-the-crt)). The **units** are the elements with an inverse, exactly those with $\gcd(a, n) = 1$, and the extended Euclidean algorithm finds the inverse. They form the group $\mathbb Z_n^*$ of size $\varphi(n)$, Euler's totient: $\varphi(p) = p - 1$ for a prime, and for $n = pq$ the non-units are the $q$ multiples of $p$ and the $p$ multiples of $q$ (0 counted twice), so $\varphi(pq) = pq - p - q + 1 = (p-1)(q-1)$. **Fermat's little theorem** gives $a^{p-1} \equiv 1 \pmod p$ when $p \nmid a$ (so $2^{22} \bmod 23 = 1$ and $3^{6} \bmod 7 = 1$), and **Euler's theorem** gives $a^{\varphi(n)} \equiv 1 \pmod n$ for every unit. Hence, for a unit $a$, $a^x \bmod n$ depends only on $x \bmod \varphi(n)$, and if $d = e^{-1} \bmod \varphi(n)$ then $(a^e)^d \equiv a$. No classical way is known to undo an $e$-th power without $\varphi(n)$.

Rivest, Shamir and Adleman circulated RSA in 1977 and published it in 1978, the first public-key encryption scheme in the open literature; Clifford Cocks had found it at GCHQ in 1973. Key generation picks primes $p, q$ of about 1024 bits, sets $n = pq$ and $\varphi = (p-1)(q-1)$, chooses $e$ coprime to $\varphi$ (usually $e = 65537 = 2^{16} + 1$) and computes $d = e^{-1} \bmod \varphi$. Bob publishes $(n, e)$ and keeps $d$, along with $p$, $q$ and $\varphi$. Encryption is $c = m^e \bmod n$ and decryption $m = c^d \bmod n$; only decryption needs $d$, which needs $\varphi$, which needs $p$ and $q$. The toy key $p = 61$, $q = 53$, $e = 17$ gives $n = 3233$, $\varphi = 3120$ and $d = 2753$, and the message 65 encrypts to 2790:

```python title="rsa_toy.py"
# Textbook RSA with the toy key p = 61, q = 53. This is for learning only:
# real systems use a vetted library, 2048-bit moduli and OAEP or PSS padding.
from math import gcd

def egcd(a, b):                        # returns (g, u, v) with u*a + v*b = g
    if b == 0:
        return a, 1, 0
    g, u, v = egcd(b, a % b)
    return g, v, u - (a // b) * v

p, q, e = 61, 53, 17
n, phi = p * q, (p - 1) * (q - 1)
g, u, v = egcd(phi, e)                 # u*phi + v*e = 1
d = v % phi
assert g == 1 and d == pow(e, -1, phi) # agrees with Python's built-in inverse
print(f"n = {n}, phi = {phi}, {u}*{phi} + ({v})*{e} = 1, d = {d}")

m = 65
c = pow(m, e, n)                       # square-and-multiply, reduced at every step
print(f"encrypt {m} -> {c}, decrypt -> {pow(c, d, n)}")
print("messages that do not decrypt:", sum(pow(x, e * d, n) != x for x in range(n)))
guess = next(x for x in range(n) if pow(x, e, n) == c)   # determinism
c2 = c * pow(2, e, n) % n                                # malleability
print(f"Eve's guess {guess}; c * 2^e = {c2} decrypts to {pow(c2, d, n)}")
```

```text id="rsa-toy-out"
n = 3233, phi = 3120, 2*3120 + (-367)*17 = 1, d = 2753
encrypt 65 -> 2790, decrypt -> 65
messages that do not decrypt: 0
Eve's guess 65; c * 2^e = 3017 decrypts to 130
```

Find $d$ and $c$ by hand, reducing after every multiplication so that $65^{17}$ is never formed.

> [!SOLUTION] Show solution
> 1. Euclid: $3120 = 183 \cdot 17 + 9$, $17 = 1 \cdot 9 + 8$, $9 = 1 \cdot 8 + 1$.
> 2. Back-substitution: $1 = 9 - 8 = 2 \cdot 9 - 17 = 2 \cdot 3120 - 367 \cdot 17$, so $d = -367 + 3120 = 2753$. Check: $17 \cdot 2753 = 46801 = 15 \cdot 3120 + 1$.
> 3. Squaring modulo 3233: $65^2 \equiv 992$, $65^4 \equiv 1232$, $65^8 \equiv 1547$, $65^{16} \equiv 789$.
> 4. Since $17 = 16 + 1$, $65^{17} \equiv 789 \cdot 65 = 51285 \equiv 2790$.
> 5. Decryption raises 2790 to $2753 = 101011000001_2$: eleven squarings and four multiplications give 65.

All 3233 messages decrypt, even the multiples of 61 and 53 that are not units.

> [!DEEPER] Going deeper: why decryption works for every message
> Write $ed = 1 + k\varphi(n)$. If $\gcd(m, n) = 1$, Euler gives $m^{ed} = m\,(m^{\varphi(n)})^k \equiv m$. Otherwise work modulo each prime. Modulo $p$: if $p \mid m$ both sides are 0; else $m^{ed} = m\,(m^{p-1})^{k(q-1)} \equiv m$ by Fermat. The same holds modulo $q$, and the Chinese remainder theorem gives $m^{ed} \equiv m \pmod n$.
>
> Fermat's proof: for $p \nmid a$, the numbers $a, 2a, \dots, (p-1)a$ are nonzero and distinct modulo $p$ (if $ia \equiv ja$ then $p \mid (i - j)a$, so $i = j$), hence a reordering of $1, \dots, p-1$. Multiplying gives $a^{p-1}(p-1)! \equiv (p-1)!$, and cancelling the unit $(p-1)!$ leaves $a^{p-1} \equiv 1$. Euler's theorem is the same argument with multiplication by $a$ permuting the units.

**Textbook RSA is insecure** ([attacks](/attacks-on-textbook-rsa-and-oaep)). It is deterministic, so it fails IND-CPA: for a 4-digit PIN Eve encrypts all $10^4$ candidates and compares, as the program does for every value below $n$. It is malleable, because $(m_1 m_2)^e = m_1^e m_2^e$: multiplying $c$ by $2^e$ gives an encryption of $2m = 130$ without knowing $m$. Given a decryption oracle, this structure has led to full breaks, most famously Bleichenbacher's 1998 attack on PKCS #1 v1.5 padding. The fix is OAEP, randomised padding whose hash structure is checked on decryption; RSA-OAEP has a proof of IND-CCA security that models the hash as a random oracle and assumes the RSA problem is hard. Signatures $\sigma = H(m)^d \bmod n$, checked by $\sigma^e \equiv H(m)$, need the hash to compress the message and destroy the multiplicative structure; the standard padding is PSS. Messages must satisfy $m < n$, since $n + 65$ encrypts exactly like 65.

**Factoring.** The RSA problem is to recover $m$ from $m^e$ without $d$. Factoring $n$ gives $\varphi(n)$ and $d$, and knowing $d$ lets one factor $n$ efficiently, so finding $d$ is as hard as factoring; whether the RSA problem itself is that hard is open, but nothing faster is known. The best classical method, the general number field sieve (GNFS), costs about

$$
L_n = \exp\!\Big( \big(\tfrac{64}{9}\big)^{1/3} (\ln n)^{1/3} (\ln \ln n)^{2/3} \Big),
$$

which grows more slowly than any exponential in the bit length (trial division on a $b$-bit modulus needs $2^{b/2}$ steps) and faster than any polynomial.

> [!DEEPER] Going deeper: the factoring records
> RSA-250 (829 bits) was factored in 2020 in about 2700 core-years. In 2026 the same sieve on GPUs, with no algorithmic change, factored RSA-260 (862 bits) and RSA-896 (896 bits). RSA-896 took about 30 GPU-years, and no larger RSA challenge number had been factored by December 2026.

| Modulus (bits) | Shor (Toffoli operations) | GNFS formula | Standard estimate (bits) |
|---|---|---|---|
| 1024 | about 300 million | $2^{87}$ | 80 |
| 2048 | about 3 billion | $2^{117}$ | 112 |
| 3072 | about 9 billion | $2^{139}$ | 128 |
| 4096 | about 20 billion | $2^{156}$ | 152 |
| 15360 | about 1 trillion | | 256 |

Evaluating the formula directly drops its lower-order terms and so overstates the work; key-size tables use NIST's estimates, which are fitted to actual factoring records. The Shor column uses Gidney and Ekerå's estimate of about $0.3\,b^3$ Toffoli operations for a $b$-bit modulus. Going from 2048 to 4096 bits adds 40 bits of classical security but multiplies the quantum cost by only $2^3 = 8$: against Shor the cost is a low-degree polynomial, and bigger RSA keys buy almost nothing.

**The attack.** [Shor's algorithm](/shors-algorithm) reduces factoring to order finding, and the key falls in four steps:

1. Run Shor on $n$: choose $x$ at random, let quantum period finding return its order $r$ (the least $r$ with $x^r \equiv 1$), and compute $\gcd(x^{r/2} \pm 1, n)$. At least half of all $x$ give a factor, so a few tries suffice.
2. Compute $\varphi = (p-1)(q-1)$.
3. Compute $d = e^{-1} \bmod \varphi$.
4. Decrypt any $c$ as $c^d \bmod n$, or forge a signature $H(m')^d \bmod n$ on any $m'$.

Only step 1 is quantum, and it runs once; the rest is classical and instant. Below, a brute-force search stands in for the quantum step.

```python title="shor_rsa.py"
# Shor's attack on the toy RSA key, with the quantum step replaced by a
# brute-force order search (fine for n = 3233, hopeless for 2048 bits).
from math import gcd

n, e, c = 3233, 17, 2790               # public key and an intercepted ciphertext

def order(x, n):                       # the only step a quantum computer does
    r, y = 1, x % n
    while y != 1:
        r, y = r + 1, y * x % n
    return r

x = 7
r = order(x, n)
half = pow(x, r // 2, n)
p, q = gcd(half - 1, n), gcd(half + 1, n)
print(f"order of {x}: r = {r}, {x}^{r // 2} mod n = {half}, factors {p} and {q}")
phi = (p - 1) * (q - 1)
d = pow(e, -1, phi)
print(f"phi = {phi}, d = {d}, message = {pow(c, d, n)}")

units = [y for y in range(1, n) if gcd(y, n) == 1]
good = [y for y in units if (s := order(y, n)) % 2 == 0 and pow(y, s // 2, n) != n - 1]
print(f"bases that give a factor: {len(good)} of {len(units)}")
```

```text id="shor-rsa-out"
order of 7: r = 780, 7^390 mod n = 2439, factors 53 and 61
phi = 3120, d = 2753, message = 65
bases that give a factor: 1950 of 3120
```

With $x = 7$, $7^{390} \equiv 2439$ gives $\gcd(2438, 3233) = 53$ and $\gcd(2440, 3233) = 61$, and 62.5% of all bases work. In papers the result appears as "the RSA assumption fails for QPT adversaries", or as RSA falling to a cryptographically relevant quantum computer; resource estimates such as Gidney's 2025 paper (RSA-2048 with fewer than a million noisy qubits) say how big that computer must be.

<Quiz id="q6" />

## Diffie-Hellman and the discrete logarithm {#dh}

Diffie-Hellman derives a shared secret from two public messages and sets up the keys of almost every TLS connection ([in full](/diffie-hellman-and-ecdh)). For a prime $p$, the units $\mathbb Z_p^* = \{1, \dots, p-1\}$ form a cyclic group of order $p - 1$ with a **generator** $g$ whose powers run through every unit once. For $p = 23$, $g = 5$:

| $i$ | $5^i \bmod 23$ | $i$ | $5^i \bmod 23$ |
|---|---|---|---|
| 1 | 5 | 12 | 18 |
| 2 | 2 | 13 | 21 |
| 3 | 10 | 14 | 13 |
| 4 | 4 | 15 | 19 |
| 5 | 20 | 16 | 3 |
| 6 | 8 | 17 | 15 |
| 7 | 17 | 18 | 6 |
| 8 | 16 | 19 | 7 |
| 9 | 11 | 20 | 12 |
| 10 | 9 | 21 | 14 |
| 11 | 22 | 22 | 1 |

Computing $h = g^x$ is cheap by square-and-multiply. Finding $x = \log_g h$ is the **discrete logarithm problem** (DLP); for a 2048-bit $p$ the best classical algorithms are sieve methods whose cost has the same shape as the GNFS.

Alice draws a secret $a \in \{1, \dots, p-2\}$ and sends $A = g^a$; Bob sends $B = g^b$; both compute $K = B^a = A^b = g^{ab}$. With $a = 6$ and $b = 15$, $A = 8$, $B = 19$ and $K = 2$; as a check, $ab = 90 \equiv 2 \pmod{22}$ and $5^2 = 2$, since exponents reduce modulo $p - 1 = 22$.

Compute $K$ by hand on both sides, and the ElGamal ciphertext described below.

> [!SOLUTION] Show solution
> 1. Alice: $19^2 = 361 \equiv 16$, $19^4 \equiv 16^2 = 256 \equiv 3$, $19^6 \equiv 3 \cdot 16 = 48 \equiv 2$.
> 2. Bob: $8^2 = 64 \equiv 18$, $8^4 \equiv 18^2 = 324 \equiv 2$, $8^8 \equiv 4$.
> 3. Bob: $8^{15} = 8^8 \cdot 8^4 \cdot 8^2 \cdot 8 \equiv 4 \cdot 2 \cdot 18 \cdot 8 = 1152 \equiv 2$. Both get $K = 2$.
> 4. ElGamal with $x = 6$, so $h = 8$, and $m = 10$, $k = 3$: $c_1 = 125 \equiv 10$, $h^3 = 512 \equiv 6$, $c_2 = 60 \equiv 14$. Bob finds $c_1^6 \equiv 6$, inverts it to 4 (as $24 \equiv 1$) and gets $14 \cdot 4 = 56 \equiv 10$.

Besides the DLP there are **CDH**, computing $g^{ab}$ from $g^a$ and $g^b$, and **DDH**, deciding whether a given $Z$ is $g^{ab}$ or random. The DLP solves CDH (find $a$, compute $B^a$), the converse is unknown, and DDH, the strongest assumption, is what makes $K$ look random in IND-CPA proofs. It is false in $\mathbb Z_p^*$ itself: the Legendre symbol $h^{(p-1)/2} \bmod p$ shows whether $h$ is a square, that is whether its exponent is even ($8 = 5^6$ is a square, $19 = 5^{15}$ is not). Deployed groups therefore restrict to a subgroup of prime order $q \mid p - 1$, inside which nobody knows how to decide DDH.

Plain Diffie-Hellman authenticates nobody. A **man in the middle** replaces $A$ with $g^{e_2}$ on its way to Bob and $B$ with $g^{e_1}$ on its way to Alice (Figure 3). Alice then shares $g^{a e_1}$ with Eve and Bob shares $g^{b e_2}$ with Eve, who decrypts and re-encrypts everything. Signing the key shares cures it, which is the job of CertificateVerify in TLS, and that signature must then be quantum-safe too.

![Three lifelines: Alice, Eve and Bob. Alice's value A travels to Eve, who keeps it and sends her own value to Bob; Bob's value B travels to Eve, who keeps it and sends her own value to Alice. Two boxes below show Alice and Eve computing one common key, and Eve and Bob computing another.](figures/dh-mitm.svg)

*Figure 3. Eve in the middle with $e_1 = 3$ and $e_2 = 9$. Each victim shares a key with Eve and believes it is shared with the other.*

**ElGamal** encryption uses the same group ([ElGamal](/elgamal-and-hybrid-encryption#scheme)): the public key is $h = g^x$, a ciphertext is $(c_1, c_2) = (g^k, m h^k)$ with fresh $k$, and $m = c_2 (c_1^x)^{-1}$. With $x = 6$, $m = 10$ and $k = 3$ the ciphertext is $(10, 14)$, and the full program below checks the decryption. Unlike textbook RSA it is randomised, and working in a prime-order subgroup it achieves IND-CPA assuming DDH.

<details><summary>Full program: Diffie-Hellman, the man in the middle and ElGamal modulo 23</summary>

```python title="dh_toy.py"
# Toy Diffie-Hellman and ElGamal in the units modulo 23 with generator 5. This is
# for learning only: real systems use a vetted library and much larger groups.
p, g = 23, 5
print("powers of 5:", [pow(g, i, p) for i in range(1, p)])

a, b = 6, 15                           # Alice's and Bob's secret exponents
A, B = pow(g, a, p), pow(g, b, p)
print(f"A = {A}, B = {B}, Alice's key {pow(B, a, p)}, Bob's key {pow(A, b, p)}")

def dlog(h):                           # Eve's brute force; Shor does this fast
    return next(x for x in range(p - 1) if pow(g, x, p) == h)

print(f"Eve finds a = {dlog(A)} and the key {pow(B, dlog(A), p)}")
e1, e2 = 3, 9                          # Eve in the middle
print(f"keys: Alice-Eve {pow(pow(g, e1, p), a, p)} = {pow(A, e1, p)},",
      f"Eve-Bob {pow(pow(g, e2, p), b, p)} = {pow(B, e2, p)}")

x, m, k = 6, 10, 3                     # ElGamal: secret x, message m, fresh k
h = pow(g, x, p)
c1, c2 = pow(g, k, p), m * pow(h, k, p) % p
print(f"ElGamal ({c1}, {c2}) decrypts to {c2 * pow(c1, -x, p) % p}")
for y in (A, B):                       # Legendre symbol = parity of the exponent
    sq = pow(y, (p - 1) // 2, p) == 1
    print(f"{y}: square {sq}, exponent {dlog(y)}")
```

```text id="dh-toy-out"
powers of 5: [5, 2, 10, 4, 20, 8, 17, 16, 11, 9, 22, 18, 21, 13, 19, 3, 15, 6, 7, 12, 14, 1]
A = 8, B = 19, Alice's key 2, Bob's key 2
Eve finds a = 6 and the key 2
keys: Alice-Eve 6 = 6, Eve-Bob 10 = 10
ElGamal (10, 14) decrypts to 10
8: square True, exponent 6
19: square False, exponent 15
```

</details>

**Where Shor enters.** Given $g$ and $A$, the discrete-log variant of Shor's algorithm outputs $a$ in polynomial time, and $K = B^a$ follows. Every stored exchange, including the key shares of captured TLS handshakes, can be opened later. **Forward secrecy**, drawing fresh ephemeral $a$ and $b$ per connection so that stolen long-term keys reveal nothing, gives no protection here: the quantum attacker needs no long-term key, because the ephemeral public values are in the recording.

## Elliptic curves, the softest target {#curves}

Diffie-Hellman works in any cyclic group with easy powers and hard logarithms, and Neal Koblitz and Victor Miller each suggested, in 1985, the points of an elliptic curve. The sieve attacks on $\mathbb Z_p^*$ exploit integer arithmetic and nothing similar is known on curves, so curves reach the same security with far smaller keys ([elliptic curves](/elliptic-curves)).

A curve is $y^2 = x^3 + ax + b$ with $4a^3 + 27b^2 \ne 0$ (smooth), plus a **point at infinity** $\mathcal O$. The line through $P$ and $Q$ meets the cubic in one more point (counting tangency twice), and its reflection in the $x$-axis is $P + Q$; doubling uses the tangent. A vertical line meets $(x, y)$, $(x, -y)$ and $\mathcal O$, so $\mathcal O$ is the identity and $-P = (x, -y)$. For $P + Q = (x_3, y_3)$:

$$
\begin{aligned}
\lambda &= \frac{y_2 - y_1}{x_2 - x_1} \quad (x_1 \ne x_2),\\
\lambda &= \frac{3x_1^2 + a}{2y_1} \quad (P = Q,\ y_1 \ne 0),\\
x_3 &= \lambda^2 - x_1 - x_2,\\
y_3 &= \lambda(x_1 - x_3) - y_1.
\end{aligned}
$$

On $y^2 = x^3 - x + 1$ (Figure 4), $P = (-1, 1)$ and $Q = (1, 1)$ give $\lambda = 0$, $x_3 = 0 - (-1) - 1 = 0$, $y_3 = -1$: the chord $y = 1$ meets the curve again at $(0, 1)$ and $P + Q = (0, -1)$. Doubling $P$ gives $\lambda = (3 - 1)/2 = 1$, $x_3 = 1 + 1 + 1 = 3$, $y_3 = 1 \cdot (-1 - 3) - 1 = -5$: the tangent $y = x + 2$ meets the curve at $(3, 5)$ and $2P = (3, -5)$. The points form an abelian group; associativity is true but tedious to check, and we take it on trust.

![A single smooth branch of an elliptic curve over the real numbers, symmetric about the x-axis. A horizontal chord through two points P and Q meets the curve at a third point, and a dashed vertical line reflects it to P + Q below the axis. The tangent line at P meets the curve again higher up, and a dashed line reflects that point to 2P.](figures/curve-real.svg)

*Figure 4. The chord gives $P + Q$ and the tangent gives $2P$, each after a reflection in the $x$-axis.*

> [!DEEPER] Going deeper: where the formulas come from
> Substituting the line $y = \lambda(x - x_1) + y_1$ into the curve gives $x^3 - \lambda^2 x^2 + \dots = 0$, whose roots are $x_1$, $x_2$, $x_3$. By Vieta's formulas they sum to $\lambda^2$, which gives $x_3$; reflecting the third point $(x_3, \lambda(x_3 - x_1) + y_1)$ gives $y_3$. For doubling, implicit differentiation $2y\,dy = (3x^2 + a)\,dx$ gives the tangent's slope, which needs $y_1 \ne 0$.

The formulas use only $+$, $-$, $\times$ and $\div$, so they work in any field with $2 \ne 0$, such as $\mathbb F_p$ for odd $p$, where division is multiplication by a modular inverse. The picture is lost and the group law survives, free of rounding; real curves use primes of about 256 bits. The toy curve $y^2 = x^3 + 2x + 2$ over $\mathbb F_{17}$ has 18 affine points plus $\mathcal O$ (Figure 5), a group of prime order 19, so every point except $\mathcal O$ generates it. With $G = (5, 1)$, $2G = (6, 3)$ and $3G = (10, 6)$.

![A square grid with eighteen dots, the solutions of the toy curve equation over the integers modulo seventeen. The dots come in vertically mirrored pairs about a dashed middle line. The points G, 2G and 3G are highlighted and labelled.](figures/curve-f17.svg)

*Figure 5. The 18 affine points of the toy curve over $\mathbb F_{17}$. Negation maps $(x, y)$ to $(x, 17 - y)$, the reflection in the dashed line.*

Find the points with $x = 5$, then compute $2G$ and $3G$ by hand.

> [!SOLUTION] Show solution
> 1. The squares modulo 17 are $\{0, 1, 2, 4, 8, 9, 13, 15, 16\}$. For $x = 5$, $125 + 10 + 2 = 137 \equiv 1 = 1^2 = 16^2$, which gives $(5, 1)$ and $(5, 16)$.
> 2. Doubling: $\lambda = (3 \cdot 25 + 2) \cdot 2^{-1} = 77 \cdot 2^{-1}$, with $77 \equiv 9$ and $2^{-1} \equiv 9$ (as $18 \equiv 1$), so $\lambda \equiv 81 \equiv 13$.
> 3. $x_3 = 169 - 5 - 5 = 159 \equiv 6$ and $y_3 = 13(5 - 6) - 1 = -14 \equiv 3$, so $2G = (6, 3)$.
> 4. Adding $G$: $\lambda = (3 - 1)(6 - 5)^{-1} = 2$, $x_3 = 4 - 5 - 6 = -7 \equiv 10$, $y_3 = 2(5 - 10) - 1 = -11 \equiv 6$, so $3G = (10, 6)$.

The arithmetic fits in a short module:

```python title="ec17.py"
# The toy curve y^2 = x^3 + 2x + 2 over F_17. This is for learning only: real
# curves use 256-bit primes, constant-time code and a vetted library.
P, A, B = 17, 2, 2
G, O = (5, 1), None                    # base point, point at infinity

def add(U, V):
    if U is O or V is O:
        return V if U is O else U
    (x1, y1), (x2, y2) = U, V
    if x1 == x2 and (y1 + y2) % P == 0:
        return O                       # U + (-U)
    if U == V:
        lam = (3 * x1 * x1 + A) * pow(2 * y1, -1, P)
    else:
        lam = (y2 - y1) * pow(x2 - x1, -1, P)
    x3 = (lam * lam - x1 - x2) % P
    return x3, (lam * (x1 - x3) - y1) % P

def mul(k, U):                         # double-and-add, bits left to right
    R = O
    for bit in bin(k)[2:]:
        R = add(R, R)
        if bit == "1":
            R = add(R, U)
    return R
```

The program below lists every multiple of $G$. Each $kG$ and $(19 - k)G$ share their $x$-coordinate and are negatives of each other, and $19G = \mathcal O$.

<details><summary>Full program: points, multiples and ECDH on the toy curve</summary>

```python title="ec_demo.py"
# Points, multiples, double-and-add and ECDH on the toy curve over F_17.
from ec17 import P, A, B, G, add, mul

assert (4 * A**3 + 27 * B**2) % P != 0             # the curve is smooth
pts = [(x, y) for x in range(P) for y in range(P) if (y*y - x**3 - A*x - B) % P == 0]
print("affine points:", len(pts))
assert abs(len(pts) + 1 - (P + 1)) <= 2 * P**0.5      # Hasse's bound

R, k = G, 1
while R is not None:                               # add G until we reach O
    R, k = add(R, G), k + 1
print("order of G:", k)
print("kG:", [mul(j, G) for j in range(1, 10)])
print("   ", [mul(j, G) for j in range(10, 19)])
print("13G =", mul(13, G))

a, b = 3, 7                                        # ECDH secrets
print("ECDH:", mul(a, G), mul(b, G), mul(a, mul(b, G)), mul(b, mul(a, G)))
```

```text id="ec-demo-out"
affine points: 18
order of G: 19
kG: [(5, 1), (6, 3), (10, 6), (3, 1), (9, 16), (16, 13), (0, 6), (13, 7), (7, 6)]
    [(7, 11), (13, 10), (0, 11), (16, 4), (9, 1), (3, 16), (10, 11), (6, 14), (5, 16)]
13G = (16, 4)
ECDH: (10, 6) (0, 6) (6, 3) (6, 3)
```

</details>

**Double-and-add**, the curve version of square-and-multiply, reads the bits of $k$ from the left, doubling for every bit and adding $G$ on each 1. For $13 = 1101_2$ the chain $G \to 2G \to 3G \to 6G \to 12G \to 13G = (16, 4)$ takes three doublings and two additions in place of twelve additions. A 256-bit scalar needs about 256 doublings and at most as many additions, a saving of more than a factor of $10^{74}$.

**The ECDLP**, finding $d$ from $G$ and $Q = dG$, has resisted four decades of study: the best attack on a well-chosen curve is still generic, **Pollard's rho** ([rho on a curve](/ecdlp-and-scalar-multiplication#rho)), which needs $\Theta(\sqrt n)$ group operations and constant memory. A 256-bit group order gives $\sqrt n \approx 2^{128}$, 128-bit security. Shoup proved in 1997 that no generic algorithm beats $\Omega(\sqrt n)$; anything faster must exploit a particular curve. A 256-bit curve matches 3072-bit RSA with keys, signatures and computation about ten times smaller. **P-256**, the NIST curve $y^2 = x^3 - 3x + b$ over a 256-bit prime with prime group order, is in every TLS stack. **Curve25519** (Bernstein, 2006), $y^2 = x^3 + 486662x^2 + x$ over $p = 2^{255} - 19$, is fast and easy to make constant-time and underlies X25519 and Ed25519. Both resist the known special-purpose attacks.

> [!DEEPER] Going deeper: how rho finds the key
> Rho walks pseudorandomly but deterministically through points $a_i G + b_i Q$ with known $a_i, b_i$ until two coincide. By the birthday bound that happens after about $\sqrt n$ steps, on average $\sqrt{\pi n/2} \approx 1.25\sqrt n$. A collision gives $d \equiv (a_i - a_j)(b_j - b_i)^{-1} \bmod n$ provided $b_i \ne b_j$; otherwise the walk restarts.

**ECDH** sends $A = aG$ and $B = bG$ and hashes the shared point $abG$ into a key; it is the TLS key share that ML-KEM is replacing. On the toy curve $a = 3$ and $b = 7$ give $A = (10, 6)$, $B = (0, 6)$ and the shared point $21G = 2G = (6, 3)$, as $21 \equiv 2 \pmod{19}$.

### ECDSA and the reused nonce {#ecdsa}

ECDSA signs TLS certificates and Bitcoin transactions ([in full](/schnorr-dsa-and-ecdsa#ecdsa)). It uses a base point $G$ of prime order $n$, a hash $H$, a secret key $d \in \{1, \dots, n-1\}$ and the public key $Q = dG$.

> [!DEFINITION] ECDSA
> **Sign**: $z = H(m) \bmod n$; draw a nonce $k \in \{1, \dots, n-1\}$; $R = kG = (x_R, y_R)$, $r = x_R \bmod n$, $s = k^{-1}(z + rd) \bmod n$; redraw $k$ if $r = 0$ or $s = 0$. The signature is $(r, s)$.
>
> **Verify**: $w = s^{-1}$, $u_1 = zw$, $u_2 = rw$ (mod $n$), $X = u_1 G + u_2 Q$; accept if $x_X \bmod n = r$.

Verification works because $k = w(z + rd) = u_1 + u_2 d$, so $X = u_1 G + u_2 dG = R$, rebuilt from public data alone. If one $k$ signs two hashes, both signatures share $r$, and $s_1 - s_2 = k^{-1}(z_1 - z_2)$ gives

$$
\begin{aligned}
k &= (z_1 - z_2)(s_1 - s_2)^{-1} \bmod n,\\
d &= (s_1 k - z_1)\, r^{-1} \bmod n,
\end{aligned}
$$

for $z_1 \ne z_2$ (and $r$ is invertible because $n$ is prime and $r \ne 0$). The program signs $z_1 = 8$ and $z_2 = 14$ with $d = 3$ and the same $k = 5$:

```python title="ecdsa_toy.py"
# Toy ECDSA on the F_17 curve and the attack on a reused nonce. This is for
# learning only: real signatures come from a vetted library.
from ec17 import G, add, mul
n = 19                                 # the prime order of G

def sign(d, z, k):
    r = mul(k, G)[0] % n
    s = pow(k, -1, n) * (z + r * d) % n
    assert r != 0 and s != 0           # otherwise draw a new k
    return r, s

def verify(Q, z, r, s):
    w = pow(s, -1, n)
    X = add(mul(z * w % n, G), mul(r * w % n, Q))
    return X is not None and X[0] % n == r

d = 3
Q = mul(d, G)
(r, s1), (_, s2) = sign(d, 8, 5), sign(d, 14, 5)   # the same k = 5 twice
print(f"Q = {Q}, signatures ({r}, {s1}) and ({r}, {s2})")
print("valid:", verify(Q, 8, r, s1), verify(Q, 14, r, s2), verify(Q, 9, r, s1))

k = (8 - 14) * pow(s1 - s2, -1, n) % n             # Eve, from public data
print(f"Eve recovers k = {k} and d = {(s1 * k - 8) * pow(r, -1, n) % n}")
```

```text id="ecdsa-out"
Q = (10, 6), signatures (9, 7) and (9, 12)
valid: True True False
Eve recovers k = 5 and d = 3
```

Check the first signature, its verification and Eve's recovery by hand.

> [!SOLUTION] Show solution
> 1. $R = 5G = (9, 16)$, so $r = 9$. Since $5 \cdot 4 = 20 \equiv 1$, $5^{-1} = 4$ and $s_1 = 4 \cdot (8 + 27) = 4 \cdot 35 \equiv 4 \cdot 16 = 64 \equiv 7$.
> 2. Verify: $w = 7^{-1} = 11$ (as $77 = 4 \cdot 19 + 1$), $u_1 = 88 \equiv 12$, $u_2 = 99 \equiv 4$, and $X = 12G + 4 \cdot 3G = 24G = 5G = (9, 16)$, whose $x$-coordinate is $r$.
> 3. Second signature: $s_2 = 4 \cdot 41 \equiv 12$.
> 4. Eve: $k = (-6)(-5)^{-1} = 6 \cdot 4 = 24 \equiv 5$, and with $9^{-1} = 17$ (as $153 = 8 \cdot 19 + 1$), $d = (35 - 8) \cdot 17 = 27 \cdot 17 \equiv 8 \cdot 17 = 136 \equiv 3$.

The PlayStation 3 fell exactly this way in 2010. Its firmware signatures all used one constant $k$, hobbyists computed the private key from two of them, and Sony could not recover, since every console had the matching public key built in. A nonce that is merely biased, with a few bits known, also breaks ECDSA through lattice techniques. Ed25519 derives $k$ deterministically from the key and the message, and RFC 6979 does the same for ECDSA. Randomness matters for signatures as much as for encryption; ML-DSA has a deterministic mode and uses rejection sampling so that its signatures do not leak the key.

**Where Shor enters.** Shor's discrete-logarithm algorithm works in any cyclic group whose operation is a reversible circuit, and point addition is one. It returns $d$ from $G$ and $Q$, so Eve can forge signatures or compute the ECDH secret $a(bG)$. Shoup's barrier covers only generic algorithms, and this one is not generic: the quantum Fourier transform exploits the group structure directly. Estimates from 2017 put P-256 at about 2330 logical qubits and $1.3 \times 10^{11}$ Toffoli operations, while RSA-2048 needed about 4100 logical qubits and $5 \times 10^{12}$. By December 2026 the published records had dropped to roughly 1400 logical qubits with $6.5 \times 10^{9}$ Toffolis for RSA-2048 (Gidney, 2025), and to under 1200 logical qubits with $9 \times 10^{7}$ for a 256-bit curve (Babbush and colleagues, 2026). Both need similar numbers of qubits, but the curve needs about 70 times fewer Toffolis because its arithmetic is on 256-bit numbers. The compactness that made curves attractive makes them the softer quantum target. Physical-qubit counts depend on the error-correction architecture.

<Quiz id="q7" />

## The scoreboard {#scoreboard}

The three families stand or fall together:

| Family | Against Shor | Resting on | Key sizes with classical security |
|---|---|---|---|
| RSA | broken by order finding | factoring | 2048-bit key: 112 bits; 3072-bit: 128; 15360-bit: 256 |
| DH, DSA, ElGamal | broken by discrete logs | DLP in $\mathbb F_p^*$ | 2048-bit: 112 bits; 3072-bit: 128 |
| ECDH, ECDSA, Ed25519 | broken, and the cheapest | ECDLP | 256-bit: 128 bits; 384-bit: 192; 521-bit: 256 |
| ML-KEM, ML-DSA | built to withstand it | lattices | keys of 800 to 2600 bytes; 128 to 256 bits |
| SLH-DSA | built to withstand it | hash functions | public keys of 32 to 64 bytes; 128 to 256 bits |

The classical levels follow NIST SP 800-57, and no key size repairs the broken rows. Across the toolkit only key exchange and signatures need new algorithms:

| Tool | Examples | Quantum effect | Response |
|---|---|---|---|
| Symmetric cipher | AES-128, AES-256 | Grover halves the key length | AES-256 |
| Hash | SHA-256, SHA-3 | preimage bits halved; SHA-256 keeps 128 | some policies want 384-bit digests |
| MAC, AEAD | HMAC, AES-GCM | as symmetric | longer keys |
| Key exchange, KEM | ECDH, RSA | broken by Shor | ML-KEM |
| Signature | ECDSA, RSA, Ed25519 | broken by Shor | ML-DSA, SLH-DSA |
| One-time pad | | unaffected | impractical |

One algorithm breaks three problems because each is a case of the abelian **hidden subgroup problem**. A function on an abelian group is constant on the cosets of a hidden subgroup and differs between cosets, and quantum period finding recovers the subgroup efficiently.

> [!DEEPER] Going deeper: the three hidden subgroups
> In factoring, $f(x) = a^x \bmod n$ on the integers hides the multiples of the order $r$. For $h = g^x$, $f(u, v) = g^u h^v$ on pairs of exponents depends only on $u + xv$, so it hides the subgroup generated by $(-x, 1)$, and a generator reveals $x$. Curves work the same way with points in place of powers.

Post-quantum cryptography must therefore rest on problems outside this family. The surviving candidates are lattice problems, decoding problems for error-correcting codes and properties of hash functions. How soon to move is the question the series takes up later.

<Quiz id="q8" />

## A last exercise: open an intercepted message {#last-exercise}

Bob's RSA public key is $(n, e) = (2773, 17)$, and Eve has stored the ciphertext $c = 1952$. A quantum computer reports that $x = 2$ has order $r = 1334$ modulo 2773. Finish the attack with classical arithmetic (Python's `pow` and `math.gcd` are fine) and recover the message. What would go wrong with the base $x = 3$, whose order is 667?

> [!SOLUTION] Show solution
> 1. The order is even, so compute $2^{667} \bmod 2773 = 471$, which is not $-1 \equiv 2772$.
> 2. $\gcd(470, 2773) = 47$ and $\gcd(472, 2773) = 59$, and $47 \cdot 59 = 2773$.
> 3. $\varphi = 46 \cdot 58 = 2668$.
> 4. $d = 17^{-1} \bmod 2668 = 157$, since $17 \cdot 157 = 2669 = 2668 + 1$.
> 5. $m = 1952^{157} \bmod 2773 = 100$.
>
> The base 3 fails because its order 667 is odd, so $3^{r/2}$ is undefined. Eve draws another base; at least half of all bases work, so a few draws suffice.

## Sources {#sources}

- Kerckhoffs, 1883; Shannon, *Bell System Technical Journal*, 1949; Diffie and Hellman, *IEEE Trans. Information Theory*, 1976.
- Rivest, Shamir and Adleman, *Communications of the ACM*, 1978; Cocks, CESG, 1973; Bleichenbacher, CRYPTO 1998.
- Koblitz, *Mathematics of Computation*, 1987; Miller, CRYPTO 1985; Shoup, EUROCRYPT 1997; Bernstein, PKC 2006.
- RFC 6979, 2013; RFC 8446, 2018; NIST FIPS 203, 2024; NIST SP 800-57 Part 1, 2020; NIST SP 800-56B, 2019.
- Boudot and colleagues, RSA-250, 2020; Gidney and Ekerå, *Quantum*, 2021; Gidney, 2025.
- Roetteler and colleagues, ASIACRYPT 2017; Häner, Roetteler and Svore, 2017; Babbush and colleagues, *PRX Quantum*, 2026.
- Norvig, English letter frequency counts, 2013.
