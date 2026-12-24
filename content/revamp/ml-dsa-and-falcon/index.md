---
title: "ML-DSA and FN-DSA (Falcon)"
slug: "ml-dsa-and-falcon"
date: "2026-12-24"
updated: "2026-12-24"
description: "How Fiat-Shamir with aborts becomes ML-DSA, the lattice signature of FIPS 204: high bits, low bits and hints, the full signing loop, a toy instance worked by hand, and the parameter sets. Then FN-DSA (Falcon), which signs by Gaussian sampling in an NTRU lattice, and how to choose between the post-quantum signatures."
tags: [quantum-computing, post-quantum, ml-dsa, dilithium, fn-dsa, falcon, ntru, lattice-signatures]
series: "quantum-computing"
series_order: 36
teaches: [qc-highbits-lowbits-hints, qc-power2round, qc-ml-dsa, qc-gpv-gaussian-sampling, qc-ntru-trapdoor, qc-fn-dsa, qc-choosing-pq-signature]
mentions: [qc-fiat-shamir-with-aborts, qc-module-lwe, qc-number-theoretic-transform, shake-xof, qc-self-target-msis, qc-hawk]
prerequisites: [lattice-signatures-from-schnorr, from-regev-to-ml-kem, lattices]
merged_from: []
---

NIST published FIPS 204 in August 2024. It standardises ML-DSA, the module-lattice signature that grew out of the CRYSTALS-Dilithium design, and it is the signature most systems will adopt first when they move away from RSA and elliptic curves. A second lattice signature, FN-DSA, based on Falcon, was selected by NIST in 2022 together with ML-DSA and is still being written up as FIPS 206.

The [previous chapter](/lattice-signatures-from-schnorr) built the idea behind ML-DSA: a Schnorr-style signature over a lattice, made safe by Fiat-Shamir with aborts, where the signer throws away any response that would leak the secret. This chapter turns that idea into the standard. Three tricks with rounding (high bits, `Power2Round` and hints) make the keys and signatures small. After them come the complete algorithms, a toy instance you can check by hand, and the parameter sets. Falcon takes the other road, hash-and-sign, and the chapter shows how Gaussian sampling repairs the leak that sank the early lattice signatures. It closes with a comparison that helps you choose.

**Prerequisites:** [Fiat-Shamir with aborts](/lattice-signatures-from-schnorr) for the signing loop and the GGH leak, [from Regev to ML-KEM](/from-regev-to-ml-kem) for module lattices, SHAKE and the number-theoretic transform, [lattices](/lattices) for bases, Gram-Schmidt and Babai's algorithm, and [Schnorr and ECDSA](/schnorr-dsa-and-ecdsa) for the classical signatures being replaced.

## What the verifier can recompute {#approximation}

In the scheme of the previous chapter the public key is a matrix $A$ and a vector $t = A s_1 + s_2$, where $s_1$ and $s_2$ have small coefficients. This is a module-LWE sample, so $t$ looks random. To sign, the signer picks a short mask $y$, computes the commitment $w = Ay$, hashes it with the message to get a short challenge $c$, and answers with $z = y + c s_1$.

The verifier knows $A$, $t$, $c$ and $z$, and computes

$$
\begin{aligned}
Az - ct &= Ay + cAs_1 - cAs_1 - cs_2\\
&= w - cs_2 .
\end{aligned}
$$

That is the commitment with a small error $c s_2$ added, and the verifier cannot remove it, since removing it would require $s_2$. So the signer cannot hash $w$ itself. It hashes only the **high bits** of $w$ instead, the leading digits that a small error usually leaves unchanged. The next sections make "usually" exact and turn it into a rule the signer can check before it publishes anything.

## Decompose: high bits and low bits {#decompose}

Splitting a number into high and low digits works like reading a clock in whole hours plus minutes. Here the "hour" has length $\alpha$, an even number that divides $q - 1$, and the low part is centred on zero so that it can be negative.

> [!DEFINITION] Centred remainder and Decompose
> For an even $\alpha$, $r \bmod^{\pm} \alpha$ is the unique $r_0 \equiv r \pmod{\alpha}$ with $-\alpha/2 < r_0 \le \alpha/2$. Let $m = (q-1)/\alpha$. For $r$ in $\{0, \dots, q-1\}$, $\mathrm{Decompose}(r)$ computes $r_0 = r \bmod^{\pm} \alpha$ and returns
> - $(0,\ r_0 - 1)$ if $r - r_0 = q - 1$ (the fold),
> - $\bigl((r - r_0)/\alpha,\ r_0\bigr)$ otherwise.
>
> $\mathrm{HighBits}(r) = r_1$ is the first component and $\mathrm{LowBits}(r) = r_0$ the second. On a vector or polynomial, both act on every coefficient.

ML-DSA uses $\alpha = 2\gamma_2$ for a parameter $\gamma_2$. In every case $r \equiv r_1 \alpha + r_0 \pmod q$, with a high digit $r_1$ from $0$ to $m - 1$.

The fold handles the top of the range. Take $q = 97$ and $\alpha = 16$, so $m = 6$. Without the fold, $r = 96$ would get the high digit $96/16 = 6$, a seventh digit that does not exist among $0, \dots, 5$. But 96 is $-1$ modulo 97, a neighbour of 0, and a small error can carry it across to 0 or 1. The fold therefore files it under digit 0 and subtracts 1 from the low part, which keeps the equation true: $0 \cdot 16 + (0 - 1) = -1 \equiv 96$. The high digits live on a circle, like the hours.

![The residues 0 to 96 around a circle in six arcs, one per high digit. Digit 0 owns 17 residues, 89 to 96 and 0 to 8, straddling the top where 96 meets 0. Digits 1 to 5 own 16 residues each: 9 to 24, 25 to 40, 41 to 56, 57 to 72 and 73 to 88. Two marked examples: 9 gives (1, minus 7) and 96 folds to (0, minus 1).](figures/decompose-circle.svg)

*Figure 1. Decompose with $q = 97$ and $\alpha = 16$. The arc of digit 0 wraps across the point where 96 meets 0.*

Some values to check by hand: $\mathrm{Decompose}(7) = (0, 7)$ and $\mathrm{Decompose}(8) = (0, 8)$. For 9 the centred remainder is $9 - 16 = -7$, so $\mathrm{Decompose}(9) = (1, -7)$. Further up, $\mathrm{Decompose}(40) = (2, 8)$ and $\mathrm{Decompose}(88) = (5, 8)$. The value 95 has centred remainder $-1$ and $95 + 1 = 96 = q - 1$, so it folds to $(0, -2)$.

Two facts follow from the definition. The low part always satisfies $-\alpha/2 \le r_0 \le \alpha/2$; the folded values have $r_0 \le 0$ before the subtraction, so their low parts land in $[-\alpha/2, -1]$, and $-\alpha/2$ itself appears only with digit 0. The decomposition is also unique. Digit 0 owns $\alpha + 1$ residues and every other digit owns $\alpha$; with $m - 1$ such digits the arcs hold $m\alpha + 1 = q$ residues between them, and no residue sits in two arcs. In the toy, $17 + 5 \cdot 16 = 97$.

The program below checks both facts on every residue. Like all the programs in this chapter it is a small model for learning; real systems should use a vetted ML-DSA or FN-DSA library.

