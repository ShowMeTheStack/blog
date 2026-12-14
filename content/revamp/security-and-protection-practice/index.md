---
title: "Security Practice: Cryptography, Authentication and Threat Questions"
slug: "security-and-protection-practice"
date: "2026-12-13"
updated: "2026-12-13"
description: "Graded practice for the security chapters: numericals on RSA, Diffie-Hellman, stream ciphers and hashes, passwords, one-time codes, biometrics and detection rates, and questions on program and network attacks."
tags: [operating-systems, security, cryptography, authentication, buffer-overflow, firewalls, practice-problems]
series: "Operating Systems"
series_order: 55
teaches: [crypto-questions, auth-questions, threat-questions]
mentions: [security-goals, stack-smashing-defenses, viruses-worms, network-threats, symmetric-encryption, public-key, hashes-macs, digital-signatures, certificates-pki, password-hashing-salting, mfa, firewalls, auditing, buffer-overflow, stack-canary, syn-flood]
prerequisites: [the-security-problem-and-program-threats, viruses-worms-and-network-threats, cryptography-for-operating-systems, authentication-and-security-defenses]
merged_from: []
---

Security questions in exams and interviews test whether you notice the weak link: the exponent checked against the wrong number, the salt shared by fifty users, the canary checked only at return, the firewall rule that no packet reaches. This chapter collects such questions by topic: cryptography first, then passwords and authentication, then program and network threats. Rates and sizes are assumptions stated in each problem; each solution works the problem step by step and then names the trap.

**Prerequisites:** [The security problem](/the-security-problem-and-program-threats), [Viruses, worms and network threats](/viruses-worms-and-network-threats), [Cryptography for operating systems](/cryptography-for-operating-systems) and [User authentication and security defenses](/authentication-and-security-defenses).

## Cryptography numericals {#crypto}

