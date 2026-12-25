---
title: "Blind, Ring, Group and Adaptor Signatures"
slug: "blind-ring-group-and-adaptor-signatures"
date: "2026-12-24"
updated: "2026-12-24"
description: "Signatures that change what a signature reveals: blind signatures for tokens and e-cash, ring and linkable ring signatures as Monero uses them, group signatures and BBS+ credentials, sequential aggregates, and adaptor signatures behind payment channels and atomic swaps."
tags: [cryptography, digital-signatures, blind-signatures, privacy-pass, ring-signatures, monero, group-signatures, bbs-signatures, aggregate-signatures, adaptor-signatures, lightning, atomic-swaps]
series: "cryptography"
series_order: 59
teaches: [crypto-blind-signatures, crypto-blind-rsa, crypto-blind-schnorr-ros, crypto-ring-signatures, crypto-linkable-ring-signatures, crypto-group-signatures, crypto-bbs-signatures, crypto-sequential-aggregate-signatures, crypto-adaptor-signatures, crypto-ptlc, crypto-adaptor-atomic-swaps]
mentions: [rsa-fdh, schnorr-signatures, sigma-protocols, bls-signatures, pairings, euf-cma, random-oracle-model, zero-knowledge-proofs, pedersen-commitments, hash-to-curve, bip-340, hash-time-locked-contracts]
prerequisites: [rsa, digital-signatures-and-rsa-signatures, schnorr-dsa-and-ecdsa, pairings-and-bls-signatures, threshold-and-multi-signatures]
merged_from: []
---

An ordinary signature says that the holder of one known key approved one known message. Each scheme in this chapter changes a part of that statement. A blind signature is made by a signer who never sees the message. A ring signature proves that one of several named people signed, and hides which one. A group signature hides the signer from everyone except a designated opener. An aggregate signature packs many signatures into one. An adaptor signature is an incomplete signature that only the holder of a certain secret can complete, and completing it publishes that secret.