```python title="decompose.py"
# Decompose, HighBits and LowBits on a toy modulus, with two facts checked by brute force.
# Toy code for learning; real systems use a vetted ML-DSA library.
Q, ALPHA = 97, 16                     # alpha = 2*gamma2 must divide q - 1
M = (Q - 1) // ALPHA                  # how many high digits there are


def mod_pm(r, a):                     # the remainder of r in (-a/2, a/2]
    r0 = r % a
    return r0 - a if r0 > a // 2 else r0


def decompose(r):
    r = r % Q
    r0 = mod_pm(r, ALPHA)
    if r - r0 == Q - 1:               # the fold at the top of the range
        return 0, r0 - 1
    return (r - r0) // ALPHA, r0


for r in (7, 8, 9, 40, 88, 95, 96):
    print(f"Decompose({r}) = {decompose(r)}")
digits = [decompose(r)[0] for r in range(Q)]
print("residues per digit:", [digits.count(d) for d in range(M)])
assert all((r1 * ALPHA + r0) % Q == r for r in range(Q) for r1, r0 in [decompose(r)])
lemma = all(decompose(r + s)[0] == decompose(r)[0]
            for beta in range(ALPHA // 2) for r in range(Q) for s in range(-beta, beta + 1)
            if abs(decompose(r)[1]) < ALPHA // 2 - beta)
print("high bits unchanged in every allowed case:", lemma)
```

```text id="decompose-out"
Decompose(7) = (0, 7)
Decompose(8) = (0, 8)
Decompose(9) = (1, -7)
Decompose(40) = (2, 8)
Decompose(88) = (5, 8)
Decompose(95) = (0, -2)
Decompose(96) = (0, -1)
residues per digit: [17, 16, 16, 16, 16, 16]
high bits unchanged in every allowed case: True
```

The last line of the output already tests the lemma of the next section.

<Quiz id="q1" />

## High bits survive small changes {#perturbation}

A small change moves $r$ a little way around the circle. It changes the high digit only if $r$ sits close enough to the edge of its arc to be pushed over.

> [!THEOREM] Perturbation lemma
> If $\|s\|_\infty \le \beta$ and $\|\mathrm{LowBits}(r)\|_\infty < \alpha/2 - \beta$, then $\mathrm{HighBits}(r + s) = \mathrm{HighBits}(r)$.

> [!PROOF]
> Work with one coefficient. Write $\mathrm{Decompose}(r) = (r_1, r_0)$. Then $r + s \equiv r_1\alpha + (r_0 + s) \pmod q$ and $|r_0 + s| < \alpha/2 - \beta + \beta = \alpha/2$. So $(r_1, r_0 + s)$ is a high digit and a low part in the allowed range that represent $r + s$. By uniqueness it is the decomposition of $r + s$, and its high digit is $r_1$.

The signer applies the lemma with $r = w - cs_2$ and $s = cs_2$. Only $\tau$ coefficients of the challenge $c$ are nonzero, each of them $\pm 1$, and each coefficient of $s_2$ lies in $[-\eta, \eta]$, so each coefficient of $cs_2$ is a sum of $\tau$ terms of size at most $\eta$, and $\|cs_2\|_\infty \le \beta = \tau\eta$. If the signer checks

$$
\|\mathrm{LowBits}(w - cs_2)\|_\infty < \gamma_2 - \beta ,
$$

then $\mathrm{HighBits}(w - cs_2) = \mathrm{HighBits}(w)$, and a verifier who computes $w - cs_2$ recovers the committed high bits $w_1$ exactly. This is the second rejection condition of ML-DSA. The first, $\|z\|_\infty < \gamma_1 - \beta$, is the one from the previous chapter that keeps $z$ from leaking $s_1$. The signer knows $s_2$ and can test the condition; when it fails, it starts again with a fresh mask.

<Quiz id="q2" />

## Shrinking the public key with Power2Round {#power2round}

The vector $t$ holds $256k$ coefficients modulo $q = 8380417$, a 23-bit number, and $k$ is 4 to 8. Sent in full, $t$ alone would take 2944 bytes in ML-DSA-44. ML-DSA publishes only the top bits of each coefficient and keeps the bottom $d = 13$ bits in the secret key.

> [!DEFINITION] Power2Round
> $\mathrm{Power2Round}(r) = (r_1, r_0)$ with $r_0 = r \bmod^{\pm} 2^d$ and $r_1 = (r - r_0)/2^d$, so that $r = r_1 2^d + r_0$ and $|r_0| \le 2^{d-1}$.

The public key becomes $(\rho, t_1)$: the 32-byte seed $\rho$ from which $A$ is generated, and $t_1$, with $23 - 13 = 10$ bits per coefficient. The low part $t_0$ goes into the secret key. That cuts $t$ from 23 to 10 bits a coefficient, and the public key to less than half.

The verifier now knows only $t_1 2^d = t - t_0$, so the quantity it can compute changes:

$$
\begin{aligned}
Az - ct_1 2^d &= Az - ct + ct_0\\
&= w - cs_2 + ct_0 .
\end{aligned}
$$

This time the perturbation lemma does not apply, because $ct_0$ can be large. Each coefficient of $ct_0$ can reach $\tau \cdot 2^{d-1}$, which is $39 \cdot 4096 = 159744$ for ML-DSA-44, while $\gamma_2 = 95232$ there. Some coefficients of $w - cs_2 + ct_0$ will have crossed into a neighbouring arc, and their high digits will be off by one. In the toy instance later in this chapter, the verifier computes 24 where the signer had 26, and $\mathrm{HighBits}$ gives 1 instead of 2.

## Hints repair the carry {#hints}

The signer can see exactly which coefficients went wrong, because it knows $t_0$. It sends one bit per coefficient, a **hint**, that says "your high digit is off by one here", and the verifier fixes those digits. The direction of the fix needs no extra bit: the low part of the verifier's own value says which neighbour is meant.

> [!DEFINITION] MakeHint and UseHint
> $\mathrm{MakeHint}(z, r) = 1$ if $\mathrm{HighBits}(r) \ne \mathrm{HighBits}(r + z)$, else 0. With $(r_1, r_0) = \mathrm{Decompose}(r)$, $\mathrm{UseHint}(h, r)$ returns
> - $r_1$ if $h = 0$,
> - $(r_1 + 1) \bmod m$ if $h = 1$ and $r_0 > 0$,
> - $(r_1 - 1) \bmod m$ if $h = 1$ and $r_0 \le 0$.

> [!THEOREM] Hint lemma
> If $\|z\|_\infty \le \alpha/2$ and $h = \mathrm{MakeHint}(z, r)$, then $\mathrm{UseHint}(h, r) = \mathrm{HighBits}(r + z)$.

> [!PROOF]
> Work with one coefficient and write $(r_1, r_0) = \mathrm{Decompose}(r)$. If $h = 0$, the high digits of $r$ and $r + z$ agree and $\mathrm{UseHint}$ returns $r_1$. If $h = 1$, adding $z$ moved $r$ out of its arc. Since $|r_0| \le \alpha/2$ and $|z| \le \alpha/2$, the sum $r_0 + z$ lies within $\alpha$ of the centre of the arc, so it reaches only the neighbouring arc, and only on the side it moved towards. When $r_0 > 0$, a shift down by at most $\alpha/2$ leaves $r_0 + z > -\alpha/2$, still inside the arc, so the change was upwards, into digit $r_1 + 1$. When $r_0 \le 0$, a shift up by at most $\alpha/2$ leaves $r_0 + z \le \alpha/2$, so the change was downwards, into digit $r_1 - 1$. Taking the digit modulo $m$ covers the wrap: from digit 0 downwards the neighbour is $m - 1$, and from $m - 1$ upwards it is 0, which is where the fold puts the values near $q - 1$.

The signer computes

$$
h = \mathrm{MakeHint}(-ct_0,\ w - cs_2 + ct_0),
$$

and the lemma gives the verifier

