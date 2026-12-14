---
title: "Cryptography for Operating Systems: Ciphers, Signatures and Trust"
slug: "cryptography-for-operating-systems"
date: "2026-12-13"
updated: "2026-12-13"
description: "How keys protect what crosses a network: symmetric ciphers and their modes, RSA and Diffie-Hellman worked by hand with small numbers, hash functions, MACs and digital signatures, public-key certificates, and how TLS and IPsec combine them."
tags: [operating-systems, security, cryptography, aes, rsa, diffie-hellman, hash-functions, hmac, digital-signatures, certificates, tls, ipsec]
series: "Operating Systems"
series_order: 52
teaches: [symmetric-encryption, public-key, hashes-macs, digital-signatures, certificates-pki]
mentions: [des, triple-des, aes, ecb-mode, cbc-mode, initialization-vector, stream-cipher, keystream-reuse, key-distribution-problem, modular-arithmetic, euler-totient, fermat-little-theorem, extended-euclid, rsa, square-and-multiply, factoring, diffie-hellman, discrete-logarithm, man-in-the-middle, birthday-bound, avalanche-effect, hmac, nonrepudiation, raw-rsa-forgery, x509, certificate-chain, trust-store, tls-handshake, forward-secrecy, ipsec, esp, ah, ike, vpn, aead, hybrid-encryption, disk-encryption, code-signing, secure-boot, kernel-randomness]
prerequisites: [the-security-problem-and-program-threats, viruses-worms-and-network-threats]
merged_from: []
---

