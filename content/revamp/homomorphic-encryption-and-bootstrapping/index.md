---
title: "Homomorphic Encryption and Gentry's Bootstrapping"
slug: "homomorphic-encryption-and-bootstrapping"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a server can compute on data it cannot read: what fully homomorphic encryption must guarantee, the one-operation schemes RSA, ElGamal and Paillier, the noise in lattice ciphertexts and the depth limit it sets, and Gentry's bootstrapping, which refreshes a ciphertext by decrypting it under encryption."
tags: [cryptography, homomorphic-encryption, fhe, paillier, elgamal, lwe, noise, bootstrapping, circular-security]
series: "cryptography"
series_order: 68
teaches: [crypto-outsourced-computation, crypto-homomorphic-encryption, crypto-fhe-definition, crypto-fhe-compactness, crypto-fhe-vs-mpc, crypto-partially-homomorphic-encryption, crypto-paillier, crypto-somewhat-homomorphic-encryption, crypto-fhe-noise-growth, crypto-relinearization, crypto-multiplicative-depth, crypto-bootstrapping, crypto-bootstrappable-scheme, crypto-squashing, crypto-circular-security]
mentions: [crypto-textbook-rsa, crypto-rsa-oaep, elgamal-encryption, exponential-elgamal, ciphertext-rerandomisation, ddh-assumption, crypto-ind-cpa, crypto-ind-cca, qc-lwe-problem, qc-regev-encryption, crypto-garbled-circuits, crypto-secret-sharing-mpc, intel-sgx, amd-sev]
prerequisites: [rsa, attacks-on-textbook-rsa-and-oaep, indistinguishability-and-unforgeability, elgamal-and-hybrid-encryption, garbled-circuits-in-depth, secret-sharing-based-mpc-and-spdz]
merged_from: []
---

In 1978, the year RSA appeared in print, Rivest and Adleman wrote a paper with Michael Dertouzos that asked for something stranger: encryption functions under which a computer could operate on data while it stayed encrypted. They called them privacy homomorphisms. Picture a hospital that sends encrypted patient records to a cloud service. The service runs a diagnostic model on the ciphertexts and sends back an encrypted risk score that only the hospital can decrypt. The service has done the work and has learned nothing about any patient.

The question stayed open for about 30 years, until Craig Gentry answered it in 2009 with a scheme that can evaluate any computation on encrypted data. The first implementation, by Gentry and Halevi, took about 30 minutes to refresh one ciphertext. Since that scheme refreshes roughly once per logic gate, the cost is often quoted as half an hour per logic gate. Years of later work have made the idea practical for many tasks, and libraries such as Microsoft SEAL and OpenFHE implement it. This chapter builds up the ideas behind Gentry's result: what the definition has to demand, the older schemes that support a single operation, the noise that limits lattice schemes, and the bootstrapping trick that removes the limit.