$$
\begin{aligned}
&\mathrm{UseHint}(h,\ w - cs_2 + ct_0)\\
&\quad = \mathrm{HighBits}(w - cs_2) = w_1 .
\end{aligned}
$$

The last step is the perturbation lemma from the signer's second check. The lemma needs $\|ct_0\|_\infty \le \gamma_2$, which is why the signer adds a third check, $\|ct_0\|_\infty < \gamma_2$. A fourth check caps the number of ones in $h$ at a parameter $\omega$, so that hints have a fixed budget in the signature. Hints are sparse, so the signature lists the positions of the ones instead of sending every bit: for ML-DSA-44, with at most 80 ones among 1024 coefficients, that costs $80 + k = 84$ bytes.

The hint carries no information about the secret. It is a function of two values the verifier also holds: the approximation $w - cs_2 + ct_0$, which it computes from public data, and $w_1$, which it recovers and checks against the hash. A design that also sent hints for the error $cs_2$ would be different: the pattern of those hints would depend on $s_2$, and many signatures together would leak it, much as GGH signatures leaked their basis. Every value an ML-DSA signature publishes is either derived from public data or independent of the secret.

The program below checks the hint lemma on every residue of the toy. With $|z| \le 8 = \alpha/2$ the hint never fails. With $|z| = 12$ it gives the wrong digit in 47 of 194 cases, which shows that the bound $\|ct_0\|_\infty < \gamma_2$ is needed.

<details><summary>Full program: Power2Round and the hint lemma on the toy modulus</summary>

```python title="hints.py"
# Power2Round, MakeHint and UseHint on the toy modulus q = 97, alpha = 16, d = 2.
# The hint lemma is checked for every residue r and every shift z with |z| <= alpha/2.
# Toy code for learning; real systems use a vetted ML-DSA library.
Q, ALPHA, D = 97, 16, 2
M = (Q - 1) // ALPHA


def mod_pm(r, a):
    r0 = r % a
    return r0 - a if r0 > a // 2 else r0


def decompose(r):
    r = r % Q
    r0 = mod_pm(r, ALPHA)
    if r - r0 == Q - 1:
        return 0, r0 - 1
    return (r - r0) // ALPHA, r0


def high(r):
    return decompose(r)[0]


def power2round(r):                   # r = r1 * 2^d + r0 with |r0| <= 2^(d-1)
    r = r % Q
    r0 = mod_pm(r, 2 ** D)
    return (r - r0) >> D, r0


def make_hint(z, r):                  # 1 when adding z changes the high bits of r
    return int(high(r) != high(r + z))


def use_hint(h, r):                   # move the high digit of r one step, in the direction of r0
    r1, r0 = decompose(r)
    if h == 0:
        return r1
    return (r1 + 1) % M if r0 > 0 else (r1 - 1) % M


if __name__ == "__main__":
    print("Power2Round(30) =", power2round(30), " Power2Round(6) =", power2round(6))
    for d in (4, 8, 12, 16):
        bad = sum(use_hint(make_hint(z, r), r) != high(r + z) for r in range(Q) for z in (-d, d))
        print(f"|z| = {d:2}: hint gives the wrong high digit for {bad:3} of {2 * Q} cases")
    lemma = all(use_hint(make_hint(z, r), r) == high(r + z)
                for r in range(Q) for z in range(-ALPHA // 2, ALPHA // 2 + 1))
    print("hint lemma holds for every r and every |z| <= 8:", lemma)
```

```text id="hints-out"
Power2Round(30) = (7, 2)  Power2Round(6) = (1, 2)
|z| =  4: hint gives the wrong high digit for   0 of 194 cases
|z| =  8: hint gives the wrong high digit for   0 of 194 cases
|z| = 12: hint gives the wrong high digit for  47 of 194 cases
|z| = 16: hint gives the wrong high digit for  95 of 194 cases
hint lemma holds for every r and every |z| <= 8: True
```

</details>

<Quiz id="q3" />

## ML-DSA in full {#ml-dsa}

ML-DSA works in the ring $\mathbb{Z}_q[x]/(x^{256} + 1)$ with

$$
q = 8380417 = 2^{23} - 2^{13} + 1 .
$$

Since 512 divides $q - 1$, there are 512th roots of unity modulo $q$, and the number-theoretic transform splits $x^{256} + 1$ all the way down to linear factors. ML-KEM's $q = 3329$ stops at quadratic factors. Products are computed in the NTT domain. Every hash is SHAKE256 with whatever output length is needed, written $H$ below. Three expansion functions turn seeds into objects: ExpandA gives the uniform matrix $A$ with $k \times \ell$ polynomial entries, ExpandS gives secrets with coefficients in $[-\eta, \eta]$, and ExpandMask gives masks with coefficients in $[-\gamma_1 + 1, \gamma_1]$.

**Key generation.**