[The previous chapter](/viruses-worms-and-network-threats#network-threats) showed what an attacker on a network can do: read packets, forge the sender's address, replay old messages and sit in the middle of a conversation. Nothing in a packet tells the receiver who read it on the way or who really sent it; the source address is a few bytes that anyone can write.

Cryptography answers with secrets called **keys**. Whoever holds the right key can read a message, or could have produced it, and nobody else can. This chapter builds the tools in the order a system needs them: ciphers, key agreement, hashes, MACs and signatures, public-key certificates, and finally TLS and IPsec, which combine them. Every computation is done by hand with small numbers, and short programs repeat it.

**Prerequisites:** [Network threats](/viruses-worms-and-network-threats#network-threats) for sniffing, spoofing, replay and man-in-the-middle attacks, and the [XOR operation on bits](/viruses-worms-and-network-threats#polymorphic).

## The encryption model {#encryption-model}

Alice sends Bob a message $m$, the **plaintext**. She passes it with a key $k$ through an encryption function $E$ and sends the **ciphertext** $c = E_k(m)$. Eve can read $c$ but lacks $k$. Bob runs the decryption function $D$ with the same $k$ and gets $m$ back.

Silberschatz uses three sets: keys $K$, messages $M$ and ciphertexts $C$. For each key $k$, $E_k$ maps $M$ to $C$ and $D_k$ maps $C$ back to $M$, and both are fast. The essential property: with $k$, recovering $m$ from $c$ is easy; without $k$, it takes longer than anyone can wait.

The algorithms $E$ and $D$ are public and only the key is secret (**Kerckhoffs's principle**). Public algorithms get studied by many experts, and a leaked key can be replaced, which a leaked secret algorithm cannot.

## Symmetric ciphers: DES, triple DES and AES {#symmetric}

In a **symmetric** cipher one key both encrypts and decrypts, so it must stay secret at both ends.

- **DES**, the Data Encryption Standard, encrypts 64-bit blocks with a 56-bit key in 16 rounds. Each round combines **substitution** (small groups of bits are replaced from a table) with **permutation** (bits change places). A 56-bit key now falls to brute force.
- **Triple DES** computes $c = E_{k_3}(D_{k_2}(E_{k_1}(m)))$. It has 168 key bits but runs three times slower than DES and is being retired.
- **AES**, the Advanced Encryption Standard, is today's standard, chosen by NIST, the United States standards institute, from a public competition; its original name is Rijndael. It uses 128-bit blocks and 128-, 192- or 256-bit keys.

A symmetric cipher costs a few lookups, shifts and XORs per byte, so bulk data is always encrypted this way.

**Problem.** Eve tries $10^{12}$ keys per second. On average, how long does a 56-bit DES key take, and a 128-bit AES key?

> [!SOLUTION] Show solution
>
> 1. DES has $2^{56} \approx 7.2 \times 10^{16}$ keys; on average the key turns up halfway:
>
>    $$
>    \begin{aligned}
>    \frac{3.6 \times 10^{16}}{10^{12}\ \text{s}^{-1}} &\approx 36\,029\ \text{s}\\
>    &\approx 10\ \text{hours}.
>    \end{aligned}
>    $$
>
> 2. For AES, half the space is $2^{127} \approx 1.7 \times 10^{38}$ keys:
>
>    $$
>    \begin{aligned}
>    \frac{1.7 \times 10^{38}}{10^{12}\ \text{s}^{-1}} &\approx 1.7 \times 10^{26}\ \text{s}\\
>    &\approx 5.4 \times 10^{18}\ \text{years},
>    \end{aligned}
>    $$
>
>    with $3.16 \times 10^{7}$ seconds per year. That is about $3.9 \times 10^{8}$ times the age of the universe, $1.38 \times 10^{10}$ years.
> 3. The trap is to think 128 bits are only $128/56 \approx 2.3$ times as strong. Each bit doubles the work, so 72 extra bits multiply it by $2^{72}$.

> [!DEEPER] Going deeper: triple DES in detail
>
> With $k_1 = k_2 = k_3$ the middle decryption cancels the first encryption, so triple DES hardware can talk to plain DES. A meet-in-the-middle attack, which stores the first step's output for every $k_1$ and meets it from the other end, cuts three-key triple DES from $2^{168}$ to about $2^{112}$ work; for the same reason double DES was never used. NIST disallowed triple DES for new encryption after 2023. DES itself ended in 1998, when the Electronic Frontier Foundation's machine found a key in 56 hours. AES runs 10, 12 or 14 rounds for its three key sizes.

## Block modes and stream ciphers {#modes}

A **block cipher** cuts the message into fixed-size blocks and applies $E_k$ to each. Used block by block with one key, this is **electronic codebook (ECB) mode**, and equal plaintext blocks give equal ciphertext blocks: if $m_1 = m_3$ then $c_1 = c_3$, and Eve sees the repeat.

**Cipher block chaining (CBC)** mixes each ciphertext block into the next. It starts from a random **initialization vector (IV)** sent in the clear. With $\oplus$ for XOR and $c_0 = \text{IV}$:

$$
\begin{aligned}
c_i &= E_k(m_i \oplus c_{i-1}),\\
m_i &= D_k(c_i) \oplus c_{i-1}.
\end{aligned}
$$

![Three plaintext blocks m1, m2 and m3, where m3 equals m1. The first block is XORed with a random IV, the second with c1 and the third with c2, and each result goes through the block cipher E with key k. Because m3 is XORed with c2 and m1 with the IV, the cipher gets different inputs, so c3 differs from c1.](figures/cbc-chain.svg)

*Figure 1. CBC with three blocks. The chaining makes c3 differ from c1 although m3 equals m1.*

Because $c_2 \ne \text{IV}$, the cipher sees different inputs for blocks 1 and 3, so $c_3 \ne c_1$. A fresh IV per message also makes the same message encrypt differently each time.

A **stream cipher** turns the key into a long pseudo-random **keystream** and XORs it with the message bit by bit; decryption XORs the same keystream again, since $k \oplus k = 0$. RC4, once the most common stream cipher, was used in WEP, the broken early Wi-Fi security; ChaCha20 is a modern one.

**Problem.** Encrypt $m_1 = 1100\,1010$ with keystream $k = 0110\,0111$ and decrypt. Then $m_2 = 1111\,0000$ is sent with the same keystream. What does $c_1 \oplus c_2$ tell Eve?

> [!SOLUTION] Show solution
>
> 1. Column by column, $c_1 = m_1 \oplus k = 1010\,1101$, and $c_1 \oplus k = 1100\,1010 = m_1$.
> 2. $c_2 = m_2 \oplus k = 1001\,0111$.
> 3. Eve computes $c_1 \oplus c_2 = 0011\,1010$, which is exactly $m_1 \oplus m_2$:
>
>    $$
>    (m_1 \oplus k) \oplus (m_2 \oplus k) = m_1 \oplus m_2 .
>    $$
>
>    The key is gone, and if Eve ever learns $m_2$, then $m_1 = (c_1 \oplus c_2) \oplus m_2$.

```c title="xorstream.c"
#include <stdio.h>

static void bits(const char *label, unsigned v)
{
    printf("%-7s", label);
    for (int i = 7; i >= 0; i--) {
        putchar((v >> i) & 1 ? '1' : '0');
        if (i == 4)
            putchar(' ');
    }
    putchar('\n');
}

int main(void)
{
    unsigned k = 0x67;              /* keystream 0110 0111 */
    unsigned m1 = 0xCA, m2 = 0xF0;  /* 1100 1010, 1111 0000 */
    unsigned c1 = m1 ^ k, c2 = m2 ^ k;
    bits("c1", c1);
    bits("c1^k", c1 ^ k);
    bits("c2", c2);
    bits("c1^c2", c1 ^ c2);
    bits("m1^m2", m1 ^ m2);
    return 0;
}
```

```text output-of="xorstream.c"
c1     1010 1101
c1^k   1100 1010
c2     1001 0111
c1^c2  0011 1010
m1^m2  0011 1010
```

A keystream must therefore not be used twice. Real stream ciphers take a **nonce**, a number used once, along with the key, so that every message gets its own keystream.

> [!DEEPER] Going deeper: encryption alone does not stop tampering
>
> Flipping bit $i$ of a stream-cipher ciphertext flips bit $i$ of the plaintext. If Mallory knows a message reads `PAY 100`, he can XOR the digit's byte with $\texttt{'1'} \oplus \texttt{'9'}$, a single bit, and Bob decrypts `PAY 900`. Integrity needs a [MAC](#mac); modern **authenticated encryption** (AES-GCM, ChaCha20-Poly1305) encrypts and computes a MAC in one step. A CBC IV must also be unpredictable; TLS 1.0 reused the previous record's last ciphertext block as the IV, and the BEAST attack of 2011 exploited it.

<Quiz id="q1" />

## The key-distribution problem {#key-distribution}

A symmetric key must first reach the other side by some secret path, such as a meeting or a courier. Every pair of users needs its own key, or they could read each other's mail: five users form 10 pairs. With $n$ users, each pairs with $n-1$ others and every pair is counted twice, so

$$
\text{keys} = \frac{n(n-1)}{2}.
$$

That is 1225 keys for 50 users and 499 500 for 1000, each delivered secretly. With **public-key** (asymmetric) cryptography each user has one key pair and publishes half, so 1000 users need 1000 pairs.

**Problem.** A school has 120 users. Compare pairwise symmetric keys with one key pair per user: total keys, secrets per user, keys delivered in secret, and the cost of a 121st user.

> [!SOLUTION] Show solution
>
> | | Symmetric | Public key |
> |:--|:--|:--|
> | Total keys | $120 \times 119/2 = 7140$ | $2 \times 120 = 240$ halves |
> | Secrets per user | 119 | 1 |
> | Delivered in secret | 7140 | 0 |
> | User 121 adds | 120 secret keys | 1 pair |
>
> The 120 public keys are published openly, and a private key never leaves its owner's machine. The trap is to read 240 as 240 published keys: it counts both halves, and only 120 are published.

Publishing raises a new question: is the key published under Bob's name really his? [Public-key certificates](#certificates) answer it.

<Quiz id="q2" />

## Public-key encryption {#public-key}

Bob has a **public key** $e$, given to everyone, and a **private key** $d$ that only he holds. Anyone can encrypt for Bob with $e$, but only $d$ decrypts. This requires that $d$ cannot be computed from $e$ in practice, and RSA rests that on the difficulty of factoring a large number into two primes. Producing something with $d$ that anyone can check with $e$ is a [digital signature](#signatures).

### Arithmetic modulo n {#modular-arithmetic}

- $a \bmod n$ is the remainder of $a$ divided by $n$: $17 \bmod 5 = 2$, since $17 = 3 \times 5 + 2$.
- **Reduce early.** $ab \bmod n$ can be computed from reduced factors: $17 \times 13 = 221 \to 1$ modulo 5, and $2 \times 3 = 6 \to 1$ as well. No large number is ever needed.
- $\gcd(a,b)$ is the greatest common divisor: $\gcd(12,18) = 6$, and $\gcd(13,220) = 1$, so 13 and 220 share no factor.
- **Euler's totient** $\varphi(N)$ counts the numbers from 1 to $N$ sharing no factor with $N$. For primes $p$, $q$, $\varphi(pq) = (p-1)(q-1)$; for example $\varphi(15) = 2 \times 4 = 8$, counting 1, 2, 4, 7, 8, 11, 13 and 14.
- **Euler's theorem:** if $\gcd(m, N) = 1$ then $m^{\varphi(N)} \bmod N = 1$, as in $2^8 = 256 = 17 \times 15 + 1$. For a prime $p$ this reads $a^{p-1} \bmod p = 1$, **Fermat's little theorem**.

### Making an RSA key {#rsa-keys}

1. Choose large primes $p$ and $q$; let $N = pq$.
2. Let $\varphi = (p-1)(q-1)$. The textbook uses $\varphi$; some standards use $\operatorname{lcm}(p-1, q-1)$, which also works.
3. Choose $e$ with $\gcd(e, \varphi) = 1$.
4. Find $d$ with $ed \bmod \varphi = 1$.
5. Publish $(e, N)$; keep $(d, N)$ private. Keep $p$, $q$ and $\varphi$ as secret as $d$, since each leads to $d$ (real private keys store $p$ and $q$ to speed up decryption with the Chinese remainder theorem).
6. Encrypt $c = m^e \bmod N$; decrypt $m = c^d \bmod N$, for $0 \le m < N$.

Silberschatz writes $k_e$ and $k_d$. A real $N$ has at least 2048 bits.

**Problem.** With $p = 11$, $q = 23$ and $e = 13$, find $N$, $\varphi$ and $d$.

> [!SOLUTION] Show solution
>
> 1. $N = 11 \times 23 = 253$ and $\varphi = 10 \times 22 = 220 = 2^2 \times 5 \times 11$.
> 2. The prime 13 does not divide 220, so $\gcd(13, 220) = 1$.
> 3. $13d$ must be one more than a multiple of 220. Try 221: $221 / 13 = 17$, so $d = 17$, and indeed $13 \times 17 = 221 = 220 + 1$.
> 4. Public key $(13, 253)$, private key $(17, 253)$.
> 5. The trap is to invert modulo $N$: $13 \times 39 = 507 = 2 \times 253 + 1$, but decrypting with 39 turns the ciphertext 112 of the next section into 237. The inverse is taken modulo $\varphi$.

Guessing $\varphi + 1$, $2\varphi + 1, \dots$ only suits toy numbers. In general $d$ comes from the **extended Euclidean algorithm**.

**Problem.** Find $d$ with $13d \bmod 220 = 1$ by extended Euclid.

> [!SOLUTION] Show solution
>
> 1. Divide until the remainder is 1, which also confirms $\gcd = 1$:
>
>    $$
>    \begin{aligned}
>    220 &= 16 \times 13 + 12,\\
>    13 &= 1 \times 12 + 1.
>    \end{aligned}
>    $$
>
> 2. Work backwards, substituting $12 = 220 - 16 \times 13$:
>
>    $$
>    \begin{aligned}
>    1 &= 13 - 1 \times 12\\
>    &= 13 - (220 - 16 \times 13)\\
>    &= 17 \times 13 - 1 \times 220 .
>    \end{aligned}
>    $$
>
> 3. The coefficient of 13 is $d = 17$. A negative coefficient gets $\varphi$ added: $-203 + 220 = 17$.

[Security practice](/security-and-protection-practice#crypto) has more RSA keys, Diffie-Hellman exchanges, signatures and key counts to work by hand.

<Quiz id="q3" />

### Encrypting and decrypting with square-and-multiply {#square-and-multiply}

**Problem.** Alice sends $m = 7$ to Bob, whose public key is $(13, 253)$. Compute $7^{13} \bmod 253$ without large numbers.

> [!SOLUTION] Show solution
>
> 1. Square repeatedly, reducing each time ($253 \times 9 = 2277$, $253 \times 60 = 15180$):
>
>    $$
>    \begin{aligned}
>    7^2 &= 49,\\
>    7^4 &= 49^2 = 2401 \to 124,\\
>    7^8 &= 124^2 = 15376 \to 196.
>    \end{aligned}
>    $$
>
> 2. $13 = 8 + 4 + 1$, and multiplying powers adds exponents, so $7^{13} = 7^8 \times 7^4 \times 7^1$, reduced after each product:
>
>    $$
>    \begin{aligned}
>    196 \times 124 &= 24304 \to 16,\\
>    16 \times 7 &= 112,
>    \end{aligned}
>    $$
>
>    since $253 \times 96 = 24288$. Only $c = 112$ crosses the wire.

**Problem.** Bob decrypts with $(17, 253)$: compute $112^{17} \bmod 253$.

> [!SOLUTION] Show solution
>
> 1. Square up to 16, since 32 exceeds 17 ($253 \times 49 = 12397$):
>
>    $$
>    \begin{aligned}
>    112^2 &= 12544 \to 147,\\
>    112^4 &= 147^2 = 21609 \to 104,\\
>    112^8 &= 104^2 = 10816 \to 190,\\
>    112^{16} &= 190^2 = 36100 \to 174.
>    \end{aligned}
>    $$
>
> 2. $17 = 16 + 1$: $174 \times 112 = 19488$, and $19488 - 253 \times 77 = 7$.
> 3. $m = 7$, Alice's message. The powers 2, 4 and 8 were only steps toward 16.

Each step multiplies two numbers below 253 and keeps the remainder. Here $7^{13} = 96\,889\,010\,407$ could still be computed outright, but with a 2048-bit $d$, $c^d$ would have more digits than the universe has atoms. Square-and-multiply needs at most one squaring and one multiplication per exponent bit. The C function below walks the bits from the lowest, squaring as it goes and multiplying into the result when a bit is set.

```c id="modpow"
/* base^exp mod n by square and multiply (n below 2^32) */
u64 modpow(u64 base, u64 exp, u64 n)
{
    u64 result = 1;
    u64 sq = base % n;          /* base^1, base^2, base^4, ... mod n */
    while (exp > 0) {
        if (exp & 1)            /* this power of two is in exp */
            result = result * sq % n;
        sq = sq * sq % n;
        exp >>= 1;
    }
    return result;
}
```

Here `u64` is `unsigned long long`; every product stays below $n^2 < 2^{64}$ for $n < 2^{32}$. Real RSA runs the same algorithm on a big-number library.

<details><summary>Full program</summary>

```c title="rsa.c"
#include <stdio.h>

typedef unsigned long long u64;

/* base^exp mod n by square and multiply (n below 2^32) */
u64 modpow(u64 base, u64 exp, u64 n)
{
    u64 result = 1;
    u64 sq = base % n;          /* base^1, base^2, base^4, ... mod n */
    while (exp > 0) {
        if (exp & 1)            /* this power of two is in exp */
            result = result * sq % n;
        sq = sq * sq % n;
        exp >>= 1;
    }
    return result;
}

/* d with e*d mod phi = 1 (extended Euclid), or 0 if none */
u64 inverse(long long e, long long phi)
{
    long long r0 = phi, r1 = e, t0 = 0, t1 = 1;
    while (r1 != 0) {
        long long q = r0 / r1;
        long long r = r0 - q * r1, t = t0 - q * t1;
        r0 = r1; r1 = r;
        t0 = t1; t1 = t;
    }
    if (r0 != 1)
        return 0;               /* gcd(e, phi) is not 1 */
    return (u64)(t0 < 0 ? t0 + phi : t0);
}

int main(void)
{
    u64 p = 11, q = 23, e = 13;
    u64 N = p * q, phi = (p - 1) * (q - 1);
    u64 d = inverse((long long)e, (long long)phi);
    printf("N = %llu, phi = %llu, d = %llu\n", N, phi, d);

    u64 c = modpow(7, e, N);
    printf("encrypt 7: c = %llu\n", c);
    printf("decrypt %llu: m = %llu\n", c, modpow(c, d, N));

    int ok = 0;
    for (u64 m = 0; m < N; m++)
        ok += modpow(modpow(m, e, N), d, N) == m;
    printf("%d of %llu messages come back\n", ok, N);
    printf("m = 300 comes back as %llu\n",
           modpow(modpow(300, e, N), d, N));
    return 0;
}
```

```text output-of="rsa.c"
N = 253, phi = 220, d = 17
encrypt 7: c = 112
decrypt 112: m = 7
253 of 253 messages come back
m = 300 comes back as 47
```

</details>

### Why RSA works and what protects it {#why-rsa-works}

Since $ed \bmod \varphi = 1$, $ed = 1 + k\varphi$ for a whole number $k$ (here $221 = 1 + 220$). With Euler's theorem:

$$
\begin{aligned}
m^{ed} &= m \cdot \left(m^{\varphi}\right)^{k}\\
&\equiv m \cdot 1^{k} = m \pmod N .
\end{aligned}
$$

The program confirms that all 253 messages from 0 to 252 come back.

Eve has $e = 13$ and $N = 253$. For $d$ she needs $\varphi$, hence $p$ and $q$. Trial division finds them at once: 2, 3, 5 and 7 fail, 11 divides, and $253 / 11 = 23$. A real 2048-bit $N$ has about 617 decimal digits, and no known method on ordinary computers factors it in useful time. RSA's security rests on that.

The message must be below $N$: sending $m = 300$ with $N = 253$ delivers $300 \bmod 253 = 47$. Long data therefore goes by **hybrid encryption**: RSA, or the key agreement below, carries a short random AES key, and AES encrypts the data.

> [!DEEPER] Going deeper: the proof's gap, padding, and quantum computers
>
> - Euler's theorem needs $\gcd(m, N) = 1$, yet $m = 11$ also comes back. Modulo $p$, either $p$ divides $m$ (both sides 0) or Fermat gives $m^{ed} \equiv m$, since $p - 1$ divides $ed - 1$; likewise modulo $q$, and by the Chinese remainder theorem the result holds modulo $N$.
> - With $\lambda = \operatorname{lcm}(10, 22) = 110$, the inverse of 13 is again 17.
> - Textbook RSA is deterministic: Eve can encrypt guesses ("yes", "no") with the public key and compare. Real RSA adds random padding (OAEP), and $e = 65537$ is the usual exponent.
> - Shor's algorithm on a large quantum computer would factor $N$ and solve discrete logarithms. NIST's 2024 replacements are ML-KEM for key exchange and ML-DSA for signatures.

## Diffie-Hellman key agreement {#diffie-hellman}

Public-key operations are slow, so it is better to agree on a symmetric key in public and then use AES. **Diffie-Hellman** does this.

1. A prime $p$ and a base $g$ are public.
2. Alice picks a secret $a$ and sends $A = g^a \bmod p$; Bob picks $b$ and sends $B = g^b \bmod p$.
3. Alice computes $B^a \bmod p$ and Bob computes $A^b \bmod p$.

Both get $g^{ab} \bmod p$, the shared key, while $a$ and $b$ never cross the wire. Eve sees $p$, $g$, $A$ and $B$. Her obvious route is to find an $x$ with $g^x \bmod p = A$, the **discrete logarithm problem**, which has no known fast method for large $p$. Computing $g^{ab}$ directly from $A$ and $B$ (the Diffie-Hellman problem) is believed to be just as hard.

With $p = 29$ and $g = 2$, Alice picks $a = 9$: $2^9 = 512 = 17 \times 29 + 19$, so $A = 19$. Bob picks $b = 13$: $2^{13} = 8192 = 282 \times 29 + 14$, so $B = 14$. Alice computes $14^9 \bmod 29 = 3$ and Bob $19^{13} \bmod 29 = 3$.

![Alice picks the secret a = 9 and sends A = 2 to the 9 mod 29 = 19. Bob picks the secret b = 13 and sends B = 2 to the 13 mod 29 = 14. Eve on the wire sees 29, 2, 19 and 14. Alice computes 14 to the 9 mod 29 = 3 and Bob computes 19 to the 13 mod 29 = 3, so both hold the key 3.](figures/dh-exchange.svg)

*Figure 2. Diffie-Hellman with p = 29 and g = 2. Only public values cross the wire.*

**Problem.** Compute Alice's $14^9 \bmod 29$ and Bob's $19^{13} \bmod 29$ by square-and-multiply, then check against $2^{ab}$.

> [!SOLUTION] Show solution
>
> 1. **Alice**, $9 = 8 + 1$, using $29 \times 6 = 174$, $29 \times 16 = 464$, $29 \times 13 = 377$:
>
>    $$
>    \begin{aligned}
>    14^2 &= 196 \to 22,\\
>    14^4 &= 22^2 = 484 \to 20,\\
>    14^8 &= 20^2 = 400 \to 23,\\
>    23 \times 14 &= 322 \to 322 - 319 = 3.
>    \end{aligned}
>    $$
>
> 2. **Bob**, $13 = 8 + 4 + 1$, using $29 \times 12 = 348$:
>
>    $$
>    \begin{aligned}
>    19^2 &= 361 \to 13,\\
>    19^4 &= 169 \to 169 - 145 = 24,\\
>    19^8 &= 576 \to 576 - 551 = 25,\\
>    25 \times 24 &= 600 \to 600 - 580 = 20,\\
>    20 \times 19 &= 380 \to 380 - 377 = 3.
>    \end{aligned}
>    $$
>
> 3. **Check.** $ab = 117$. Since 29 is prime, $2^{28} \bmod 29 = 1$, so multiples of 28 drop out of the exponent: $117 - 4 \times 28 = 5$, and $2^5 = 32 \to 3$.

Eve, holding 29, 2 and 19, can try $x = 1, 2, 3, \dots$: the powers run 2, 4, 8, 16, $32 \to 3$, 6, 12, 24 and, at $x = 9$, 19. She computes $14^9 \bmod 29 = 3$ as well; the toy key falls in 9 tries. With a 2048-bit $p$, or on elliptic curves, trying every $x$ is as hopeless as brute-forcing AES.

<details><summary>Full program: Diffie-Hellman and Eve's search</summary>

```c title="dh.c"
#include <stdio.h>

typedef unsigned long long u64;

u64 modpow(u64 base, u64 exp, u64 n)
{
    u64 result = 1, sq = base % n;
    for (; exp > 0; exp >>= 1) {
        if (exp & 1)
            result = result * sq % n;
        sq = sq * sq % n;
    }
    return result;
}

int main(void)
{
    u64 p = 29, g = 2;          /* public */
    u64 a = 9, b = 13;          /* Alice's and Bob's secrets */
    u64 A = modpow(g, a, p), B = modpow(g, b, p);
    printf("on the wire: A = %llu, B = %llu\n", A, B);
    printf("Alice: B^a = %llu\n", modpow(B, a, p));
    printf("Bob:   A^b = %llu\n", modpow(A, b, p));

    for (u64 x = 1; x < p; x++) /* Eve tries every exponent */
        if (modpow(g, x, p) == A) {
            printf("Eve: 2^%llu = %llu, key B^%llu = %llu\n",
                   x, A, x, modpow(B, x, p));
            break;
        }
    return 0;
}
```

```text output-of="dh.c"
on the wire: A = 19, B = 14
Alice: B^a = 3
Bob:   A^b = 3
Eve: 2^9 = 19, key B^9 = 3
```

</details>

The real weakness lies elsewhere: Alice cannot tell that 14 came from Bob. An attacker in the middle can run one exchange with Alice and another with Bob and relay everything. Signatures and public-key certificates close that hole.

> [!DEEPER] Going deeper: choosing p and g
>
> The powers of 2 modulo 29 run through all of 1 to 28 before repeating, so 2 is a **generator**; a poor $g$ would confine $A$ and $B$ to a small set. Real systems use published groups, such as a safe prime $p = 2q + 1$ with $q$ prime, or the elliptic curve X25519, whose 256-bit keys match RSA at about 3072 bits.

<Quiz id="q4" />

## Hash functions {#hashes}

A **hash function** $H$ maps a message of any length to a fixed-size **digest**. It has no key; anyone can compute it. A cryptographic hash needs four properties.

- **Preimage resistance:** given $h$, finding any $m$ with $H(m) = h$ is infeasible, so $H$ is one-way.
- **Second-preimage resistance:** given $m$, finding another message with the same digest is infeasible.
- **Collision resistance:** finding any two messages with one digest is infeasible, even if the attacker picks both.
- **Avalanche:** flipping one input bit changes about half the digest bits.

MD5 (128 bits) and SHA-1 (160 bits) are broken, since collisions have been found for both; SHA-256 is the common choice today. Hashes check downloads, store passwords ([the next chapter](/authentication-and-security-defenses#storing-passwords)) and are what signatures sign.

**Problem.** A toy hash maps a = 1, …, z = 26 and returns the letter sum modulo 26. Hash "rat", "tar" and "sat". Which properties fail?

> [!SOLUTION] Show solution
>
> 1. "rat": $18 + 1 + 20 = 39 \to 13$. "tar" has the same letters, so it also gives 13, a free collision.
> 2. "sat" replaces r (18) by s (19): the sum is 40 and the hash 14, a change of only 1.
> 3. Every anagram collides, so collision and second-preimage resistance fail, and there is no avalanche. Preimage resistance fails too: for any target $h$ from 1 to 25 the letter with number $h$ is a preimage, and z gives 0.

With only 26 outputs, 27 words must contain a collision, but it comes much sooner. Seven random words all hash differently with probability

$$
\begin{aligned}
&\tfrac{26}{26} \times \tfrac{25}{26} \times \cdots \times \tfrac{20}{26}\\
&\quad\approx 0.41,
\end{aligned}
$$

so a collision has a 59% chance. This is the **birthday bound**: $k$ messages form about $k^2/2$ pairs, so an $n$-bit digest collides after roughly $2^{n/2}$ tries. MD5 thus offers at most $2^{64}$, SHA-256 about $2^{128}$.

The program below hashes `PAY 100` and `PAY 900`; the characters 1 and 9 differ in one bit.

```python title="avalanche.py"
import hashlib

def sha(msg):
    return hashlib.sha256(msg).hexdigest()

a, b = b"PAY 100", b"PAY 900"
print("SHA-256 of", a.decode(), sha(a)[:16], "...")
print("SHA-256 of", b.decode(), sha(b)[:16], "...")
diff = int(sha(a), 16) ^ int(sha(b), 16)
print("digest bits that differ:", bin(diff).count("1"), "of 256")
```

```text output-of="avalanche.py"
SHA-256 of PAY 100 8cf33bf8ec57b0d8 ...
SHA-256 of PAY 900 9a5bf9642dc88796 ...
digest bits that differ: 133 of 256
```

One input bit changed 133 of the 256 digest bits, close to half.

<Quiz id="q5" />

## Proving who sent a message: MACs and signatures {#authentication}

Silberschatz models authentication with keys $K$, messages $M$ and **authenticators** $A$. For each key $k$, $S_k$ makes an authenticator from a message, and $V_k(m, a)$ answers true or false. The sender sends $m$ with $a = S_k(m)$, and the receiver runs $V_k$. The requirement: only a holder of $k$ can produce an $a$ that $V_k$ accepts, so a valid $a$ proves who made the message. The two forms are the MAC and the digital signature.

### Why a hash alone does not authenticate {#hash-is-not-enough}

Alice sends her bank `PAY 100` with its hash. Mallory, on the network between them, changes it to `PAY 900`, computes the new hash himself and forwards the pair. The bank's check passes and it pays. The hash function is public, so the check value must depend on something Mallory lacks: a key.

### Message authentication codes {#mac}

A **message authentication code (MAC)** is a cryptographic checksum of the message and a secret key. In the textbook form,

$$
S_k(m) = f\bigl(k, H(m)\bigr),
$$

where $f$ combines key and hash into a **tag** without revealing $k$. Alice and the bank share $k$. The bank recomputes the tag of `PAY 100` with its own $k$ and compares. To make a valid tag for `PAY 900`, Mallory needs $k$, so the bank refuses his version.

The usual MAC is **HMAC**, built from a hash such as SHA-256; it is symmetric and fast. But both sides hold $k$, so in a dispute the bank could have made the tag itself: a MAC cannot prove to a judge that Alice sent the message.

<details><summary>Full program: HMAC tags for the two payments</summary>

```python title="hmac_tags.py"
import hashlib
import hmac

key = b"bank and Alice"
for msg in (b"PAY 100", b"PAY 900"):
    tag = hmac.new(key, msg, hashlib.sha256).hexdigest()
    print("HMAC of", msg.decode(), tag[:16], "...")
```

```text output-of="hmac_tags.py"
HMAC of PAY 100 d243cad3691db34a ...
HMAC of PAY 900 2ad7fbfa0bee854d ...
```

</details>

> [!DEEPER] Going deeper: why HMAC is not simply H(k ‖ m)
>
> SHA-256 processes its input block by block and outputs its final internal state, so from $H(k \,\|\, m)$ an attacker can compute $H(k \,\|\, m \,\|\, \text{pad} \,\|\, x)$ for any $x$ without $k$. HMAC, $H\bigl((k \oplus \text{opad}) \,\|\, H((k \oplus \text{ipad}) \,\|\, m)\bigr)$, blocks this **length-extension attack**. Tags should also be compared in constant time, or the time to reject reveals how many leading bytes were right.

### Digital signatures with RSA {#signatures}

A **digital signature** uses a key pair: Alice keeps the private signing key, and everyone gets the public verification key. With RSA:

$$
\begin{aligned}
\text{sign:}\quad s &= H(m)^d \bmod n,\\
\text{verify:}\quad s^e \bmod n &\overset{?}{=} H(m).
\end{aligned}
$$

The rule is to sign the hash with $d$ and check with $e$. Anyone can verify, but only the holder of $d$ can sign, so Alice cannot later deny signing: **nonrepudiation**. The price is speed, since RSA is far slower than a MAC.

**Problem.** Alice picks $p = 11$, $q = 17$, $e = 7$. Find $n$, $\varphi(n)$ and $d$.

> [!SOLUTION] Show solution
>
> 1. $n = 187$ and $\varphi(n) = 10 \times 16 = 160$.
> 2. $d = 23$, since $7 \times 23 = 161 = 160 + 1$. The verification key $(7, 187)$ is public; $d = 23$ stays with Alice.
> 3. Trap: the inverse of 7 modulo 187 is 107 ($7 \times 107 = 749 = 4 \times 187 + 1$), and it is useless.

**Problem.** Her message hashes to 42. Compute the signature $42^{23} \bmod 187$ and verify it as the bank does.

> [!SOLUTION] Show solution
>
> 1. Square ($187 \times 9 = 1683$, $187 \times 35 = 6545$, $187 \times 25 = 4675$):
>
>    $$
>    \begin{aligned}
>    42^2 &= 1764 \to 81,\\
>    42^4 &= 6561 \to 16,\\
>    42^8 &= 256 \to 69,\\
>    42^{16} &= 4761 \to 86.
>    \end{aligned}
>    $$
>
> 2. $23 = 16 + 4 + 2 + 1$; multiply those rows, reducing each time ($187 \times 18 = 3366$, $187 \times 3 = 561$, $187 \times 6 = 1122$):
>
>    $$
>    \begin{aligned}
>    42 \times 81 &= 3402 \to 36,\\
>    36 \times 16 &= 576 \to 15,\\
>    15 \times 86 &= 1290 \to 168.
>    \end{aligned}
>    $$
>
>    The signature is $s = 168$.
> 3. **Verify** with $7 = 4 + 2 + 1$: $168^2 = 28224 \to 174$, $174^2 = 30276 \to 169$, then
>
>    $$
>    \begin{aligned}
>    168 \times 174 &= 29232 \to 60,\\
>    60 \times 169 &= 10140 \to 42.
>    \end{aligned}
>    $$
>
>    The result equals the hash 42, so the signature is valid.
> 4. If Mallory alters the message so its hash is 43, $168^7 \bmod 187$ is still 42, and the bank refuses. A repair needs $43^{23} \bmod 187$, hence $d$, and with a real $n$ that means factoring $n$.

The signing code differs from RSA encryption only in which key goes first.

```c id="sign-core"
    u64 n = 187, e = 7, d = 23;     /* Alice: p = 11, q = 17 */
    u64 h = 42;                     /* hash of her message */

    u64 s = modpow(h, d, n);        /* sign with private d */
    u64 v = modpow(s, e, n);        /* anyone verifies with e */
```

<details><summary>Full program</summary>

```c title="sign.c"
#include <stdio.h>

typedef unsigned long long u64;

u64 modpow(u64 base, u64 exp, u64 n)
{
    u64 result = 1, sq = base % n;
    for (; exp > 0; exp >>= 1) {
        if (exp & 1)
            result = result * sq % n;
        sq = sq * sq % n;
    }
    return result;
}

int main(void)
{
    u64 n = 187, e = 7, d = 23;     /* Alice: p = 11, q = 17 */
    u64 h = 42;                     /* hash of her message */

    u64 s = modpow(h, d, n);        /* sign with private d */
    u64 v = modpow(s, e, n);        /* anyone verifies with e */
    printf("sign %llu: s = %llu\n", h, s);
    printf("verify: s^e = %llu, %s\n", v, v == h ? "valid" : "invalid");
    printf("hash 43 instead: %s\n", v == 43 ? "valid" : "invalid");

    /* raw RSA without a hash: Mallory multiplies two signatures */
    u64 s2 = modpow(2, d, n), s21 = modpow(21, d, n);
    u64 forged = s2 * s21 % n;
    printf("sig(2) = %llu, sig(21) = %llu\n", s2, s21);
    printf("forged = %llu, forged^e = %llu\n",
           forged, modpow(forged, e, n));
    return 0;
}
```

```text output-of="sign.c"
sign 42: s = 168
verify: s^e = 42, valid
hash 43 instead: invalid
sig(2) = 162, sig(21) = 98
forged = 168, forged^e = 42
```

</details>

> [!DEEPER] Going deeper: signing is not encrypting with the private key
>
> "A signature is the hash encrypted with the private key" is a common interview answer. For textbook RSA the arithmetic coincides, but the goals differ: encryption hides a message, while a signature lets everyone check its origin. Real RSA signatures use their own padding (PKCS#1 v1.5 signature padding or PSS), different from the encryption padding, and ECDSA and Ed25519 sign with no encryption operation at all.

### Why we sign the hash {#hash-then-sign}

1. **Size.** RSA signs only numbers below $n$; a 1 MB message signed in pieces could have pieces dropped or reordered.
2. **Speed.** Hashing is fast, and one RSA operation follows.
3. **Binding.** Changing one bit of the message changes the hash, so the old signature fails.
4. **Forgery.** In raw RSA the signature of a product is the product of the signatures.

Suppose Alice signs plain numbers with $d = 23$, $n = 187$. Mallory has seen her signature of 2, which is 162, and of 21, which is 98. She never signed 42, but $42 = 2 \times 21$, so Mallory computes $162 \times 98 = 15876$ and $15876 - 84 \times 187 = 168$. The bank finds $168^7 \bmod 187 = 42$ and accepts, because $2^d \times 21^d = 42^d$. With hashing, 168 is valid only for a message whose hash is 42, which nobody can find. The trap is to believe that a forgery always needs $d$.

<Quiz id="q6" />

### MACs and signatures side by side {#mac-vs-signature}

| | MAC | Signature |
|:--|:--|:--|
| Key | shared $k$ | private $d$, public $(e, n)$ |
| Who can create | every holder of $k$ | only the holder of $d$ |
| Who can check | holders of $k$ | anyone |
| Speed | fast | slow |
| Nonrepudiation | no | yes |

Why authenticate separately when the message could be encrypted? An authenticator is short and cheap, works when the message need not be secret, and, as a signature, gives nonrepudiation.

> [!REALRUN] On a real machine
> On a 13th-generation Intel Core i9 desktop, OpenSSL's benchmark gave, for 16 KiB blocks in thousands of bytes per second, and for RSA-2048:
>
> ```text
> AES-128-GCM   10189234.18k
> sha256         2791522.30k
> hmac(sha256)   2781151.23k
>                                keygen     signs    verify keygens/s    sign/s  verify/s
>                     rsa2048 0.024578s 0.000329s 0.000010s      40.7    3042.0   97878.0
> ```
>
> AES ran at about 10.2 GB/s, so a 16 KiB block took 1.6 µs; one RSA signature took 329 µs, about 200 times longer. Verifying took 10 µs, because the public exponent 65537 is small. A second run agreed within a few percent.

## Binding a key to a name: public-key certificates {#certificates}

Public keys help only if Alice gets the right one. Bob sends his key $k_B$; Mallory intercepts it and sends Alice his own $k_M$ under Bob's name. Alice encrypts with $k_M$; Mallory decrypts, reads or changes the message, re-encrypts it with $k_B$ and forwards it, and Bob notices nothing. No cipher was broken; the binding between key and name failed, because Alice never checked whose key she had.

A **public-key certificate** binds a key to a name. For a bank's server it holds the **subject** and **subject alternative names** (`bank.example`), the bank's public key, the **validity** dates and the **issuer**, a certificate authority (CA). Below the body sits the CA's signature over the body's hash, the hash-then-sign of the previous section. The CA's public key is already in the browser's or operating system's **trust store**, so the browser checks the signature itself. The common format, X.509, fixes which fields a public-key certificate holds and in what order.

### Checking a server certificate chain {#certificate-chain}

Most server certificates are signed by an **intermediate CA**, whose X.509 certificate is signed by a **root CA** in the trust store. The server sends its own server certificate and the intermediate's, and the browser checks:

1. The bank's server certificate names Inter CA as issuer, and Inter CA's public key, taken from the intermediate's record, verifies the bank's signature.
2. Root CA signed Inter CA's record; the browser takes the root key from its own trust store, never from the server, and verifies that signature.
3. The root certificate is self-signed and proves nothing alone; it is trusted only because it came installed with the browser or operating system.
4. The requested name must appear in the server certificate's subject alternative names, each certificate in the chain must be within its validity dates, and every issuer except the server must be marked as a CA. Any failure rejects the chain.

![Three X.509 certificates stacked. At the bottom, bank.example's server certificate, issued by Inter CA. In the middle, the intermediate certificate authority's record, issued by Root CA; the server sends both. At the top, Root CA's self-signed certificate, which comes from the trust store installed with the browser or operating system. The browser checks the bank's signature with Inter CA's public key and Inter CA's signature with the root key from the trust store, then checks the name and the dates.](figures/cert-chain.svg)

*Figure 3. A server certificate chain. Each arrow is one signature check, ending at a root key the browser already holds.*

**Problem.** The CA uses the toy key $(7, 187)$. The body of the bank's server certificate hashes to 42 and carries the CA signature 168. Mallory puts his key into the body, which now hashes to 77, and keeps the signature. What does the browser do? What if he shows his own genuine server certificate instead?

> [!SOLUTION] Show solution
>
> 1. The browser hashes the received body: 77. It checks the signature with the trusted CA key: $168^7 \bmod 187 = 42$.
> 2. 42 differs from 77, so the body was changed, and the browser refuses. A new signature needs the CA's private key.
> 3. Mallory's own server certificate verifies, but its subject is `mallory.example`, not the requested name, so it is refused too.
> 4. The trap: a server certificate is public, and anyone can copy the bank's. The server must also prove it holds the private key, which TLS does.

> [!DEEPER] Going deeper: revocation and public logs
>
> A leaked key or a fooled certificate authority calls for **revocation** before expiry, through published lists (CRLs) or online queries (OCSP); since browsers often skip slow checks, short validity periods have become the main defence. **Certificate Transparency** requires every publicly trusted server certificate to appear in public append-only logs, so a bank can spot a certificate issued in its name that it never requested.

## Where cryptography sits in the network stack {#layers}

An **application**, such as a browser, has data for a program on another machine. The **transport layer** prepends a TCP header whose [port numbers](/interprocess-communication#sockets) name the program at each end (443 for secure web traffic); TCP numbers the bytes and resends lost ones, giving the two programs a connection. The **network layer** prepends an IP header with the source and destination machine addresses, forming an **IP packet** that routers forward hop by hop. The **link layer** adds a header for one hop, such as Ethernet or Wi-Fi. The receiver strips the headers in reverse, and every machine on the path can read everything unless some layer encrypts it.

- **Application layer:** secure email with S/MIME (secure multipurpose internet mail extensions) or PGP (pretty good privacy); the program signs and encrypts the message itself.
- **Transport layer:** **TLS**, transport layer security, protecting one connection between two programs.
- **Network layer:** **IPsec**, protecting every IP packet between two hosts.

The lower the layer, the more traffic one mechanism protects, but the less it knows about the user and the meaning of the data.

## TLS: protecting one connection {#tls}

The textbook TLS handshake (Figure 4) runs in five steps.

1. The client sends a random **nonce** $n_c$, a number used once, which defeats [replay](/viruses-worms-and-network-threats#replay-mitm).
2. The server sends its nonce $n_s$ and its server certificate.
3. The client verifies that server certificate with the CA key from its trust store and checks the name.
4. The client picks a random **premaster secret** $pms$ and sends it encrypted with the server's public key $k_s$ from the server certificate. Only the real server can decrypt it.
5. Both compute the **master secret** $ms = f(pms, n_c, n_s)$, with $f$ a fixed mixing function; $ms$ never crosses the network.

![Time runs downwards between a client on the left and a server on the right. The client sends its nonce n_c. The server replies with its nonce n_s and its server certificate. The client checks it and the name, then sends a premaster secret pms encrypted with the server's public key k_s. The server decrypts pms with its private key. Both sides compute the master secret ms = f(pms, n_c, n_s), derive four symmetric keys, and exchange records that carry a MAC and are encrypted.](figures/tls-handshake.svg)

*Figure 4. The textbook TLS handshake. Public-key cryptography runs once per connection.*

From $ms$ both derive four symmetric keys, an encryption key and a MAC key per direction. Each message gets a MAC, and message and MAC are encrypted together into a **TLS record**; the receiver decrypts and checks the MAC.

Only the real server can open $pms$, so a copied server certificate gains Mallory nothing. The fresh $n_s$ stops replay: a replayed TLS session meets a new $n_s$, a new $ms$ results, and the old records fail. RSA runs once per connection; the data uses fast symmetric keys. Only the server is authenticated; the user then logs in with a password inside the connection, as [the next chapter](/authentication-and-security-defenses#three-factors) describes.

<Quiz id="q7" />

### Forward secrecy {#forward-secrecy}

In the textbook handshake, $pms$ travels under the server's long-term RSA key. If someone records today's traffic and steals that key three years later, every recorded $pms$ opens, and so does every old TLS session.

TLS 1.3 dropped this key exchange. Every connection runs a fresh Diffie-Hellman exchange, $g^a$ from the client and $g^b$ from the server, and the server signs the handshake with the private key of its server certificate to prove who it is. Afterwards $a$ and $b$ are erased. The recording holds only $g^a$ and $g^b$, from which no known method computes $g^{ab}$ without solving a discrete logarithm, and the stolen key could only sign. This property is **forward secrecy**.

> [!DEEPER] Going deeper: MAC-then-encrypt
>
> The textbook record, like TLS 1.2 with CBC, computes the MAC and then encrypts. The receiver must decrypt and strip padding before checking the MAC, so the way it rejects bad padding can leak plaintext: through small timing differences in Lucky Thirteen (2013, against TLS up to 1.2), and in POODLE (2014) because SSL 3.0, the predecessor of TLS, does not check its padding bytes at all. Computing the MAC over the ciphertext avoids this. TLS 1.3 allows only authenticated encryption (AES-GCM, ChaCha20-Poly1305) and completes its handshake in one round trip.

<Quiz id="q8" />

## IPsec and VPNs {#ipsec}

IPsec adds authenticators to IP packets and can encrypt their contents. Its symmetric keys are agreed by **IKE**, the Internet Key Exchange, which uses public-key cryptography.

Take an original packet from a host in an office to a host in a branch: IP header, TCP header, data. In **tunnel mode** the whole packet, IP header included, is encrypted. An **ESP header** (Encapsulating Security Payload) goes in front; it names the keys and carries a sequence number that stops replay. Authentication data, a MAC over the ESP header and the encrypted part, goes behind. A new IP header from gateway gw1 to gateway gw2 goes in front of everything, where a **gateway** connects a site's network to the internet.

![Top: the original packet, an IP header, then TCP and data. Bottom: the tunnel-mode packet. The whole original packet is encrypted, an ESP header is placed in front of it and ESP authentication data after it, and a new IP header from gateway gw1 to gateway gw2 goes in front of everything. The MAC covers the ESP header and the encrypted part.](figures/esp-tunnel.svg)

*Figure 5. An ESP packet in tunnel mode. The internet can read only the gateway-to-gateway header.*

This is a **virtual private network (VPN)**: on the internet only gw1 and gw2 appear, and the inside machines use private addresses that the internet does not route. **AH** (Authentication Header) authenticates without encrypting. In **transport mode**, between two hosts, the original IP header stays and only the payload is protected. Working at the network layer, IPsec protects every application unchanged.

## Cryptography inside the operating system {#inside-the-os}

- **Random numbers.** Keys, IVs, nonces and Diffie-Hellman secrets must be unpredictable. The kernel mixes randomness from hardware events and the CPU's random-number instruction and serves it through the `getrandom` [system call](/system-calls#up-close) and `/dev/urandom`.
- **Disk encryption.** dm-crypt with LUKS on Linux, BitLocker and FileVault encrypt whole [volumes](/disk-management-swap-space-and-raid#formatting) with AES at the block layer; a passphrase or security chip releases the volume key at boot.
- **Signed software.** Package managers verify a signature over each package's hash against trusted keys. With Secure Boot, [firmware](/system-calls#boot) verifies the boot loader, the boot loader verifies the kernel, and the kernel can refuse unsigned modules.
- **The network stack.** IPsec, and on Linux even TLS record encryption, can run inside the kernel.

Who may do what on one machine is a question of authentication and [protection](/protection-and-the-access-matrix#domains). [The next chapter](/authentication-and-security-defenses) starts with passwords, salts and second factors.

## Sources {#sources}

- Silberschatz, Galvin and Gagne, Operating System Concepts, security chapter: the encryption and authentication models, the textbook TLS handshake, the layer trade-off and IPsec.
- Diffie and Hellman, "New Directions in Cryptography", 1976; Rivest, Shamir and Adleman, Communications of the ACM, 1978.
- NIST FIPS 197 (AES), 180-4 (SHA-2), 198-1 (HMAC), 203 and 204 (2024); SP 800-131A; RFC 8446 (TLS 1.3), RFC 4303 (ESP), RFC 5280 (X.509).