**Prerequisites:** [textbook RSA](/rsa) and [its malleability](/attacks-on-textbook-rsa-and-oaep#malleability), [IND-CPA](/indistinguishability-and-unforgeability#ind-cpa) and [IND-CCA](/indistinguishability-and-unforgeability#ind-cca), [ElGamal](/elgamal-and-hybrid-encryption#scheme), [Regev's encryption scheme](/learning-with-errors#regev-encryption) from the quantum-computing series, and the MPC chapters on [garbled circuits](/garbled-circuits-in-depth) and [secret-sharing MPC](/secret-sharing-based-mpc-and-spdz).

## Computing on data you cannot read {#outsourcing}

Three situations show what is wanted. A genetics company would like to give each customer a disease-risk score computed from their genome, and its customers would rather the company never held the genome. A group of banks would like to search their pooled transaction logs for fraud patterns without showing one another their customers' payments. A defence agency would like to train a model on classified data using rented cloud processors.

Today the usual answer is trust. Data is encrypted while it is stored (with AES) and while it travels (with TLS), but the provider decrypts it inside its own machines in order to compute on it. Trust can fail in several ways:

- an insider with access to the servers reads the data;
- a bug in the operating system or the hypervisor exposes one customer's memory to another;
- a court or a government compels the provider to hand the data over;
- a hardware enclave meant to protect the computation leaks it. [Intel SGX](/intel-sgx-enclaves-and-measurement) and [AMD SEV](/confidential-vms-amd-sev) shrink the set of components that must be trusted, but they still rely on the hardware, and both have been broken: Foreshadow (2018) extracted secrets from SGX enclaves through a transient-execution [side channel](/side-channel-fundamentals), and SEVered (2018) recovered the memory of SEV-protected virtual machines through a malicious hypervisor.

"Encrypted at rest and in transit" therefore says nothing about the moment of computation. The goal of **outsourced computation** is to keep the data secret even from the people who operate the server. The client encrypts its input $m$ and sends the ciphertext. The server runs an evaluation algorithm $\mathsf{Eval}$ on a description of the function $f$ and the ciphertext, and returns a ciphertext that decrypts to $f(m)$:

$$
\mathsf{Dec}\bigl(sk,\ \mathsf{Eval}(pk, f, \mathsf{Enc}(pk, m))\bigr) = f(m).
$$

![Four boxes. On the left, the client encrypts m into c and later decrypts c prime to get f of m. On the right, inside a dashed red border labelled untrusted server, one box receives c and sees only ciphertext, and a second box computes c prime as Eval of pk, f and c. Arrows carry c from the client to the server and c prime back. A note at the bottom says the secret key sk never leaves the client.](figures/outsourcing.svg)

*Figure 1. Outsourced computation: the server computes on ciphertexts only, and the secret key stays with the client.*

### Malleability on purpose {#malleability}

AES behaves like a pseudorandom permutation. Change one byte of a ciphertext and the whole decrypted block turns into unrelated bytes, and there is no operation on two AES ciphertexts that matches adding the two plaintexts. For ordinary encryption this is exactly what we want.

A scheme is **malleable** if anyone can turn a ciphertext of $m$ into a ciphertext of a related message $f(m)$ without the key. Malleability usually counts as a break, because it enables chosen-ciphertext attacks: the attacker transforms the ciphertext it cannot read, gets the transformed one decrypted, and undoes the transformation. IND-CCA2 security implies non-malleability, and the [multiplication attack on textbook RSA](/attacks-on-textbook-rsa-and-oaep#malleability) is the classic example.

Homomorphic encryption makes a scheme malleable on purpose, for a chosen family of operations. The consequence is that a homomorphic scheme can never be IND-CCA2 secure: given the challenge $c$, the attacker computes a ciphertext $c'$ of a related message with $\mathsf{Eval}$, asks the decryption oracle about $c' \ne c$, and inverts the relation. Homomorphic schemes therefore aim at IND-CPA security, which protects against a passive adversary who sees ciphertexts but cannot have chosen ones decrypted. IND-CPA forces encryption to be randomised, and one might expect randomness to wipe out every algebraic pattern. It need not: ElGamal and Paillier, below, are IND-CPA secure and homomorphic.

<Quiz id="q1" />

### What fully homomorphic means {#fhe-definition}

> [!DEFINITION] FHE, informally
> A public-key encryption scheme $(\mathsf{KeyGen}, \mathsf{Enc}, \mathsf{Dec})$ together with an algorithm $\mathsf{Eval}$, which takes the public key, a circuit $C$ and ciphertexts, such that:
> - **Correctness:** for every circuit $C$ the scheme supports, every key pair $(pk, sk) \leftarrow \mathsf{KeyGen}(1^\lambda)$ and every vector of plaintexts $\mathbf{m}$, $\mathsf{Dec}(sk, \mathsf{Eval}(pk, C, \mathsf{Enc}(pk, \mathbf{m}))) = C(\mathbf{m})$.
> - **Compactness:** every ciphertext that $\mathsf{Eval}$ outputs is bounded in size by a fixed function of $\lambda$ and of the number of output bits of $C$, however large $C$ itself is.
> - **Security:** the underlying scheme $(\mathsf{KeyGen}, \mathsf{Enc}, \mathsf{Dec})$ resists chosen-plaintext attacks in the IND-CPA sense.
>
> The scheme is *fully* homomorphic when it supports every circuit.

Functions are given as circuits: arithmetic circuits built from additions and multiplications over the plaintext ring, or Boolean circuits of XOR and AND gates. Over bits the two pictures agree, since XOR is addition modulo 2 and AND is multiplication modulo 2, and XOR, AND and the constant 1 together express every Boolean function. A scheme that can add and multiply ciphertexts without limit can therefore compute anything.

Compactness looks like a technicality, yet without it the definition is empty. Here is a cheating scheme: $\mathsf{Eval}$ attaches a description of $C$ to the input ciphertexts and returns the bundle, and $\mathsf{Dec}$ decrypts the inputs and runs $C$ itself. It is correct and as secure as the base scheme, but the server has done no work and the client does all of it. The bundle grows with $C$, so compactness rules the cheat out.

The previous chapters solved related problems with interaction. A [garbled circuit](/garbled-circuits-in-depth) also lets one party compute on another party's secret input, but it is as large as the circuit it encodes, and the evaluator's work grows with the circuit, so garbled circuits are not compact. [Secret-sharing MPC](/secret-sharing-based-mpc-and-spdz) needs every party online, exchanging messages for each layer of multiplications. A rule of thumb follows. FHE fits a large computation on a small input with a small output, done by one server, such as a big model applied to one patient's record. MPC fits several parties who each hold part of the input and are willing to interact.

<Quiz id="q2" />

## One operation at a time: RSA and ElGamal {#partially-homomorphic}

A **partially homomorphic** scheme supports one operation on ciphertexts, as often as you like. These schemes came long before FHE and are still used wherever one operation is enough.

**Textbook RSA multiplies.** With public key $(N, e)$ and $\mathsf{Enc}(m) = m^e \bmod N$,

$$
\begin{aligned}
\mathsf{Enc}(m_1)\,\mathsf{Enc}(m_2) &= m_1^e\, m_2^e \\
&= (m_1 m_2)^e \\
&\equiv \mathsf{Enc}(m_1 m_2) \pmod N .
\end{aligned}
$$

Take $N = 33 = 3 \cdot 11$, $e = 3$ and $d = 7$; this works because $\varphi(N) = 20$ and $3 \cdot 7 = 21 \equiv 1 \pmod{20}$. Encrypting $m_1 = 4$ gives $4^3 = 64 \equiv 31$, and encrypting $m_2 = 5$ gives $5^3 = 125 \equiv 26$. Anyone can multiply the ciphertexts: $31 \cdot 26 = 806 \equiv 14 \pmod{33}$. The key holder decrypts $14^7 \bmod 33 = 20$, which is $4 \cdot 5$.

This homomorphism is the same malleability that chosen-ciphertext attacks exploit, and textbook RSA is deterministic, so it is not even IND-CPA secure. RSA-OAEP, specified in PKCS #1 v2.2 (RFC 8017), mixes randomness and redundancy into the message before exponentiating. The product of two OAEP ciphertexts decrypts to a value whose padding is invalid, so the multiplicative structure is destroyed, as intended.

**ElGamal multiplies too.** In a group generated by $g$ of prime order, with public key $h = g^x$, ElGamal encrypts $m$ as $(g^r, m h^r)$ for a random $r$. Multiplying two ciphertexts component by component gives

$$
\begin{aligned}
&(g^{r_1} g^{r_2},\ m_1 h^{r_1} \cdot m_2 h^{r_2}) \\
&\quad = (g^{r_1 + r_2},\ m_1 m_2\, h^{r_1 + r_2}),
\end{aligned}
$$

an encryption of $m_1 m_2$ with randomness $r_1 + r_2$. That randomness is uniform if either input's randomness was, but whoever created the inputs knows $r_1 + r_2$ and can recognise the product. When unlinkability matters, the server [re-randomises](/elgamal-and-hybrid-encryption#malleability) by multiplying with a fresh encryption of 1, the pair $(g^{r'}, h^{r'})$. Under the DDH assumption ElGamal achieves IND-CPA security, and its homomorphism costs only IND-CCA security. Whether a scheme is "safe" depends on the adversary you have in mind.

```python title="rsa_elgamal.py"
# Textbook RSA and ElGamal: multiplying ciphertexts multiplies plaintexts.
# A learning toy with tiny numbers; real systems use a vetted library.
N, e, d = 33, 3, 7                     # N = 3 * 11, phi(N) = 20, 3 * 7 = 21
assert e * d % 20 == 1
c1, c2 = pow(4, e, N), pow(5, e, N)
prod = c1 * c2 % N
print("RSA:     Enc(4) =", c1, " Enc(5) =", c2, " product =", prod)
print("         Dec(product) =", pow(prod, d, N), " 4 * 5 =", 4 * 5)

p, g, x = 23, 4, 6                     # g = 4 has order 11 mod 23
h = pow(g, x, p)                       # public key h = g^x


def enc(m, r):
    return (pow(g, r, p), m * pow(h, r, p) % p)


def dec(c):
    return c[1] * pow(c[0], -x, p) % p


a, b = enc(3, 3), enc(6, 5)
ab = (a[0] * b[0] % p, a[1] * b[1] % p)
print("ElGamal: Enc(3) =", a, " Enc(6) =", b, " product =", ab)
print("         Dec(product) =", dec(ab), " same as Enc(18, r = 3 + 5)?", ab == enc(18, 8))
```

```text output-of="rsa_elgamal"
RSA:     Enc(4) = 31  Enc(5) = 26  product = 14
         Dec(product) = 20  4 * 5 = 20
ElGamal: Enc(3) = (18, 1)  Enc(6) = (12, 8)  product = (9, 8)
         Dec(product) = 18  same as Enc(18, r = 3 + 5)? True
```

The ElGamal half works in the subgroup of order 11 inside $\mathbb{Z}_{23}^*$, and its messages 3 and 6 lie in that subgroup, as the security proof requires. The product of the two ciphertexts is exactly the ciphertext that encrypting 18 with $r = 8$ would produce. The [exponential ElGamal](/elgamal-and-hybrid-encryption#exponential) chapter shows how moving the message into the exponent turns this multiplication into addition.

## Paillier: adding under encryption {#paillier}

Pascal Paillier published in 1999 the scheme that became the standard example of additive homomorphism. It works modulo $N^2$ for an RSA-style modulus $N$.

> [!DEFINITION] Paillier's scheme
> - **KeyGen:** primes $p$, $q$ with $\gcd(N, \varphi(N)) = 1$ for $N = pq$. The public key is $(N, g)$ with $g = N + 1$ (in general any $g \in \mathbb{Z}_{N^2}^*$ whose order is a multiple of $N$). The secret key is $\lambda = \mathrm{lcm}(p - 1, q - 1)$ together with $\mu = L(g^\lambda \bmod N^2)^{-1} \bmod N$, where $L(u) = (u - 1)/N$.
> - **Enc:** for $m \in \mathbb{Z}_N$ pick a random $r \in \mathbb{Z}_N^*$ and output $c = g^m r^N \bmod N^2$.
> - **Dec:** $m = L(c^\lambda \bmod N^2) \cdot \mu \bmod N$.

Its security rests on the Decisional Composite Residuosity assumption: without the factors of $N$, the $N$-th powers $r^N \bmod N^2$ cannot be told apart from random elements of $\mathbb{Z}_{N^2}^*$. Under that assumption the scheme is IND-CPA secure.

> [!PROOF]
> By the binomial theorem, $(1 + N)^m = 1 + mN + \binom{m}{2} N^2 + \dots \equiv 1 + mN \pmod{N^2}$. Every element of $\mathbb{Z}_{N^2}^*$ raised to the power $N\lambda$ gives 1, because the exponent of that group, $\mathrm{lcm}(p(p-1), q(q-1))$, divides $N\lambda$. Hence
>
> $$
> \begin{aligned}
> c^\lambda &= (1 + N)^{m\lambda}\, r^{N\lambda} \\
> &\equiv 1 + m\lambda N \pmod{N^2},
> \end{aligned}
> $$
>
> so $L(c^\lambda \bmod N^2) = m\lambda \bmod N$. The same computation with $m = 1$ gives $L(g^\lambda \bmod N^2) = \lambda \bmod N$, so $\mu = \lambda^{-1} \bmod N$, and multiplying by $\mu$ leaves $m$.

$L$ is an exact integer division. The number $u - 1$ is a multiple of $N$, and dividing it by $N$ is ordinary division of integers; it cannot be done as multiplication by an inverse, because $N$ has no inverse modulo $N^2$.

**The homomorphisms.** For ciphertexts $c_1$, $c_2$ of $m_1$, $m_2$ and a known integer $k$,

$$
\begin{aligned}
c_1 c_2 &= g^{m_1 + m_2} (r_1 r_2)^N \bmod N^2, \\
c_1^{\,k} &= g^{k m_1} (r_1^{\,k})^N \bmod N^2 .
\end{aligned}
$$

Multiplying ciphertexts adds plaintexts, and raising a ciphertext to a known power $k$ multiplies its plaintext by $k$. Both results are taken modulo $N$. What Paillier cannot do is multiply two ciphertexts: no known operation on $c_1$ and $c_2$ alone produces an encryption of $m_1 m_2$.

**An encrypted tally.** Each voter encrypts a ballot $b_i \in \{0, 1\}$. The tally server multiplies all the ballots, $C = \prod_i c_i \bmod N^2$, which encrypts $\sum_i b_i \bmod N$, the number of yes votes. The authority holding the key decrypts only $C$, so no single ballot is ever decrypted, and the server that does the counting holds no key at all. The count is exact as long as there are fewer voters than $N$. A real election also needs each voter to prove that the ballot encrypts 0 or 1, which an [OR proof](/sigma-protocols-and-bulletproofs#or) provides. Helios, the best-known deployed system that tallies homomorphically, uses exponential ElGamal for this rather than Paillier.

```python title="paillier.py"
# Paillier with p = 11, q = 13: multiplying ciphertexts adds plaintexts.
# A learning toy with tiny numbers; real systems use a vetted library.
from math import gcd, lcm

p, q = 11, 13
N, N2 = p * q, (p * q) ** 2
g, lam = N + 1, lcm(p - 1, q - 1)
L = lambda u: (u - 1) // N            # exact integer division
mu = pow(L(pow(g, lam, N2)), -1, N)
print("N =", N, " N^2 =", N2, " lambda =", lam, " mu =", mu)

def enc(m, r):                        # r must be a unit mod N
    assert gcd(r, N) == 1
    return pow(g, m, N2) * pow(r, N, N2) % N2

def dec(c):
    return L(pow(c, lam, N2)) * mu % N

ballots, rs = [1, 0, 1, 1, 0, 1, 1], [2, 3, 5, 7, 8, 9, 10]
C = 1
for b, r in zip(ballots, rs):         # the server multiplies, holding no key
    C = C * enc(b, r) % N2
print("tally ciphertext", C, "decrypts to", dec(C), "yes votes")
print("Enc(40)^3 decrypts to", dec(pow(enc(40, 17), 3, N2)))
print("Enc(100) * Enc(50) decrypts to", dec(enc(100, 2) * enc(50, 3) % N2))
```

```text output-of="paillier"
N = 143  N^2 = 20449  lambda = 60  mu = 31
tally ciphertext 10443 decrypts to 5 yes votes
Enc(40)^3 decrypts to 120
Enc(100) * Enc(50) decrypts to 7
```

With $p = 11$ and $q = 13$, $N = 143$ and $\lambda = \mathrm{lcm}(10, 12) = 60$. Since $(1 + N)^{60} \equiv 1 + 60 \cdot 143 = 8581$ and $8581 < N^2$, $L$ gives 60, and $\mu = 31$ because $60 \cdot 31 = 1860 = 13 \cdot 143 + 1$. The seven ballots hold five ones, and the tally decrypts to 5. Raising an encryption of 40 to the power 3 gives an encryption of 120. The last line shows the wrap-around: $100 + 50 = 150$, and $150 \bmod 143 = 7$. The random values $r$ are fixed in the program only so that it prints the same output on every run; a real encryption draws $r$ at random each time.

**Cost and use.** One homomorphic addition is one modular multiplication of numbers twice as long as $N$, which is far cheaper than any fully homomorphic operation. Paillier appears in electronic elections, in threshold cryptosystems and in systems that compute statistics over private data, and ISO/IEC 18033-6:2019 standardises it together with exponential ElGamal.

![A table with three rows. Textbook RSA: multiplying ciphertexts modulo N gives m1 times m2; it lacks addition and is deterministic. ElGamal: the componentwise product gives m1 times m2; it lacks addition. Paillier: multiplying ciphertexts modulo N squared gives m1 plus m2, and raising to a known k gives k times m; it lacks a product of two ciphertexts.](figures/phe-table.svg)

*Figure 2. What each partially homomorphic scheme computes, and what it cannot.*

**Why both operations are hard.** Computing anything needs addition and multiplication together, which means ciphertexts that behave like elements of a ring under two operations while hiding the plaintext. The number-theoretic schemes live in groups with one operation, and every attempt to add the second failed or stopped early. The pairing-based scheme of Boneh, Goh and Nissim (2005), for example, allows any number of additions but a single multiplication. Lattices finally supplied the right structure: vectors that add, and in the ring variants polynomials that also multiply. The price is noise.

<Quiz id="q3" />

<Quiz id="q4" />

## Noise: somewhat homomorphic encryption {#noise}

A **somewhat homomorphic** scheme (SHE) supports both addition and multiplication, but only a bounded number of them. Each operation increases a noise term hidden in the ciphertext, and once the noise crosses a threshold, decryption fails. Such schemes existed before Gentry and simply stopped working at that point.

The lattice schemes rest on learning with errors, which the [quantum-computing series](/learning-with-errors) treats in full. In one sentence: linear equations modulo $q$ are easy to solve, but adding a little noise to each one makes them look random.

> [!DEFINITION] Decision LWE
> Let $\mathbf{A} \in \mathbb{Z}_q^{m \times n}$ be uniform, $\mathbf{s} \in \mathbb{Z}_q^n$ a secret, $\mathbf{e} \leftarrow \chi^m$ a vector of short errors and $\mathbf{u} \in \mathbb{Z}_q^m$ uniform. The decision LWE problem is to tell $(\mathbf{A}, \mathbf{A}\mathbf{s} + \mathbf{e})$ apart from $(\mathbf{A}, \mathbf{u})$.

Regev introduced LWE in 2005 and showed that solving it on average is at least as hard as solving certain lattice problems (approximate GapSVP and SIVP) in the worst case. His reduction is quantum: it turns an LWE solver into a quantum algorithm for the lattice problems. Classical reductions came later, for some parameters, from Peikert (2009) and from Brakerski, Langlois, Peikert, Regev and Stehlé (2013). Regev's secret is uniform in $\mathbb{Z}_q^n$; practical schemes use a small secret, for instance with entries in $\{-1, 0, 1\}$, and their security analysis has to account for that choice.

**Regev's scheme, briefly.** The public key is $(\mathbf{A}, \mathbf{b} = \mathbf{A}\mathbf{s} + \mathbf{e})$. To encrypt a bit $\mu$, pick a random subset of the rows, $\mathbf{r} \in \{0, 1\}^m$, and output

$$
\begin{aligned}
\mathbf{u} &= \mathbf{A}^{T}\mathbf{r}, \\
v &= \langle \mathbf{r}, \mathbf{b} \rangle + \mu \lfloor q/2 \rfloor \pmod q .
\end{aligned}
$$

Call $v - \langle \mathbf{u}, \mathbf{s} \rangle$ the **phase** of the ciphertext. The $\mathbf{A}\mathbf{s}$ parts cancel and leave

$$
v - \langle \mathbf{u}, \mathbf{s} \rangle = \mu \lfloor q/2 \rfloor + \langle \mathbf{r}, \mathbf{e} \rangle \pmod q .
$$

The term $\langle \mathbf{r}, \mathbf{e} \rangle$ is the ciphertext's **noise**. Decryption outputs 0 if the phase lies within $q/4$ of 0 and 1 otherwise, so it is correct as long as the noise stays below $q/4$ in absolute value. That margin is the **noise budget**.

**Adding ciphertexts.** Add two ciphertexts entry by entry, $(\mathbf{u} + \mathbf{u}', v + v')$. The phases add:

$$
(\mu + \mu')\lfloor q/2 \rfloor + \bigl(\langle \mathbf{r}, \mathbf{e} \rangle + \langle \mathbf{r}', \mathbf{e} \rangle\bigr).
$$

For even $q$, $2\lfloor q/2 \rfloor = q \equiv 0$, so the message part is $(\mu \oplus \mu')\lfloor q/2 \rfloor$: adding ciphertexts computes the XOR of the bits, and the noises add. For odd $q$, $2\lfloor q/2 \rfloor = q - 1 \equiv -1$, so every pair of ones leaves an extra $-1$ in the noise, a small offset that counts against the budget like any other noise. The program below adds fresh encryptions of random bits until decryption fails.

```python title="regev_add.py"
# Adding Regev ciphertexts XORs their bits and adds their noise.
# A learning toy with tiny numbers; real systems use a vetted library.
import random
rng = random.Random(2009)
n, m, q, half = 8, 16, 401, 401 // 2
s = [rng.randrange(q) for _ in range(n)]
A = [[rng.randrange(q) for _ in range(n)] for _ in range(m)]
b = [(sum(a * x for a, x in zip(row, s)) + rng.choice((-1, 0, 1))) % q for row in A]
dot = lambda x, y: sum(i * j for i, j in zip(x, y))
centre = lambda v: (v + half) % q - half          # into -200 .. 200

def enc(bit):                          # a random subset of the rows, plus bit * 200
    r = [rng.randrange(2) for _ in range(m)]
    return [dot(r, col) % q for col in zip(*A)], (dot(r, b) + bit * half) % q
u, v, xor = [0] * n, 0, 0
for k in range(1, 101):
    bit = rng.randrange(2)
    cu, cv = enc(bit)
    u, v, xor = [(x + y) % q for x, y in zip(u, cu)], (v + cv) % q, xor ^ bit
    phase = centre(v - dot(u, s))
    got = 0 if abs(phase) < q / 4 else 1
    if k % 10 == 0 or got != xor:
        print(f"{k:3} sums: noise {centre(phase - xor * half):4}  bit {got}  true XOR {xor}")
    if got != xor:
        break
```

```text output-of="regev_add"
 10 sums: noise   20  bit 1  true XOR 1
 20 sums: noise   39  bit 1  true XOR 1
 30 sums: noise   58  bit 0  true XOR 0
 40 sums: noise   85  bit 1  true XOR 1
 50 sums: noise  102  bit 0  true XOR 1
```

Here $n = 8$, $m = 16$, $q = 401$ and every error is $-1$, 0 or 1, so a fresh ciphertext carries noise of at most 16 and the budget is $q/4 \approx 100$. The noise grows steadily, by about 2 per addition: the 16 errors of this key sum to 4, and each encryption picks a random half of them. After 50 additions the noise has passed the budget and the decrypted bit is wrong. Nothing announces the failure; the result is simply a well-formed ciphertext of the wrong bit.

<Quiz id="q5" />

## Multiplying ciphertexts {#multiplication}

Multiplication is where the budget really goes. Think of a ciphertext $c = (\mathbf{u}, v)$ as a linear function of the secret, $\phi_c(\mathbf{s}) = v - \langle \mathbf{u}, \mathbf{s} \rangle$, whose value at the true key is the phase. The product of two such functions is

$$
\begin{aligned}
\phi_c(\mathbf{s})\,\phi_{c'}(\mathbf{s}) ={}& v v' - v \langle \mathbf{u}', \mathbf{s} \rangle - v' \langle \mathbf{u}, \mathbf{s} \rangle \\
&+ \textstyle\sum_{i,j} u_i u'_j\, s_i s_j ,
\end{aligned}
$$

a quadratic function of $\mathbf{s}$. With a suitable scaling of the messages, which the next chapter's schemes arrange, its value at the key encodes $\mu\mu'$. The coefficients of this quadratic form a valid ciphertext of the product, but a larger one: it has about $n^2$ entries instead of $n + 1$, and another multiplication would make it quartic. **Relinearization**, introduced by Brakerski and Vaikuntanathan (2011), fixes the size. The key owner publishes encryptions of the products $s_i s_j$ under a linear key, in small pieces, and the evaluator uses them to replace each quadratic term by a homomorphic linear combination, which brings the ciphertext back to $n + 1$ entries. Relinearization adds noise of its own.

The noise grows by simple rules of thumb. Write $\eta$ for the size of the noise in a fresh ciphertext.

- **Addition** adds noise. Two ciphertexts with noise $\eta$ give at most $2\eta$, and a running sum of $k$ fresh ciphertexts gives about $k\eta$, as the program showed.
- **Multiplication** multiplies noise. Two fresh inputs give about $\eta^2$, a second level of a balanced tree gives $\eta^4$, and a balanced tree of depth $L$ gives $\eta^{2^L}$.
- **A chain** in which each step multiplies by a fresh ciphertext grows more slowly: after $L$ multiplications the noise is about $\eta^{L+1}$ times a factor polynomial in $n$. The noise-management techniques of modern schemes aim to keep every circuit close to this regime.

![A plot of the logarithm of the noise against the number of operations. A dashed red line near the top marks q over 4, where decryption fails. A grey line for additions barely rises. A blue straight line for a chain of multiplications climbs steadily and crosses the threshold between the 18th and the 19th multiplication. An orange curve for a balanced tree shoots up and crosses it between level 4 and level 5. A green dotted arrow labelled bootstrapping drops the blue line to a lower level, from which a green line climbs again.](figures/noise-growth.svg)

*Figure 3. Noise growth with fresh noise $2^{10}$ and $q/4 = 2^{198}$: additions barely move it, a chain of multiplications climbs in a straight line, and a balanced tree explodes.*

<Quiz id="q6" />

## How deep can a circuit go? {#depth}

The **multiplicative depth** of a circuit is the largest number of multiplications on any path from an input to the output. Since multiplications set the noise, depth decides whether a somewhat homomorphic scheme can evaluate a circuit at all.

> [!THEOREM] Depth limit (informal)
> If each multiplication multiplies the noise by about $\eta$ and decryption needs noise below $q/4$, a chain of multiplications supports a depth of about $L \approx \log_\eta(q/4) - 1$, and a balanced tree without noise management only about $L \approx \log_2 \log_\eta(q/4)$.

Both bounds come from requiring the final noise to stay below the threshold. For the chain, $\eta^{L+1} < q/4$ means $L + 1 < \log_\eta(q/4)$. For the tree, $\eta^{2^L} < q/4$ means $2^L < \log_\eta(q/4)$, so $L < \log_2 \log_\eta(q/4)$.

A worked problem: take fresh noise $\eta = 2^{10}$ and modulus $q = 2^{200}$. How deep can a chain and a balanced tree go?

> [!SOLUTION] Show solution
> 1. The threshold is $q/4 = 2^{200}/2^2 = 2^{198}$, so $\log_\eta(q/4) = 198/10 = 19.8$.
> 2. Chain: $L + 1 < 19.8$, so $L < 18.8$. The formula's value 18.8 is often rounded to "about 19", but the largest whole depth that keeps the noise below the line is 18: $\eta^{19} = 2^{190} < 2^{198}$, while $\eta^{20} = 2^{200}$ is too much.
> 3. Tree: $2^L < 19.8$, and $\log_2 19.8 \approx 4.31$, so $L = 4$. Such a tree multiplies 16 inputs, and its noise is $\eta^{16} = 2^{160}$.

```python title="depth.py"
# How many multiplications fit under the threshold q/4 = 2^198 when fresh noise is 2^10?
# Noise is tracked as a base-2 logarithm, so multiplying noises adds exponents.
fresh, limit = 10, 198                 # log2(eta) and log2(q/4)

chain, L = fresh, 0                    # multiply by one fresh ciphertext per step
while chain + fresh < limit:
    chain, L = chain + fresh, L + 1
print(f"chain: {L} multiplications, noise 2^{chain}; one more gives 2^{chain + fresh}")

tree, D = fresh, 0                     # square the noise at every level of a balanced tree
while 2 * tree < limit:
    tree, D = 2 * tree, D + 1
print(f"tree:  depth {D}, {2 ** D} inputs, noise 2^{tree}; one more level gives 2^{2 * tree}")
```

```text output-of="depth"
chain: 18 multiplications, noise 2^190; one more gives 2^200
tree:  depth 4, 16 inputs, noise 2^160; one more level gives 2^320
```

A depth of 18 sounds generous until you count what real workloads need. A neural network with 20 layers spends at least one multiplication level per layer, and more when its activation functions are approximated by polynomials. A database query with several joins and comparisons needs comparison circuits whose depth grows with the bit length of the values. One could enlarge $q$ to absorb more noise, but every ciphertext entry is a number modulo $q$, so ciphertexts grow and operations slow down, and a larger $q$ at the same dimension makes LWE easier, which forces $n$ up as well. Before 2009, growing $q$ to fit an arbitrary computation was out of reach.

<Quiz id="q7" />

## Gentry's bootstrapping {#bootstrapping}

Suppose a ciphertext $c$ of a bit $\mu$ has noise close to $q/4$. The key holder could decrypt it and encrypt $\mu$ again, getting a fresh ciphertext, but the server must never hold $sk$. Gentry's idea in 2009 was to let the server run the decryption algorithm *homomorphically*.

Decryption is a function of two inputs, a key and a ciphertext. Fix the noisy ciphertext $c$ as a constant and view

$$
D_c(k) = \mathsf{Dec}(k, c)
$$

as a circuit whose inputs are the bits of a key $k$. Give the server the **bootstrapping key**, the bits of the secret key encrypted under the public key, $\overline{sk} = \mathsf{Enc}(pk, sk)$ (one ciphertext per bit). The server computes

$$
c' = \mathsf{Eval}(pk, D_c, \overline{sk}).
$$

Because $D_c(sk) = \mu$, correctness of $\mathsf{Eval}$ says that $c'$ decrypts to $\mu$: it is a new encryption of the same bit. Its noise comes from evaluating $D_c$ on the fresh ciphertexts in $\overline{sk}$, so it depends on the depth of the decryption circuit and not on how noisy $c$ was. Call it $\eta_{\mathrm{boot}}$. The old noise sits inside the constant $c$, and the decryption circuit removes it, exactly as ordinary decryption would, except that it happens under encryption. This step is called **bootstrapping** or **recryption**.

The roles are easy to swap by mistake. The noisy ciphertext $c$ is not encrypted again; the server knows it, and it is wired into the circuit as a constant. The encrypted key $\overline{sk}$ is the data the circuit runs on. At no point does the server learn $sk$.

![Two boxes at the top feed a central box. The left one holds the noisy ciphertext c, with noise near q over 4, labelled a constant wired into the circuit. The right one holds the encrypted secret key, sk bar equals Enc of pk and sk, labelled the encrypted input. The central box computes Eval of pk, the circuit Dec of dot and c, and sk bar; a side label says it evaluates the decryption circuit homomorphically. An arrow leads down to a green box: a fresh ciphertext c prime of the same bit, with noise eta boot.](figures/bootstrapping.svg)

*Figure 4. Bootstrapping: the decryption circuit, with the noisy ciphertext built in, runs on an encryption of the key.*

**Bootstrappable schemes.** For this to help, $\eta_{\mathrm{boot}}$ must leave room for real work. Gentry's condition is that the scheme can evaluate its *augmented* decryption circuits: decryption of two ciphertexts followed by one more logic gate, such as $k \mapsto \mathsf{Dec}(k, c_1) \cdot \mathsf{Dec}(k, c_2)$ or the same with addition. If a scheme can only just evaluate its decryption circuit, the refreshed ciphertext is already too noisy for anything else, and a scheme that only breaks even makes no progress. With augmented circuits, each step refreshes two inputs and applies one logic gate in the same evaluation, and the result is fresh enough to be refreshed again, so any circuit can be evaluated one logic gate at a time. In practice the recipe is to build a somewhat homomorphic scheme with a budget of, say, ten multiplications beyond its own decryption, compute until the noise nears the threshold, bootstrap, and continue. Circuits of any depth follow.

**Gentry's construction.** Most of Gentry's dissertation builds a bootstrappable scheme. He started from a somewhat homomorphic scheme over ideal lattices whose decryption circuit was too deep for its own budget. **Squashing** made decryption shallower: the public key gains a large set of numbers containing a hidden sparse subset whose sum is tied to the secret key, so decryption reduces to adding a few of those numbers, which is a low-depth circuit.

> [!THEOREM] Gentry's bootstrapping theorem (informal)
> Suppose a somewhat homomorphic scheme can homomorphically evaluate its decryption circuit augmented by one addition and its decryption circuit augmented by one multiplication, and stays secure when the bootstrapping key $\mathsf{Enc}(pk, sk)$ is published. Then bootstrapping turns it into a fully homomorphic scheme.

The second condition is **circular security**: the scheme stays secure even though an encryption of its own secret key is public. IND-CPA says nothing about this case, because in the IND-CPA game the messages are chosen without knowledge of $sk$, and contrived schemes exist that are IND-CPA secure yet fall apart once $\mathsf{Enc}(pk, sk)$ is published. Lattice schemes are believed to be circular secure, but no proof from standard assumptions is known, and every deployed FHE scheme that bootstraps relies on the assumption.

> [!DEEPER] Going deeper: the price of squashing and of avoiding circularity
> Squashing adds an assumption of its own: that nobody can find the hidden sparse subset among the published numbers, a sparse subset-sum problem. The schemes in the next chapter decrypt with shallow circuits by design and no longer need it. Circular security can be avoided too, at a cost. With a sequence of key pairs, the bootstrapping key encrypts each secret key under the next public key, so a ciphertext moves one key forward each time it is refreshed. No key is ever encrypted under itself, but the number of keys grows with the depth of the circuit, which fixes the depth in advance. Such schemes are called leveled fully homomorphic.

**What it costs.** A bootstrapping evaluates the whole decryption circuit under encryption, so it costs several orders of magnitude more than a single homomorphic multiplication. Gentry and Halevi's implementation of the original scheme, at lattice dimension 32768, had a public key of 2.3 GB and needed about 31 minutes for one recryption. Making bootstrapping cheap, or rare, is the main theme of the schemes that followed.

<Quiz id="q8" />

## A last exercise: how often to bootstrap {#exercise}

Keep the chain model and the numbers of the worked problem: fresh noise $2^{10}$, each multiplication by a fresh ciphertext multiplies the noise by $2^{10}$, and decryption fails at $q/4 = 2^{198}$. Suppose bootstrapping returns ciphertexts with noise $2^{150}$. How many multiplications can follow each bootstrapping before the next one is needed? What happens if bootstrapping returned noise $2^{195}$ instead?

> [!SOLUTION] Show solution
> 1. After $j$ multiplications the noise is $2^{150 + 10j}$, and it must stay below $2^{198}$, so $150 + 10j < 198$ and $j < 4.8$.
> 2. Four multiplications fit: they bring the noise to $2^{160}$, $2^{170}$, $2^{180}$ and $2^{190}$, and a fifth would give $2^{200}$. The server bootstraps after every fourth multiplication.
> 3. With $\eta_{\mathrm{boot}} = 2^{195}$, a single multiplication gives $2^{205}$, which is past the threshold. Bootstrapping then only breaks even and the scheme is not bootstrappable: this is why Gentry's theorem asks for room for one more operation.

The next chapter, [BGV, BFV, CKKS and TFHE](/bgv-bfv-ckks-and-tfhe), moves the noise analysis to Ring-LWE and shows how modulus switching keeps the noise of deep circuits close to the chain regime, how CKKS treats noise as rounding error in approximate arithmetic, and how TFHE makes bootstrapping fast enough to run after every logic gate.

## Sources {#sources}

- R. L. Rivest, L. Adleman and M. L. Dertouzos, "On Data Banks and Privacy Homomorphisms", in *Foundations of Secure Computation*, Academic Press, 1978.
- C. Gentry, "Fully Homomorphic Encryption Using Ideal Lattices", STOC 2009; and *A Fully Homomorphic Encryption Scheme*, PhD thesis, Stanford University, 2009.
- C. Gentry and S. Halevi, "Implementing Gentry's Fully-Homomorphic Encryption Scheme", EUROCRYPT 2011.
- P. Paillier, "Public-Key Cryptosystems Based on Composite Degree Residuosity Classes", EUROCRYPT 1999.
- B. Adida, "Helios: Web-based Open-Audit Voting", USENIX Security 2008.
- K. Moriarty and others, RFC 8017, "PKCS #1: RSA Cryptography Specifications", v2.2, 2016.
- O. Regev, "On Lattices, Learning with Errors, Random Linear Codes, and Cryptography", STOC 2005; Journal of the ACM, 2009.
- Z. Brakerski and V. Vaikuntanathan, "Efficient Fully Homomorphic Encryption from (Standard) LWE", FOCS 2011.
- D. Boneh, E.-J. Goh and K. Nissim, "Evaluating 2-DNF Formulas on Ciphertexts", TCC 2005.
- M. Albrecht and others, *Homomorphic Encryption Standard*, v1.1, HomomorphicEncryption.org, 2018.