Every problem in this section uses the conventions of [the cryptography chapter](/cryptography-for-operating-systems#rsa-keys).

- **RSA.** A key is built from primes $p$ and $q$, with $n = pq$ and $\varphi = (p-1)(q-1)$. The public exponent $e$ and the private exponent $d$ satisfy $ed \bmod \varphi = 1$. Encryption is $c = m^e \bmod n$ and decryption is $m = c^d \bmod n$.
- **Signatures.** Alice signs the hash of a message, $s = H(m)^d \bmod n$, and anyone verifies with her public key by checking $s^e \bmod n = H(m)$.
- **Diffie-Hellman.** The prime $p$ and the generator $g$ are public. Alice picks a secret $a$ and sends $A = g^a \bmod p$, Bob picks $b$ and sends $B = g^b \bmod p$, and both compute the key $g^{ab} \bmod p$.

**Problem 1.** Bob builds a small RSA key from $p = 13$ and $q = 19$ and considers $e = 9$, $11$ and $15$. Which are allowed, and what is $d$ for each? His friend finds $\gcd(e, n) = 1$ for all three and calls them all fine. Is he right?

> [!SOLUTION] Show solution
>
> 1. Compute the modulus and $\varphi$:
>
>    $$
>    \begin{aligned}
>    n &= 13 \times 19 = 247,\\
>    \varphi &= 12 \times 18 = 216 = 2^3 \cdot 3^3.
>    \end{aligned}
>    $$
>
> 2. An allowed $e$ shares no factor with $\varphi$, so it must be odd and not a multiple of 3. Since $9 = 3^2$, $\gcd(9, 216) = 9$, and since $15 = 3 \cdot 5$, $\gcd(15, 216) = 3$; both are rejected. The prime 11 is neither 2 nor 3, so $\gcd(11, 216) = 1$ and only $e = 11$ is allowed.
> 3. For $d$, the product $11d$ must be one more than a multiple of 216. For $k = 1, 2, 3$ the candidates $216k + 1$ are 217, 433 and 649, and only $649 = 11 \times 59$ is divisible by 11. So $d = 59$, the public key is $(11, 247)$ and the private key is $(59, 247)$.
> 4. No $d$ exists for $e = 9$: both $9d$ and 216 are multiples of 9, so $9d \bmod 216$ is always a multiple of 9 and never 1.
>
> The friend is wrong. His test uses $n$, and 247 has no factor 3, so 9 and 15 pass it. The condition is on $\varphi$.

**Problem 2.** Bob's public key is $(5, 221)$, and Eve captures a ciphertext $c = 108$ sent to Bob. Working only from the public key, find $p$, $q$, $\varphi$, $d$ and the message $m$, and check the result.

> [!SOLUTION] Show solution
>
> 1. Factor $n$. The primes 2, 3, 5, 7 and 11 do not divide 221, and 13 does: $221 = 13 \times 17$. Only primes up to $\sqrt{221} \approx 14.9$ need trying, because if both factors were larger their product would exceed 221.
> 2. Then $\varphi = 12 \times 16 = 192$. The product $5d$ must be $192k + 1$: for $k = 1$ it is 193, not a multiple of 5, and for $k = 2$ it is $385 = 5 \times 77$, so $d = 77$. Eve now holds exactly Bob's private key.
> 3. Compute $108^{77} \bmod 221$ by repeated squaring. Write $77 = 64 + 8 + 4 + 1$ and square row by row, reducing each time:
>
>    $$
>    \begin{aligned}
>    108^2 &= 11664 \to 172,\\
>    172^2 &= 29584 \to 191,\\
>    191^2 &= 36481 \to 16,\\
>    16^2 &= 256 \to 35,\\
>    35^2 &= 1225 \to 120,\\
>    120^2 &= 14400 \to 35.
>    \end{aligned}
>    $$
>
>    These are $108$ raised to 2, 4, 8, 16, 32 and 64.
> 4. Multiply the rows for 64, 8, 4 and 1: $35 \times 16 = 560 \to 118$, then $118 \times 191 = 22538 \to 217$, then $217 \times 108 = 23436 \to 10$. So $m = 10$, and indeed $10^5 \bmod 221 = 108$.
>
> The trap is to take $d$ as the inverse of 5 modulo 221, which is 177 and decrypts nothing. The private exponent comes from $\varphi$, and $\varphi$ comes only from the factors. For a 2048-bit $n$, factoring is the one step nobody can do; everything after it is easy.

Repeated squaring squares the base once per bit of the exponent and multiplies it in when the bit is 1. This program checks Problems 2, 4 and 6; all moduli are below $2^{16}$, so products fit in an `unsigned long`.

```c title="powmod.c"
#include <stdio.h>

/* b^e mod n by repeated squaring */
static unsigned long powmod(unsigned long b,
                            unsigned long e,
                            unsigned long n) {
    unsigned long r = 1;
    b %= n;
    while (e > 0) {
        if (e & 1)          /* this bit of e is 1 */
            r = r * b % n;
        b = b * b % n;      /* next row: square */
        e >>= 1;
    }
    return r;
}

int main(void) {
    unsigned long s[] = {130, 127, 67};
    printf("108^77 mod 221 = %lu\n", powmod(108, 77, 221));
    for (int i = 0; i < 3; i++)
        printf("%lu^5 mod 161 = %lu\n", s[i], powmod(s[i], 5, 161));
    printf("31^7, 31^11, 5^77 mod 47 = %lu %lu %lu\n",
           powmod(31, 7, 47), powmod(31, 11, 47), powmod(5, 77, 47));
    return 0;
}
```

```text output-of="powmod.c"
108^77 mod 221 = 10
130^5 mod 161 = 30
127^5 mod 161 = 64
67^5 mod 161 = 37
31^7, 31^11, 5^77 mod 47 = 15 35 39
```

**Problem 3.** A lab sends each patient's severity score, a whole number from 1 to 6, with textbook RSA (no padding) under the public key $(3, 145)$. Eve sees ciphertext 71 for patient X and 27 for patient Y; $n$ cannot be factored. Find both scores. What is broken, and what fixes it?

> [!SOLUTION] Show solution
>
> 1. The public key is public, so Eve encrypts every possible score herself. The cubes of 1 to 5 are 1, 8, 27, 64 and 125, all below 145, so the reduction changes nothing. For 6, $216 = 145 + 71$, so 6 encrypts to 71.
> 2. Matching gives X = 6 and Y = 3. Eve needed neither $d$ nor the factors of $n$, and for scores up to 5 she could even take an ordinary cube root.
> 3. Textbook RSA is deterministic: the same message always gives the same ciphertext. Real RSA encryption first adds random padding, for example OAEP (Optimal Asymmetric Encryption Padding), so Eve's trial encryptions match nothing.
>
> The trap is to believe that an unfactorable $n$ keeps the scores safe. When the message space is small, the public key itself is the attack.

**Problem 4.** Alice signs hashes, $s = H(m)^d \bmod n$, with public key $(5, 161)$. A bank computes each message's hash itself: A has hash 30 and signature 130, B hash 50 and signature 127, C hash 52 and signature 67. Which signatures are valid? One was made by Alice's assistant and one message was altered in transit: which is which?

> [!SOLUTION] Show solution
>
> 1. Verify by computing $s^5 \bmod 161$: square twice, then multiply by $s$.
> 2. For A: $130^2 = 16900 \to 156$, $156^2 = 24336 \to 25$, and $25 \times 130 = 3250 \to 30$. This equals the hash, so A is valid.
> 3. For B: $127^2 = 16129 \to 29$, $29^2 = 841 \to 36$, and $36 \times 127 = 4572 \to 64$, which differs from 50. Rejected.
> 4. For C: $67^2 = 4489 \to 142$, $142^2 = 20164 \to 39$, and $39 \times 67 = 2613 \to 37$, which differs from 52. Rejected.
> 5. B is the assistant's work: $50^5 \bmod 161 = 127$, so the assistant "signed" with the public exponent, which anyone can do. Since $161 = 7 \times 23$, Alice's $d$ is 53 and her real signature on hash 50 would be 36.
> 6. C carries a genuine signature, but of a message whose hash is 37. The message that arrived hashes to 52, so it was changed after signing.
>
> The trap is to accept B because the formula is right and the key is Alice's. It is the public half of her key. Signing needs $d$, and verifying needs only $e$, so the bank never needs $d$.

**Problem 5.** Alice and Bob run Diffie-Hellman with $p = 31$ and $g = 5$. Alice's secret is $a = 17$ and Bob's is $b = 22$. Find $A$, $B$ and the shared key. Eve knows neither secret: at most how many keys must she try?

> [!SOLUTION] Show solution
>
> 1. List the powers of 5 before touching large exponents: $5^1 = 5$, $5^2 = 25$, and $5^3 = 125 = 4 \times 31 + 1$, so $5^3 \bmod 31 = 1$. The list repeats 5, 25, 1. The **order** of $g$ is the smallest $k$ with $g^k \bmod p = 1$, here 3.
> 2. Since $17 = 5 \times 3 + 2$, $A = 5^{17} \bmod 31 = 5^2 \bmod 31 = 25$. Since $22 = 7 \times 3 + 1$, $B = 5$.
> 3. Alice computes $B^{17} = 5^{17} \to 25$. Bob computes $A^{22} = 5^{44}$, and $44 = 14 \times 3 + 2$, so he also gets 25.
> 4. Every key is a power of 5, so it is 1, 5 or 25. Eve needs at most 3 tries, however large the secrets.
>
> The fault is the generator. Modulo 31 the element 3 has order 30, so its powers take all 30 nonzero values; real systems use a large $p$ and a generator of large prime order. The trap is to count about 30 keys because $p$ is prime. The size that matters is the order of $g$.

**Problem 6.** With $p = 47$ and $g = 5$, Alice's secret is 7 and Bob's is 11. Mallory, on the wire with secret 3, keeps each value he intercepts and forwards $5^3 \bmod 47$ both ways instead. Which key does Alice end with, which does Bob, and which does Mallory know? What would the honest key have been?

> [!SOLUTION] Show solution
>
> 1. Reduce modulo 47 after every step. $5^4 = 625 \to 14$, so $A = 5^7 = 5^4 \cdot 5^2 \cdot 5$ gives $14 \times 25 \to 21$ and $21 \times 5 \to 11$. Then $5^8 = 14^2 = 196 \to 8$, so $B = 5^{11}$ gives $8 \times 25 \to 12$ and $12 \times 5 \to 13$. Mallory sends $5^3 = 125 \to 31$ to both.
> 2. Alice computes $31^7$: $31^2 = 961 \to 21$, $31^4 = 21^2 = 441 \to 18$, then $18 \times 21 = 378 \to 2$ and $2 \times 31 = 62 \to 15$. Mallory computes $11^3 = 1331 \to 15$, the same key.
> 3. Bob computes $31^{11}$: $31^8 = 18^2 = 324 \to 42$, then $42 \times 21 = 882 \to 36$ and $36 \times 31 = 1116 \to 35$. Mallory computes $13^3 = 2197 \to 35$.
> 4. There are two keys, 15 with Alice and 35 with Bob, and Mallory knows both. He decrypts with one, reads or alters, and re-encrypts with the other, and neither side sees an error. The honest key $5^{77} \bmod 47$ would have been 39.
>
> Plain Diffie-Hellman does not say who sent 31. The fix is authentication: Bob signs $B$ with the key in his public-key certificate, and Alice verifies it. The trap is to think that a hard discrete logarithm makes the exchange safe. Mallory solved no logarithm; he ran two honest exchanges. Diffie-Hellman defeats a listener and does nothing against a man in the middle.

<Quiz id="q1" />

**Problem 7.** A trading app encrypts 4-letter orders with a stream cipher, $c = m \oplus k$, under a 128-bit key, but a bug restarts the keystream for every order. Eve records $c_1$ = C9 79 3D A9 and $c_2$ = D2 73 3D A1 (hex). What can she tell before learning any order? Order 1 is later published as SELL (53 45 4C 4C in ASCII). What was order 2?

> [!SOLUTION] Show solution
>
> 1. XOR the two ciphertexts. The keystream cancels, because $k \oplus k = 0$:
>
>    $$
>    \begin{aligned}
>    c_1 \oplus c_2 &= (m_1 \oplus k) \oplus (m_2 \oplus k)\\
>    &= m_1 \oplus m_2.
>    \end{aligned}
>    $$
>
>    In bits, C9 = 1100 1001 and D2 = 1101 0010, so the first byte is 0001 1011 = 1B. The four bytes are 1B 0A 00 08.
> 2. The third byte is 00, so both orders have the same third letter. Eve learns this without any plaintext.
> 3. With SELL known, the keystream is $c_1 \oplus m_1$ = 9A 3C 71 E5, and $c_2$ XOR the keystream is 48 4F 4C 44, which is HOLD in ASCII. In one step, $m_2 = m_1 \oplus c_1 \oplus c_2$.
>
> The trap is to trust the 128-bit key. Eve never touched it: a reused keystream cancels whatever its length. Every message needs a fresh **nonce**, a number used once, so that each message gets its own keystream. With these four keystream bytes in hand, Eve can also read every other order hit by the bug.

The arithmetic of Problem 7 in C:

```c title="keystream.c"
#include <stdio.h>

int main(void) {
    unsigned char c1[] = {0xC9, 0x79, 0x3D, 0xA9};
    unsigned char c2[] = {0xD2, 0x73, 0x3D, 0xA1};
    const unsigned char m1[] = "SELL";
    char m2[5] = {0};

    printf("c1^c2:");
    for (int i = 0; i < 4; i++)
        printf(" %02X", c1[i] ^ c2[i]);
    printf("\nkey:  ");
    for (int i = 0; i < 4; i++)
        printf(" %02X", c1[i] ^ m1[i]);
    for (int i = 0; i < 4; i++)
        m2[i] = (char)(c2[i] ^ c1[i] ^ m1[i]);
    printf("\nm2:    %s\n", m2);
    return 0;
}
```

It prints `c1^c2: 1B 0A 00 08`, the keystream `9A 3C 71 E5` and `HOLD`.

**Problem 8.** A backup tool names each chunk by its hash cut to 40 bits and treats equal names as equal data. An attacker computes $10^6$ hashes per second. Around how many chunks make a name collision likely, and how long does finding one take? How long does it take to match one given name? How many hash bits are needed for collision work of $2^{128}$?

> [!SOLUTION] Show solution
>
> 1. A collision needs two chunks with the same name, so count pairs. With $k$ chunks there are $k(k-1)/2 \approx k^2/2$ pairs, and each pair matches with probability $1/N$, where $N = 2^{40} \approx 1.1 \times 10^{12}$. The chance of at least one match is about $1 - e^{-k^2/(2N)}$.
> 2. At $k = 2^{20}$ there are about $2^{39}$ pairs, half a match expected, and a chance of $1 - e^{-0.5} \approx 39\%$. The chance passes 50% when $k^2/(2N) = \ln 2 \approx 0.693$:
>
>    $$
>    k \approx 1.18\sqrt{N} \approx 1.23 \times 10^6 .
>    $$
>
>    At $10^6$ hashes per second, the attacker finds a colliding pair in about a second.
> 3. Matching a given name is different: each try succeeds with probability $2^{-40}$, so it takes about $2^{40}$ tries, $1.1 \times 10^6$ seconds or about 12.7 days. Any collision is $2^{40} / 2^{20} = 2^{20}$, about a million times, easier than a given one.
> 4. Collision work for an $n$-bit digest is about $2^{n/2}$, so $2^{128}$ needs $n = 256$, as in SHA-256. A generic 128-bit digest such as MD5's gives only $2^{64}$, and MD5 is far weaker than even that: cryptanalysis finds MD5 collisions in seconds, which is why it must not be used where collisions matter.
>
> The traps are answering $2^{40}$ in the first part, which is the answer to the second, and 128 bits in the last.

**Problem 9.** A company gives every pair of employees its own symmetric key, and its key store holds 2016 keys. How many employees are there? When 16 people join, how many new keys must be delivered secretly, and how many keys does each newcomer hold? What changes if everyone has a public-key pair instead?

> [!SOLUTION] Show solution
>
> 1. $n(n-1)/2 = 2016$ gives $n(n-1) = 4032$. Since $\sqrt{4032} \approx 63.5$, try $64 \times 63 = 4032$: there are 64 employees.
> 2. With 80 people there are $80 \times 79 / 2 = 3160$ keys, so $3160 - 2016 = 1144$ are new. Check by counting pairs: newcomer with old employee, $16 \times 64 = 1024$, plus newcomer with newcomer, $16 \times 15 / 2 = 120$, gives 1144.
> 3. Each newcomer holds 79 keys, and every old employee receives 16 new ones, all 1144 delivered secretly.
> 4. With public keys, only 16 new key pairs are made, 80 in all. Nothing secret travels, and the old employees change nothing.
>
> The trap is 120, which counts only the pairs among the newcomers.

<Quiz id="q2" />

## Passwords and authentication {#auth}

In brute-force problems the attacker searches a space of $S$ candidates, so the average time is $S/2$ divided by the guessing rate, and the [strength in bits](/authentication-and-security-defenses#entropy) is $\log_2 S$. A year is 365.25 days, about $3.16 \times 10^7$ seconds. Every rate below is an assumption of the problem.

**Problem 10.** A policy demands that an offline attacker, guessing against a leaked hash file with no lockout, needs at least a year on average. Assume $4 \times 10^{11}$ guesses per second. What minimum length is needed for random passwords over (a) lowercase letters and digits, 36 symbols, and (b) all 95 printable ASCII characters? (c) Next year the rig is 10 times faster: what does (a) need?

> [!SOLUTION] Show solution
>
> 1. Work backwards. The space must satisfy $S/2 \ge 4 \times 10^{11} \times 3.16 \times 10^7$, so
>
>    $$
>    \begin{aligned}
>    S &\ge 2.52 \times 10^{19},\\
>    \log_2 S &\ge 64.45 \text{ bits}.
>    \end{aligned}
>    $$
>
> 2. (a) One of 36 symbols carries $\log_2 36 = 5.17$ bits, and $64.45 / 5.17 = 12.47$. Lengths are whole numbers, so check both neighbours: 12 characters give $36^{12}/2$ divided by the rate, only 68.6 days, and fail; 13 characters give 6.76 years and pass. The answer is 13.
> 3. (b) One of 95 symbols carries 6.57 bits, and $64.45 / 6.57 = 9.81$, so 10 characters.
> 4. (c) Ten times the rate needs ten times the space, $2.52 \times 10^{20}$ or 67.77 bits, and $67.77 / 5.17 = 13.11$, so 14 characters. The 13-character margin of 6.76 times is eaten by the faster rig: 13 characters now fall in 0.68 years, while 14 last about 24 years.
>
> The traps are rounding 12.47 down to 12 (a minimum length always rounds up) and forgetting the factor of one half.

**Problem 11.** A site requires 8 characters with an uppercase letter, a lowercase letter and a digit, and every user writes a capital, six lowercase letters and a digit, as in Monsoon7. The attacker knows the pattern and makes $10^9$ guesses per second. The site claims $8 \log_2 62 = 47.6$ bits. What are the real entropy and average cracking time? Compare 4 words drawn at random from a list of 2048.

> [!SOLUTION] Show solution
>
> 1. The site's claim: $62^8 = 2.18 \times 10^{14}$, half of it at $10^9$ per second is 30.3 hours.
> 2. Count position by position: 26 capitals, then 26 choices for each of the six lowercase positions, then 10 digits.
>
>    $$
>    \begin{aligned}
>    S &= 26 \cdot 26^6 \cdot 10\\
>    &\approx 8.03 \times 10^{10},\\
>    \log_2 S &= 7 \times 4.70 + 3.32\\
>    &= 36.2 \text{ bits}.
>    \end{aligned}
>    $$
>
> 3. The average time is $4.02 \times 10^{10} / 10^9 = 40.2$ seconds, against the claimed 30 hours.
> 4. Since $2048 = 2^{11}$, each random word gives 11 bits and four give 44. Then $2^{44} \approx 1.76 \times 10^{13}$ and the average is 8796 seconds, about 2.4 hours. The difference is $44 - 36.2 = 7.8$ bits, a factor of about 219 from the unrounded bit counts.
>
> The trap is to use 62 symbols per position because the password contains all three classes. The pattern fixes which class sits where, so each position has 26 or 10 choices.

**Problem 12.** An attacker builds a full lookup table, sorted by hash, of every password of 1 to 7 characters over 62 symbols, at 16 bytes per entry and $2.5 \times 10^{10}$ hashes per second. (a) How many entries and bytes, and how long to build? (b) What does the table cost once a 12-bit salt is added? (c) A leaked file has 200,000 users with 12-bit salts, and a dictionary has $5 \times 10^7$ words. How many hashes does running it against every user take? Compare no salt and a long random salt per user.

> [!SOLUTION] Show solution
>
> 1. (a) Summing $62^L$ for $L = 1$ to 7 gives $3.58 \times 10^{12}$ entries, 98.4% of them of length 7. At 16 bytes that is $5.73 \times 10^{13}$ bytes, 57.3 TB. Building takes $3.58 \times 10^{12} / (2.5 \times 10^{10}) = 143$ seconds.
> 2. (b) A different salt gives a different hash, so each of the $2^{12} = 4096$ salts needs its own table: $4096 \times 57.3$ TB is about 235 PB. Storage alone kills the attack.
> 3. (c) With only 4096 salts, an average of $200000 / 4096 = 48.8$ users share each salt. Without salt, each word is hashed once and compared with all 200,000 stored hashes: $5 \times 10^7$ hashes, 0.002 seconds.
> 4. With 12-bit salts, each word is hashed once per salt, and the result checks all of that salt's users at once: $4096 \times 5 \times 10^7 = 2.05 \times 10^{11}$ hashes, 8.2 seconds.
> 5. With a long random salt per user, every group has one member: $2 \times 10^5 \times 5 \times 10^7 = 10^{13}$ hashes, 400 seconds. Rainbow tables compress lookup tables by trading lookup time for space, and salt defeats them the same way.
>
> The trap is to say that salt multiplies the work by the number of users. It multiplies by the number of distinct salts. A salt must be long and random so that no two users share one.

**Problem 13.** A server may spend 0.25 seconds of one core per login; a core computes $4 \times 10^6$ hashes per second, and the salted hash is iterated $k$ times. The attacker's rig computes $8 \times 10^{10}$ hashes per second. Find the largest $k$, the attacker's guesses per second, and his average time against a password in a list of $2 \times 10^9$. How many cores does hashing use at 120 logins per second, and what changes with $4k$?

> [!SOLUTION] Show solution
>
> 1. In 0.25 seconds a core computes $4 \times 10^6 \times 0.25 = 10^6$ hashes, so $k = 10^6$.
> 2. Each guess also costs $k$ hashes: $8 \times 10^{10} / 10^6 = 80000$ guesses per second. The rig equals $8 \times 10^{10} / (4 \times 10^6) = 20000$ server cores, each checking 4 logins per second.
> 3. On average half the list is tried: $10^9 / 80000 = 12500$ seconds, about 3.5 hours.
> 4. At peak, $120 \times 0.25 = 30$ cores do nothing but hash. With $4k$, the attacker needs 13.9 hours and the server needs 120 cores.
>
> The factor $k$ cancels in the ratio: the rig is always worth 20,000 server cores. A slow hash buys a constant factor and cannot save a password that is on the attacker's list. Memory-hard hashes such as scrypt and Argon2 shrink the rig's advantage. The trap is to make $k$ huge, because the server pays $k$ on every login.

**Problem 14.** TOTP uses 30-second steps with counter $C(t) = \lfloor t/30 \rfloor$, where $t$ is Unix time in seconds. This server accepts only $C(t)$ and $C(t) - 1$, one step back for typing delay and none forward. (a) A token with a correct clock shows a code at $t$ = 1,900,000,012. Which counter is it, and until when will the server accept the code? (b) The server log says a code arriving at 1,900,000,075 matched $C(t) - 1$. When did the token make it? (c) A token's clock runs 6 seconds fast and its user types at once. What share of logins fail?

> [!SOLUTION] Show solution
>
> 1. (a) $1900000012 / 30 = 63333333.73$, so the counter is 63,333,333, the step from 1,899,999,990 to 1,900,000,019. The next steps, 63,333,334 and 63,333,335, run from 020 to 049 and from 050 to 079 (last three digits).
> 2. In its own step the code is $C(t)$ and is accepted until 019. Through the whole next step it is $C(t) - 1$ and is accepted until 049. At 050 it is two steps old and rejected. Shown at 012, the code lives 38 seconds.
> 3. (b) $1900000075 / 30 = 63333335.83$, so $C(t) = 63,333,335$ and the match was counter 63,333,334, which on the token's clock ran from 020 to 049. The code was made 26 to 55 seconds before it arrived, typing delay and clock difference together.
> 4. (c) The token shows $C(t + 6)$. For the first 24 seconds of every step that is still $C(t)$, but in the last 6 seconds it is $C(t) + 1$, which this server never accepts: 20% of logins typed at once fail. A user who takes 10 seconds to type always passes, because the code is then 4 seconds old. The fix is to accept $C(t) + 1$ as well, or to remember each token's drift.
>
> The trap is to say a TOTP code lives 30 seconds. Its life depends on the window and on where in its step it appeared; here it gets 8 seconds of its own step plus one whole step. In (c) the trap is to think 6 seconds is small next to 30: every step has its last 6 seconds.

![A time axis from 10 seconds before 1,900,000,000 to 80 seconds after, split into three 30-second steps with counters 63,333,333, 63,333,334 and 63,333,335. A green bar marks the code shown at second 12 as accepted from 12 to 49, and a red-outlined bar marks it rejected from 50. A lower row marks in red the last 6 seconds of each step, 24 to 29 seconds into the step, where a token whose clock is 6 seconds fast already shows the next counter.](figures/totp-windows.svg)

*Figure 1. Acceptance of one TOTP code, and the seconds in which a token 6 seconds fast fails.*

**Problem 15.** An HOTP server has look-ahead 5: expecting 731, it accepts codes for 731 to 735, and after a match at $j$ it expects $j + 1$. Each button press advances the token by 1. Events: a login; 3 presses without login; a login; a child presses 6 times; a login; a login. Which logins succeed, where do both counters end, and what does look-ahead 5 cost against guessing?

> [!SOLUTION] Show solution
>
> | Event | Token's code | Server's window | Result | Server expects |
> |:--|:--|:--|:--|:--|
> | login | 731 | 731 to 735 | accept | 732 |
> | 3 presses | 732 to 734 wasted | | | 732 |
> | login | 735 | 732 to 736 | accept | 736 |
> | 6 presses | 736 to 741 wasted | | | 736 |
> | login | 742 | 736 to 740 | reject | 736 |
> | login | 743 | 736 to 740 | reject | 736 |
>
> The first two logins succeed and the last two fail. The token's next counter is 744 and the server's is 736, so the token never returns to the window. The fix is resynchronisation: the server asks for two consecutive codes and searches a wider range, since one code may match by chance but two consecutive ones almost never do.
>
> Against guessing, one guess now matches any of 5 codes, a chance of 5 in $10^6$ instead of 1. The traps are pressing once more, which only moves the token further ahead (the gap grows 6, 7, 8 against a window of 5), and treating a large look-ahead as free.

**Problem 16.** An attacker who knows a user's password guesses the 6-digit TOTP code at random; the server accepts 2 counters, with different codes. Scheme A locks the account after 10 wrong codes. Scheme B never locks but allows 4 attempts per minute. What is his chance under A, and under B after 30 days of nonstop trying? After 90 days?

> [!SOLUTION] Show solution
>
> 1. One guess succeeds with $p = 2/10^6 = 2 \times 10^{-6}$.
> 2. Scheme A allows 10 guesses, so the chance is at most $10p = 2 \times 10^{-5}$, 1 in 50,000.
> 3. Scheme B allows $n = 4 \times 60 \times 24 \times 30 = 172800$ guesses in 30 days. Then $np = 0.346$, but that is the expected number of hits. The attacker fails only if all $n$ guesses fail:
>
>    $$
>    \begin{aligned}
>    P &= 1 - (1-p)^n \approx 29.2\%.
>    \end{aligned}
>    $$
>
> 4. In 90 days $n = 518400$ and $np = 1.04$, more than 1, while the correct formula gives 64.5%.
>
> The trap is adding chances, which gives 34.6% and then an impossible 104%. Adding is a valid upper bound only when $np$ is small, as in scheme A. A rate limit only slows the attacker; a limit on the total number of wrong codes stops him.

**Problem 17.** A fingerprint reader has a false accept rate (FAR) of 0.2% and a false reject rate (FRR) of 3%, and staff enter 1500 times a day; attempts are independent. Policy 1 allows 3 attempts to everyone. Policy 2 requires one fingerprint attempt and one face-reader attempt (FAR 1%, FRR 5%) to both accept. Give each policy's FAR, FRR and daily staff rejections.

> [!SOLUTION] Show solution
>
> 1. Policy 1. Staff are rejected only if all three attempts fail: $0.03^3 = 2.7 \times 10^{-5}$, or 0.0027%. An impostor gets in if any attempt passes:
>
>    $$
>    1 - 0.998^3 \approx 0.599\%,
>    $$
>
>    about three times the single-attempt FAR.
> 2. Policy 2. An impostor must fool both readers: $0.002 \times 0.01$, or 0.002%. Staff pass only if both pass: $0.97 \times 0.95 = 0.9215$, so the FRR is 7.85%.
> 3. Per day: one attempt of the fingerprint alone rejects 45 staff entries, policy 1 about 0.04 (one every 25 days or so) at a FAR of 0.599%, and policy 2 about 118 at a FAR of 0.002%.
>
> Repeated attempts with the same finger are not really independent, so the 0.0027% is optimistic. The traps are to think retries help only genuine users, and to keep 3% as the FRR of the AND policy; the two readers' FRRs roughly add.

**Problem 18.** A host-based intrusion detection system (IDS) sees 2,000,000 events a day, 4 of them attacks. It detects 75% of attacks and falsely alarms on 0.05% of normal events. What is the chance that an alarm is a real attack? Which false-positive rate would make at least half the alarms real? At 4 minutes per alarm and 8-hour shifts, how many analysts are needed per day?

> [!SOLUTION] Show solution
>
> 1. Split the events: 4 attacks and 1,999,996 normal events. Detection gives 3 true alarms; the false alarms are 0.05% of the normal events, about 1000.
> 2. Of 1003 alarms, 3 are real: $3/1003 \approx 0.30\%$.
> 3. For half the alarms to be real, the false alarms may not exceed 3, so the rate must be at most $3/1999996 \approx 0.00015\%$, about 333 times lower.
> 4. A shift handles $8 \times 60 / 4 = 120$ alarms, and $1003/120 = 8.36$, so 9 analysts.
>
> Even 100% detection gives only $4/1004 \approx 0.40\%$, because normal events outnumber attacks 500,000 to 1, and the false-positive rate decides. The trap is to reason that 99.95% of normal events are judged correctly, so an alarm is 99.95% certain.

**Problem 19.** A company locks each of its 20,000 accounts after 5 wrong passwords in an hour. An attacker tries the 3 most common passwords once on every account (**password spraying**); 0.4% of users use one of them. How many accounts fall, and how many lockouts fire? What should the logs watch? What would deliberately locking out every user take?

> [!SOLUTION] Show solution
>
> 1. The attack makes $20000 \times 3 = 60000$ attempts, and $0.004 \times 20000 = 80$ accounts fall.
> 2. No account sees more than 3 failures, and a lockout needs 5, so no lockout fires.
> 3. The logs should count failures across accounts, by source address and in total: up to 59,920 failures, spread thin, often from few addresses. A second factor makes the 80 stolen passwords useless on their own.
> 4. Locking everyone out takes $5 \times 20000 = 100000$ wrong attempts, which makes lockout a denial-of-service weapon. Temporary locks or slowing down are safer.
>
> The trap is to believe the lockout stops guessing. A per-account counter never sees spraying; only a count across accounts does.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [Passwords, salted and hashed](proses:topic/prot-passwords) shows two accounts with one password: switch the salt off and compare the stored hashes, as in Problem 12.
> - [Why a slow hash?](proses:exercise/prt-x-slow) asks what a costly hash buys once a password file has been stolen, the question of Problem 13.
> - [Limiting guesses, and a second factor](proses:topic/prot-login) steps through free tries, doubling waits, a lock and a one-time code.
> - [Guesses in an hour](proses:exercise/prt-x-budget) asks how many wrong passwords a login with doubling waits lets through, a cousin of Problem 16.

## Program and network threats {#threats}

These problems use [the security problem](/the-security-problem-and-program-threats), [viruses, worms and network threats](/viruses-worms-and-network-threats) and the [firewalls](/authentication-and-security-defenses#firewalls) of the defenses chapter.

**Problem 20.** An office log has five lines. L1: a mail "from IT" leads to a realistic login page, and clerk Meena types her password. L2: someone outside logs in as Meena through the college VPN. L3: a kernel bug turns Meena's ordinary login into root. L4: 12,000 records are copied out, then the originals and the backup are deleted. L5: at night the lab's GPU server mines cryptocurrency for someone else. Name each line's breach, method and failed level (physical, human, operating system or network). How many levels failed?

> [!SOLUTION] Show solution
>
> | Line | Breach | Method | Level that failed |
> |:--|:--|:--|:--|
> | L1 | confidentiality | phishing | human |
> | L2 | (uses L1) | masquerading | none new |
> | L3 | (enables L4) | privilege escalation | operating system |
> | L4 | confidentiality and availability | copy, then destroy | none new |
> | L5 | theft of service | | none new |
>
> L4 holds two breaches: copying is reading without permission, and destroying data is listed under availability. Only two levels failed, the human at L1 and the operating system at L3. The VPN checked a correct password, as designed.
>
> The traps are calling L2 a network failure because the login came over the network, and giving L4 a single label.

**Problem 21.** A root shell sits in `/tmp/drop`. Root's PATH is `/usr/local/sbin`, `/usr/local/bin`, `/usr/sbin`, `/usr/bin` and a trailing colon. An install left `/usr/local/bin` at mode 777. A student put a program `top` in `/usr/local/bin` and programs `ls` and `mroe` in `/tmp/drop`; the real ones are in `/usr/bin`. Root types `ls`, `top` and `mroe` (a typo for `more`). Which file runs each time, with whose rights? PATH has no `.`: is the current directory safe?

> [!SOLUTION] Show solution
>
> 1. The shell tries the entries from left to right and runs the first match. After the last colon comes an entry of length zero, and the shell treats an empty entry as the current directory, exactly like `.`. A leading colon or two adjacent colons do the same.
> 2. `ls` is found in `/usr/bin`, the real one; the search stops before the current directory.
> 3. `top` is found in `/usr/local/bin`, which comes before `/usr/bin` and was writable by everyone. The student's program runs with root's rights. The current directory plays no part.
> 4. `mroe` is in no system directory, so the search falls through to the empty entry, `/tmp/drop`, and the student's file runs as root. Every typo of root's now runs student code.
>
> This is the [search-path trojan](/the-security-problem-and-program-threats#path-trojan). The fix: remove the trailing colon, make `/usr/local/bin` writable only by root, and delete the planted `top`. Root's PATH must contain only directories that only root can write. The traps are believing that no dot means no current directory, and treating the current directory as the only danger: every writable directory in root's PATH is the same hole.

> [!REALRUN] On a real machine
>
> The script plants `mroe` and runs it with and without a trailing colon in PATH. It ran as an ordinary user on Linux; run by root, `mroe` would get root's rights.
>
> ```sh id="path-demo"
> mkdir -p drop && cd drop
> printf '#!/bin/sh\necho "drop/mroe ran, uid $(id -u)"\n' > mroe
> chmod 755 mroe
> PATH=/usr/sbin:/usr/bin: sh -c 'mroe; command -v mroe'
> PATH=/usr/sbin:/usr/bin sh -c 'mroe'
> echo "exit status $?"
> ```
>
> ```text
> drop/mroe ran, uid 1000
> mroe
> sh: 1: mroe: not found
> exit status 127
> ```

**Problem 22.** In a toy x86-64 frame with 8-byte slots and no padding, the locals `char name[40]` and `char role[8]` lie below the canary, the saved `rbp` and the return address (Figure 2). The function calls `strcpy(name, s)` without a length check, then `show_menu(role)`, then returns; `strcpy` also writes a terminating zero byte. What is the longest `s` that changes only `name`? The longest that spares the canary, and what has it changed? For 52 characters, which slots change, and in what order do things happen?

![A frame of 72 bytes drawn with low addresses at the bottom: name from byte 0 to 39, role from 40 to 47, the canary from 48 to 55, the saved rbp from 56 to 63 and the return address from 64 to 71. Three bars on the right show how far a copy of 39, 47 and 52 characters reaches: to byte 39, to byte 47 and to byte 52.](figures/stack-frame.svg)

*Figure 2. The toy frame and the reach of three copies, each including its terminating zero byte.*

> [!SOLUTION] Show solution
>
> 1. The offsets are: name 0 to 39, role 40 to 47, canary 48 to 55, saved `rbp` 56 to 63, return address 64 to 71.
> 2. 39 characters plus the zero byte fill bytes 0 to 39, only `name`. With 40 characters the zero byte would land in `role`.
> 3. 47 characters plus the zero fill bytes 0 to 47. The canary survives, but all 8 bytes of `role` have changed. On Linux, where the canary's first (lowest-addressed) byte is zero, 48 characters also leave the canary intact: the terminator rewrites that zero with a zero, and `role` is overwritten with no check failing.
> 4. 52 characters plus the zero fill bytes 0 to 52: `name`, `role` and the first 5 bytes of the canary.
> 5. The order of events is the real question. Right after `strcpy`, `show_menu` runs with the corrupted `role`. The canary is checked only just before the return; then the program aborts, and the return address is never used.
>
> The canary protects the return address at the moment of return. Locals below it are used before the check, and in the second part `role` changed with no check at all. The traps are believing that a canary protects the whole frame, and fitting 40 characters into `name[40]`: the zero byte is the 41st.

> [!DEEPER] Going deeper
>
> Real compilers reduce this risk by placing character arrays directly below the canary and other locals below the arrays, so that an overflowing array runs into the canary before it reaches a pointer or an integer. Here both locals are arrays, so the ordering cannot save `role`. On common Linux systems the canary's lowest byte is zero, so a string copy that tries to rewrite the canary unchanged must stop at that byte. The [secure coding chapter](/secure-coding-in-c#stack-canary) builds the canary from the compiler's side.

**Problem 23.** A server on x86-64 faces four attacks. S1: a linear overflow points the return address at the buffer on the stack. S2: a linear overflow points it at a function of the program. S3: a bad index `buf[i]` writes only the return-address slot, with S2's target. S4: a linear overflow changes only the neighbouring local `role`, used before the return. Which attacks does each defense stop: a canary, NX (no-execute data pages), ASLR without PIE (program code fixed) and ASLR with PIE (code moves too)? The server has NX and ASLR without PIE. Does a canary or PIE add more?

> [!SOLUTION] Show solution
>
> | Attack | Canary | NX | ASLR, no PIE | ASLR with PIE |
> |:--|:--|:--|:--|:--|
> | S1 | stops | stops | stops | stops |
> | S2 | stops | no | no | stops |
> | S3 | no | no | no | stops |
> | S4 | no | no | no | no |
>
> 1. S1 passes through the canary, executes stack bytes and needs the buffer's random address, so all four stop it.
> 2. S2 also passes through the canary, but its target has always been executable code, at a fixed place without PIE.
> 3. S3 writes one slot and never touches the canary; only moving the code stops it.
> 4. S4 involves no address at all. Only a bounds-checked copy stops it.
>
> NX and ASLR stop only S1. A canary adds S2; PIE adds S2 and S3, so PIE adds more here. Each defense protects one thing: the canary the straight line up to the return address, NX the data pages, ASLR and PIE the addresses. The traps are believing that NX stops any overflow from running code (S2 and S3 run existing code) and that a canary catches every overwrite of the return address (S3 never crosses it).

> [!DEEPER] Going deeper
>
> The NX column is one bit in each page-table entry. How xv6, the teaching kernel for RISC-V, sets that bit when [kexec()](xv6:kernel/exec.c#kexec) loads a program, and keeps the user stack writable but never executable, is shown under [non-executable pages](/the-security-problem-and-program-threats#nx); see [the permission bits](xv6:concept/page-protection-bits) for the flags.

**Problem 24.** A forking server gives every child the same memory layout, and each wrong guess crashes a child. An average attack needs 32,768 crashes. How many random bits does the layout have, and how long is an average attack at 40 guesses per second? If a detector blocks the attacker after 500 guesses, what is his chance of success, and with 28 bits?

> [!SOLUTION] Show solution
>
> 1. The layout never changes, so a wrong position is ruled out for good and never tried again. The average is then half the space: $2 \times 32768 = 65536 = 2^{16}$, 16 bits.
> 2. $32768 / 40 = 819.2$ seconds, about 13.7 minutes.
> 3. 500 distinct guesses cover 500 of 65,536 positions, 0.76%.
> 4. With 28 bits, $500 / 2^{28}$ is about 1 in 537,000, 4096 times less.
>
> Randomness alone buys minutes; with a detector that stops repeated guessing, the attack becomes nearly hopeless. The trap is $\log_2 32768 = 15$ bits, which treats the average as the whole space. Without a limit, even 28 bits fall in about 39 days at 40 guesses per second.

<Quiz id="q4" />

**Problem 25.** Name the type in each report; one is not a virus. (1) Two copies have no common byte pattern in their bodies, but both start with the same decryption routine. (2) The scanner cleans every program, but after the next boot they are infected again; the boot sector was infected too, and a copy was in memory. (3) Clean binaries were installed, but the company's own app is infected again after every nightly build. (4) It arrives over the network, runs in its own process without any click, attaches to no file and probes other machines. (5) On the running system a file's size and hash look unchanged; booted from a clean USB stick, the file is larger and its hash differs.

> [!SOLUTION] Show solution
>
> 1. **Encrypted.** Each copy uses its own key, but the decryptor is the same, and scanners match the decryptor. A polymorphic virus would change its decryptor too.
> 2. **Multipartite.** Boot sector, memory and files are infected together, and each part restores the others.
> 3. **Source code.** The virus lives in the repository's source, and every build puts it back. Clean the source.
> 4. **Worm.** It is a standalone program that spreads by itself; a virus needs a host program.
> 5. **Stealth.** It intercepts the scanner's reads and returns the old bytes; only a clean boot shows the truth.
>
> The traps are calling the first polymorphic because the copies look different, and calling the fourth a virus.

**Problem 26.** A toy worm probes random IPv4 addresses ($2^{32}$ of them), of which $2^{18} = 262144$ are vulnerable, at 4000 probes per second per infected host. How long would one host take to probe every address? How many probes and seconds does a host need per new victim? From one infected host, when is half the vulnerable population infected?

> [!SOLUTION] Show solution
>
> 1. One host covers $2^{32} / 4000 \approx 1073741.8$ seconds, about 12.4 days.
> 2. One address in $2^{32} / 2^{18} = 16384$ is vulnerable, so a host finds a victim every $16384 / 4000 = 4.096$ seconds.
> 3. Every 4.1 seconds each infected host adds one more, and the new one starts scanning at once, so the count doubles. Half the population is $2^{17}$, reached after 17 doublings:
>
>    $$
>    17 \times 4.096 \approx 69.6 \text{ s}.
>    $$
>
> 4. Near the end, probes start landing on hosts already infected, and growth slows. Counting that effect, the doubling model needs 18 rounds, about 74 seconds. Either way it is about a minute.
>
> The trap is $262144 \times 4.096$ seconds, again 12.4 days, which assumes one host does all the work. Patching by hand cannot keep up with a minute.

> [!DEEPER] Going deeper
>
> The round model lets a new victim start scanning only at the end of a round. In continuous time, each infected host finds victims at rate $\beta = 4000 \times 2^{18} / 2^{32} \approx 0.244$ per second, and the infected count $I$ grows as $dI/dt = \beta I (1 - I/V)$, the logistic curve used to model random-scanning worms. The doubling time is then $\ln 2 / \beta \approx 2.84$ seconds, and half of $V$ is reached after $\ln(V-1)/\beta \approx 51$ seconds. The round model overestimates the time, and the answer is still about a minute.

**Problem 27.** A server keeps a half-open slot for every SYN it receives. If no ACK comes, it resends the SYN-ACK after 1, 2, 4, 8 and 16 seconds, then waits 32 seconds and frees the slot. The attacker sends 200 spoofed SYNs per second. How many slots are needed for a real client to get one? With 4096 slots, at most how many resends can the server afford? For a bandwidth flood of a 2 Gbit/s link from zombies with 4 Mbit/s each, of which only one in four is online at a time, how many zombies must be recruited?

> [!SOLUTION] Show solution
>
> 1. Resends go out at 1, 3, 7, 15 and 31 seconds, and the slot is freed at $1 + 2 + 4 + 8 + 16 + 32 = 63$ seconds.
> 2. Every spoofed SYN of the last 63 seconds still holds a slot, so the attack occupies rate times holding time: $200 \times 63 = 12600$ slots. A real client needs more than 12,600, at least 12,601. With 12,600 or fewer, the table stays full and real clients' SYNs are dropped.
> 3. Fewer resends shorten the hold: 5, 4, 3 and 2 resends need 12,600, 6200, 3000 and 1400 slots. Since 6200 exceeds 4096, at most 3 resends fit. The cost is that a client whose SYN-ACK is lost 4 times fails. SYN cookies need no slot at all.
> 4. $2000 / 4 = 500$ zombies must send at once, and since only one in four is online, 2000 must be recruited. For comparison, the SYN flood used only about $200 \times 60 \times 8 = 96000$ bits per second with 60-byte SYNs: one machine fills the slot table, but filling a link takes a botnet.
>
> The traps are 200 or 63 slots, and 500 zombies.

**Problem 28.** Payment server B accepts messages signed by A, and E records everything on the path. T1: B accepts a timestamp within 60 seconds of its own clock, which runs 25 seconds slow. A stamps a message 10:00:00 using a correct clock, and E later replays it. T2: B accepts only counters larger than any it has seen; it has seen 44, and E replays 41. T3: A logs in over plain HTTP on E's café Wi-Fi, and E forwards every packet unchanged. Until what real time does the T1 replay work? Which attacks succeed, and what stops each?

> [!SOLUTION] Show solution
>
> 1. T1. B accepts the timestamp while its own clock reads 09:59:00 to 10:01:00. Its clock reads real time minus 25 seconds, so it shows 10:01:00 at real time 10:01:25: the replay works for 85 seconds after A sent. A replay at 10:01:10 is accepted, and the payment goes out twice. A window alone never stops a quick replay; B must also remember the timestamps it accepted within the window and refuse repeats.
> 2. T2. 41 is not larger than 44, so the replay is dropped, and always will be, because the counter is inside the signed part and E cannot change it.
> 3. T3. E keeps the password, and A sees nothing unusual. The attack succeeds. The fix is TLS with B's server certificate; if A clicks through a browser warning, E is in the middle again.
>
> T1 and T3 succeed and T2 fails. The traps are 10:01:00, which measures the window on the wrong clock, and calling T3 safe because E changed nothing: reading the password is the attack.

**Problem 29.** A firewall tries its rules from the top, and the first match decides. A network written with the suffix /24 has its first 24 bits fixed (256 addresses), and /16 fixes 16 bits (65,536 addresses). Port 22 is SSH, 3306 MySQL, and 80 and 443 the web. The policy: the backup server gets no SSH, and the lab reaches nothing. What happens to packets P1 to P4, which rule never decides anything, and what order is correct?

```text
R1  allow  port 22    to 10.0.0.0/24, from anywhere
R2  deny   port 22    to 10.0.0.7 (the backup server)
R3  allow  port 3306  from 172.16.0.0/16
R4  deny   everything from 172.16.5.0/24 (the lab)
R5  allow  ports 80 and 443
R6  deny   everything

P1  from outside  to 10.0.0.7, port 22
P2  from the lab, port 3306
P3  from the lab, port 443
P4  from 172.16.9.4 (another subnet), port 3306
```

> [!SOLUTION] Show solution
>
> 1. P1: the backup server lies in R1's /24 range, so R1 allows the packet, against the policy.
> 2. P2: R3 gives port 3306 to the whole /16 network, which contains the lab, so the packet is allowed before R4 is reached. Against the policy.
> 3. P3: port 443 skips R3, and R4 catches the lab: denied, correctly.
> 4. P4: not from the lab, allowed by R3, correctly.
> 5. R2 never decides: any packet matching it, port 22 to the backup server, has already matched R1. R4 is half hidden too, because R3 takes the lab's port-3306 traffic first.
> 6. Put specific denies above broad allows: R4, R2, R1, R3, R5, R6. Now P1 stops at R2, P2 and P3 at R4, and P4 is allowed by R3. SSH to the other servers is still allowed by R1, and no rule is hidden.
>
> After every change, check that no rule is completely covered by an earlier one; a covered rule is the sign of a wrong order. The traps are believing that a deny rule for the backup server blocks SSH, when a rule acts only if a packet reaches it, and believing that R4 keeps the lab out.

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [A buffer, a canary, and a bounded copy](proses:topic/prot-canary) lets you lengthen a copy until it reaches the canary, the saved frame pointer and the return address, as in Problem 22.
> - [Non-executable pages and shuffled addresses](proses:topic/prot-nx-aslr) runs a program several times to see which addresses move, the idea behind Problem 23 and Problem 24.
> - [What each defence does](proses:exercise/prt-x-canary-table) asks you to fill in which defense stops which copy.
> - [How many places to start?](proses:exercise/prt-x-aslr) counts the starting positions a randomised layout allows.

The access-matrix questions, the Linux protection mechanisms and a layered design that confines untrusted programs on a grading server continue in [Protection practice](/protection-practice).