Almost everything here is built from two earlier ideas: the multiplicative structure of [textbook RSA](/rsa#textbook) and the linearity of [Schnorr signatures](/schnorr-dsa-and-ecdsa#example), whose response $s = k + c\,sk$ can be shifted by anyone who knows the right offset. The [pairings chapter](/pairings-and-bls-signatures) supplies BLS and the [previous chapter](/threshold-and-multi-signatures) the multi-party versions of Schnorr.

## Signing without seeing the message {#blind}

David Chaum proposed blind signatures at CRYPTO '82 as the basis of digital cash. A bank should be able to sign a coin's serial number, so that shops can check the coin is genuine, without learning the serial number, so that it cannot later recognise where the coin was spent. The same need appears whenever an issuer must vouch for something it should not be able to trace: an anonymous access token, a credential, a vote.

A blind signature scheme has the usual key generation and verification, but signing is an interactive protocol between the signer, who holds $sk$, and a user, who holds the message $m$. At the end the user has an ordinary signature $\sigma$ on $m$ that anyone can verify with $pk$.

> [!DEFINITION] Blind signature security
> **Blindness.** The signer learns nothing about $m$ from a signing session. Shown a valid pair $(m, \sigma)$ later, it cannot tell which of its sessions produced it.
>
> **One-more unforgeability.** A user who completes $\ell$ signing sessions cannot output $\ell + 1$ valid message-signature pairs with distinct messages.

The second notion replaces the usual [unforgeability under chosen-message attack](/digital-signatures-and-rsa-signatures#euf-cma). The ordinary game asks for a signature on a message that was never queried, which makes no sense here because the signer never sees any message. Counting is all that is left: each signing session may yield at most one signature. Pointcheval and Stern, and independently Juels, Luby and Ostrovsky, set out these two notions in the 1990s.

## Chaum's blind RSA signature {#blind-rsa}

RSA is multiplicative: $(ab)^d = a^d b^d \bmod N$. Chaum's protocol uses this to let the user hide the message behind a random factor that only the user can remove.

1. **Blind.** The user picks $r$ uniformly from $\mathbb{Z}_N^*$ and sends $m' = m\,r^e \bmod N$.
2. **Sign.** The signer returns $\sigma' = (m')^d \bmod N$, an ordinary RSA signature on whatever it received.
3. **Unblind.** The user computes $\sigma = \sigma'\,r^{-1} \bmod N$.

The unblinding works because $r^{ed} = r$ for every $r$ modulo $N$:

$$
\begin{aligned}
\sigma &= (m\,r^e)^d\,r^{-1} = m^d\,r^{ed}\,r^{-1} \\
&= m^d \pmod N .
\end{aligned}
$$

Take the toy key $N = 3233 = 61 \cdot 53$, $e = 17$ and $d = 2753$, the message $m = 65$ and the blinding factor $r = 7$. The user sends $m' = 65 \cdot 7^{17} \bmod 3233 = 2034$. The signer returns $2034^{2753} \bmod 3233 = 883$, and the user multiplies by $7^{-1}$ to get $\sigma = 588$. This is exactly $65^{2753} \bmod 3233$, and $588^{17} \bmod 3233 = 65$, so it verifies.

![The user, holding m = 65 and the secret factor r = 7, sends m' = 65 times 7 to the 17 mod 3233, which is 2034, to the signer, who holds d. The signer raises 2034 to d and sends back 883. The user multiplies 883 by the inverse of 7 modulo 3233 and obtains 588, which equals 65 to the d, a valid signature on m. A grey box notes that the signer's view, 2034 and 883, is random for any m](figures/blind-rsa.svg)

*Figure 1. Blind RSA with the toy key. The signer sees only the blinded value; the user divides out r.*

The program runs the protocol and checks two further properties. As $r$ ranges over the units, $m\,r^e$ takes every unit value exactly once, because raising to the power $e$ permutes the units. A blinded message is therefore uniformly random whatever $m$ is, and blindness holds against a signer with unlimited computing power. The last line shows why the message must be hashed, as the next section explains. This toy and the others in the chapter are for learning; real systems use a vetted library.

```python title="rsa_blind.py"
# Chaum's blind RSA signature with the toy key N = 61 * 53. For learning only:
# real systems use RSA blind signatures with PSS padding from a vetted library.
from math import gcd

N, e, d = 3233, 17, 2753          # e * d = 1 mod lcm(60, 52)
m, r = 65, 7                      # the message and the user's blinding factor

assert gcd(r, N) == 1                       # r must be invertible mod N
blinded = m * pow(r, e, N) % N              # user -> signer
signed = pow(blinded, d, N)                 # signer: an ordinary RSA signature
sigma = signed * pow(r, -1, N) % N          # user divides out r
print("blinded", blinded, "signed", signed, "unblinded", sigma)
print("equals m^d:", sigma == pow(m, d, N), " verifies:", pow(sigma, e, N) == m)

# Blinding hides m completely: as r runs over the units, m * r^e hits every unit.
units = [x for x in range(1, N) if gcd(x, N) == 1]
for msg in (65, 66):
    reach = {msg * pow(x, e, N) % N for x in units}
    print("m =", msg, "can be blinded to", len(reach), "of", len(units), "units")

# Without a hash, two signed messages give a third signature for free.
s2, s3 = pow(2, d, N), pow(3, d, N)
print("sig(2) * sig(3) is a valid sig(6):", pow(s2 * s3 % N, e, N) == 6)
```

```text id="rsa-blind-out"
blinded 2034 signed 883 unblinded 588
equals m^d: True  verifies: True
m = 65 can be blinded to 3120 of 3120 units
m = 66 can be blinded to 3120 of 3120 units
sig(2) * sig(3) is a valid sig(6): True
```

The factor $r$ must be a unit. If $\gcd(r, N) > 1$, then $r^{-1}$ does not exist, and $r$ would share a prime with $N$, which factors the key.

## Hashing first, and blind RSA in practice {#blind-rsa-practice}

Textbook blind RSA is not one-more unforgeable. Two signing sessions on $2$ and $3$ give $2^d$ and $3^d$, and their product is a valid signature on $6$: three signatures from two sessions. The fix is the one used for ordinary signatures, [full-domain hashing](/digital-signatures-and-rsa-signatures#fdh): the user blinds $H(m)$ instead of $m$, and a signature is valid when $\sigma^e = H(m)$. Products of hashes are not hashes of anything useful, and hashed values are uniformly spread, so blinded requests look alike. Bellare, Namprempre, Pointcheval and Semanko proved in 2003 that hashing first is enough. Modelling the hash as a random oracle, blind RSA-FDH is one-more unforgeable if the **one-more-RSA** problem is hard: given $\ell$ calls to an RSA inversion oracle, nobody can invert RSA on $\ell + 1$ random targets. The assumption is stronger than plain RSA, and it is what blind RSA rests on.

The deployed form is RFC 9474, RSA Blind Signatures (October 2023), which blinds a PSS-encoded message and keeps the signatures verifiable as standard RSA-PSS. Privacy Pass uses it. A website that would otherwise show a CAPTCHA accepts a token instead, and an issuer hands out tokens after a separate check, so the website learns that a check passed and nothing about the person. RFC 9578 (June 2024) defines two issuance types: type 0x0001 uses a verifiable oblivious pseudorandom function over P-384 with SHA-384 and can be checked only by the issuer, and type 0x0002 uses blind RSA with a 2048-bit key and can be checked by anyone with the public key. RFC 9576 and RFC 9577 give the architecture and the HTTP authentication scheme. Apple's Private Click Measurement in WebKit uses blinded RSA tokens for fraud prevention in the same way.

<Quiz id="q1" />

## Blind Schnorr signatures and the ROS attack {#blind-schnorr}

A [Schnorr signature](/schnorr-dsa-and-ecdsa#example) $(R, s)$ on $m$ satisfies $g^s = R\,pk^c$ with $c = H(R, m)$. The signing protocol has three moves, and the user hides the signing session with two random exponents $\alpha$ and $\beta$:

$$
\begin{aligned}
&\text{signer: } R = g^k \\
&\text{user: } R' = R\,g^{\alpha}\,pk^{\beta},\;\; c' = H(R', m), \\
&\text{user: } c = c' + \beta \\
&\text{signer: } s = k + c\,sk \\
&\text{user: } s' = s + \alpha .
\end{aligned}
$$

The signature is $(R', s')$, and it verifies because

$$
\begin{aligned}
g^{s'} &= g^{k}\,pk^{c}\,g^{\alpha} = R\,g^{\alpha}\,pk^{c' + \beta} \\
&= R'\,pk^{c'} .
\end{aligned}
$$

With the toy group from the Schnorr chapter, $p = 23$ and the subgroup of order $q = 11$, now with generator $g = 4$: let $sk = 3$, so $pk = 18$. With $k = 5$, the signer's first message is $R = 12$. On the other side, $\alpha = 1$ and $\beta = 3$ give $g^{\alpha} = 4$, $pk^{\beta} = 13$ and $R' = 12 \cdot 4 \cdot 13 \bmod 23 = 3$. Suppose the hash gives $c' = 5$, a stand-in value that keeps the arithmetic small. The user sends $c = 8$, the signer answers $s = 5 + 8 \cdot 3 = 29 \equiv 7$, and the user's $s' = 8$. Both sides of the check equal 9: $g^{8} = 9$ and $R'\,pk^{5} = 3 \cdot 3 = 9$.

```python title="blind_schnorr.py"
# Blind Schnorr in the subgroup of order q = 11 modulo p = 23, generator g = 4.
# For learning only; the hash H(R', m) is replaced by the stand-in value 5.
p, q, g = 23, 11, 4
sk = 3; pk = pow(g, sk, p)               # signer's key pair
k = 5; R = pow(g, k, p)                  # message 1, signer -> user
alpha, beta = 1, 3                       # the user's secret blinding exponents
R2 = R * pow(g, alpha, p) * pow(pk, beta, p) % p
c2 = 5                                   # stand-in for c' = H(R', m)
c = (c2 + beta) % q                      # message 2, user -> signer
s = (k + c * sk) % q                     # message 3, signer -> user
s2 = (s + alpha) % q                     # the user unblinds
print("signer sees R =", R, " c =", c, " s =", s)
print("signature (R', s') =", (R2, s2), " with c' =", c2)
print("g^s' =", pow(g, s2, p), " R' * pk^c' =", R2 * pow(pk, c2, p) % p)

# Blindness: every valid (R', c', s') fits this session for some (alpha, beta).
fits = 0
for c_any in range(q):
    for s_any in range(q):
        R_any = pow(g, s_any, p) * pow(pk, -c_any, p) % p   # makes it valid
        a, b = (s_any - s) % q, (c - c_any) % q
        fits += R_any == R * pow(g, a, p) * pow(pk, b, p) % p
print(fits, "of", q * q, "valid signatures could come from this session")
```

```text id="blind-schnorr-out"
signer sees R = 12  c = 8  s = 7
signature (R', s') = (3, 8)  with c' = 5
g^s' = 9  R' * pk^c' = 9
121 of 121 valid signatures could come from this session
```

The last line is the blindness argument in miniature. For every valid signature there is exactly one pair $\alpha = s' - s$, $\beta = c - c'$ that links it to what this signer saw, so the signer's view reveals nothing about which signature it helped to produce.

Unforgeability is the weak point. Blind Schnorr is one-more unforgeable in the random-oracle model only when few sessions run at the same time. Schnorr observed in 2001 that a user who opens many sessions concurrently can forge if they solve a linear-algebra problem called **ROS** (random inhomogeneities in an overdetermined solvable system of linear equations). Wagner's generalised birthday algorithm of 2002 solves ROS in subexponential time. In 2021 Benhamouda, Lepoint, Loss, Orrù and Raykova gave a polynomial-time attack once more than $\log_2 q$ sessions are open together, which is about 256 sessions for a 256-bit group. An issuer that serves many users at once cannot use plain blind Schnorr. One remedy is to cap how many signing sessions may be open at the same time; the others change the scheme: blind RSA as in RFC 9474, blind BLS signatures from pairings, Schnorr variants with new proofs such as the clause blind Schnorr scheme of Fuchsbauer, Plouviez and Seurin (2020) and Snowblind (Crites and others, 2023), and lattice-based blind signatures, which exist but are large.

> [!DEEPER] Going deeper: where the ROS system comes from
> Suppose the user opens $\ell$ sessions and receives $R_1, \dots, R_\ell$. For each of $\ell + 1$ messages it chooses coefficients $\rho_{i,1}, \dots, \rho_{i,\ell}$ and sets $R'_i = \prod_j R_j^{\rho_{i,j}}$ and $c'_i = H(R'_i, m_i)$. If it can then choose the $\ell$ challenges $c_j$ to send so that
>
> $$
> c'_i = \sum_{j=1}^{\ell} \rho_{i,j}\,c_j \pmod q \quad \text{for all } i,
> $$
>
> the responses give $s'_i = \sum_j \rho_{i,j} s_j$, and $g^{s'_i} = \prod_j (R_j\,pk^{c_j})^{\rho_{i,j}} = R'_i\,pk^{c'_i}$, so all $\ell + 1$ signatures verify. The system has $\ell + 1$ equations and $\ell$ unknowns, and its right-hand sides are random hash outputs: an overdetermined system that the attacker needs to be solvable. The polynomial attack chooses the $\rho$ so that the challenges encode the binary digits of a target, which is why it needs about $\log_2 q$ sessions.

<Quiz id="q2" />

## E-cash and anonymous credentials {#blind-uses}

In Chaum's e-cash a customer withdraws a coin by having the bank blindly sign a random serial number, and the bank debits the account. A shop accepts the coin after checking the signature and deposits it. The bank sees a serial number only when the coin is deposited, never at withdrawal, so it cannot link a deposit to a withdrawal. Spending the same coin twice is stopped either online, by the bank recording every serial number it has seen, or offline with the construction of Chaum, Fiat and Naor (CRYPTO '88), in which the coin hides the owner's identity in a way that one spend leaves hidden and two spends reveal.

Anonymous credentials extend the idea from a serial number to a set of attributes. The issuer blindly signs a commitment to the attributes, and the holder later proves statements about them, such as "over 18", without showing the signature itself. The Dutch Yivi wallet (formerly IRMA) uses Idemix, which is built on Camenisch-Lysyanskaya signatures. The [BBS+ section](#bbs) shows the modern form.

## Ring signatures {#ring}

A member of a small engineering team wants to report a safety problem to a regulator. The regulator should be sure that the report comes from someone in the team, and nobody, including the regulator, should be able to tell who. Rivest, Shamir and Tauman introduced ring signatures for this situation at ASIACRYPT 2001, in a paper titled "How to Leak a Secret".

To sign, member $j$ takes any set of public keys $\mathcal{R} = \{pk_1, \dots, pk_n\}$ that contains its own, called the ring, and computes $\sigma = \mathrm{Sign}(sk_j, m, \mathcal{R})$; anyone can check $\mathrm{Vrfy}(\mathcal{R}, m, \sigma)$. **Anonymity** means the signature hides $j$ among the $n$ members, and **unforgeability** means nobody can sign for a ring without one of its private keys. There is no manager, no setup and no cooperation: the other members need not know that their keys were used, and nobody can ever reveal the signer.

The construction joins $n$ Schnorr proofs in a loop, in the style of Abe, Ohkubo and Suzuki. Each member $i$ has a challenge $c_i$ and a response $r_i$, and the challenge of the next member is a hash of the previous member's commitment:

$$
c_{i+1} = H\!\left(m,\; g^{r_i}\,pk_i^{c_i}\right).
$$

The signer starts at its own position with a fresh $u$, setting $c_{j+1} = H(m, g^u)$, and walks around the ring choosing random responses for everyone else. When the walk comes back, the signer knows $c_j$ and closes the loop with $r_j = u - sk_j\,c_j$, so that $g^{r_j}\,pk_j^{c_j} = g^u$ and the hash chain lands on $c_{j+1}$ again. The signature is $(c_1, r_1, \dots, r_n)$, which is $n + 1$ numbers, and its size grows linearly with the ring.

![Four nodes on a circle labelled pk1 to pk4, joined by clockwise arrows labelled with the challenges c2, c3, c4 and c1. The centre of the circle gives the rule c(i+1) = H(m, X_i) with X_i = g to the r_i times pk_i to the c_i. Nodes pk1, pk2 and pk4 are marked as having random responses. The node pk3 is highlighted as the signer, the arrow leaving it is labelled c4 from g to the u, and a note under it says r3 = u minus sk3 times c3 closes the loop](figures/ring-loop.svg)

*Figure 2. A ring of four keys. Three responses are random; the signer's response is computed last and closes the loop.*

In the program, members 0 and 2 of a four-member ring sign the same message. Both signatures verify, nothing in them marks the signer, and changing one letter of the message breaks the loop.

```python title="ring.py"
# A ring signature built from n Schnorr proofs (Abe-Ohkubo-Suzuki style) in the
# order-1019 subgroup modulo 2039. For learning only; use a vetted library.
import hashlib, random
p, q, g = 2039, 1019, 4

def H(m, X):                               # challenge = SHA-256(m, X) mod q
    return int(hashlib.sha256(f"{m}|{X}".encode()).hexdigest(), 16) % q

def sign(m, ring, j, x, rng):              # member j signs with secret key x
    n, u = len(ring), rng.randrange(1, q)
    c, r = [0] * n, [0] * n
    c[(j + 1) % n] = H(m, pow(g, u, p))    # start the loop just after j
    for i in [(j + t) % n for t in range(1, n)]:
        r[i] = rng.randrange(q)            # made-up response for member i
        c[(i + 1) % n] = H(m, pow(g, r[i], p) * pow(ring[i], c[i], p) % p)
    r[j] = (u - x * c[j]) % q              # close the loop with the real key
    return c[0], r

def verify(m, ring, sig):
    c, r = sig
    for i, P in enumerate(ring):
        c = H(m, pow(g, r[i], p) * pow(P, c, p) % p)
    return c == sig[0]

rng = random.Random(59); keys = [rng.randrange(1, q) for _ in range(4)]
ring = [pow(g, x, p) for x in keys]
for j in (0, 2):
    sig = sign("leak", ring, j, keys[j], rng)
    print("member", j, sig, verify("leak", ring, sig), verify("leek", ring, sig))
```

```text id="ring-out"
member 0 (189, [297, 470, 23, 139]) True False
member 2 (885, [731, 23, 231, 307]) True False
```

## Linkable ring signatures and Monero {#linkable}

A cryptocurrency that hides the spender in a ring meets a problem: a plain ring signature is unlinkable, so nothing stops the owner of a coin from spending it twice in two different rings. Linkable ring signatures add a tag that is the same every time the same key signs. Liu, Wei and Wong introduced them (LSAG, ACISP 2004), and the CryptoNote design of 2013, which Monero inherited, uses the **key image**

$$
I = H_p(pk_j)^{sk_j},
$$

where $H_p$ hashes into the group with no known discrete logarithm. The ring loop now also proves that $I$ was formed with the same secret as one of the keys: each step hashes a second commitment $H_p(pk_i)^{r_i}\,I^{c_i}$ alongside the first. A double spend shows up as a repeated key image, and the key image does not say which ring member it belongs to. In the LSAG paper the tag depends on the entire ring, so it links two signatures only over the same ring; CryptoNote's key image depends on the key alone and links across rings, which is what spending needs.

The program in the box signs twice with the same key and once with another. All three signatures verify, the two spends by the same key carry the same key image, which a network would reject as a double spend, and the third key image is unrelated.

<details><summary>Full program: a linkable ring signature with key images</summary>

```python title="lsag.py"
# A linkable ring signature (LSAG style, with a CryptoNote key image) in the
# order-1019 subgroup modulo 2039. For learning only; use a vetted library.
import hashlib, random
p, q, g = 2039, 1019, 4

def H(*xs):                                # challenge = SHA-256(...) mod q
    return int(hashlib.sha256(repr(xs).encode()).hexdigest(), 16) % q

def Hp(P):                                 # hash into the group: a square mod p
    return pow(int(hashlib.sha256(b"Hp%d" % P).hexdigest(), 16) % p, 2, p)

def step(m, P, I, c, r):                   # one link of the ring
    return H(m, pow(g, r, p) * pow(P, c, p) % p,
             pow(Hp(P), r, p) * pow(I, c, p) % p)

def sign(m, ring, j, x, rng):
    n, u = len(ring), rng.randrange(1, q)
    I = pow(Hp(ring[j]), x, p)             # key image: the same for every use of x
    c, r = [0] * n, [0] * n
    c[(j + 1) % n] = H(m, pow(g, u, p), pow(Hp(ring[j]), u, p))
    for i in [(j + t) % n for t in range(1, n)]:
        r[i] = rng.randrange(q)
        c[(i + 1) % n] = step(m, ring[i], I, c[i], r[i])
    r[j] = (u - x * c[j]) % q
    return c[0], r, I

def verify(m, ring, sig):
    c, r, I = sig
    for i, P in enumerate(ring):
        c = step(m, P, I, c, r[i])
    return c == sig[0]

rng = random.Random(16)
keys = [rng.randrange(1, q) for _ in range(4)]
ring = [pow(g, x, p) for x in keys]
a = sign("spend output 7", ring, 2, keys[2], rng)
b = sign("spend output 7 again", ring, 2, keys[2], rng)
c = sign("spend output 9", ring, 1, keys[1], rng)
print("all three verify:", all(verify(m, ring, s) for m, s in
      [("spend output 7", a), ("spend output 7 again", b), ("spend output 9", c)]))
print("key images:", a[2], b[2], c[2])
print("a and b linked:", a[2] == b[2], " a and c linked:", a[2] == c[2])
```

```text id="lsag-out"
all three verify: True
key images: 194 194 1366
a and b linked: True  a and c linked: False
```

</details>

Monero's transactions grew from this core. Ring Confidential Transactions (Noether, 2016) introduced MLSAG, a matrix of keys with one row per input and one column per ring member, signed with a single secret column; in practice each input got its own MLSAG with a key row and an amount-commitment row. The hard fork of 17 October 2020 replaced MLSAG with CLSAG (Goodell, Noether and RandomRun), which made a typical transaction about 25% smaller and verification about 10% faster. The ring size is fixed by the protocol: 11 from October 2019, then 16 from the upgrade of 13 August 2022, so each input hides among 15 decoys. Signatures still grow linearly with the ring, and a small ring has a weakness that no signature fixes: if decoys are chosen in a way that differs from how people really spend, statistics can often pick out the real input.

Logarithmic schemes enlarge the set. Triptych (Noether and Goodell, 2020) builds a linkable ring signature of size $O(\log n)$ from the one-out-of-many proofs of Groth and Kohlweiss, which prove knowledge of an opening to zero among $n$ commitments by writing the secret index in binary. Monero's researchers studied Triptych and the Seraphis transaction design, then chose full-chain membership proofs (FCMP++), in which the anonymity set is every output on the chain, at a higher cost in proving and verifying time. As of December 2026, FCMP++ was in public test networks and not yet active on the main network.

<Quiz id="q3" />

## Group signatures {#group}

Group signatures, introduced by Chaum and van Heyst at EUROCRYPT '91, keep the signer anonymous but make the anonymity revocable. A group manager runs key generation, which outputs a group public key $gpk$ and one signing key $gsk_i$ per member. Members sign under $gpk$, and a verifier learns only that some member signed. The manager, or a separate opener, holds a tracing key and can run **Open** on a signature to identify the member. Membership is decided once at setup, or extended later by a join protocol.

| | Ring signature | Group signature |
|---|---|---|
| Setup | none: any set of public keys | a manager issues member keys |
| Who can identify the signer | nobody | the opener |
| Suited to | whistleblowing, private payments | accountable employees, device fleets |

The table sums up the design choice. A ring gives unconditional privacy, and a group gives privacy that rests on the opener's discretion, which is what an employer or a regulator wants.

The best-known deployments are close relatives that drop the opener. Direct Anonymous Attestation (Brickell, Camenisch and Chen, 2004) lets a TPM prove that it is a genuine chip of some fleet without saying which one, and Intel's EPID (Brickell and Li, 2009) did the same for [SGX attestation](/intel-sgx-enclaves-and-measurement). Neither has an Open algorithm, so nobody, including the manufacturer, can de-anonymise a signature. Instead they revoke compromised keys with revocation lists, and EPID can also revoke by listing signatures. Both offer optional linkability through a basename, so that a verifier who asks for it sees repeat visits from the same chip.

<Quiz id="q4" />

## BBS+ signatures and selective disclosure {#bbs}

Most modern group-signature and credential systems use a signature from a pairing. BBS+ comes from the short group signatures of Boneh, Boyen and Shacham (CRYPTO 2004), with a modification by Au, Susilo and Mu (2006) that gives it its plus. The [pairing](/pairings-and-bls-signatures) is written $\hat{e}$ here, because BBS+ uses the letter $e$ for a scalar. Let $g_1, h_0, h_1, \dots, h_L$ be fixed elements of $G_1$, $g_2$ a generator of $G_2$, and $pk = g_2^{sk}$. To sign attributes $m_1, \dots, m_L$, the signer picks random scalars $e$ and $s$, forms the base

$$
B = g_1\,h_0^{s}\,h_1^{m_1} \cdots h_L^{m_L},
$$

and outputs $(A, e, s)$ with $A = B^{1/(sk + e)}$. Verification checks $\hat{e}(A,\; g_2^{e}\,pk) = \hat{e}(B,\; g_2)$, which holds because the left side equals $\hat{e}(A, g_2)^{e + sk} = \hat{e}(A^{e + sk}, g_2)$.

The base $B$ is a [Pedersen vector commitment](/commitments-and-zero-knowledge-proofs#pedersen) to all the attributes at once. This is what makes BBS+ useful: the holder can prove in [zero knowledge](/commitments-and-zero-knowledge-proofs) that it knows a valid signature, reveal some attributes and keep the rest hidden, and every such proof looks fresh, so two presentations of the same credential cannot be linked. A credential holding a name, a birth date and an address can be shown with only the birth year revealed. Proving a predicate such as "born before 2008" without revealing the date needs a range proof added on top of BBS, or an attribute such as "over 18" that the issuer signed.

On the curve BLS12-381 a $G_1$ element takes 48 bytes and a scalar 32, so a BBS+ signature takes $48 + 32 + 32 = 112$ bytes. The IETF's BBS draft drops $s$, giving $48 + 32 = 80$ bytes, and the public key is one $G_2$ element. Security rests on the $q$-strong Diffie-Hellman assumption in the pairing groups; Tessaro and Zhu gave a tight proof for the short form in 2023.

BBS is moving into identity standards. The W3C's Data Integrity BBS cryptosuite (bbs-2023) signs credentials in the Verifiable Credentials Data Model 2.0, which became a W3C Recommendation on 15 May 2025; the cryptosuite itself was a Candidate Recommendation Draft, dated 10 September 2026, as of December 2026. The European Union's Digital Identity Wallet project is evaluating BBS for unlinkable selective disclosure, while its current baseline uses SD-JWT and mdoc credentials. BBS is pairing-based, so a large quantum computer running Shor's algorithm would break it.

<Quiz id="q5" />

## Aggregate signatures beyond BLS {#aggregate}

An aggregate signature compresses $n$ signatures by $n$ signers on $n$ messages into one short signature. With [BLS](/pairings-and-bls-signatures) the aggregate is simply the product of the signatures in the group, so anyone can combine any signatures in any order and combine aggregates further. Boneh, Gentry, Lynn and Shacham (2003) called this general, or unrestricted, aggregation. Most other schemes cannot do it.

The best-known alternative is sequential. Lysyanskaya, Micali, Reyzin and Shacham (EUROCRYPT 2004) let signer $i$ take the aggregate from signer $i-1$ and fold in its own signature by applying its RSA trapdoor:

$$
\sigma_i = \left(\sigma_{i-1} \oplus h_i\right)^{d_i} \bmod N_i,
$$

where $h_i$ hashes the public keys and messages of signers $1$ to $i$, and $\sigma_0 = 0$. The verifier peels the layers in reverse, raising to $e_i$ and removing $h_i$, and accepts if it reaches 0. Their motivating example was internet routing: in BGP a route announcement passes from one autonomous system to the next, and each could fold its attestation into one signature. The program in the box uses three toy keys whose moduli grow in bit length, so that each running value fits below the next modulus; real schemes need the same care when moduli differ. The aggregate after the third signer is one number below the largest modulus, it verifies, and changing one hop of the route makes the peeling fail.

<details><summary>Full program: a sequential aggregate of three RSA signatures</summary>

```python title="seq_aggregate.py"
# Sequential aggregate RSA signatures (the Lysyanskaya-Micali-Reyzin-Shacham
# idea) with three toy keys. For learning only; real keys are 2048 bits or more.
import hashlib
from math import lcm
e = 7
keys = [(a * b, pow(e, -1, lcm(a - 1, b - 1))) for a, b in
        [(61, 53), (101, 103), (157, 163)]]    # each N has more bits than the last

def h(i, msgs):                      # 11-bit hash of the moduli and messages so far
    data = repr(([N for N, _ in keys[:i + 1]], msgs[:i + 1])).encode()
    return int.from_bytes(hashlib.sha256(data).digest(), "big") % 2048

def verify(agg, msgs):               # peel the layers off in reverse order
    for i in reversed(range(len(keys))):
        agg = pow(agg, e, keys[i][0]) ^ h(i, msgs)
    return agg == 0

route = ["AS1 to AS2", "AS2 to AS3", "AS3 to AS4"]
agg = 0
for i, (N, d) in enumerate(keys):    # signer i folds its signature in
    agg = pow(agg ^ h(i, route), d, N)
    print("after signer", i + 1, "the aggregate is", agg, "< N =", N)
print("verifies:", verify(agg, route))
print("with one hop changed:", verify(agg, route[:2] + ["AS3 to AS9"]))
```

```text id="seq-aggregate-out"
after signer 1 the aggregate is 809 < N = 3233
after signer 2 the aggregate is 441 < N = 10403
after signer 3 the aggregate is 4904 < N = 25591
verifies: True
with one hop changed: False
```

</details>

Sequential schemes fix the order of signing, and many need the earlier messages and keys. A **history-free** sequential scheme (Fischlin, Lehmann and Schröder, 2012) removes the second requirement: each signer needs only the current aggregate. Deployment chose neither. BGPsec (RFC 8205, September 2017) attaches one ECDSA P-256 signature per hop, so the path signature grows linearly with the path.

Post-quantum signatures do not aggregate like BLS. Lattice schemes such as ML-DSA (FIPS 204, August 2024) and Falcon, described in the [lattice signatures chapter](/ml-dsa-and-falcon), have no group structure to multiply, and concatenating signatures saves nothing. Aardal and others (CRYPTO 2024) aggregate Falcon signatures with the LaBRADOR proof system into a proof of logarithmic size, at a computing cost far above that of BLS.

<Quiz id="q6" />

## Adaptor signatures {#adaptor}

An adaptor signature lets a signer hand over a signature that is valid except for one missing secret. Completing it requires the secret, and once the completed signature is published, anyone holding the incomplete version can compute the secret. A signature on a payment can therefore be tied to the disclosure of a secret without any script on the blockchain, an idea Andrew Poelstra called scriptless scripts (2017).

> [!DEFINITION] Adaptor signature
> The secret is a witness $y$ for a statement $Y = g^y$ in a group of prime order $q$. The scheme adds four algorithms to a signature scheme:
> - $\mathrm{PreSign}(sk, m, Y) \to \tilde\sigma$, a pre-signature;
> - $\mathrm{PreVrfy}(pk, m, Y, \tilde\sigma) \to \{0, 1\}$;
> - $\mathrm{Adapt}(\tilde\sigma, y) \to \sigma$, a full signature;
> - $\mathrm{Extract}(\tilde\sigma, \sigma, Y) \to y$.
>
> Aumayr and others (ASIACRYPT 2021) require **pre-signature unforgeability** (without $sk$ nobody can make a valid pre-signature), **pre-signature adaptability** (a valid pre-signature adapted with a valid $y$ always gives a valid signature) and **witness extractability** (a valid signature together with its pre-signature always yields $y$).

For Schnorr, the signer shifts the nonce by $Y$. With $R = g^k$ and $R' = R\,Y$, the challenge is computed from the shifted nonce, $c = H(R', m, pk)$, and the pre-signature is $(R, \tilde s)$ with $\tilde s = k + c\,sk$. It passes PreVrfy, $g^{\tilde s} = R\,pk^c$, but it is not a signature, because a signature with challenge $c$ must use $R'$. Adapting adds the secret: $s = \tilde s + y$, and $(R', s)$ is valid because

$$
g^{\tilde s + y} = R\,pk^{c}\,Y = R'\,pk^{c}.
$$

Extracting subtracts: $y = s - \tilde s \bmod q$.

![A box labelled pre-signature (R, s~) = (12, 6) with an arrow to a box labelled signature (R', s) = (4, 2); the arrow's label says add y: 6 + 7 = 13, which is 2 mod 11. Under the boxes are the checks g^6 = R times pk^4 = 2 and g^2 = R' times pk^4 = 16. An arrow from the signature leads back to a box labelled secret y = 7, with the label s minus s~ = 2 minus 6, which is 7](figures/adaptor.svg)

*Figure 3. Completing a pre-signature reveals the secret to anyone who holds the pre-signature.*

In the toy group, $sk = 3$, $pk = 18$, $k = 5$ and $R = 12$ as before. The secret is $y = 7$, so $Y = 4^7 \bmod 23 = 8$ and $R' = 12 \cdot 8 \bmod 23 = 4$. With the stand-in challenge $c = 4$, the pre-signature is $\tilde s = 5 + 4 \cdot 3 = 17 \equiv 6$, and PreVrfy holds: $g^6 = 2$ and $R\,pk^4 = 12 \cdot 4 \bmod 23 = 2$. Adapting gives $s = 6 + 7 = 13 \equiv 2$, which verifies as $g^2 = 16 = R'\,pk^4 = 4 \cdot 4$, and $2 - 6 \equiv 7 \pmod{11}$ recovers $y$.

```python title="adaptor.py"
# A Schnorr adaptor signature in the subgroup of order q = 11 modulo p = 23,
# generator g = 4. For learning only; the hash is the stand-in challenge c = 4.
p, q, g = 23, 11, 4
sk = 3; pk = pow(g, sk, p)                  # signer's key pair: pk = 18
y = 7; Y = pow(g, y, p)                     # the secret y and its public point Y
k = 5; R = pow(g, k, p)                     # nonce and commitment R = 12
R2 = R * Y % p                              # R' = R * Y, used in the challenge
c = 4                                       # stand-in for c = H(R', m, pk)

s_pre = (k + c * sk) % q                    # PreSign: (R, s~), made without y
print("pre-signature (R, s~) =", (R, s_pre))
print("PreVrfy:", pow(g, s_pre, p), "=", R * pow(pk, c, p) % p)

s = (s_pre + y) % q                         # Adapt: whoever knows y adds it
print("signature (R', s) =", (R2, s))
print("Vrfy:", pow(g, s, p), "=", R2 * pow(pk, c, p) % p)

print("Extract: s - s~ =", (s - s_pre) % q, " and y =", y)
```

```text id="adaptor-out"
pre-signature (R, s~) = (12, 6)
PreVrfy: 2 = 2
signature (R', s) = (4, 2)
Vrfy: 16 = 16
Extract: s - s~ = 7  and y = 7
```

The common mistake is to mix up the two nonces. PreVrfy checks against $R$, while the challenge, and the final signature, use $R' = R\,Y$. Hashing $R$ instead of $R'$ gives a pre-signature that no $y$ can complete.

> [!DEEPER] Going deeper: adaptors with BIP 340 keys
> Bitcoin's Schnorr signatures (BIP 340) store only the $x$-coordinate of the public key and of the nonce point, and require both to have an even $y$-coordinate. A signer whose $R'$ has an odd $y$ negates its nonce, and the rule then reaches the adaptor: the completed $s$ may need $\tilde s - y$ instead of $\tilde s + y$, and extraction must undo the same sign. Implementations carry a parity bit with the pre-signature for this reason.

<Quiz id="q7" />

## From hash locks to point locks {#ptlc}

The Lightning Network moves bitcoin through chains of payment channels, and today it routes with **hash time-locked contracts** (HTLCs), specified in the BOLT documents. When $A$ pays $C$ through $B$, $C$ picks a random preimage $r$ and gives $A$ the hash $h = H(r)$. $A$ locks a payment to $B$ that $B$ can claim by revealing a preimage of $h$ before a deadline, and $B$ locks one to $C$ on the same terms with a shorter deadline. $C$ claims by revealing $r$, which lets $B$ claim from $A$. The locks are set up forward from the payer to the payee, and the secret travels back from the payee to the payer.

Every hop uses the same $h$. Anyone who watches two channels and sees the same hash knows they carry the same payment, which defeats the onion routing that hides the path. Malavolta and others (NDSS 2019) also described the **wormhole attack**: two colluding nodes on a route pass $r$ between themselves around the honest nodes in between and collect those nodes' fees.

**Point time-locked contracts** (PTLCs) replace the hash by a point and the preimage by a discrete logarithm, and give each hop a different point. $C$'s invoice contains $Y = g^y$. $A$ chooses a blinding value $r_B$ and passes it to $B$ inside the onion. The hop from $B$ to $C$ is an adaptor pre-signature relative to $Y$, and the hop from $A$ to $B$ is one relative to $Y\,g^{r_B}$. When $C$ completes $B$'s pre-signature to collect its payment, the published signature reveals $y$ to $B$, who adds $r_B$ and completes $A$'s pre-signature. The two hops carry unrelated points, and $A$, who knows $r_B$, learns $y$ from $B$'s claim, which serves as a receipt.

![Three circles A, B and C from left to right. The channel from A to B is labelled Y times g to the r_B and the channel from B to C is labelled Y. A dashed arrow from A to B carries r_B, in the onion, and an arrow from C back to A across the top carries the invoice Y = g to the y. Below the channels, arrows run right to left: C claims, revealing y, and B claims with y + r_B. A note at the bottom says each hop is locked to a different point](figures/ptlc-route.svg)

*Figure 4. A two-hop PTLC. The locks differ per hop, so an observer cannot match the two channels.*

The program in the box runs this route with adaptor signatures in a larger toy group. Both claims verify, the two hops show different lock points, and $A$ recovers $y$ from the two values it holds.

<details><summary>Full program: a two-hop payment with point locks</summary>

```python title="ptlc.py"
# A pays C through B with point locks (PTLC) built from Schnorr adaptor
# signatures in the order-1019 subgroup modulo 2039. For learning only.
import hashlib, random
p, q, g = 2039, 1019, 4
rng = random.Random(2021)
H = lambda *xs: int(hashlib.sha256(repr(xs).encode()).hexdigest(), 16) % q

def presign(x, m, Y):                       # pre-signature locked to point Y
    k = rng.randrange(1, q); R = pow(g, k, p)
    return R * Y % p, (k + H(R * Y % p, m, pow(g, x, p)) * x) % q

def verify(pk, m, R2, s):                   # ordinary Schnorr verification
    return pow(g, s, p) == R2 * pow(pk, H(R2, m, pk), p) % p

y = rng.randrange(1, q); Y = pow(g, y, p)   # C's secret and invoice point
rB = rng.randrange(1, q)                    # blinding A sends B in the onion
lock_AB, lock_BC = Y * pow(g, rB, p) % p, Y
a, b = rng.randrange(1, q), rng.randrange(1, q)        # A's and B's keys
R_AB, t_AB = presign(a, "A pays B", lock_AB)
R_BC, t_BC = presign(b, "B pays C", lock_BC)
s_BC = (t_BC + y) % q                       # C claims with y, on chain
y_B = (s_BC - t_BC) % q                     # B extracts y from C's claim
s_AB = (t_AB + y_B + rB) % q                # and claims from A with y + rB
print("locks on the two hops:", lock_AB, lock_BC)
print("claims valid:", verify(pow(g, b, p), "B pays C", R_BC, s_BC),
      verify(pow(g, a, p), "A pays B", R_AB, s_AB))
print("A learns y:", (s_AB - t_AB - rB) % q == y)
```

```text id="ptlc-out"
locks on the two hops: 680 926
claims valid: True True
A learns y: True
```

</details>

Bitcoin gained Schnorr signatures with the Taproot upgrade (BIP 340 to BIP 342), activated in November 2021 at block 709,632, which made PTLCs possible on Bitcoin. As of December 2026 they were still not deployed on the public Lightning Network. The specification for simple taproot channels was merged in May 2026 and ships in LND and Eclair, but those channels still settle payments with HTLCs.

## Atomic swaps with adaptor signatures {#swaps}

The idea is clearest for two chains that both accept pre-signed transactions and time locks. Alice offers coin X for Bob's coin Z, and an adaptor signature makes the two payments depend on one secret. Neither trusts the other to pay second. Bob alone picks $y$ and tells Alice only $Y = g^y$. Each coin is first locked in an output that needs both parties to spend. Alice pre-signs the transaction that pays her coin X to Bob, relative to $Y$, and Bob pre-signs the transaction that pays his coin Z to Alice, relative to the same $Y$. Bob can claim coin X by adapting Alice's pre-signature with $y$, but publishing that signature puts $s$ on the chain of X, and Alice extracts $y = s - \tilde s$ and completes Bob's pre-signature to claim coin Z. Time locks give each side a refund path if the other stops halfway.

The asymmetry matters. If both parties knew $y$, either could complete both pre-signatures and take both coins; the swap is safe because only one party knows $y$ and must reveal it by claiming first. Apart from the time locks for refunds, the chains need no special support: the coupling between the two payments lives in the signatures.

For 1 BTC against 20 XMR the swap differs from this picture in two ways. Bitcoin and Monero use different groups, secp256k1 and the group of ed25519, so the protocol of Gugger (2020) needs a cross-group discrete-logarithm equality proof, following Noether's MRL-0010 note, showing that one secret underlies a point in each group. And Monero has no scripts or time locks, so it cannot carry a pre-signed transaction. Bob's secret $y$ is instead his share of the key that locks the monero, and the Bitcoin chain carries the pre-signature, the time locks and the refunds. The secret revealed by the bitcoin claim is one party's share of that Monero key, which hands the other party the whole key.

<Quiz id="q8" />

## A last exercise: one more blind Schnorr session {#last-exercise}

Run blind Schnorr again in the subgroup of order 11 modulo 23 with $g = 4$, $sk = 3$ and $pk = 18$. In this new session the signer picks a fresh $k = 2$, so $R = 16$, the user picks $\alpha = 2$ and $\beta = 4$, and the stand-in hash is $c' = 3$. Compute $R'$, the challenge $c$ the signer sees, the signer's $s$ and the final $s'$, and check the signature. Then find the $(\alpha, \beta)$ that would link this signature to the signing session of the [worked example](#blind-schnorr), where the signer sent $R = 12$ and answered $s = 7$ to $c = 8$.

> [!SOLUTION] Show solution
> 1. $g^{\alpha} = 4^2 = 16$ and $pk^{\beta} = 18^4 \bmod 23 = 4$, since $18^2 = 324 \equiv 2$ and $2^2 = 4$. So $R' = 16 \cdot 16 \cdot 4 = 1024 \equiv 12 \pmod{23}$.
> 2. The signer sees $c = c' + \beta = 3 + 4 = 7$ and answers $s = 2 + 7 \cdot 3 = 23 \equiv 1 \pmod{11}$.
> 3. The user's $s' = s + \alpha = 3$, and the signature is $(12, 3)$.
> 4. Check: $g^{3} = 64 \equiv 18 \pmod{23}$, and $R'\,pk^{c'} = 12 \cdot 18^3 \equiv 12 \cdot 13 = 156 \equiv 18 \pmod{23}$. Both sides equal 18.
> 5. For the earlier signing session, the linking pair is $\alpha = s' - s = 3 - 7 \equiv 7$ and $\beta = c - c' = 8 - 3 = 5$. Indeed $12 \cdot g^{7} \cdot pk^{5} = 12 \cdot 8 \cdot 3 = 288 \equiv 12 \pmod{23}$, which is $R'$. The signature fits the earlier signing session as well as the one that made it, which is what blindness means.
> 6. The signer needs a fresh $k$ in every signing session. Answering two different challenges with the same $k$ gives $s_1 - s_2 = (c_1 - c_2)\,sk$, which reveals $sk$.
