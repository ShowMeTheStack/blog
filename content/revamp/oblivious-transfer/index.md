---
title: "Oblivious Transfer"
slug: "oblivious-transfer"
date: "2026-12-24"
updated: "2026-12-24"
description: "The two-message primitive behind secure computation: what 1-out-of-2 oblivious transfer promises, Bellare-Micali OT from Diffie-Hellman with its two simulators, OT from public-key encryption, Naor-Pinkas batching, IKNP OT extension worked by hand, and random and correlated OT."
tags: [cryptography, oblivious-transfer, mpc, bellare-micali, ot-extension, iknp, random-ot, correlated-ot]
series: "cryptography"
series_order: 64
teaches: [crypto-ot-definition, crypto-ot-privacy-asymmetry, crypto-ot-completeness, crypto-ot-black-box-separation, crypto-bellare-micali-ot, crypto-ot-simulators, crypto-pke-based-ot, crypto-naor-pinkas-ot, crypto-ot-extension, crypto-iknp, crypto-random-ot, crypto-correlated-ot]
mentions: [crypto-rabin-ot, crypto-ddh, crypto-cdh, crypto-random-oracle-methodology, crypto-hashed-elgamal, crypto-prg, crypto-simulation-security, crypto-kos-consistency-check, crypto-gilboa-multiplication, crypto-beaver-triples, crypto-garbled-circuits]
prerequisites: [secret-sharing-and-the-mpc-problem, elgamal-and-hybrid-encryption, pseudorandomness, applications-of-hash-functions]
merged_from: []
---

A pharmacy server holds two discount codes, one for each of two loyalty tiers. A customer is entitled to exactly one of them and does not want the server to learn which tier she belongs to, because the tier reveals how much she spends. The server, for its part, will not hand over both codes. Oblivious transfer (OT) is the protocol that settles this: the customer receives the code she chose, the server learns nothing about her choice, and she learns nothing about the other code.

The problem looks narrow, but OT is enough to compute any function securely between two parties, and the protocols of the next chapters consume it by the million. This chapter defines OT precisely, builds it from the Diffie-Hellman problem and from public-key encryption, and then shows how a few hundred public-key OTs are stretched into millions of cheap ones.

