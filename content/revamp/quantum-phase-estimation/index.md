---
title: "Quantum Phase Estimation"
slug: "quantum-phase-estimation"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a quantum computer reads the eigenvalue of a unitary as a binary number: eigenphases, the Hadamard test, the phase estimation circuit and its inverse Fourier transform, the odds when the phase has too many digits, and order finding, the quantum core of Shor's algorithm."
tags: [quantum-computing, phase-estimation, eigenphase, hadamard-test, phase-kickback, inverse-qft, order-finding, modular-exponentiation]
series: "quantum-computing"
series_order: 25
teaches: [qc-eigenphase, qc-hadamard-test, qc-phase-estimation, qc-phase-estimation-success-probability, qc-phase-estimation-qubit-count, qc-phase-estimation-on-superpositions, qc-order-finding, qc-modular-multiplication-unitary, qc-controlled-powers-by-repeated-squaring]
mentions: [qc-phase-kickback, qc-quantum-fourier-transform, qc-eigenvalues-and-eigenvectors, qc-unitary-matrix, qc-born-rule, qc-bloch-sphere, qc-toffoli-gate, qc-shor-algorithm, qc-continued-fractions, qc-hhl-algorithm, qc-iterative-phase-estimation, qc-hamiltonian-simulation]
prerequisites: [the-quantum-fourier-transform, superposition-and-interference, matrices-as-transformations, the-quantum-circuit-model, probability-and-the-born-rule]
merged_from: []
---

The [quantum Fourier transform](/the-quantum-fourier-transform) turns a number stored in the phases of a register into the same number stored in its bits. This chapter puts that to work. A unitary operation $U$ has eigenvectors, states that $U$ changes only by a constant factor, and for a unitary that factor is always a point on the unit circle, $e^{2\pi i\varphi}$. **Phase estimation** is the circuit that reads $\varphi$ out as a binary number. It is the step inside Shor's factoring algorithm that finds a period, and it is how a quantum computer would read off the energy of a molecule.

We start with a single control qubit, grow the circuit to $t$ of them, work out what happens when $\varphi$ has more binary digits than the register holds, and end by writing the order of a number modulo $N$ as an eigenphase.