1. Pick a random 256-bit seed $\xi$ and expand it: $(\rho, \rho', K) = H(\xi \,\|\, k \,\|\, \ell)$, of 256, 512 and 256 bits.
2. $A = \mathrm{ExpandA}(\rho)$ and $(s_1, s_2) = \mathrm{ExpandS}(\rho')$.
3. $t = As_1 + s_2$ and $(t_1, t_0) = \mathrm{Power2Round}(t)$.
4. $tr = H(\rho \,\|\, t_1)$, 512 bits.
5. Publish $(\rho, t_1)$ and keep $(\rho, K, tr, s_1, s_2, t_0)$ as the secret key.

**Signing** a message $M$:

1. $\mu = H(tr \,\|\, M)$ and $\rho'' = H(K \,\|\, rnd \,\|\, \mu)$, where $rnd$ is 256 bits (see [hedged signing](#hedged)). Set a counter $\kappa = 0$. (The standard also puts a domain-separation byte and an optional context string in front of $M$; they are left out here.)
2. $y = \mathrm{ExpandMask}(\rho'', \kappa)$ and $\kappa \leftarrow \kappa + \ell$.
3. $w = Ay$ and $w_1 = \mathrm{HighBits}(w)$.
4. $\tilde c = H(\mu \,\|\, w_1)$ and $c = \mathrm{SampleInBall}(\tilde c)$.
5. $z = y + cs_1$, $r_0 = \mathrm{LowBits}(w - cs_2)$ and $h = \mathrm{MakeHint}(-ct_0,\ w - cs_2 + ct_0)$.
6. If $\|z\|_\infty \ge \gamma_1 - \beta$, or $\|r_0\|_\infty \ge \gamma_2 - \beta$, or $\|ct_0\|_\infty \ge \gamma_2$, or $h$ has more than $\omega$ ones, go back to step 2.
7. Output the signature $(\tilde c, z, h)$.

**Verification** of $(\tilde c, z, h)$ on $M$:

1. Recompute $A = \mathrm{ExpandA}(\rho)$, $tr = H(\rho \,\|\, t_1)$ and $\mu = H(tr \,\|\, M)$.
2. $c = \mathrm{SampleInBall}(\tilde c)$ and $w'_1 = \mathrm{UseHint}(h,\ Az - ct_1 2^d)$.
3. Accept if $\|z\|_\infty < \gamma_1 - \beta$, $\tilde c = H(\mu \,\|\, w'_1)$ and $h$ has at most $\omega$ ones.

![Two columns. The signer column runs from the secret key through binding the message, the commitment w = A y with its high bits, the challenge, the response z and hint h, to four checks; a dashed arrow labelled "fail: retry with a new y" returns from the checks to the commitment. Passing gives the signature (c-tilde, z, h), which an arrow carries to the verifier column. The verifier recomputes A and mu, rebuilds c, computes the approximate w, repairs it with UseHint and accepts when z is short, the hash matches and there are at most omega hints.](figures/mldsa-flow.svg)

*Figure 2. ML-DSA signing (left) and verification (right).*

Hashing the message with $tr$, a hash of the public key, binds every signature to one key: a signature that verifies under one public key says nothing about another. The key $K$ makes the masks unpredictable to anyone without the secret key.

**Why the verifier accepts.** The verifier's value is $Az - ct_1 2^d = w - cs_2 + ct_0$, as computed above. The third check and the hint lemma turn $\mathrm{UseHint}$ of it into $\mathrm{HighBits}(w - cs_2)$, and the second check and the perturbation lemma turn that into $\mathrm{HighBits}(w) = w_1$. So $w'_1 = w_1$, the hash matches, and the first check guarantees the norm test on $z$.

## A toy ML-DSA by hand {#toy}

The toy keeps every step of the real algorithm but uses polynomials of degree 0, so each "polynomial" is one number modulo $q = 97$. The parameters are $k = \ell = 2$, $\gamma_2 = 8$ (so $\alpha = 16$ and $m = 6$, the Decompose example), $\gamma_1 = 32$ (masks from $-31$ to 32), $d = 2$, $\eta = 1$, $\tau = 1$ (so $c = \pm 1$), $\beta = \tau\eta = 1$ and $\omega = 1$. The hash is replaced by a rule you can apply in your head: $c = +1$ when the entries of $w_1$ plus $\mu$ add up to an even number, and $c = -1$ otherwise, with $\mu = 3$.

**Keys.** Take $A = \begin{pmatrix} 31 & 72 \\ 5 & 88 \end{pmatrix}$, $s_1 = (1, 0)$ and $s_2 = (-1, 1)$. Then $As_1 = (31, 5)$ and $t = (30, 6)$. Power2Round with $2^d = 4$ writes $30 = 7 \cdot 4 + 2$ and $6 = 1 \cdot 4 + 2$, so $t_1 = (7, 1)$ is published and $t_0 = (2, 2)$ is kept.

**First attempt**, mask $y = (9, -31)$. Then the first entry of $w$ is $31 \cdot 9 + 72 \cdot (-31) = 279 - 2232 = -1953 \equiv 84$, and the second is $5 \cdot 9 + 88 \cdot (-31) = -2683 \equiv 33$. Decompose gives $84 = 5 \cdot 16 + 4$ and $33 = 2 \cdot 16 + 1$, so $w_1 = (5, 2)$. The sum $5 + 2 + 3 = 10$ is even, so $c = +1$ and $z = y + s_1 = (10, -31)$. The first check fails: $\|z\|_\infty = 31$ is not below $\gamma_1 - \beta = 31$. The rejection matters here. A mask entry is at least $-31$, so $z_2 = y_2 + s_{1,2} = -31$ would be impossible if $s_{1,2} = +1$, and publishing it would tell everyone that $s_{1,2} \ne 1$.

**Second attempt**, $y = (1, -13)$. Now $w = (65, 25)$, with $65 = 4 \cdot 16 + 1$ and $25 = 2 \cdot 16 - 7$, so $w_1 = (4, 2)$. The sum $4 + 2 + 3 = 9$ is odd, so $c = -1$ and $z = y - s_1 = (0, -13)$, which passes. Then $w - cs_2 = w + s_2 = (64, 26)$ has low parts $(0, -6)$, within $\gamma_2 - \beta = 7$. Next, $ct_0 = (-2, -2)$, within $\gamma_2 = 8$. The verifier will see $w - cs_2 + ct_0 = (62, 24)$. Its first entry has the same high digit as 64 (both 4), but $\mathrm{HighBits}(24) = 1$ while $\mathrm{HighBits}(26) = 2$, so $h = (0, 1)$. One hint is within $\omega = 1$, and the signature is $(c, z, h) = (-1, (0, -13), (0, 1))$.

**Verification.** The verifier computes $Az = (-936, -1144)$ and adds $4t_1 = (28, 4)$ (because $c = -1$), getting $(-908, -1140) \equiv (62, 24)$, the value the signer predicted. The first entry has no hint and high digit 4. The second has a hint and $\mathrm{Decompose}(24) = (1, 8)$ with $r_0 > 0$, so $\mathrm{UseHint}$ moves the digit up to 2. The verifier gets $w'_1 = (4, 2) = w_1$, the sum 9 is odd, and the recomputed $c = -1$ matches. Without the hint it would compute $(4, 1)$, an even sum, $c = +1$, and reject a valid signature.

```text id="toy-out"
keys: t = (30, 6), t1 = (7, 1), t0 = (2, 2)
y = (9, -31): w = (84, 33), w1 = (5, 2), c = +1, z = (10, -31)
   reject, fails |z| < gamma1 - beta
y = (1, -13): w = (65, 25), w1 = (4, 2), c = -1, z = (0, -13)
   r0 = (0, -6), c t0 = (-2, -2), h = (0, 1): all four checks pass
signature (c, z, h) = (-1, (0, -13), (0, 1))
verify with the hint:    A z - c t1 2^d = (62, 24), w1 = (4, 2), c = -1: accept
verify without the hint: A z - c t1 2^d = (62, 24), w1 = (4, 1), c = +1: reject
```

<details><summary>Full program: the toy ML-DSA, signing loop and verifier</summary>

```python title="toy_mldsa.py"
# A toy ML-DSA with n = 1: polynomials become single numbers modulo q = 97.
# It follows the real signing loop (four checks) and the real verifier (UseHint).
# Toy code for learning; real systems use a vetted ML-DSA library.
from hints import Q, ALPHA, D, decompose, high, power2round, make_hint, use_hint

GAMMA1, GAMMA2, BETA, OMEGA, MU = 32, ALPHA // 2, 1, 1, 3
A = [[31, 72], [5, 88]]
s1, s2 = [1, 0], [-1, 1]


def mat(A, v):
    return [sum(a * x for a, x in zip(row, v)) % Q for row in A]


def toy_hash(mu, w1):                 # stands in for SHAKE256 and SampleInBall
    return 1 if (sum(w1) + mu) % 2 == 0 else -1


t = [(a + b) % Q for a, b in zip(mat(A, s1), s2)]
t1, t0 = zip(*(power2round(x) for x in t))
print(f"keys: t = {tuple(t)}, t1 = {t1}, t0 = {t0}")


def sign(y):
    w = mat(A, y)
    w1 = [high(x) for x in w]
    c = toy_hash(MU, w1)
    z = [a + c * b for a, b in zip(y, s1)]
    r0 = [decompose(x - c * e)[1] for x, e in zip(w, s2)]
    ct0 = [c * x for x in t0]
    h = [make_hint(-a, x - c * e + a) for a, x, e in zip(ct0, w, s2)]
    print(f"y = {tuple(y)}: w = {tuple(w)}, w1 = {tuple(w1)}, c = {c:+d}, z = {tuple(z)}")
    checks = {"|z| < gamma1 - beta": max(map(abs, z)) < GAMMA1 - BETA,
              "|r0| < gamma2 - beta": max(map(abs, r0)) < GAMMA2 - BETA,
              "|c t0| < gamma2": max(map(abs, ct0)) < GAMMA2,
              "hints <= omega": sum(h) <= OMEGA}
    for name, ok in checks.items():
        if not ok:
            print("   reject, fails", name)
            return None
    print(f"   r0 = {tuple(r0)}, c t0 = {tuple(ct0)}, h = {tuple(h)}: all four checks pass")
    return c, z, h


def verify(sig, hints=True):
    c, z, h = sig
    if max(map(abs, z)) >= GAMMA1 - BETA or sum(h) > OMEGA:
        return "reject"
    w_approx = [(a - c * b * 2 ** D) % Q for a, b in zip(mat(A, z), t1)]
    w1 = [use_hint(e, x) if hints else high(x) for e, x in zip(h, w_approx)]
    c2 = toy_hash(MU, w1)
    verdict = "accept" if c2 == c else "reject"
    return f"A z - c t1 2^d = {tuple(w_approx)}, w1 = {tuple(w1)}, c = {c2:+d}: {verdict}"


for y in ([9, -31], [1, -13]):
    sig = sign(y)
    if sig:
        break
print("signature (c, z, h) =", (sig[0], tuple(sig[1]), tuple(sig[2])))
print("verify with the hint:   ", verify(sig))
print("verify without the hint:", verify(sig, hints=False))
```

</details>

## The challenge polynomial {#challenge}

The challenge $c$ must come from a large set. A forger who could guess $c$ in advance could run the honest-verifier simulator of the previous chapter: pick $z$ first, compute the commitment that makes it valid, and hope the hash returns the guessed $c$. With a tiny challenge set that hope pays off often. At the same time $c$ must stay short, because $\beta = \tau\eta$ enters every bound of the scheme.

In ML-DSA, $\tau$ of the 256 coefficients of $c$ are $+1$ or $-1$ and the other $256 - \tau$ are zero. $\mathrm{SampleInBall}$ builds it from the bytes of SHAKE256 applied to $\tilde c$: the first eight bytes supply sign bits, and the following bytes drive a Fisher-Yates shuffle that places each new nonzero entry in a random slot, rejecting bytes that name a slot outside the current range. The number of possible challenges is

$$
\binom{256}{\tau} 2^{\tau},
$$

which for $\tau = 39$ is about $2^{192}$. FIPS 204 lists this as the challenge entropy of ML-DSA-44: 192 bits, and 225 and 257 for the larger sets.

<details><summary>Full program: SampleInBall with SHAKE256 and the challenge entropy</summary>

```python title="sampleinball.py"
# SampleInBall from FIPS 204: a challenge with exactly tau coefficients +1 or -1.
# Toy code for learning; real systems use a vetted ML-DSA library.
import hashlib
from math import comb, log2


def sample_in_ball(seed, tau, n=256):
    stream = hashlib.shake_256(seed).digest(8 + 4 * n)   # SHAKE256 output, read in order
    signs = int.from_bytes(stream[:8], "little")         # bit k signs the k-th new entry
    pos, c = 8, [0] * n
    for i in range(n - tau, n):                          # an inside-out Fisher-Yates shuffle
        while stream[pos] > i:                           # reject bytes that do not name a slot <= i
            pos += 1
        j = stream[pos]
        pos += 1
        c[i] = c[j]
        c[j] = -1 if (signs >> (i + tau - n)) & 1 else 1
    return c


c = sample_in_ball(bytes(32), 39)
print("nonzero:", sum(x != 0 for x in c), " +1:", c.count(1), " -1:", c.count(-1))
print("first nonzero positions:", [i for i, x in enumerate(c) if x][:8])
for tau in (39, 49, 60):
    print(f"tau = {tau}: log2(C(256, tau) * 2^tau) = {log2(comb(256, tau)) + tau:.1f}")
```

```text id="sampleinball-out"
nonzero: 39  +1: 19  -1: 20
first nonzero positions: [5, 17, 18, 23, 25, 29, 30, 34]
tau = 39: log2(C(256, tau) * 2^tau) = 192.8
tau = 49: log2(C(256, tau) * 2^tau) = 225.3
tau = 60: log2(C(256, tau) * 2^tau) = 257.0
```

</details>

## Parameter sets and sizes {#parameters}

FIPS 204 defines three parameter sets. All use $q = 8380417$, $n = 256$ and $d = 13$; the security category, the dimensions and the bounds are:

| set | category | $(k, \ell)$ | $\eta$ | $\tau$ | $\beta = \tau\eta$ | $\omega$ |
|---|---|---|---|---|---|---|
| ML-DSA-44 | 2 | (4, 4) | 2 | 39 | 78 | 80 |
| ML-DSA-65 | 3 | (6, 5) | 4 | 49 | 196 | 55 |
| ML-DSA-87 | 5 | (8, 7) | 2 | 60 | 120 | 75 |

The masks, the rounding and the cost of signing:

| set | $\gamma_1$ | $\gamma_2$ | challenge bits | attempts |
|---|---|---|---|---|
| ML-DSA-44 | $2^{17}$ | $(q-1)/88$ | 192 | 4.25 |
| ML-DSA-65 | $2^{19}$ | $(q-1)/32$ | 225 | 5.1 |
| ML-DSA-87 | $2^{19}$ | $(q-1)/32$ | 257 | 3.85 |

The sizes in bytes:

| set | public key | secret key | signature |
|---|---|---|---|
| ML-DSA-44 | 1312 | 2560 | 2420 |
| ML-DSA-65 | 1952 | 4032 | 3309 |
| ML-DSA-87 | 2592 | 4896 | 4627 |

Every size follows from the parameters. For ML-DSA-44 the public key is the 32-byte seed plus $4 \cdot 256$ coefficients of 10 bits, $32 + 1280 = 1312$ bytes. The signature is dominated by $z$: $\ell \cdot 256 = 1024$ coefficients in a range of width $2\gamma_1 = 2^{18}$, so 18 bits each and 2304 bytes. Add 32 bytes for $\tilde c$ and $\omega + k = 84$ bytes of hints, and the total is 2420. The expected number of attempts is roughly $e^{256\beta(\ell/\gamma_1 + k/\gamma_2)}$, the product of the chances that the first two checks pass; the last two almost never fail.

```python title="params.py"
# ML-DSA key and signature sizes, and the expected number of signing attempts,
# computed from the parameters of FIPS 204 and compared with its size table.
from math import exp

Q, N, D = 8380417, 256, 13
SETS = {  # k, l, eta, tau, gamma1, gamma2, omega, lambda; then pk, sk, sig from the standard
    "ML-DSA-44": (4, 4, 2, 39, 2**17, (Q - 1) // 88, 80, 128, 1312, 2560, 2420),
    "ML-DSA-65": (6, 5, 4, 49, 2**19, (Q - 1) // 32, 55, 192, 1952, 4032, 3309),
    "ML-DSA-87": (8, 7, 2, 60, 2**19, (Q - 1) // 32, 75, 256, 2592, 4896, 4627),
}
print("set        beta  z bits    pk    sk   sig  attempts")
for name, (k, l, eta, tau, g1, g2, omega, lam, *table) in SETS.items():
    beta = tau * eta
    zbits = 1 + (g1 - 1).bit_length()           # z has coefficients in [-gamma1 + 1, gamma1]
    t1bits = (Q - 1).bit_length() - D           # 23 - 13 = 10 bits per coefficient of t1
    pk = 32 + N * k * t1bits // 8               # rho and t1
    sk = 32 + 32 + 64 + N * (k + l) * (2 * eta).bit_length() // 8 + N * k * D // 8
    sig = lam // 4 + N * l * zbits // 8 + omega + k   # c-tilde, z, hints
    attempts = exp(N * beta * (l / g1 + k / g2))
    assert [pk, sk, sig] == table
    print(f"{name}  {beta:4}  {zbits:6}  {pk:4}  {sk:4}  {sig:4}  {attempts:8.2f}")
```

```text id="params-out"
set        beta  z bits    pk    sk   sig  attempts
ML-DSA-44    78      18  1312  2560  2420      4.25
ML-DSA-65   196      20  1952  4032  3309      5.09
ML-DSA-87   120      20  2592  4896  4627      3.85
```

The estimate gives 5.09 for ML-DSA-65, which the standard rounds to 5.1. Compared with a 64-byte ECDSA signature, an ML-DSA-65 signature is about 50 times larger and its public key about 30 times larger. The cost of ML-DSA is mostly bytes. Signing takes a few attempts on average, and verifying is a handful of matrix-vector products in the NTT domain.

<Quiz id="q4" />

## Deterministic or hedged signing {#hedged}

The mask seed $\rho'' = H(K \,\|\, rnd \,\|\, \mu)$ depends on a 256-bit value $rnd$. Setting $rnd$ to zero makes signing **deterministic**: signing one message twice produces identical signatures, and a broken random number generator can never cause two different signatures to reuse a mask, the failure that has leaked ECDSA keys in practice.

Determinism brings its own risk on hardware an attacker can touch. Sign the same message twice and the mask $y$ is the same both times. If a glitch during the second run corrupts the challenge to $c'$, the two responses satisfy

$$
z - z' = (c - c')\,s_1 ,
$$

and $c - c'$ is known, so $s_1$ can be solved for. FIPS 204 therefore makes the **hedged** variant the default: $rnd$ is fresh randomness, mixed with the secret $K$, so a weak random number generator still cannot cause mask reuse, and a repeated message no longer repeats the mask. The deterministic variant is allowed where fault attacks are not a concern.

The number of attempts varies from signature to signature, so signing time varies too. That is safe: whether an attempt is rejected depends on the mask and the challenge, and the rejection rule was designed so that the published signatures have a distribution independent of the secret.

<Quiz id="q5" />

## What the security rests on {#security}

Three lattice problems carry the security of ML-DSA.

- **Module-LWE** says that $(A, t)$ looks uniformly random, so the public key hides $s_1$ and $s_2$.
- **Module-SIS** says that no efficient algorithm finds a short vector $v \ne 0$ with $[I \mid A]\,v = 0$. This makes ML-DSA strongly unforgeable: if someone held two distinct valid signatures of one message sharing the same $w_1$, their difference would be such a vector.
- **SelfTargetMSIS** says that, given $A$ and access to the hash, nobody can efficiently produce a short vector $v = (r, c)$ whose image under $[I \mid A \mid t]$ hashes, together with $\mu$, back to the $c$ inside $v$. A forger who produces a valid signature has solved exactly this problem.

Against classical attackers, SelfTargetMSIS reduces to MSIS by the forking lemma: run the forger, rewind it to the moment it asked for $c$, answer with a different hash value, and subtract the two forgeries. A quantum attacker may query the hash in superposition, and rewinding such an attacker is the step these proofs cannot carry over. The designers therefore state SelfTargetMSIS as an assumption of its own and give a proof with the hash modelled as a random oracle that the attacker may query in superposition (the QROM).

> [!DEEPER] Going deeper
> Kiltz, Lyubashevsky and Schaffner (EUROCRYPT 2018) gave the concrete bound. For the deterministic scheme, with the mask generator modelled as an ideal pseudorandom function, a strong-unforgeability attacker's advantage satisfies
>
> $$
> \begin{aligned}
> \mathrm{Adv}^{\mathrm{SUF\text{-}CMA}} \le\ &\mathrm{Adv}^{\mathrm{MLWE}} + \mathrm{Adv}^{\mathrm{STMSIS}}_{\zeta}\\
> &+ \mathrm{Adv}^{\mathrm{MSIS}}_{\zeta'} + 2^{-\alpha + 1}
> \end{aligned}
> $$
>
> with norm bounds
>
> $$
> \begin{aligned}
> \zeta &= \max(\gamma_1 - \beta,\ 2\gamma_2 + 1 + 2^{d-1}\tau),\\
> \zeta' &= \max(2(\gamma_1 - \beta),\ 4\gamma_2 + 2).
> \end{aligned}
> $$
>
> Here $\alpha$ measures in bits how hard the commitment $w_1$ is to guess (its min-entropy), and has nothing to do with the $\alpha$ of Decompose. The bound does not grow with how often the attacker calls the hash, so the parameters follow directly from estimates of how hard MLWE and MSIS are.

<Quiz id="q6" />

## FN-DSA: hash-and-sign done right {#falcon}

The GGH and NTRUSign signatures of the [previous chapter](/lattice-signatures-from-schnorr) had a sound idea. Hash the message to a target point, use a secret short basis to find a lattice point close to it, and publish the difference. Their flaw was how they found the point. Babai's rounding with the secret basis always lands inside the same parallelepiped around the target, so the differences fill out the shape of the basis, and enough signatures reveal it.

Gentry, Peikert and Vaikuntanathan (STOC 2008) replaced the rounding with sampling. The signer draws a **random** lattice point near the target, from a discrete Gaussian distribution centred on it. If the Gaussian is wide enough, the distribution of the output depends only on the lattice and the target, so it is the same whichever good basis the signer used, and the signatures carry no information about the trapdoor. Falcon is the most compact instance of this framework.

## The NTRU lattice and its trapdoor {#ntru}

Falcon works in $R = \mathbb{Z}[x]/(x^n + 1)$ with $n = 512$ or 1024 and the modulus $q = 12289$. The secret key starts with two polynomials $f$ and $g$ with small coefficients, a few units each, where $f$ is invertible modulo $q$. The public key is

$$
h = g f^{-1} \bmod q .
$$

It defines the NTRU lattice

$$
\Lambda_h = \{(u, v) \in R^2 : u + vh \equiv 0 \pmod q\},
$$

of dimension $2n$. Anyone can write down a basis of it from $h$, the rows of $\begin{pmatrix} q & 0 \\ -h & 1 \end{pmatrix}$, but this basis is bad: one row is long and the other has the huge coefficients of $h$. The owner knows a short vector, $(g, -f)$, which lies in the lattice because $g - fh \equiv 0 \pmod q$.

One short vector is not a basis. Key generation finds a second one by solving the **NTRU equation**

$$
fG - gF = q
$$

for polynomials $F$ and $G$ that are also small, though larger than $f$ and $g$. Then $(G, -F)$ lies in the lattice too, because

$$
\begin{aligned}
G - Fh &\equiv (fG - gF)\,f^{-1}\\
&= q f^{-1} \equiv 0 \pmod q .
\end{aligned}
$$

The $2 \times 2$ matrix $\begin{pmatrix} g & -f \\ G & -F \end{pmatrix}$ has determinant $fG - gF = q$. Written out as a $2n \times 2n$ integer matrix, its determinant is $q^n$, which is also the determinant of $\Lambda_h$ (for each $v$, the residue of $u$ modulo $q$ is fixed). A full-rank set of lattice vectors with the same determinant as the lattice is a basis of it, so these rows are the secret good basis. Solving the NTRU equation is the expensive part of key generation. It runs a recursion down the tower of rings $x^n + 1$, $x^{n/2} + 1$, and so on, solving a smaller equation at each level and lifting the solution back up.

## Signing with a Gaussian {#gaussian}

To sign $M$, the signer picks a fresh random salt $r$ and hashes to a target $c = \mathrm{Hash}(r \,\|\, M) \in \mathbb{Z}_q^n$. It needs short polynomials $(s_1, s_2)$ with $s_1 + s_2 h \equiv c \pmod q$. The pair $(c, 0)$ meets the congruence, yet it is long. Every other solution has the form $(c, 0) - v$ for a lattice point $v$, so the signer needs a lattice point close to $(c, 0)$, an instance of the closest vector problem that only the good basis makes easy. With the secret basis it samples $v$ from a discrete Gaussian around $(c, 0)$, with $\sigma$ about $1.5\sqrt q$, which is about 166 for $n = 512$.

The signature is $(r, s_2)$. The verifier recomputes $c$, sets $s_1 = c - s_2 h \bmod q$, and accepts if $\|(s_1, s_2)\|^2 \le \beta^2$. For FN-DSA-512 the bound is $\beta^2 = 34034726$, roughly $(1.1\,\sigma\sqrt{2n})^2$.

![Points of a two-dimensional lattice, shaded darker the closer they are to a target drawn as a red cross, with a dashed circle of radius sigma around it. A short red arrow goes to the nearest lattice point, the one Babai rounding returns. A longer green arrow goes to a point further away, one draw of the Gaussian sampler. Two blue arrows from a lattice point at the lower left show the short secret basis vectors (g, minus f) and (G, minus F).](figures/gpv-lattice.svg)

*Figure 3. One target, two ways to pick a lattice point, drawn in the toy NTRU lattice with $q = 97$.*

The toy in Figure 3 takes $n = 1$, where the ring is just the integers and the lattice is a plane. With $f = 5$, $g = 7$ and $q = 97$ the public key is $h = 79$, and solving the NTRU equation gives $(G, -F) = (4, 11)$, so the secret basis is $(7, -5)$ and $(4, 11)$, with determinant 97. A plane is far too small to hide anything: anyone can reduce a two-dimensional basis, and even $(97, 0)$ is a lattice point. The toy shows the mechanics, and the security comes from dimension $2n = 1024$.

Gaussian sampling is what makes the difference, and a short experiment shows it. Take two good bases of the toy lattice, $B$ and $B'$, where $B'$ replaces the second row by the sum of both rows. For random targets, record the error (target minus chosen point) and estimate its covariance. With Babai rounding the covariance is close to $B^{\mathsf T}B/12$, which is $(5.4, 0.75, 12.2)$ for $B$ (entries $xx$, $xy$, $yy$) and $(14.2, 2.6, 5.1)$ for $B'$: the errors reveal which basis was used. With Gaussian sampling at $\sigma = 20$ both give about $\sigma^2 = 400$ on the diagonal and nearly 0 off it.

```python title="falcon_leak.py"
# What a signer's errors reveal: Babai rounding versus Gaussian sampling, two bases of one lattice.
# Toy code for learning; real systems use a vetted FN-DSA library.
import random
from ntru_toy import Q, keygen, klein, babai

h, b1, b2 = keygen(5, 7)
bases = {"B ": (b1, b2), "B'": (b1, (b1[0] + b2[0], b1[1] + b2[1]))}   # same lattice
rng = random.Random(2026)
targets = [(rng.uniform(0, Q), rng.uniform(0, Q)) for _ in range(20000)]


def covariance(errors):                       # entries xx, xy, yy of the error covariance
    n = len(errors)
    return tuple(round(sum(e[i] * e[j] for e in errors) / n, 1) for i, j in ((0, 0), (0, 1), (1, 1)))


for name, B in bases.items():
    for method, sigma in (("Babai rounding", None), ("Gaussian, sigma 20", 20.0)):
        errors = []
        for t in targets:
            v = babai(B, t) if sigma is None else klein(rng, B, t, sigma)
            errors.append((t[0] - v[0], t[1] - v[1]))
        print(f"basis {name}  {method:18} covariance (xx, xy, yy) = {covariance(errors)}")
```

```text id="leak-out"
basis B   Babai rounding     covariance (xx, xy, yy) = (5.3, 0.7, 12.2)
basis B   Gaussian, sigma 20 covariance (xx, xy, yy) = (402.5, 1.1, 397.2)
basis B'  Babai rounding     covariance (xx, xy, yy) = (14.2, 2.5, 5.1)
basis B'  Gaussian, sigma 20 covariance (xx, xy, yy) = (406.0, 1.3, 402.2)
```

<details><summary>Full programs: the toy NTRU keys and sampler, and one signature signed and verified</summary>

```python title="ntru_toy.py"
# A one-dimensional NTRU lattice (n = 1, q = 97) for learning how FN-DSA signs.
# With n = 1 the ring Z[x]/(x + 1) is just the integers, so keys are numbers and the lattice is a plane.
# Toy code for learning; real systems use a vetted FN-DSA library.
from math import exp, floor, sqrt

Q = 97


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1]


def egcd(a, b):                               # returns (g, x, y) with a*x + b*y = g
    if b == 0:
        return a, 1, 0
    g, x, y = egcd(b, a % b)
    return g, y, x - (a // b) * y


def keygen(f, g, q=Q):
    h = g * pow(f, -1, q) % q                 # public key h = g / f mod q
    _, x, y = egcd(f, g)                      # f*x + g*y = 1
    G, F = q * x, -q * y                      # so f*G - g*F = q (the NTRU equation)
    k = round((G * g + F * f) / (g * g + f * f))
    G, F = G - k * g, F - k * f               # shorten (G, -F) against (g, -f); still f*G - g*F = q
    return h, (g, -f), (G, -F)


def gram_schmidt(B):
    b1, b2 = B
    mu = dot(b2, b1) / dot(b1, b1)
    return b1, (b2[0] - mu * b1[0], b2[1] - mu * b1[1])


def sample_z(rng, centre, s):                 # discrete Gaussian on the integers, by rejection
    lo, hi = floor(centre - 6 * s), floor(centre + 6 * s) + 1
    while True:
        x = rng.randint(lo, hi)
        if rng.random() < exp(-(x - centre) ** 2 / (2 * s * s)):
            return x


def klein(rng, B, t, sigma):                  # nearest plane with randomised rounding
    star = gram_schmidt(B)
    v, t = [0, 0], list(t)
    for i in (1, 0):
        n2 = dot(star[i], star[i])
        z = sample_z(rng, dot(t, star[i]) / n2, sigma / sqrt(n2))
        t = [t[0] - z * B[i][0], t[1] - z * B[i][1]]
        v = [v[0] + z * B[i][0], v[1] + z * B[i][1]]
    return v


def babai(B, t):                              # round the coordinates of t in the basis B
    (a, b), (c, d) = B
    det = a * d - b * c
    x = round((t[0] * d - t[1] * c) / det)    # t = x*B[0] + y*B[1]
    y = round((t[1] * a - t[0] * b) / det)
    return [x * a + y * c, x * b + y * d]
```

```python title="falcon_sign.py"
# Key generation, signing and verification in the one-dimensional NTRU toy.
# Toy code for learning; real systems use a vetted FN-DSA library.
import hashlib
import random
from ntru_toy import Q, keygen, klein

SIGMA, BOUND2 = 20.0, 3600                    # toy width and squared norm bound
h, b1, b2 = keygen(5, 7)
print(f"h = {h}; secret basis (g, -f) = {b1}, (G, -F) = {b2}")
print("both in the lattice:", all((u + v * h) % Q == 0 for u, v in (b1, b2)),
      " determinant:", b1[0] * b2[1] - b1[1] * b2[0])


def target(salt, msg):                        # c = Hash(salt || message) mod q
    return int.from_bytes(hashlib.sha256(salt + msg).digest(), "big") % Q


def sign(rng, msg):
    while True:
        salt = rng.randbytes(5)
        c = target(salt, msg)
        v = klein(rng, (b1, b2), (c, 0), SIGMA)
        s1, s2 = c - v[0], -v[1]              # (s1, s2) = (c, 0) - v
        if s1 * s1 + s2 * s2 <= BOUND2:
            return salt, c, v, s1, s2


def verify(msg, salt, s2):
    c = target(salt, msg)
    s1 = (c - s2 * h) % Q
    s1 = s1 - Q if s1 > Q // 2 else s1        # the representative nearest 0
    return s1 * s1 + s2 * s2 <= BOUND2, s1


rng = random.Random(2026)
salt, c, v, s1, s2 = sign(rng, b"hello")
print(f"target (c, 0) = ({c}, 0); sampled lattice point v = {tuple(v)}")
print(f"signature (salt, s2) = ({salt.hex()}, {s2}); s1 = {s1}; |s|^2 = {s1 * s1 + s2 * s2}")
ok, s1v = verify(b"hello", salt, s2)
print("verifier recomputes s1 =", s1v, "and", "accepts" if ok else "rejects")
print("same message signed again:", sign(rng, b"hello")[3:])
```

```text id="sign-out"
h = 79; secret basis (g, -f) = (7, -5), (G, -F) = (4, 11)
both in the lattice: True  determinant: 97
target (c, 0) = (95, 0); sampled lattice point v = (100, -16)
signature (salt, s2) = (19a47e1e51, 16); s1 = -5; |s|^2 = 281
verifier recomputes s1 = -5 and accepts
same message signed again: (54, -4)
```

</details>

**How wide is wide enough.** The output distribution of the ideal sampler mentions only the lattice and the target. Real samplers, such as Klein's algorithm (Babai's nearest-plane method with each rounding step replaced by a random choice), reach that ideal only when $\sigma$ exceeds the longest Gram-Schmidt vector of the basis times a **smoothing factor**

$$
\eta_\epsilon \approx \frac{1}{\pi}\sqrt{\tfrac12 \ln\bigl(4n(1 + 1/\epsilon)\bigr)},
$$

about 1.28 for FN-DSA-512. Below that, the output again depends on the basis and leaks it. A shorter secret basis allows a smaller $\sigma$ and so shorter signatures. Falcon's key generation rejects any $(f, g)$ whose Gram-Schmidt norm exceeds $1.17\sqrt q$, which gives $\sigma \approx 1.28 \cdot 1.17 \cdot \sqrt q \approx 166$.

<Quiz id="q7" />

## Implementing Falcon, and its sizes {#falcon-practice}

The sampler needs the Gram-Schmidt data of the secret basis, and Falcon computes the centres of its Gaussians in floating point, to about 53 bits, the precision of an IEEE double. That makes Falcon hard to deploy. Many small devices have no floating-point unit, and emulating doubles in constant time is slow and easy to get wrong. A sampler whose timing depends on secret values has already been used to recover Falcon keys.

The Gram-Schmidt step also has a cost problem. Done naively on a $2n \times 2n$ basis it takes $O(n^3)$ time and $O(n^2)$ storage. Ducas and Prest's fast Fourier sampling uses the ring structure: it computes an $LDL^*$ decomposition of the Gram matrix recursively in the FFT domain, down the same tower of rings, in $O(n \log n)$. The result is precomputed once and stored with the secret key as the "Falcon tree". This is the "fast-Fourier" in the name Falcon, "Fast-Fourier lattice-based compact signatures over NTRU".

Verification is easy by comparison: the verifier multiplies $s_2$ by $h$ modulo $q$ once and checks a norm, so checking a Falcon signature costs less than checking almost any other post-quantum signature.

| | security category | public key | signature |
|---|---|---|---|
| FN-DSA-512 | 1 | 897 B | 666 B |
| FN-DSA-1024 | 5 | 1793 B | 1280 B |

A public key is one header byte plus $n$ coefficients of 14 bits (since $q < 2^{14}$): $1 + 512 \cdot 14/8 = 897$ bytes. A Falcon-512 public key and signature together take 1563 bytes, against 3732 for ML-DSA-44 ($1312 + 2420$). The difference counts wherever many keys and signatures travel together: TLS certificate chains, DNSSEC records and constrained radio links.

NIST selected Falcon in 2022, together with Dilithium and SPHINCS+. ML-DSA became final in August 2024, but as of December 2026 FIPS 206 for FN-DSA has not been published, and the sizes above come from the Falcon specification. The usual advice is to use FN-DSA where the size of ML-DSA is unacceptable and ML-DSA everywhere else.

> [!DEEPER] Going deeper
> Hawk (Ducas, Postlethwaite, Pulles and van Woerden, 2022) uses the same kind of NTRU lattice but chooses it so that, up to a hidden rotation, the lattice is $\mathbb{Z}^{2n}$. Sampling a Gaussian over the integers is simple and needs no floating point, so Hawk avoids Falcon's hardest implementation problem. Breaking it means recovering that hidden rotation, an instance of the lattice isomorphism problem. In May 2026 Hawk and eight other schemes went through to round three of NIST's call for additional signatures, and no decision on standardising it has been made.

## Choosing a signature {#choosing}

The table collects the schemes a designer chooses between today. Speeds are qualitative, for laptop-class processors, because measured numbers change with every new implementation.

| scheme | hard problem | key (B) | sig. (B) | signing | verifying |
|---|---|---|---|---|---|
| RSA-2048 | factoring, Shor | 256 | 256 | slow | very fast |
| ECDSA P-256 | ECDLP, Shor | 64 | 64 | fast | moderate |
| Ed25519 | ECDLP, Shor | 32 | 64 | fast | fast |
| ML-DSA-44 | MLWE, MSIS | 1312 | 2420 | moderate | fast |
| ML-DSA-65 | MLWE, MSIS | 1952 | 3309 | moderate | fast |
| FN-DSA-512 | NTRU, SIS | 897 | 666 | moderate | very fast |
| SLH-DSA-128s | hashes | 32 | 7856 | very slow | moderate |
| SLH-DSA-128f | hashes | 32 | 17088 | slow | slow |

The first three fall to Shor's algorithm. ML-DSA's security also uses SelfTargetMSIS, FN-DSA signing needs constant-time floating point, and SLH-DSA, the hash-based standard, is the subject of the [next chapter](/hash-based-signatures). ML-DSA's signing time varies because of the rejection loop, but the variation does not depend on the secret.

Three questions settle most choices.

1. **How precious are the bytes?** If keys and signatures travel by the thousand or over a slow link, FN-DSA's 1563 bytes beat ML-DSA's 3732.
2. **How much do you trust lattices?** For a key that must stay trustworthy for decades, such as a root of trust burned into hardware, a mistake in lattice cryptanalysis may be unaffordable. SLH-DSA rests only on hash functions, although its signatures are large and slow to make.
3. **Where does the signer run?** A constrained or physically exposed signer is better served by ML-DSA, which needs only integer arithmetic, with hedged signing against faults.

ML-DSA is the default. FN-DSA is for places where bytes are precious and the signing platform can run its floating-point sampler safely, and SLH-DSA is for long-lived roots of trust that cannot afford a lattice surprise.

<Quiz id="q8" />

## A last exercise {#exercise}

A company ships a sensor that signs its readings in the field, where an attacker can open it and glitch it. The firmware updates for the sensor are signed by a root key that will be used for twenty years and whose public key is burned into the sensor's ROM. Which scheme would you pick for each key, and how would you configure the sensor's signer?

> [!SOLUTION] Show solution
> 1. The sensor's own key signs on exposed hardware. FN-DSA would need a constant-time floating-point sampler on a small processor, and timing leaks in that sampler have recovered keys, so ML-DSA is the better choice: integer arithmetic only.
> 2. Configure it hedged (fresh $rnd$, the FIPS 204 default). With deterministic signing a glitch on a repeated message gives $z - z' = (c - c')s_1$ and reveals $s_1$.
> 3. The root key signs rarely, in a protected facility, and must stay trustworthy for twenty years. Signing speed hardly matters and a 32-byte public key fits easily in ROM, so SLH-DSA is a good fit: its security rests only on hash functions. The price is a signature of 7856 bytes or more on each update, which a firmware download easily absorbs.