**Prerequisites:** [the MPC problem and simulation-based security](/secret-sharing-and-the-mpc-problem), [the DDH and CDH problems](/elgamal-and-hybrid-encryption#assumptions), [pseudorandom generators](/pseudorandomness#prg) and [the random oracle model](/applications-of-hash-functions#random-oracle).

## What oblivious transfer promises {#definition}

Michael Rabin introduced the first form of oblivious transfer in 1981: the sender transmits one message, which arrives with probability 1/2, and the sender cannot tell whether it arrived. In 1985 Shimon Even, Oded Goldreich and Abraham Lempel defined the version that everything later uses, **1-out-of-2 OT**, written $\binom{2}{1}$-OT. The sender has two messages and the receiver picks one.

The cleanest way to state what it promises is to imagine a trusted box. The sender puts in two strings $m_0, m_1$, the receiver puts in a bit $b$, and the box hands $m_b$ to the receiver and nothing to the sender. A protocol is a secure OT if running it is as good as using the box.

![Three boxes. Top left, the sender holds m0 = PIN 4071 and m1 = PIN 9352. Top right, the receiver holds the bit b = 1. Arrows from both lead down to a trusted box labelled ideal OT in the middle; a third arrow leads from the box back up to the receiver, labelled m1. Two lines underneath say that the sender learns nothing about b and the receiver learns nothing about m0.](figures/ot-ideal.svg)

*Figure 1. The ideal 1-out-of-2 OT. A real protocol must give each party no more than this box gives it.*

> [!DEFINITION] 1-out-of-2 oblivious transfer
> The sender holds $m_0, m_1 \in \{0,1\}^\ell$ and the receiver holds $b \in \{0,1\}$. A protocol between them is a semi-honest secure $\binom{2}{1}$-OT if it has three properties.
>
> 1. **Correctness.** When both follow the protocol, the receiver outputs $m_b$.
> 2. **Receiver privacy.** There is an efficient simulator $\mathcal{S}_S$ which, given only $(m_0, m_1)$, produces output indistinguishable from the sender's view of the protocol (its inputs, its random choices and every message it receives).
> 3. **Sender privacy.** There is an efficient simulator $\mathcal{S}_R$ which, given only $(b, m_b)$, produces output indistinguishable from the receiver's view.

A simulator is a way of saying "this party could have written its own transcript". If the sender's view can be produced from $(m_0, m_1)$ alone, the view contains nothing about $b$ that the sender did not already have. The same idea defined zero knowledge in the chapter on [zero-knowledge proofs](/commitments-and-zero-knowledge-proofs#zk-goal).

The two privacy goals are not mirror images. Receiver privacy protects a single bit, so a protocol that leaks even a slight bias in $b$ fails it. Sender privacy protects an entire $\ell$-bit message $m_{1-b}$, which may be a 128-bit key. Against **malicious** parties, who may deviate from the protocol, the simulators get a harder job. A cheating receiver has no honest input $b$, so the simulator must extract from the receiver's messages which message it is effectively asking for, then hand it exactly that one. A cheating sender's simulator must likewise extract the pair $(m_0, m_1)$ that the sender effectively used.

<Quiz id="q1" />

## Why OT is complete and why it needs public-key work {#completeness}

A single OT already computes something useful. Suppose the sender holds a bit $a$ and the receiver a bit $b$, and they want $a \wedge b$. The sender offers $m_0 = 0$ and $m_1 = a$, and the receiver chooses with $b$:

| Receiver's $b$ | Message received | Equals $a \wedge b$ |
|---|---|---|
| 0 | $m_0 = 0$ | yes |
| 1 | $m_1 = a$ | yes |

The receiver learns $a \wedge b$, which is the output it is supposed to learn, and nothing more. When $b = 0$ it learns nothing about $a$, as it should, since the AND is then 0 regardless of $a$. The sender learns nothing.

Joe Kilian proved in 1988 that this is the start of something general: given OT as a black box, two parties can securely compute any function that has a polynomial-size circuit. OT is therefore **complete** for secure two-party computation. The protocols in the next chapters make this concrete. The garbled-circuit protocol uses one OT per input bit of the evaluator, and protocols in the style of Goldreich, Micali and Wigderson use OTs for every AND gate.

The price is that OT cannot come cheaply. Russell Impagliazzo and Steven Rudich showed in 1989 that key agreement cannot be built from one-way permutations, and hence from one-way functions, by any black-box construction. Since OT implies key agreement, OT cannot be built that way either: it needs an assumption of the public-key kind, such as the hardness of discrete logarithms. Symmetric primitives alone, the hashes and block ciphers that run at gigabytes per second, cannot give OT. The way around this, at the end of the chapter, is that only a fixed number of OTs need public-key work, and every further OT can be made from symmetric primitives.

<Quiz id="q2" />

## Bellare-Micali OT from Diffie-Hellman {#bellare-micali}

Mihir Bellare and Silvio Micali gave in 1989 an OT whose messages are Diffie-Hellman values. Work in a cyclic group $\mathbb{G} = \langle g \rangle$ of prime order $q$ in which discrete logarithms are hard, and let $H : \mathbb{G} \to \{0,1\}^\ell$ be a hash function, treated in the proofs as a random oracle. Everyone also knows a public group element $C$ whose discrete logarithm $\log_g C$ nobody knows. The usual way to get one is to hash a fixed public string, such as the protocol's name, into the group: the element is then a hash output that nobody chose.

1. **Receiver.** Pick $k$ uniformly from $\mathbb{Z}_q$. Set the key on the chosen side to $PK_b = g^k$, and the key on the other side to $PK_{1-b} = C \cdot g^{-k}$. The two keys always satisfy $PK_0 \cdot PK_1 = C$. Send only $PK_0$.
2. **Sender.** Compute $PK_1 = C \cdot PK_0^{-1}$. Pick $r_0, r_1$ uniformly from $\mathbb{Z}_q$ and send, for $i = 0$ and $i = 1$,

   $$
   \bigl(g^{r_i},\; m_i \oplus H(PK_i^{\,r_i})\bigr).
   $$

3. **Receiver.** Compute $(g^{r_b})^k = (g^k)^{r_b} = PK_b^{\,r_b}$, hash it and XOR it into the second component on side $b$ to recover $m_b$.

Each pair is a hashed ElGamal ciphertext of $m_i$ under the public key $PK_i$. The receiver knows the secret key $k$ of exactly one of them.

**A small example by hand.** Take $p = 23$ and the subgroup of order $q = 11$ generated by $g = 2$, which consists of the squares modulo 23. Its powers are

| $e$ | $2^e \bmod 23$ | $e$ | $2^e \bmod 23$ |
|---|---|---|---|
| 0 | 1 | 6 | 18 |
| 1 | 2 | 7 | 13 |
| 2 | 4 | 8 | 3 |
| 3 | 8 | 9 | 6 |
| 4 | 16 | 10 | 12 |
| 5 | 9 |  |  |

Let $C = 13$. The receiver wants $m_1$, so $b = 1$, and picks $k = 3$. Then $PK_1 = 2^3 = 8$. The inverse of 8 modulo 23 is 3, because $8 \cdot 3 = 24$, so $PK_0 = 13 \cdot 3 = 39 \equiv 16$, and the receiver sends 16. The sender recovers $PK_1 = 13 \cdot 16^{-1} = 13 \cdot 13 = 169 \equiv 8$, picks $r_0 = 5$ and $r_1 = 6$, and computes the two keys

$$
\begin{aligned}
PK_0^{\,r_0} &= 16^5 = 2^{20} = 2^{9} = 6,\\
PK_1^{\,r_1} &= 8^6 = 2^{18} = 2^{7} = 13,
\end{aligned}
$$

reducing exponents modulo 11. It sends $g^{r_0} = 9$ and $g^{r_1} = 18$ with the two masked messages. The receiver computes $18^3 = 2^{18} = 13$, the key on side 1, and unmasks $m_1$. To read $m_0$ it would need $16^5$ from $16$ and $9$, without knowing that $16 = 2^4$.

![A message-flow diagram with the receiver on the left and the sender on the right. The receiver, with b = 1 and k = 3, computes PK1 = 2 cubed = 8 and PK0 = C / PK1 = 16. An arrow to the right carries PK0 = 16. The sender, with r0 = 5 and r1 = 6 and C = 13, computes PK1 = C / PK0 = 8 and the keys 16 to the power 5 = 6 and 8 to the power 6 = 13. An arrow to the left carries 9 with m0 masked by H(6), and 18 with m1 masked by H(13). The receiver computes 18 cubed = 13 and unmasks m1.](figures/bellare-micali.svg)

*Figure 2. Bellare-Micali OT on the hand-sized group. One message from the receiver and one from the sender.*

The program runs the same example with SHA-256 as $H$ and two 8-byte messages, and checks the receiver's output. It is for learning only; real systems use a vetted library and a group of about $2^{256}$ elements. Its last line compares the sets of possible values of $PK_0$ for the two choices of $b$, which the next section explains.

```python title="bm_ot.py"
# Bellare-Micali oblivious transfer in the subgroup of order 11 modulo 23.
# For learning only; real systems use a vetted library and a 256-bit group.
import hashlib

p, q, g, C = 23, 11, 2, 13               # C is public; log_g C must stay unknown
assert hashlib.sha256(b"abc").hexdigest().startswith("ba7816bf")  # FIPS 180-2
H = lambda x: hashlib.sha256(str(x).encode()).digest()[:8]       # random oracle
xor = lambda a, c: bytes(u ^ v for u, v in zip(a, c))

m = (b"PIN 4071", b"PIN 9352")            # the sender's two messages
b, k = 1, 3                               # the receiver's choice and secret
PK = {b: pow(g, k, p), 1 - b: C * pow(g, -k, p) % p}
PK0 = PK[0]                               # the receiver sends only PK0
PK1 = C * pow(PK0, -1, p) % p             # the sender rebuilds PK1 = C / PK0
r = (5, 6)
keys = (pow(PK0, r[0], p), pow(PK1, r[1], p))
reply = [(pow(g, r[i], p), xor(m[i], H(keys[i]))) for i in (0, 1)]
print("receiver sends PK0 =", PK0, "; sender finds PK1 =", PK1)
print("sender keys", keys, "; sends g^r =", [x for x, _ in reply])
key = pow(reply[b][0], k, p)              # (g^r_b)^k = PK_b^r_b
print("receiver computes", key, "and reads", xor(reply[b][1], H(key)))
same = {pow(g, j, p) for j in range(q)} == {C * pow(g, -j, p) % p for j in range(q)}
print("PK0 has the same distribution for b = 0 and b = 1:", same)
```

```text id="bm-out"
receiver sends PK0 = 16 ; sender finds PK1 = 8
sender keys (6, 13) ; sends g^r = [9, 18]
receiver computes 13 and reads b'PIN 9352'
PK0 has the same distribution for b = 0 and b = 1: True
```

<Quiz id="q3" />

## Why Bellare-Micali is secure: two simulators {#bm-security}

**Receiver privacy is perfect.** Whatever $b$ is, $PK_0$ is a uniformly random group element. For $b = 0$ it is $g^k$ with $k$ uniform. For $b = 1$ it is $C \cdot g^{-k}$, and multiplying a uniform element by the fixed element $C$ gives a uniform element again. The sender sees only $PK_0$, so even a sender with unlimited computing power learns nothing about $b$. In the example, a receiver with $b = 0$ and $k = 4$ also sends $2^4 = 16$, the very message the receiver with $b = 1$ and $k = 3$ sent.

**Sender privacy rests on the CDH problem.** The receiver knows the discrete logarithm of exactly one key. To unmask $m_{1-b}$ it needs $H(PK_{1-b}^{\,r_{1-b}})$, and in the random oracle model the only way to get that value is to compute $PK_{1-b}^{\,r_{1-b}}$ from $g^{r_{1-b}}$ and $PK_{1-b}$. Computing it from those two values is exactly what the CDH assumption says is infeasible. Could the receiver instead choose both keys with known logarithms? If it knew $k_0 = \log_g PK_0$ and $k_1 = \log_g PK_1$, then $\log_g C = k_0 + k_1$, which nobody is supposed to know.

> [!THEOREM] Security of Bellare-Micali OT
> Let $H$ be a random oracle. If the CDH problem is hard in $\mathbb{G}$ (in particular, if DDH is hard, since DDH hardness implies CDH hardness) and nobody knows $\log_g C$, the Bellare-Micali protocol is a $\binom{2}{1}$-OT secure against semi-honest adversaries. Receiver privacy holds perfectly.

> [!PROOF]
> *Corrupt sender.* The simulator $\mathcal{S}_S$ gets $(m_0, m_1)$, picks the sender's random $r_0, r_1$ and outputs them with a uniform group element as $PK_0$. The sender's real view is exactly this distribution, as shown above, so the simulation is perfect.
>
> *Corrupt receiver.* The simulator $\mathcal{S}_R$ gets $(b, m_b)$. It picks $k$ and builds $PK_0$ as the honest receiver would. On side $b$ it outputs the real pair $(g^{r_b}, m_b \oplus H(PK_b^{\,r_b}))$. On side $1-b$ it outputs $g^{r}$ for a fresh $r$ and a uniformly random $\ell$-bit string in place of the masked $m_{1-b}$.
>
> The two views differ only if the receiver queries $H$ at the point $Z = PK_{1-b}^{\,r_{1-b}}$; until then, the random oracle's answer there is a uniform string that hides $m_{1-b}$ as a one-time pad. A receiver that queries $Z$ solves CDH. Given an instance $(X, Y) = (g^x, g^y)$, program the hash that produces $C$ to output $C = X$, and give the receiver $g^{r_{1-b}} = Y$. Then $PK_{1-b} = X g^{-k}$ and
>
> $$
> Z = (X g^{-k})^{y} = g^{xy} \cdot Y^{-k},
> $$
>
> so $g^{xy} = Z \cdot Y^{k}$. The reduction knows $k$, because a semi-honest receiver's random choices are part of its view, and it tries each $H$ query as $Z$.

**The pitfall: a known $\log_g C$.** If anyone can compute $c = \log_g C$, a receiver can pick $k_0$, set $k_1 = c - k_0$ and use $PK_0 = g^{k_0}$, $PK_1 = g^{k_1}$. Their product is still $C$, so the sender notices nothing, yet the receiver opens both messages. In the hand-sized group, the table above shows $13 = 2^7$, and the program does exactly this. In a real group of $2^{256}$ elements, the discrete logarithm of a hashed $C$ is out of reach; a $C$ chosen by one party, or by the protocol designer, has to be trusted not to come with its logarithm.

<details><summary>Full program</summary>

```python title="bm_cheat.py"
# What goes wrong in Bellare-Micali when someone knows c = log_g C.
# For learning only; in a real 256-bit group nobody can find c.
import hashlib

p, q, g, C = 23, 11, 2, 13
H = lambda x: hashlib.sha256(str(x).encode()).digest()[:8]
xor = lambda a, b: bytes(u ^ v for u, v in zip(a, b))

c = next(e for e in range(q) if pow(g, e, p) == C)  # easy only in a tiny group
k0 = 2
k1 = (c - k0) % q                         # PK0 * PK1 = g^(k0 + k1) = C still holds
PK0, PK1 = pow(g, k0, p), pow(g, k1, p)
print("log_g C =", c, "; PK0 =", PK0, "= g^%d" % k0, "; PK1 =", PK1, "= g^%d" % k1)

m, r = (b"PIN 4071", b"PIN 9352"), (5, 6)  # the honest sender, as before
reply = [(pow(g, r[i], p), xor(m[i], H(pow((PK0, PK1)[i], r[i], p)))) for i in (0, 1)]
for i, ki in ((0, k0), (1, k1)):
    print("opens m%d:" % i, xor(reply[i][1], H(pow(reply[i][0], ki, p))))
```

</details>

```text id="bm-cheat-out"
log_g C = 7 ; PK0 = 4 = g^2 ; PK1 = 9 = g^5
opens m0: b'PIN 4071'
opens m1: b'PIN 9352'
```

<Quiz id="q4" />

## OT from public-key encryption {#pke-ot}

Bellare-Micali is one case of a general recipe. Take any public-key encryption scheme in which a public key can be sampled **obliviously**, that is, produced without ever knowing a matching secret key. For ElGamal this is easy: a public key is just a group element $h$, and hashing a random string into the group gives one whose logarithm nobody has.

1. **Receiver.** Generate a real key pair $(pk_b, sk_b)$ and an oblivious key $pk_{1-b}$. Send $(pk_0, pk_1)$.
2. **Sender.** Send $c_0 = \mathrm{Enc}(pk_0, m_0)$ and $c_1 = \mathrm{Enc}(pk_1, m_1)$.
3. **Receiver.** Decrypt $c_b$ with $sk_b$.

The receiver's privacy rests on the two keys looking alike: a real ElGamal key $g^x$ and a hashed group element are both uniform in the group. The sender's privacy rests on the IND-CPA security of the scheme under $pk_{1-b}$, since the receiver holds no secret key for it. This construction, in which the receiver makes one real key and one obliviously sampled key, is usually credited to Gertner, Kannan, Malkin, Reingold and Viswanathan (2000), who studied exactly how OT and public-key encryption relate.

The construction is only semi-honest secure. A malicious receiver can ignore the instructions and generate both keys with secret keys, then decrypt both ciphertexts, and nothing in the messages shows it. Bellare-Micali closes this gap with the product constraint $PK_0 \cdot PK_1 = C$, which a receiver cannot meet with two known logarithms.

**The pitfall: a dummy key with a known exponent.** An implementer who samples the "oblivious" key as $g^z$ for a random $z$, because that is the usual way to make a group element, has written a protocol whose receiver can open both messages. Every correctness test still passes, because correctness only asks that $m_b$ arrive. The program shows an honest receiver, whose dummy key comes from hashing a label, next to a faulty one whose dummy key is $2^9 = 6$.

<details><summary>Full program</summary>

```python title="pke_ot.py"
# OT from hashed ElGamal: one real key pair and one key sampled with no secret.
# For learning only; real systems use a vetted library and a 256-bit group.
import hashlib

p, q, g = 23, 11, 2
H = lambda x: hashlib.sha256(str(x).encode()).digest()[:8]
xor = lambda a, b: bytes(u ^ v for u, v in zip(a, b))
enc = lambda pk, y, msg: (pow(g, y, p), xor(msg, H(pow(pk, y, p))))
dec = lambda sk, ct: xor(ct[1], H(pow(ct[0], sk, p)))


def oblivious_key(label):                 # a square mod p, with nobody knowing its log
    return pow(int.from_bytes(hashlib.sha256(label).digest(), "big") % p, 2, p)


m, b, x = (b"PIN 4071", b"PIN 9352"), 1, 4
for name, dummy in (("honest", oblivious_key(b"dummy key")), ("faulty", pow(g, 9, p))):
    pk = {b: pow(g, x, p), 1 - b: dummy}  # the faulty receiver knows log of dummy: 9
    ct = (enc(pk[0], 7, m[0]), enc(pk[1], 3, m[1]))
    print(name, "pk =", (pk[0], pk[1]), "opens m1:", dec(x, ct[1]), end="")
    if name == "faulty":
        print(" and m0:", dec(9, ct[0]), end="")
    print()
```

</details>

```text id="pke-out"
honest pk = (12, 16) opens m1: b'PIN 9352'
faulty pk = (6, 16) opens m1: b'PIN 9352' and m0: b'PIN 4071'
```

In this tiny group anyone could find that $12 = 2^{10}$, so the honest run is honest only in its procedure. In a group of $2^{256}$ elements, the logarithm of a hashed element is as hard to find as any other.

> [!DEEPER] Going deeper
> Even, Goldreich and Lempel's 1985 paper built its OT from a public-key scheme in a different shape, usually presented with a trapdoor permutation $f$. The sender picks $f$ and keeps the trapdoor. The receiver picks a random $x$, sends $y_b = f(x)$ and a uniformly random $y_{1-b}$, and so knows the preimage of only one of them. The sender inverts both and sends $m_i \oplus B(f^{-1}(y_i))$, where $B$ is a hard-core bit of $f$ (one message bit per OT). The receiver unmasks $m_b$ with $B(x)$. Here the sender holds the trapdoor, while in the key-pair recipe the receiver does.

<Quiz id="q5" />

## Batching with Naor-Pinkas {#naor-pinkas}

Count the work in Bellare-Micali. The sender computes $g^{r_0}$, $g^{r_1}$, $PK_0^{\,r_0}$ and $PK_1^{\,r_1}$, four exponentiations, and the receiver computes $g^k$ and $(g^{r_b})^k$, two more. An exponentiation in a 256-bit elliptic-curve group costs thousands of field multiplications, so six of them per transfer add up quickly.

Moni Naor and Benny Pinkas showed in 2001 how to share the sender's work across transfers. In their protocol the sender chooses one exponent $r$, publishes $g^r$ once, and computes $C^r$ once. For each transfer it computes only $PK_0^{\,r}$ and gets the other key by a division, since

$$
PK_1^{\,r} = \frac{C^r}{PK_0^{\,r}}.
$$

The pads hash the transfer number $j$ and the side $i$ together with the key, as $H(j, i, PK_i^{\,r})$, so that equal group elements in different places still give unrelated pads. The sender's cost drops from four exponentiations per transfer to one, and the total from six to three. The batching idea, that most of the public-key work can be done once and shared, also pointed the way to OT extension.

## How many OTs a computation needs {#cost}

Three exponentiations per OT would be fine if a protocol needed a few OTs. Secure computation needs far more. The standard Bristol-format circuit for AES-128, key schedule included, has 6800 AND gates, and a protocol that spends one OT per AND gate needs 6800 OTs to encrypt a single block; with six exponentiations each, that is 40800 exponentiations. Protocols for machine learning or database joins run into millions or billions of OTs.

Impagliazzo and Rudich rule out making all of these from symmetric primitives. The way out is to make a fixed number of OTs with public-key work and derive every further OT from them with symmetric primitives alone. This is **OT extension**. Donald Beaver showed in 1996 that it is possible, with a construction that used its primitives in a non-black-box way and was far too slow for practice. Ishai, Kilian, Nissim and Petrank (IKNP) gave the practical version in 2003, and later OT extensions refine its design.

## IKNP OT extension {#iknp}

The extension sender holds $m$ pairs of $\ell$-bit messages $(x_{j,0}, x_{j,1})$ for $j = 1, \dots, m$, and the extension receiver holds choice bits $r_1, \dots, r_m$. A security parameter $\kappa$, typically 128, fixes how many base OTs are needed. The idea is to run $\kappa$ base OTs **with the roles reversed** and then turn them, by a matrix transpose, into $m$ OTs in the original direction.

1. **Base OTs, reversed.** The receiver picks $\kappa$ pairs of short seeds $(k_{i,0}, k_{i,1})$. The sender picks a secret string $s \in \{0,1\}^\kappa$. In $\kappa$ base OTs the extension sender acts as receiver: in OT number $i$ it chooses with the bit $s_i$ and learns $k_{i,s_i}$.
2. **Expand and correct.** The receiver stretches each seed with a [pseudorandom generator](/pseudorandomness#prg) $G$ into $m$ bits. The stretched seeds are the columns of two $m \times \kappa$ bit matrices: column $i$ of $T^0$ is $G(k_{i,0})$ and column $i$ of $T^1$ is $G(k_{i,1})$. The receiver sends the **correction** matrix
   $$
   U = T^0 \oplus T^1 \oplus R,
   $$
   where row $j$ of $R$ is the bit $r_j$ repeated $\kappa$ times.
3. **The sender's matrix.** From its base OTs the sender knows column $i$ of $T^{s_i}$. It builds $Q$ column by column:
   $$
   Q_{*,i} = T^{s_i}_{*,i} \oplus s_i \, U_{*,i}.
   $$
   If $s_i = 0$ this is column $i$ of $T^0$. If $s_i = 1$ it is $T^1_{*,i} \oplus T^0_{*,i} \oplus T^1_{*,i} \oplus r$, which is column $i$ of $T^0$ XOR the column vector $r$. Read along rows, with $T = T^0$, both cases say
   $$
   Q_j = T_j \oplus (r_j \cdot s).
   $$
4. **Masked messages.** The sender sends, for each $j$,
   $$
   \begin{aligned}
   y_{j,0} &= x_{j,0} \oplus H(j, Q_j),\\
   y_{j,1} &= x_{j,1} \oplus H(j, Q_j \oplus s).
   \end{aligned}
   $$
5. **Output.** The receiver outputs $x_{j,r_j} = y_{j,r_j} \oplus H(j, T_j)$.

Everything rests on the relation $Q_j = T_j \oplus r_j s$. When $r_j = 0$, $T_j = Q_j$, and when $r_j = 1$, $T_j = Q_j \oplus s$, so the receiver always holds the input of the pad on its chosen side. The pad on the other side is $H(j, T_j \oplus s)$, and computing it needs $s$, which the receiver never sees. In the other direction, column $i$ of $U$ is masked by $G(k_{i,1-s_i})$, a seed the sender did not learn, so $U$ looks uniformly random to the sender and hides $r$.

![A message-flow diagram with the extension receiver on the left, holding choice bits r_j, and the extension sender on the right, holding a secret string s of kappa bits. First, the receiver has kappa seed pairs and the sender chooses one seed of each pair with its bit s_i, in kappa base OTs where the sender is the receiver. The receiver expands the seeds into T0 and T1 and sends U = T0 xor T1 xor R. The sender builds Q, whose row j equals T_j xor r_j times s. The sender sends x_j0 xor H(j, Q_j) and x_j1 xor H(j, Q_j xor s). The receiver opens the message on side r_j with H(j, T_j).](figures/iknp-flow.svg)

*Figure 3. IKNP OT extension. In the base OTs the extension receiver offers the seed pairs and the extension sender chooses with the bits of s, so seeds travel from left to right; everything after them is a PRG, XORs and hashes.*

The hash must hide the messages even though all the pads on side 1 use the same offset $s$. A random oracle does this, and IKNP name the weaker property they need **correlation robustness**: the values $H(j, Q_j \oplus s)$ look random even to someone who knows every $Q_j$, as long as $s$ is secret. The index $j$ inside the hash keeps two rows with equal $Q_j$ from getting equal pads.

## A hand-sized run: three columns and four OTs {#iknp-toy}

Take $\kappa = 3$ and $m = 4$, with the sender's secret $s = (1, 0, 1)$ and the receiver's choice bits $r = (1, 0, 1, 0)$. Suppose the base OTs and the PRG gave the receiver the rows of $T^0$ and $T^1$ in the first table. Rows with $r_j = 1$ have $R_j = 111$, the others $000$.

| $j$ | $T^0_j$ | $T^1_j$ | $r_j$ |
|---|---|---|---|
| 1 | 010 | 111 | 1 |
| 2 | 101 | 000 | 0 |
| 3 | 011 | 110 | 1 |
| 4 | 100 | 001 | 0 |

The second table lists the correction $U$ that the receiver sends, the sender's rows $Q_j$ and the shifted rows $Q_j \oplus s$. In the end the receiver opens $x_{1,1}$, $x_{2,0}$, $x_{3,1}$ and $x_{4,0}$.

| $j$ | $U_j$ | $Q_j$ | $Q_j \oplus s$ |
|---|---|---|---|
| 1 | 010 | 111 | 010 |
| 2 | 101 | 101 | 000 |
| 3 | 010 | 110 | 011 |
| 4 | 101 | 100 | 001 |

The sender builds $Q$ by columns. Since $s_1 = 1$, column 1 of $Q$ is column 1 of $T^1$ XOR column 1 of $U$, that is $1010 \oplus 0101 = 1111$. Since $s_2 = 0$, column 2 is column 2 of $T^0$, namely $1010$. Column 3, with $s_3 = 1$, is $1001 \oplus 0101 = 1100$. Reading these columns along the rows gives the $Q_j$ in the table.

Now check the relation row by row. Row 1 has $r_1 = 1$, so $Q_1$ should be $T^0_1 \oplus s = 010 \oplus 101 = 111$, and it is. Row 2 has $r_2 = 0$, so $Q_2 = T^0_2 = 101$. In rows 1 and 3 the receiver's $T^0_j$ equals $Q_j \oplus s$, so it can compute only the pad on side 1. In rows 2 and 4 it equals $Q_j$, so it can compute only the pad on side 0. The program repeats the computation and asserts the relation for every row.

<details><summary>Full program and its output</summary>

```python title="iknp_toy.py"
# The IKNP matrices for kappa = 3 columns and m = 4 extended OTs, by hand.
# For learning only; real OT extension uses kappa = 128 and a vetted library.
s = [1, 0, 1]                             # the extension sender's secret columns
r = [1, 0, 1, 0]                          # the extension receiver's choice bits
T0 = [[0, 1, 0], [1, 0, 1], [0, 1, 1], [1, 0, 0]]
T1 = [[1, 1, 1], [0, 0, 0], [1, 1, 0], [0, 0, 1]]
kappa, m = len(s), len(r)
show = lambda row: "".join(map(str, row))

# The receiver sends the correction U_j = T0_j xor T1_j xor (r_j, r_j, r_j).
U = [[T0[j][i] ^ T1[j][i] ^ r[j] for i in range(kappa)] for j in range(m)]
# Base OT i gave the sender column i of T^{s_i}; it adds s_i times column i of U.
Q = [[(T1 if s[i] else T0)[j][i] ^ (s[i] & U[j][i]) for i in range(kappa)] for j in range(m)]

for j in range(m):
    Qs = [Q[j][i] ^ s[i] for i in range(kappa)]
    assert Q[j] == [T0[j][i] ^ (s[i] & r[j]) for i in range(kappa)]  # Q_j = T_j xor s.r_j
    opens = 1 if T0[j] == Qs else 0       # which of Q_j, Q_j xor s the receiver holds
    print(f"row {j + 1}: U {show(U[j])}  Q {show(Q[j])}  Q^s {show(Qs)}"
          f"  T {show(T0[j])}  receiver opens m{opens} (r = {r[j]})")
```

```text id="iknp-toy-out"
row 1: U 010  Q 111  Q^s 010  T 010  receiver opens m1 (r = 1)
row 2: U 101  Q 101  Q^s 000  T 101  receiver opens m0 (r = 0)
row 3: U 010  Q 110  Q^s 011  T 011  receiver opens m1 (r = 1)
row 4: U 101  Q 100  Q^s 001  T 100  receiver opens m0 (r = 0)
```

</details>

In this small example $U_1 = U_3$ and $U_2 = U_4$ although $T^0$ differs in every row. In a real run the columns come from a PRG, and $U$ carries no visible pattern.

<Quiz id="q6" />

## IKNP at full size {#iknp-full}

The full program uses $\kappa = 128$ and $m = 1000$, with SHAKE128 as the PRG and SHA-256 as $H$. The base OTs are replaced by a one-line stand-in that hands over the chosen seed; in a deployment they would be Bellare-Micali or Naor-Pinkas OTs. Each column of a matrix is stored as one 1000-bit Python integer, and `row` reads out row $j$ as a 128-bit integer. The core is the four steps of the protocol:

```python id="iknp-core"
T0, T1 = [prg(a) for a, _ in seeds], [prg(b) for _, b in seeds]     # receiver
U = [T0[i] ^ T1[i] ^ rcol for i in range(KAPPA)]                    # receiver -> sender
Q = [prg(ot(seeds[i], s[i])) ^ (U[i] if s[i] else 0) for i in range(KAPPA)]  # sender
sent = [(xor(msgs[j][0], H(j, row(Q, j))), xor(msgs[j][1], H(j, row(Q, j) ^ sint)))
        for j in range(M)]                                          # sender -> receiver
T = [row(T0, j) for j in range(M)]
ok = sum(xor(sent[j][r[j]], H(j, T[j])) == msgs[j][r[j]] for j in range(M))
```

<details><summary>Full program</summary>

```python title="iknp.py"
# IKNP OT extension: 128 base OTs, run with the roles reversed, give 1000 OTs.
# For learning only; real systems use a vetted library (with the KOS check).
import hashlib, random

KAPPA, M, L = 128, 1000, 16               # base OTs, extended OTs, message bytes
rng = random.Random(2026)                 # a fixed seed, so every run is the same
prg = lambda seed: int.from_bytes(hashlib.shake_128(seed).digest(M // 8), "big")
H = lambda j, q: hashlib.sha256(j.to_bytes(4, "big") + q.to_bytes(16, "big")).digest()[:L]
xor = lambda a, b: bytes(u ^ v for u, v in zip(a, b))
row = lambda cols, j: sum(((c >> j) & 1) << i for i, c in enumerate(cols))
ot = lambda pair, choice: pair[choice]    # stand-in for one public-key base OT

msgs = [(rng.randbytes(L), rng.randbytes(L)) for _ in range(M)]     # sender's pairs
r = [rng.getrandbits(1) for _ in range(M)]                          # receiver's bits
s = [rng.getrandbits(1) for _ in range(KAPPA)]                      # sender's secret
seeds = [(rng.randbytes(16), rng.randbytes(16)) for _ in range(KAPPA)]  # receiver's
rcol, sint = sum(b << j for j, b in enumerate(r)), sum(b << i for i, b in enumerate(s))

T0, T1 = [prg(a) for a, _ in seeds], [prg(b) for _, b in seeds]     # receiver
U = [T0[i] ^ T1[i] ^ rcol for i in range(KAPPA)]                    # receiver -> sender
Q = [prg(ot(seeds[i], s[i])) ^ (U[i] if s[i] else 0) for i in range(KAPPA)]  # sender
sent = [(xor(msgs[j][0], H(j, row(Q, j))), xor(msgs[j][1], H(j, row(Q, j) ^ sint)))
        for j in range(M)]                                          # sender -> receiver
T = [row(T0, j) for j in range(M)]
ok = sum(xor(sent[j][r[j]], H(j, T[j])) == msgs[j][r[j]] for j in range(M))
other = sum(xor(sent[j][1 - r[j]], H(j, T[j])) == msgs[j][1 - r[j]] for j in range(M))
leak = sum(xor(sent[j][1 - r[j]], H(j, T[j] ^ sint)) == msgs[j][1 - r[j]] for j in range(M))
print(f"{KAPPA} base OTs, {M} extended OTs: receiver gets its choice in {ok}")
print(f"other message opened with T_j: {other}; with T_j xor s (s leaked): {leak}")
print(f"bytes sent: U {KAPPA * M // 8}, masked pairs {2 * L * M}")
```

</details>

```text id="iknp-out"
128 base OTs, 1000 extended OTs: receiver gets its choice in 1000
other message opened with T_j: 0; with T_j xor s (s leaked): 1000
bytes sent: U 16000, masked pairs 32000
```

The receiver gets its chosen message in all 1000 transfers and, using its own $T_j$, opens none of the others. The second count shows why $s$ must stay with the sender: a receiver that learned $s$ would open every other message too.

**What an extended OT costs.** After the $\kappa$ base OTs, each further OT costs the receiver $2\kappa$ bits of PRG output, $\kappa$ bits of $U$ to send and one hash, and the sender $\kappa$ bits of PRG output, two hashes and $2\ell$ bits to send. The slogan "an extra OT costs one hash" leaves out the PRG and the correction, and the correction dominates the traffic. In the program, $U$ is 16000 bytes against 32000 bytes of masked 16-byte messages. For a million OTs with $\kappa = 128$, $U$ alone is $128 \times 10^6$ bits, or 16 MB, while the public-key work stays at 128 base OTs: 768 exponentiations with Bellare-Micali, against 6000000 for a million Bellare-Micali OTs.

**Semi-honest only.** IKNP as described assumes the receiver builds $U$ honestly. A malicious receiver can use a different choice bit in different columns of row $j$, sending $U_j = T^0_j \oplus T^1_j \oplus v$ for a vector $v$ that is not all zeros or all ones. Then $Q_j = T_j \oplus (s \wedge v)$ depends on individual bits of $s$, and a receiver that can test guesses about these pads learns $s$ a few bits at a time, after which it opens everything. Keller, Orsini and Scholl (KOS, 2015) added a cheap consistency check, in which the receiver sends a random linear combination of its rows and choice bits that the sender checks against its own rows of $Q$, and obtained malicious security at almost the cost of the semi-honest protocol.

<Quiz id="q7" />

## Random OT and correlated OT {#rot-cot}

Many protocols do not need OTs of chosen messages. Two weaker forms are cheaper and enough for them.

**Random OT.** The functionality picks the messages itself: the sender receives two random strings $(x_0, x_1)$, and the receiver, with choice bit $c$, receives $x_c$. IKNP gives random OTs for free by skipping step 4: set $x_{j,0} = H(j, Q_j)$ and $x_{j,1} = H(j, Q_j \oplus s)$, and the receiver's output is $H(j, T_j)$. The sender sends nothing at all.

Donald Beaver showed in 1995 that random OTs computed in advance turn into OTs of chosen messages with one extra round of XORs. When the real inputs $m_0, m_1$ and $b$ arrive:

1. The receiver sends $d = b \oplus c$.
2. The sender sends $y_0 = m_0 \oplus x_d$ and $y_1 = m_1 \oplus x_{1-d}$.
3. The receiver outputs $y_b \oplus x_c$.

Side $b$ is masked by $x_{b \oplus d} = x_c$, which the receiver holds, while the other side is masked by the string it lacks. The bit $d$ tells the sender nothing about $b$, because $c$ was a uniform bit the sender never saw. For example, with $(x_0, x_1) = (6, 11)$ and $c = 1$, the receiver holds 11. When it wants $m_0$ from $(m_0, m_1) = (3, 9)$, it sends $d = 1$, gets $y_0 = 3 \oplus 11 = 8$ and $y_1 = 9 \oplus 6 = 15$, and outputs $8 \oplus 11 = 3$. The program checks every combination of 4-bit values.

```python title="rot_to_ot.py"
# Beaver's trick: a precomputed random OT becomes an OT of chosen messages.
# For learning only; real systems use a vetted library.
from itertools import product


def online(x, c, xc, m, b):
    """x = (x0, x1) and c, xc = x[c] come from the random OT; m and b are the real inputs."""
    d = b ^ c                             # receiver -> sender: hides b because c is random
    y = (m[0] ^ x[d], m[1] ^ x[1 - d])    # sender -> receiver: y_i = m_i xor x_(i xor d)
    return d, y, y[b] ^ xc                # the receiver unmasks y_b with its x_c


d, y, out = online((6, 11), 1, 11, (3, 9), 0)
print(f"example: d = {d}, y = {y}, receiver outputs {out}")
cases = 0
for x0, x1, m0, m1 in product(range(16), repeat=4):
    for c, b in product((0, 1), repeat=2):
        assert online((x0, x1), c, (x0, x1)[c], (m0, m1), b)[2] == (m0, m1)[b]
        cases += 1
print("correct in all", cases, "cases of 4-bit values")
```

```text id="rot-out"
example: d = 1, y = (8, 15), receiver outputs 3
correct in all 262144 cases of 4-bit values
```

This split is how deployed protocols use OT: the expensive part runs before the inputs are known, and the online phase costs a few XORs.

**Correlated OT.** Here the sender fixes a function $f$, receives a random $x_0$, and the receiver gets $x_0$ if $b = 0$ and $f(x_0)$ if $b = 1$. Almost always $f(x) = x \oplus \Delta$ for a fixed secret $\Delta$. IKNP produces exactly this before hashing: the sender holds $Q_j$, the receiver holds $T_j = Q_j \oplus r_j s$, and the correlation is $\Delta = s$. Correlated OT is the raw material for multiplying secret values, and in particular for the Beaver triples of the preprocessing protocols, an approach that goes back to Niv Gilboa's two-party multiplication of 1999 and is used by the MASCOT protocol of 2016.

> [!DEEPER] Going deeper
> Gilboa's multiplication uses one correlated OT per bit, with an additive correlation. The sender holds $a$, the receiver holds $b$, and they want additive shares of $ab$ modulo $2^n$. For each bit position $i$, the sender picks a random $u_i$ and offers $(u_i,\; u_i + 2^i a)$; the receiver chooses with bit $b_i$ of $b$ and gets $u_i + b_i 2^i a$. Summing, the receiver holds $\sum_i u_i + ab$ and the sender takes $-\sum_i u_i$ as its share.
>
> With $n = 3$, $a = 5$ and $b = 6$, whose bits from the lowest are 0, 1, 1, let the sender pick $u = (3, 7, 1)$. The offers are $(3, 0)$, $(7, 1)$ and $(1, 5)$ modulo 8, since $3 + 5 = 8$, $7 + 10 = 17$ and $1 + 20 = 21$. The receiver takes 3, 1 and 5, which sum to $9 \equiv 1$. The sender's share is $-(3 + 7 + 1) = -11 \equiv 5$. The shares add to $1 + 5 = 6$, and indeed $ab = 30 \equiv 6 \pmod{8}$.

<Quiz id="q8" />

## A last exercise {#last-exercise}

Run Bellare-Micali in the group of order 11 modulo 23 with $g = 2$ and $C = 13$, this time with the receiver choosing $b = 0$ and $k = 2$; the sender again uses $r_0 = 5$ and $r_1 = 6$. Compute $PK_0$, $PK_1$, both keys and the value the receiver computes. Which key can it not compute, and which CDH instance does that key solve?

> [!SOLUTION] Show solution
> 1. With $b = 0$, $PK_0 = g^k = 2^2 = 4$, and the receiver sends 4.
> 2. $PK_1 = C \cdot PK_0^{-1}$. The inverse of 4 modulo 23 is 6, since $4 \cdot 6 = 24$. So $PK_1 = 13 \cdot 6 = 78 \equiv 9$. Check: $4 \cdot 9 = 36 \equiv 13 = C$.
> 3. The sender's keys are
>
>    $$
>    \begin{aligned}
>    PK_0^{\,r_0} &= 4^5 = 2^{10} = 12,\\
>    PK_1^{\,r_1} &= 9^6 = 2^{30} = 2^{8} = 3,
>    \end{aligned}
>    $$
>
>    using $9 = 2^5$ and $30 \bmod 11 = 8$. It sends $g^{r_0} = 2^5 = 9$ and $g^{r_1} = 2^6 = 18$ with the masked messages.
> 4. The receiver computes $(g^{r_0})^k = 9^2 = 81 \equiv 12$, the key on side 0, and unmasks $m_0$.
> 5. It cannot compute the key 3 on side 1. Getting it from $g^{r_1} = 18$ and $PK_1 = 9$, without knowing either exponent, is the CDH problem for the pair $(2^6, 2^5)$, whose answer is $2^{30} = 3$. Here the receiver could read $9 = 2^5$ off the table; in a group of $2^{256}$ elements it could not.

The [next chapter](/garbled-circuits-in-depth) puts these OTs to work: in a garbled circuit, the evaluator obtains the wire labels for its own input bits through one OT per bit, and OT extension is what makes circuits with thousands of inputs affordable.