**Prerequisites:** [eigenvalues and unitary matrices](/matrices-as-transformations#eigen), [phase kickback](/superposition-and-interference#kickback), the [Born rule](/probability-and-the-born-rule#born-rule) and the [quantum Fourier transform](/the-quantum-fourier-transform), whose product formula this chapter uses directly.

## Eigenvalues of a unitary are phases {#eigenphases}

An eigenvector of a matrix $U$ is a nonzero vector that $U$ only rescales:

$$
U\ket{u} = \lambda\ket{u},
$$

and the number $\lambda$ is its eigenvalue. We always take $\ket{u}$ normalised, $\braket{u|u} = 1$. For a general matrix, $\lambda$ can be any complex number. For a unitary it cannot. A unitary satisfies $U^\dagger U = I$, and taking the inner product of $U\ket{u}$ with itself gives

$$
1 = \bra{u}U^\dagger U\ket{u} = \bar\lambda\lambda\braket{u|u} = |\lambda|^2 .
$$

So every eigenvalue of a unitary has modulus 1 and lies on the unit circle. A number like $2$ or $0.5i$ is never the eigenvalue of a unitary. We write the eigenvalue as

$$
\lambda = e^{2\pi i\varphi}, \qquad 0 \le \varphi < 1,
$$

and call $\varphi$ the **eigenphase**. Each point of the circle has exactly one $\varphi$ in this range. Pulling the $2\pi$ out of the angle is deliberate: it leaves $\varphi$ as a fraction of a full turn, and a fraction can be written in binary,

$$
\varphi = 0.\varphi_1\varphi_2\varphi_3\ldots = \frac{\varphi_1}{2} + \frac{\varphi_2}{4} + \frac{\varphi_3}{8} + \cdots,
$$

with every digit $\varphi_j$ equal to 0 or 1. A quarter turn is $0.01_2$ and three eighths of a turn is $0.011_2$.

The familiar quantum gates already have tidy eigenphases. The Pauli $Z = \mathrm{diag}(1, -1)$ leaves $\ket{0}$ alone, eigenvalue $1 = e^{2\pi i \cdot 0}$, and flips the sign of $\ket{1}$, eigenvalue $-1 = e^{2\pi i/2}$. The quantum gate $T = \mathrm{diag}(1, e^{i\pi/4})$ multiplies $\ket{1}$ by $e^{i\pi/4} = e^{2\pi i/8}$. The bit flip $X$ has eigenvectors $\ket{+}$ and $\ket{-}$ with eigenvalues $+1$ and $-1$: the same phases as $Z$, on different vectors.

| Matrix | Eigenvector | Eigenvalue | $\varphi$ | $\varphi$ in binary |
|---|---|---|---|---|
| $Z$ | $\ket{0}$ | $1$ | $0$ | $0.0_2$ |
| $Z$ | $\ket{1}$ | $-1$ | $1/2$ | $0.1_2$ |
| $X$ | $\ket{-}$ | $-1$ | $1/2$ | $0.1_2$ |
| $T$ | $\ket{1}$ | $e^{2\pi i/8}$ | $1/8$ | $0.001_2$ |

Two sources of eigenphases matter far more than single quantum gates. The first is time evolution. The [Schrödinger equation](/the-schrodinger-equation#separation) makes a state of definite energy $E$ evolve as $e^{-iEt/\hbar}$, so $U = e^{-i\hat H t/\hbar}$ has the energy eigenstates as eigenvectors with eigenphases $\varphi = -Et/(2\pi\hbar) \bmod 1$. Reading $\varphi$ reads the energy. The second is multiplication by a number modulo $N$, whose eigenphases hold a period; the [order-finding section](#order-finding) shows how.

> [!DEFINITION] The phase estimation problem
> We are given a way to apply a unitary $U$ on $L$ qubits under the control of one extra qubit, and a register prepared in an eigenvector $\ket{u}$ with eigenphase $\varphi$. The task is to output $\varphi$ to $n$ binary digits, with probability at least $1 - \epsilon$ of being right.

The matrix of $U$ is not part of the input. For the large $L$ of real applications it has $2^L$ rows, far too many to write down. What the algorithm needs is the ability to apply $U$ under the control of one qubit, and to apply its powers $U^2, U^4, U^8, \ldots$ at a reasonable cost. That second requirement decides whether phase estimation is efficient, as the [circuit section](#circuit) shows.

<Quiz id="q1" />

## One control qubit: the Hadamard test {#hadamard-test}

The simplest way to make an eigenvalue visible uses one extra qubit. Figure 1 shows the circuit. A control qubit starts in $\ket{0}$, the target register holds $\ket{u}$, and the control passes a Hadamard, then controls $U$, then passes a second Hadamard before it is measured.

![A circuit with two wires. The top wire starts in ket 0 and passes H, a control dot joined to a box U on the bottom wire, a second H and a measurement. The bottom wire starts in ket u and leaves as ket u.](figures/hadamard-test.svg)

*Figure 1. The Hadamard test. The target enters and leaves as the eigenvector; only the control is measured.*

Follow the state step by step. The first Hadamard puts the control in an equal superposition:

$$
\ket{0}\ket{u} \;\longrightarrow\; \tfrac{1}{\sqrt 2}\big(\ket{0} + \ket{1}\big)\ket{u}.
$$

Controlled-$U$ does nothing to the branch where the control is $\ket{0}$. In the branch where it is $\ket{1}$ it applies $U$ to the target, and because the target is an eigenvector, $U\ket{u} = e^{2\pi i\varphi}\ket{u}$. The factor is just a number, so it can be written on either register, and we write it on the control:

$$
\tfrac{1}{\sqrt 2}\big(\ket{0} + e^{2\pi i\varphi}\ket{1}\big)\ket{u}.
$$

This is [phase kickback](/superposition-and-interference#kickback). The eigenvalue has moved onto the control as a relative phase, the target is exactly where it started, and the two registers are not entangled, so $\ket{u}$ can be used again. The second Hadamard sends $\ket{0}$ to $(\ket{0} + \ket{1})/\sqrt2$ and $\ket{1}$ to $(\ket{0} - \ket{1})/\sqrt2$, which gives

$$
\tfrac{1}{2}\Big[\big(1 + e^{2\pi i\varphi}\big)\ket{0} + \big(1 - e^{2\pi i\varphi}\big)\ket{1}\Big]\ket{u}.
$$

For the probabilities we need $|1 + e^{i\alpha}|^2 = (1 + \cos\alpha)^2 + \sin^2\alpha = 2 + 2\cos\alpha$. The Born rule then gives

$$
\begin{aligned}
\Pr(0) &= \frac{2 + 2\cos 2\pi\varphi}{4} = \cos^2(\pi\varphi),\\
\Pr(1) &= \sin^2(\pi\varphi).
\end{aligned}
$$

When $\varphi = 0$ the control reads 0 every time, and when $\varphi = 1/2$ it reads 1 every time. So if we know the phase is one of those two, a single run gives its first binary digit $\varphi_1$ with certainty. Any other phase only tilts the odds: for $T$, $\varphi = 1/8$ and $\Pr(0) = \cos^2(\pi/8) \approx 0.854$.

The program below simulates the circuit with matrices for $Z$, $S = \mathrm{diag}(1, i)$ and $T$, each acting on $\ket{1}$, and then imitates a laboratory that only sees the counts. Like every program in this chapter, it is a small state-vector model written for learning; real quantum software is built on tested libraries.

```python title="hadamard_test.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)


def hadamard_test(U, u):                 # Pr(control reads 0); the control is the top qubit
    Z = np.zeros_like(U)
    cU = np.block([[np.eye(len(U)), Z], [Z, U]])     # |0><0| (x) I + |1><1| (x) U
    Hc = np.kron(H, np.eye(len(u)))                  # H on the control only
    psi = Hc @ cU @ Hc @ np.kron([1, 0], u)
    return np.sum(np.abs(psi[:len(u)]) ** 2)


one = np.array([0, 1])
for name, lam in [("Z", -1), ("S", 1j), ("T", np.exp(1j * np.pi / 4))]:
    phi = np.angle(lam) / (2 * np.pi) % 1
    p0 = hadamard_test(np.diag([1, lam]).astype(complex), one)
    print(f"U = {name}  phi = {phi:.3f}  Pr(0) = {p0:.4f}  cos^2(pi phi) = {np.cos(np.pi * phi) ** 2:.4f}")

rng = np.random.default_rng(7)           # seeded, so every run prints the same
p = hadamard_test(np.diag([1, np.exp(1j * np.pi / 4)]), one)
for shots in (100, 10000):               # 1000 repeated experiments of `shots` runs each
    est = rng.binomial(shots, p, size=1000) / shots
    print(f"T, {shots:5d} shots: typical error {np.sqrt(np.mean((est - p) ** 2)):.4f}")
```

```text id="hadamard-test-out"
U = Z  phi = 0.500  Pr(0) = 0.0000  cos^2(pi phi) = 0.0000
U = S  phi = 0.250  Pr(0) = 0.5000  cos^2(pi phi) = 0.5000
U = T  phi = 0.125  Pr(0) = 0.8536  cos^2(pi phi) = 0.8536
T,   100 shots: typical error 0.0350
T, 10000 shots: typical error 0.0035
```

The simulated $\Pr(0)$ agrees with $\cos^2(\pi\varphi)$ in all three rows. The last two lines show why counting is a poor way to learn many digits. Each repeats a counting experiment a thousand times and reports the typical error of the estimated $\Pr(0)$: about $0.035$ with 100 shots and about $0.0035$ with 10,000. A hundred times as many shots buy only ten times the accuracy, because the error shrinks like $1/\sqrt{\text{shots}}$, as the chapter on [shots and precision](/probability-and-the-born-rule#shots) showed. Each extra binary digit of $\varphi$ halves the error we can tolerate, so it multiplies the number of shots by four, and $n$ digits cost about $4^n$ runs.

The $S$ row hides a second problem. With $\varphi = 1/4$ the control ends up as $(\ket{0} + i\ket{1})/\sqrt2$, a point on the equator of the [Bloch sphere](/the-bloch-sphere) that faces the $y$ direction. The Hadamard and the measurement together measure along $x$, and a state facing $y$ gives a fair coin, $\Pr(0) = 1/2$. The phase is fully present in the qubit, but this measurement cannot see it. The test measures only $\cos 2\pi\varphi$, and $\varphi = 1/4$ and $\varphi = 3/4$ give the same cosine, so no number of repetitions separates them. Phase estimation removes both problems at once. It uses one control qubit per binary digit, and it lets each digit's measurement use what the other qubits know about the rest of the phase.

<Quiz id="q2" />

## The phase estimation circuit {#circuit}

Phase estimation uses $t$ control qubits, numbered 1 at the top to $t$ at the bottom, and a target register of $L$ qubits in $\ket{u}$. Every control gets a Hadamard. Control $l$ then drives the power $U^{2^{t-l}}$, so the top qubit controls $U^{2^{t-1}}$ and the bottom one controls $U$ itself. Figure 2 draws the case $t = 3$.

![A circuit with three control wires, each starting in ket 0 and passing H, above a target bundle of L qubits in ket u. The bottom control drives U to the power 1, the middle U squared and the top U to the fourth, all on the target. A box marked QFT dagger spans the three controls, which are then measured to give phi 1, phi 2 and phi 3. The target leaves as ket u.](figures/qpe-circuit.svg)

*Figure 2. Phase estimation with three control qubits. Control $l$ drives $U^{2^{t-l}}$, so the top qubit carries the highest power.*

A power of $U$ has the same eigenvector, with the phase multiplied: $U^m\ket{u} = e^{2\pi i m\varphi}\ket{u}$. Kickback from $U^{2^{t-l}}$ therefore leaves control $l$ in

$$
\tfrac{1}{\sqrt 2}\big(\ket{0} + e^{2\pi i\, 2^{t-l}\varphi}\ket{1}\big).
$$

The target is untouched by every step, so after all $t$ controlled powers the control register is a product of these qubits:

$$
\begin{aligned}
\ket{\Phi} = \tfrac{1}{\sqrt{2^t}}\,&\big(\ket{0} + e^{2\pi i\,2^{t-1}\varphi}\ket{1}\big)\\
&\otimes \cdots \otimes \big(\ket{0} + e^{2\pi i\varphi}\ket{1}\big).
\end{aligned}
$$

Multiplying out the brackets turns it into a sum over all $t$-bit strings. Choosing $\ket{1}$ from qubit $l$ adds $2^{t-l}$ to the exponent's multiplier and also contributes the bit of weight $2^{t-l}$ to the string $k$, so the multiplier is exactly the number $k$:

$$
\ket{\Phi} = \frac{1}{\sqrt{2^t}} \sum_{k=0}^{2^t - 1} e^{2\pi i\varphi k}\ket{k}.
$$

For $t = 2$ this reads $\tfrac12\big(\ket{00} + e^{2\pi i\varphi}\ket{01} + e^{2\pi i\, 2\varphi}\ket{10} + e^{2\pi i\, 3\varphi}\ket{11}\big)$.

Now suppose the phase has exactly $t$ binary digits, $\varphi = 0.\varphi_1\varphi_2\ldots\varphi_t$. Then $\varphi = b/2^t$ for the integer $b$ whose binary digits are $\varphi_1\varphi_2\ldots\varphi_t$. With $\omega = e^{2\pi i/2^t}$ every phase factor is $e^{2\pi i\varphi k} = \omega^{bk}$, and the register is

$$
\ket{\Phi} = \frac{1}{\sqrt{2^t}} \sum_{k=0}^{2^t - 1} \omega^{bk}\ket{k} = \mathrm{QFT}_{2^t}\ket{b}.
$$

This is the whole idea of phase estimation. The controlled powers write $\varphi$ into the register as the Fourier transform of the number $2^t\varphi$. The inverse Fourier transform, which is the QFT circuit run backwards with every quantum gate replaced by its adjoint, turns it back into the basis state $\ket{b}$, and measuring the controls reads the digits $\varphi_1\ldots\varphi_t$ with certainty.

**Why the top qubit gets the highest power.** Control $l$ carries the phase $2^{t-l}\varphi$. Multiplying a binary fraction by $2^{t-l}$ shifts its point $t - l$ places to the right, and the whole-number part that moves in front of the point drops out, because $e^{2\pi i m} = 1$ for every integer $m$. What remains is

$$
e^{2\pi i\, 2^{t-l}\varphi} = e^{2\pi i\, 0.\varphi_{t-l+1}\ldots\varphi_t}.
$$

The top qubit keeps only the last digit, $0.\varphi_t$, and the bottom qubit keeps them all, $0.\varphi_1\varphi_2\ldots\varphi_t$. The product formula of the QFT has the same shape: its top qubit carries $0.j_t$ and its bottom qubit $0.j_1 j_2 \ldots j_t$. The two match factor by factor, so the register is the QFT of $\ket{b}$ in the right qubit order, and no swaps are needed between the controlled powers and the inverse QFT. Wiring the top qubit to $U^1$ instead would reverse the factors and cost a row of swaps.

**What it costs.** The circuit uses $t$ Hadamards, $t$ controlled powers and an inverse QFT of $O(t^2)$ quantum gates. The controlled powers are where the danger lies. Building controlled-$U^{2^{t-1}}$ as $2^{t-1}$ copies of controlled-$U$ costs a number of quantum gates exponential in $t$, and the whole method is efficient only when $U^{2^j}$ can be applied at a cost that grows polynomially in $j$. Modular multiplication has this property: $U^{2^j}$ is multiplication by the constant $x^{2^j} \bmod N$, which a classical computer finds with $j$ squarings, so every power costs about as much as $U$ itself. Time evolution is a middle case. There $U^{2^j} = e^{-i\hat H\, 2^j t/\hbar}$ is the same evolution for a longer time, so no new kind of circuit is needed, but simulating a longer time generally costs more in proportion, and each extra digit roughly doubles the work. Chemistry wants the energy only to a fixed accuracy, which keeps that cost affordable.

<Quiz id="q3" />

## Exact phases worked through {#exact-examples}

**One control and $Z$.** Take $U = Z$ with $\ket{u} = \ket{1}$, so $\varphi = 1/2 = 0.1_2$, and a single control, $t = 1$. On one qubit the QFT and its inverse are both just $H$. After the Hadamard and the controlled-$Z$, the control holds

$$
\tfrac{1}{\sqrt 2}\big(\ket{0} + e^{2\pi i/2}\ket{1}\big) = \tfrac{1}{\sqrt 2}\big(\ket{0} - \ket{1}\big) = \ket{-},
$$

and $H\ket{-} = \ket{1}$. The measurement reads 1, so $\varphi = 0.1_2 = 1/2$. With $\ket{u} = \ket{0}$ instead, eigenphase 0, the control stays $\ket{+}$, the final $H$ returns $\ket{0}$, and the reading is $\varphi = 0$. With one control, phase estimation is the Hadamard test.

**Three controls and $T$.** Take $U = T$ with $\ket{u} = \ket{1}$. The phase $\varphi = 1/8 = 0.001_2$ has three binary digits, so we use $t = 3$. The table lists what each control receives.

| Control | Power | Phase factor | As a fraction | Control state |
|---|---|---|---|---|
| 1 | $U^4$ | $e^{2\pi i \cdot 4/8} = -1$ | $1/2 = 0.1_2$ | $(\ket{0} - \ket{1})/\sqrt2$ |
| 2 | $U^2$ | $e^{2\pi i \cdot 2/8} = i$ | $1/4 = 0.01_2$ | $(\ket{0} + i\ket{1})/\sqrt2$ |
| 3 | $U^1$ | $e^{2\pi i/8}$ | $1/8 = 0.001_2$ | $(\ket{0} + e^{i\pi/4}\ket{1})/\sqrt2$ |

Now read the table against the product formula for $\mathrm{QFT}_8\ket{j_1 j_2 j_3}$, whose three factors carry the phases $0.j_3$, $0.j_2 j_3$ and $0.j_1 j_2 j_3$. The first factor needs $0.j_3 = 1/2$, so $j_3 = 1$. The second needs $0.j_2 j_3 = 1/4 = 0.01_2$, so $j_2 = 0$. The third needs $0.j_1 j_2 j_3 = 1/8$, so $j_1 = 0$. Together these say that the control register equals $\mathrm{QFT}_8\ket{001}$. Undoing the transform leaves $\ket{001}$, and a single run reads $001$, that is, $\varphi = 0.001_2 = 1/8$.

The next program simulates the full circuit for any $U$, $\ket{u}$ and $t$. It keeps the state as a table whose row $k$ holds the target's amplitudes for control value $k$, applies each controlled power to the rows where its qubit is 1, and finishes with the matrix of the inverse QFT. Nothing in it uses the formulas derived above, so it is an independent check of them.

```python title="qpe.py"
import numpy as np


def qpe(U, u, t):                        # Pr(b) for b = 0 .. 2^t - 1; qubit 1 (top) is the high bit
    M = 2 ** t
    state = np.outer(np.ones(M) / np.sqrt(M), u).astype(complex)   # row k: controls hold k
    for l in range(1, t + 1):            # qubit l controls U^(2^(t-l))
        P = np.linalg.matrix_power(U, 2 ** (t - l))
        on = (np.arange(M) >> (t - l)) & 1 == 1                    # rows where qubit l is 1
        state[on] = state[on] @ P.T
    j = np.arange(M)
    iqft = np.exp(-2j * np.pi * np.outer(j, j) / M) / np.sqrt(M)
    return np.sum(np.abs(iqft @ state) ** 2, axis=1)


if __name__ == "__main__":
    Z, T = np.diag([1, -1]), np.diag([1, np.exp(1j * np.pi / 4)])
    one, plus = np.array([0, 1]), np.array([1, 1]) / np.sqrt(2)
    for name, U, u, t in [("Z on |1>", Z, one, 1), ("T on |1>", T, one, 3),
                          ("T on |1>", T, one, 2), ("T on |+>", T, plus, 3)]:
        p = qpe(U, u, t)
        seen = ", ".join(f"{b:0{t}b}: {p[b]:.4f}" for b in range(2 ** t) if p[b] > 1e-9)
        print(f"{name}, t = {t}:  {seen}")
```

```text id="qpe-out"
Z on |1>, t = 1:  1: 1.0000
T on |1>, t = 3:  001: 1.0000
T on |1>, t = 2:  00: 0.4268, 01: 0.4268, 10: 0.0732, 11: 0.0732
T on |+>, t = 3:  000: 0.5000, 001: 0.5000
```

The first two lines are the worked examples: a certain 1 for $Z$ and a certain $001$ for $T$. The third line runs $T$ with only two controls. Then $2^t\varphi = 4/8 = 0.5$ is not an integer, so no basis state $\ket{b}$ matches the register, and the outcome is random. The phase sits halfway between $b = 0$ (estimate $0$) and $b = 1$ (estimate $1/4$), and those two outcomes share most of the probability, $0.427$ each. Too few control qubits for the number of digits never gives an exact answer. The last line, an input that is not an eigenvector, waits for [its own section](#superposition-input).

<Quiz id="q4" />

## When the phase does not fit in t bits {#inexact}

Most phases have no finite binary expansion. One third is $0.010101\ldots_2$ forever, and even $0.3$ never terminates in binary. For such a $\varphi$ the register $\ket{\Phi}$ is not the QFT of any basis state, and we need to know what the inverse QFT produces instead.

The amplitude of outcome $b$ is $\alpha_b = \bra{b}\mathrm{QFT}^\dagger\ket{\Phi}$, the inner product of $\ket{\Phi}$ with $\mathrm{QFT}\ket{b} = 2^{-t/2}\sum_k \omega^{bk}\ket{k}$. Writing $\delta = \varphi - b/2^t$ for the gap between the true phase and the estimate that $b$ stands for,

$$
\alpha_b = \frac{1}{2^t}\sum_{k=0}^{2^t-1} e^{-2\pi i bk/2^t} e^{2\pi i\varphi k} = \frac{1}{2^t}\sum_{k=0}^{2^t-1} e^{2\pi i k\delta}.
$$

If $\delta = 0$, every term is 1 and $\alpha_b = 1$, the exact case. Otherwise we are adding a geometric progression whose common ratio is $e^{2\pi i\delta}$:

$$
\alpha_b = \frac{1}{2^t}\cdot\frac{1 - e^{2\pi i\, 2^t\delta}}{1 - e^{2\pi i\delta}}.
$$

The identity $|1 - e^{i\theta}|^2 = 2 - 2\cos\theta = 4\sin^2(\theta/2)$ turns both moduli into sines and gives the distribution of the outcomes:

$$
\Pr(b) = \frac{\sin^2(\pi\, 2^t\delta)}{2^{2t}\,\sin^2(\pi\delta)}.
$$

Changing $\delta$ by a whole number changes neither sine squared, so the outcomes behave as if they sat on a circle, with $2^t - 1$ next to $0$. If the integer nearest to $2^t\varphi$ is $2^t$ itself, the circuit reports $b = 0$ and the gap is $\delta = \varphi - 1$.

**A worked example.** Take $t = 4$ and $\varphi = 0.3$. Then $2^t\varphi = 4.8$, and the nearest outcome is $b = 5$, the estimate $5/16 = 0.3125$. Its gap is $\delta = 0.3 - 0.3125 = -0.0125$, so $2^t\delta = -0.2$ and

$$
\Pr(5) = \frac{\sin^2(0.2\pi)}{256\,\sin^2(0.0125\pi)} \approx 0.876 .
$$

The neighbours get much less: $\Pr(4) \approx 0.055$ and $\Pr(6) \approx 0.025$, then $\Pr(3) \approx 0.011$ and $\Pr(7) \approx 0.008$, and the remaining eleven outcomes share what is left. Figure 3 shows the whole distribution.

![A bar chart of the probability of each outcome b from 0 to 15 for t = 4 and phi = 0.3. The bar at b = 5 is tallest, labelled 0.876; the bars at 4 and 6 are short and the rest are close to zero. A dashed line marks 4 over pi squared, about 0.405.](figures/inexact-bars.svg)

*Figure 3. Outcome probabilities for $t = 4$ and $\varphi = 0.3$. The peak sits at $b = 5$, the integer nearest to $2^t\varphi = 4.8$.*

The program below computes the same distribution twice, once by simulating the circuit with the `qpe` function from the previous section and once from the formula, and then looks at the worst case.

```python title="inexact.py"
import numpy as np
from qpe import qpe


def formula(b, phi, t):                  # sin^2(pi 2^t d) / (2^(2t) sin^2(pi d)), d = phi - b/2^t
    d = phi - b / 2 ** t
    if abs(d - round(d)) < 1e-12:
        return 1.0
    return np.sin(np.pi * 2 ** t * d) ** 2 / (4 ** t * np.sin(np.pi * d) ** 2)


t, phi = 4, 0.3
p = qpe(np.diag([1, np.exp(2j * np.pi * phi)]), np.array([0, 1]), t)
f = np.array([formula(b, phi, t) for b in range(2 ** t)])
print(f"2^t phi = {2 ** t * phi:.1f}; simulation and formula differ by at most {np.max(np.abs(p - f)):.0e}")
for b in np.argsort(-p)[:5]:
    print(f"b = {b:2d}  estimate {b / 2 ** t:.4f}  Pr = {p[b]:.4f}")
print(f"all {2 ** t} outcomes add up to {p.sum():.4f}")
for t in (1, 2, 4, 8, 16):               # worst case: 2^t phi halfway between two integers
    print(f"t = {t:2d}  halfway case, Pr(nearest) = {formula(0, 0.5 / 2 ** t, t):.4f}")
print(f"4/pi^2 = {4 / np.pi ** 2:.4f}")
```

```text id="inexact-out"
2^t phi = 4.8; simulation and formula differ by at most 7e-16
b =  5  estimate 0.3125  Pr = 0.8756
b =  4  estimate 0.2500  Pr = 0.0551
b =  6  estimate 0.3750  Pr = 0.0248
b =  3  estimate 0.1875  Pr = 0.0113
b =  7  estimate 0.4375  Pr = 0.0077
all 16 outcomes add up to 1.0000
t =  1  halfway case, Pr(nearest) = 0.5000
t =  2  halfway case, Pr(nearest) = 0.4268
t =  4  halfway case, Pr(nearest) = 0.4066
t =  8  halfway case, Pr(nearest) = 0.4053
t = 16  halfway case, Pr(nearest) = 0.4053
4/pi^2 = 0.4053
```

The worst case is a phase that sits exactly halfway between two estimates, $|2^t\delta| = 1/2$. For $t = 4$ the nearest outcome then has probability $1/(256\sin^2(\pi/32)) \approx 0.407$, and as $t$ grows the halfway value falls towards $4/\pi^2 \approx 0.405$. It never goes below that.

> [!THEOREM] The nearest estimate is likely
> Let $b$ be the integer nearest to $2^t\varphi$ (counted around the circle), so that $|2^t\delta| \le 1/2$. Then $\Pr(b) \ge 4/\pi^2 \approx 0.405$, for every $t$ and every $\varphi$.

> [!PROOF]
> The case $\delta = 0$ gives probability 1. Otherwise we need two facts about the sine. First, $|\sin x| \le |x|$ for all $x$. Second, $\sin x \ge 2x/\pi$ for $0 \le x \le \pi/2$, because the sine is concave there and so lies above the straight line from $(0, 0)$ to $(\pi/2, 1)$. The first fact bounds the denominator: $\sin^2(\pi\delta) \le \pi^2\delta^2$. Since $\pi|2^t\delta| \le \pi/2$, the second bounds the numerator: $\sin^2(\pi 2^t\delta) \ge (2 \cdot \pi 2^t|\delta|/\pi)^2 = 4 \cdot 2^{2t}\delta^2$. Dividing,
>
> $$
> \Pr(b) \ge \frac{4 \cdot 2^{2t}\delta^2}{2^{2t}\,\pi^2\delta^2} = \frac{4}{\pi^2}.
> $$

Two points are easy to get wrong here. Phase estimation does not measure the phase exactly; it is exact only when $\varphi$ is a binary fraction with at most $t$ digits. And a single run is far from certain: in the worst case it misses the nearest estimate with probability close to $0.6$. There are two remedies. The first is to repeat the circuit and keep the most frequent result, since each run lands on the nearest estimate with probability at least $0.405$ while every distant outcome is much rarer. The second is to add a few control qubits beyond the $n$ digits we want. The peak then sits on a finer grid, and nearly all of the probability falls within a small distance of $2^t\varphi$, which is all we need when only the first $n$ digits must be right.

**How many control qubits.** An outcome at distance $m = 2^t|\delta|$ from $2^t\varphi$, counted around the circle, has $\Pr(b) \le 1/(4m^2)$, so distant outcomes are rare. Adding these bounds over all outcomes farther than $e$ on both sides gives at most $1/(2(e - 1))$. We accept the outcome if the estimate $b/2^t$ is within $2^{-n}$ of $\varphi$, which is what $n$ correct binary digits means here. Choosing $e = 2^{t-n} - 1$ and asking the failure probability to be at most $\epsilon$ leads to

$$
t = n + \left\lceil \log_2\!\left(2 + \frac{1}{2\epsilon}\right) \right\rceil .
$$

For $n = 10$ digits with $\epsilon = 0.01$, we have $2 + 1/0.02 = 52$ and $\log_2 52 \approx 5.70$, so $t = 10 + 6 = 16$. The extra qubits grow like $\log_2(1/\epsilon)$: halving the allowed failure probability costs about one more qubit, which is why the result is often quoted as $n + O(\log(1/\epsilon))$ control qubits.

> [!DEEPER] Going deeper
> **Where the tail bound comes from.** Choose the representative of $\delta$ with $|\delta| \le 1/2$. The numerator of $\alpha_b$ has $|1 - e^{2\pi i 2^t\delta}| \le 2$, and the denominator has $|1 - e^{2\pi i\delta}| = 2\sin(\pi|\delta|) \ge 4|\delta|$, by the chord bound from the proof above. So $|\alpha_b| \le 2/(2^t \cdot 4|\delta|) = 1/(2m)$ with $m = 2^t|\delta|$, and $\Pr(b) \le 1/(4m^2)$. The outcomes farther than an integer $e \ge 2$ on one side have distances that grow in steps of 1 from at least $e$, so their probabilities add up to at most $\sum_{m \ge e} 1/(4m^2) \le \tfrac14\int_{e-1}^\infty dm/m^2 = 1/(4(e-1))$, and both sides together give $1/(2(e-1))$. An accepted outcome needs $|b - 2^t\varphi| \le 2^{t-n}$, and every outcome within $e = 2^{t-n} - 1$ qualifies. The failure probability is therefore at most $1/(2(2^{t-n} - 2))$, which is at most $\epsilon$ exactly when $2^{t-n} \ge 2 + 1/(2\epsilon)$. Taking the logarithm and rounding up gives the formula for $t$.

The bound is safe rather than tight. The program in the box below adds up the formula for $\Pr(b)$ over every outcome that misses by more than $2^{t-n}$, for $n = 10$ and $\epsilon = 0.01$. The exact failure probability is about $0.0011$ for $\varphi = 0.3$, $0.0024$ for $\varphi = 1/3$, $0.0030$ for $\varphi = 2/7$ and $0.0032$ for a phase halfway between two estimates.

<details><summary>Full program</summary>

```python title="precision.py"
import math


def controls(n, eps):                    # t = n + ceil(log2(2 + 1/(2 eps)))
    return n + math.ceil(math.log2(2 + 1 / (2 * eps)))


def failure(phi, t, n):                  # Pr(|b - 2^t phi| > 2^(t-n)), distance around the circle
    M, total = 2 ** t, 0.0
    for b in range(M):
        dist = abs(b - M * phi) % M
        if min(dist, M - dist) > 2 ** (t - n):
            d = phi - b / M
            total += math.sin(math.pi * M * d) ** 2 / (M * M * math.sin(math.pi * d) ** 2)
    return total


n, eps = 10, 0.01
t = controls(n, eps)
print(f"n = {n}, eps = {eps}: t = {t} control qubits")
for phi in (0.3, 1 / 3, 2 / 7, 0.5 / 2 ** t):
    print(f"phi = {phi:.7f}  failure probability {failure(phi, t, n):.5f}  (bound {eps})")
```

```text id="precision-out"
n = 10, eps = 0.01: t = 16 control qubits
phi = 0.3000000  failure probability 0.00109  (bound 0.01)
phi = 0.3333333  failure probability 0.00237  (bound 0.01)
phi = 0.2857143  failure probability 0.00301  (bound 0.01)
phi = 0.0000076  failure probability 0.00317  (bound 0.01)
```

</details>

Every failure probability is well under the promised $0.01$. Whatever the margin, the output of phase estimation is a random $t$-bit number close to $2^t\varphi$, its precision is set by the number of control qubits we choose to spend, and some classical processing always follows. In Shor's algorithm that processing is the continued-fraction step.

<Quiz id="q5" />

<Quiz id="q6" />

## Inputs that are not eigenvectors {#superposition-input}

So far the target held an eigenvector. Preparing one is often as hard as the problem we want to solve: for a molecule the eigenvector of interest is the ground state itself, and for modular multiplication we will see that it depends on the period we are looking for. So consider a general input. Because the eigenvectors $\ket{u_s}$ of a unitary can be chosen [orthonormal](/matrices-as-transformations#spectral), any state can be expanded in them,

$$
\ket{\psi} = \sum_s c_s\ket{u_s}, \qquad \sum_s |c_s|^2 = 1,
$$

where $\ket{u_s}$ has eigenphase $\varphi_s$. Call the whole circuit $\mathcal{P}$. On a single eigenvector it gives $\mathcal{P}\ket{0^t}\ket{u_s} = \ket{\tilde\varphi_s}\ket{u_s}$, where $\ket{\tilde\varphi_s}$ is the control register's final state: the basis state of the digits when $\varphi_s$ is exact, and the spread-out state of the previous section otherwise. The circuit is linear, so

$$
\mathcal{P}\ket{0^t}\ket{\psi} = \sum_s c_s\ket{\tilde\varphi_s}\ket{u_s}.
$$

When the phases are exact and distinct, the two registers are now entangled. Measuring the controls gives the digits of $\varphi_s$ with probability $|c_s|^2$, and the target collapses to the matching eigenvector $\ket{u_s}$. When the phases are not exact, the probability of outcome $b$ is

$$
\Pr(b) = \sum_s |c_s|^2\, \big|\braket{b|\tilde\varphi_s}\big|^2 .
$$

There are no cross terms between different $s$, because they come multiplied by $\braket{u_s|u_{s'}} = 0$. The circuit behaves exactly as if nature first picked an eigenvector $\ket{u_s}$ with probability $|c_s|^2$ and then ran phase estimation on it. The result is a random eigenphase, weighted by how much of the input lies along each eigenvector. We cannot choose which one we get.

The last line printed by the phase estimation program in the [exact-phase section](#exact-examples) is an example. The input $\ket{+} = (\ket{0} + \ket{1})/\sqrt2$ is an equal mix of the $T$ eigenvectors $\ket{0}$ (phase 0) and $\ket{1}$ (phase $1/8$), and with three controls the circuit reads $000$ or $001$, each with probability $1/2$.

This is how both big applications avoid preparing eigenvectors. In chemistry one prepares a cheap approximation to the ground state that overlaps the true ground state with amplitude $c_0$; each run returns the ground-state energy with probability $|c_0|^2$, and a few repetitions find it. In Shor's algorithm the input is simply $\ket{1}$, which turns out to be a uniform superposition of the eigenvectors of modular multiplication.

<Quiz id="q7" />

## Order finding as phase estimation {#order-finding}

Let $N$ be a positive integer and $x$ a number with $1 < x < N$ and $\gcd(x, N) = 1$, so that $x$ has an [inverse modulo $N$](/gcd-and-modular-inverses). The **order** of $x$ modulo $N$ is the smallest $r \ge 1$ for which $x^r \equiv 1 \pmod N$. Such an $r$ always exists: the powers $x^0, x^1, x^2, \ldots$ can take only finitely many values modulo $N$, so two of them agree, $x^a \equiv x^b$ with $a < b$, and multiplying by the inverse of $x^a$ gives $x^{b-a} \equiv 1$. Factoring $N$ reduces to finding orders like this one, as the next chapter shows. For $N = 15$ and $x = 7$:

$$
\begin{aligned}
7^1 &= 7, \qquad 7^2 = 49 = 3 \cdot 15 + 4 \equiv 4,\\
7^3 &\equiv 7 \cdot 4 = 28 \equiv 13,\\
7^4 &\equiv 7 \cdot 13 = 91 = 6 \cdot 15 + 1 \equiv 1,
\end{aligned}
$$

so $r = 4$, and multiplication by 7 cycles $1 \to 7 \to 4 \to 13 \to 1$.

**The unitary.** Use $L = \lceil \log_2 N\rceil$ qubits and define

$$
U_x\ket{y} =
\begin{cases}
\ket{xy \bmod N}, & 0 \le y < N,\\
\ket{y}, & N \le y < 2^L.
\end{cases}
$$

Multiplying by $x$ can be undone modulo $N$, because $x$ has an inverse, so $y \mapsto xy \bmod N$ sends the numbers $0, 1, \ldots, N-1$ to themselves with no two landing on the same place. $U_x$ therefore only reorders the basis states, and a matrix that reorders basis states is unitary. The second line matters: the $2^L - N$ states that are not numbers modulo $N$ must also go somewhere, and leaving them alone keeps $U_x$ a permutation of all $2^L$ basis states. Without $\gcd(x, N) = 1$ two inputs would share an output and no unitary would do the job. As classical arithmetic that is reversible, $U_x$ can be built from [Toffoli](/randomness-and-reversible-computing#toffoli-universal) logic gates.

**Its eigenvectors.** Writing $\ket{x^k}$ for $\ket{x^k \bmod N}$, define for $s = 0, 1, \ldots, r - 1$

$$
\ket{u_s} = \frac{1}{\sqrt r}\sum_{k=0}^{r-1} e^{-2\pi i sk/r}\ket{x^k}.
$$

The $r$ states $\ket{x^0}, \ldots, \ket{x^{r-1}}$ are distinct, since $x^a \equiv x^b$ with $0 \le a < b < r$ would give $x^{b-a} \equiv 1$ with $0 < b - a < r$, so $\ket{u_s}$ is normalised. Applying $U_x$ moves each $\ket{x^k}$ to $\ket{x^{k+1}}$. Shifting the summation index by one and noting that the last term, $\ket{x^r} = \ket{x^0}$ with factor $e^{-2\pi i s} = 1$, is the old first term,

$$
\begin{aligned}
U_x\ket{u_s} &= \frac{1}{\sqrt r}\sum_{k=0}^{r-1} e^{-2\pi i sk/r}\ket{x^{k+1}}\\
&= e^{2\pi i s/r}\,\frac{1}{\sqrt r}\sum_{k=1}^{r} e^{-2\pi i sk/r}\ket{x^{k}}\\
&= e^{2\pi i s/r}\ket{u_s}.
\end{aligned}
$$

The eigenphase of $\ket{u_s}$ is $\varphi_s = s/r$, so the period $r$ now appears in a phase.

**The input $\ket{1}$.** Preparing $\ket{u_s}$ would require knowing $r$. We do not need to. Adding all the eigenvectors,

$$
\begin{aligned}
\frac{1}{\sqrt r}\sum_{s=0}^{r-1}\ket{u_s} &= \frac{1}{r}\sum_{k=0}^{r-1}\Big(\sum_{s=0}^{r-1} e^{-2\pi i sk/r}\Big)\ket{x^k}\\
&= \ket{1},
\end{aligned}
$$

because the inner sum of [roots of unity](/complex-numbers-and-phase#roots-of-unity) is $r$ for $k = 0$ and $0$ for every other $k$. The state $\ket{1}$ is trivial to prepare, and it is a uniform superposition of all the $\ket{u_s}$ with $|c_s|^2 = 1/r$. By the previous section, phase estimation with $U_x$ on $\ket{1}$ returns an estimate of $s/r$ for a value of $s$ chosen uniformly at random.

**The example $N = 15$, $x = 7$.** With $r = 4$ we have $e^{-2\pi i k/4} = (-i)^k$, and the four eigenvectors are

$$
\begin{aligned}
\ket{u_0} &= \tfrac12\big(\ket{1} + \ket{7} + \ket{4} + \ket{13}\big),\\
\ket{u_1} &= \tfrac12\big(\ket{1} - i\ket{7} - \ket{4} + i\ket{13}\big),\\
\ket{u_2} &= \tfrac12\big(\ket{1} - \ket{7} + \ket{4} - \ket{13}\big),\\
\ket{u_3} &= \tfrac12\big(\ket{1} + i\ket{7} - \ket{4} - i\ket{13}\big).
\end{aligned}
$$

Their eigenphases are $\varphi_0 = 0$, $\varphi_1 = 1/4$, $\varphi_2 = 1/2$ and $\varphi_3 = 3/4$. Check one: $U_7\ket{u_1} = \tfrac12(\ket{7} - i\ket{4} - \ket{13} + i\ket{1})$, which is $i\ket{u_1} = e^{2\pi i/4}\ket{u_1}$. Adding the four and halving, the coefficient of $\ket{1}$ is $1$ while those of $\ket{7}$, $\ket{4}$ and $\ket{13}$ cancel, so the sum is $\ket{1}$. Figure 4 places the four eigenvalues on the unit circle.

![The unit circle with four points at angles 0, 90, 180 and 270 degrees: eigenvalue 1 with phase 0, i with phase 1/4, minus 1 with phase 1/2 and minus i with phase 3/4. An arc from the positive real axis to i marks the angle 2 pi phi 1.](figures/eigen-circle.svg)

*Figure 4. The eigenvalues of multiplication by 7 modulo 15 are the fourth roots of unity, with eigenphases $s/4$.*

The phases $0.00_2$, $0.01_2$, $0.10_2$ and $0.11_2$ have two binary digits each, so with $t = 2$ controls and the input $\ket{1}$ the circuit gives one of $00$, $01$, $10$ and $11$, all equally likely at $1/4$, and $b/4$ equals $s/4$ exactly. The program below builds $U_7$ as a $16 \times 16$ permutation matrix, checks the eigenvectors and the sum, and runs the `qpe` function with two and with eight controls.

```python title="order_finding.py"
import numpy as np
from qpe import qpe
N, x, L = 15, 7, 4
U = np.zeros((2 ** L, 2 ** L))
for y in range(2 ** L):                  # |y> -> |x y mod N> for y < N; identity for y >= N
    U[x * y % N if y < N else y, y] = 1
assert np.allclose(U.T @ U, np.eye(2 ** L))          # a permutation matrix is unitary
r = next(k for k in range(1, N) if pow(x, k, N) == 1)
cycle = [pow(x, k, N) for k in range(r)]
print(f"order of {x} mod {N}: r = {r}, cycle {cycle}")
one, total = np.eye(2 ** L)[1], np.zeros(2 ** L, complex)
for s in range(r):
    u = np.zeros(2 ** L, complex)
    u[cycle] = np.exp(-2j * np.pi * s * np.arange(r) / r) / np.sqrt(r)
    assert np.allclose(U @ u, np.exp(2j * np.pi * s / r) * u)  # eigenphase s/r
    total += u / np.sqrt(r)
print("eigenphases s/r:", [s / r for s in range(r)], "; sum of u_s / sqrt(r) is |1>:", np.allclose(total, one))
for t in (2, 8):
    p = qpe(U, one, t)
    print(f"t = {t}:", ", ".join(f"b = {b} w.p. {p[b]:.2f}" for b in range(2 ** t) if p[b] > 1e-9))
powers = [x]                             # x^(2^j) mod N by repeated squaring
for j in range(1, 4):
    powers.append(powers[-1] ** 2 % N)
assert powers == [pow(x, 2 ** j, N) for j in range(4)]
print(f"x^1, x^2, x^4, x^8 mod {N}:", powers)
```

```text id="order-finding-out"
order of 7 mod 15: r = 4, cycle [1, 7, 4, 13]
eigenphases s/r: [0.0, 0.25, 0.5, 0.75] ; sum of u_s / sqrt(r) is |1>: True
t = 2: b = 0 w.p. 0.25, b = 1 w.p. 0.25, b = 2 w.p. 0.25, b = 3 w.p. 0.25
t = 8: b = 0 w.p. 0.25, b = 64 w.p. 0.25, b = 128 w.p. 0.25, b = 192 w.p. 0.25
x^1, x^2, x^4, x^8 mod 15: [7, 4, 1, 1]
```

With eight controls the outcomes are $0$, $64$, $128$ and $192$, which divided by $2^8 = 256$ are again $s/4$. Here $r = 4$ is a power of 2, so the phases are exact. For most $N$ and $x$ the order is not a power of 2, and the circuit returns only a $t$-bit approximation of $s/r$, with neither $s$ nor $r$ known. Getting $r$ back out of it is classical work, done by the continued-fraction method of the next chapter. The quantum part of Shor's algorithm is now complete.

**Why the controlled powers are cheap.** Shor's algorithm uses about $t \approx 2L$ controls, so the top control needs $U_x^{2^{t-1}}$. Built from copies of $U_x$, that is $2^{2L-1} \approx N^2/2$ multiplications by $x$, hopeless for a large $N$. But $U_x^m\ket{y} = \ket{x^m y \bmod N}$, and the constant $x^{2^j} \bmod N$ comes from $j$ squarings on a classical computer, so controlled-$U_x^{2^j}$ is a single controlled multiplication by a known constant. For $x = 7$ and $N = 15$ the constants are $7, 4, 1, 1$, the last line of the output. Taken together, the controlled powers compute $\ket{k}\ket{1} \mapsto \ket{k}\ket{x^k \bmod N}$: reversible modular exponentiation by repeated squaring, run with the exponent's bits in superposition. That is $O(L)$ controlled multiplications of $O(L^2)$ logic gates each with schoolbook arithmetic, polynomial in $\log N$. Nearly all of the quantum gates in Shor's algorithm are spent on this arithmetic, and the QFT is a small part of the total.

> [!DEEPER] Going deeper
> **Chemistry.** With $U = e^{-i\hat H t/\hbar}$ for a molecule's Hamiltonian, the ground state's eigenphase gives the ground-state energy. Reiher, Wiebe, Svore, Wecker and Troyer (2017) worked out the full resource count for a hard enzyme chemistry problem and made this one of the most studied candidates for an early useful application.
>
> **Linear systems.** The HHL algorithm of Harrow, Hassidim and Lloyd (2009) uses phase estimation to write the eigenvalues of a matrix into a register, inverts them in superposition, and so prepares a state proportional to the solution of a linear system. Whether it gives a practical speed-up is debated, because loading the input and reading out the answer can cost more than the solve.
>
> **One control qubit.** The inverse QFT at the end can be carried out by measuring the controls one at a time and turning each later controlled phase rotation into an ordinary rotation chosen by the earlier results (the semiclassical Fourier transform of Griffiths and Niu). One physical control qubit can then be reused for every digit. Iterative or Kitaev-style estimation and quantum signal processing are further variants. The 2021 resource estimate of Gidney and Ekerå for factoring 2048-bit RSA numbers recycles its control qubits in this way and processes the exponent in windows of several bits per multiplication; there, too, modular exponentiation makes up nearly all of the Toffoli gate count.
>
> **Words in papers.** Phase estimation is abbreviated QPE or PEA (phase estimation algorithm), the control qubits are often called ancilla qubits, and many papers write the eigenvalue as $e^{i\theta}$ with $\theta = 2\pi\varphi$ in $[0, 2\pi)$. "Succeeds with probability at least $4/\pi^2$" and "$t = n + O(\log(1/\epsilon))$ qubits" are the two results of the [section on inexact phases](#inexact).

<Quiz id="q8" />

## A last exercise: multiplication by 4 modulo 15 {#exercise}

Take $N = 15$ and $x = 4$. Find the order of $x$, the eigenphases of $U_4$ that appear when the input is $\ket{1}$, and the outcomes of phase estimation with $t = 3$ controls on $\ket{1}$ with their probabilities. Then explain why $x = 5$ cannot be used.

> [!SOLUTION] Show solution
> 1. The powers are $4^1 = 4$ and $4^2 = 16 \equiv 1 \pmod{15}$, so $r = 2$ and multiplication by 4 cycles $1 \to 4 \to 1$.
> 2. The eigenvectors are $\ket{u_0} = (\ket{1} + \ket{4})/\sqrt2$ and $\ket{u_1} = (\ket{1} - \ket{4})/\sqrt2$, with eigenphases $s/r$, that is $0$ and $1/2$. Their sum divided by $\sqrt2$ is $\ket{1}$.
> 3. Both phases are exact in three bits, $0 = 0.000_2$ and $1/2 = 0.100_2$, so the circuit reads $000$ or $100$, each with probability $1/2$. The reading $100$ is $b = 4$, and $4/8 = 1/2$.
> 4. For $x = 5$, $\gcd(5, 15) = 5$, and $5 \cdot 0 \equiv 5 \cdot 3 \equiv 0 \pmod{15}$. Two inputs share an output, so $y \mapsto 5y \bmod 15$ is not a permutation and no unitary implements it. (A classical computer would already have found the factor 5 from the gcd.)

The next chapter, [Shor's algorithm](/shors-algorithm), takes the $t$-bit estimate of $s/r$ that this circuit returns, recovers $r$ with continued fractions, and turns $r$ into a factor of $N$.

## Sources {#sources}

- Kitaev, "Quantum Measurements and the Abelian Stabilizer Problem", arXiv:quant-ph/9511026, 1995.
- Cleve, Ekert, Macchiavello and Mosca, "Quantum Algorithms Revisited", *Proceedings of the Royal Society of London A*, 1998.
- Griffiths and Niu, "Semiclassical Fourier Transform for Quantum Computation", *Physical Review Letters*, 1996.
- Nielsen and Chuang, *Quantum Computation and Quantum Information*, Cambridge University Press, 2000.
- Harrow, Hassidim and Lloyd, "Quantum Algorithm for Linear Systems of Equations", *Physical Review Letters* 103, 2009.
- Reiher, Wiebe, Svore, Wecker and Troyer, "Elucidating Reaction Mechanisms on Quantum Computers", *Proceedings of the National Academy of Sciences* 114, 2017.
- Gidney and Ekerå, "How to Factor 2048 Bit RSA Integers in 8 Hours Using 20 Million Noisy Qubits", *Quantum*, 2021.
