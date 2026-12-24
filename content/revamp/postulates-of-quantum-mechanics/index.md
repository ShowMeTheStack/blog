---
title: "The Postulates of Quantum Mechanics"
slug: "postulates-of-quantum-mechanics"
date: "2026-12-24"
updated: "2026-12-24"
description: "The four rules every quantum calculation rests on (states, unitary evolution, measurement and composite systems) and what follows from them: no cloning, no perfect distinguishing of overlapping states, the uncertainty relation and the density matrix."
tags: [quantum-computing, postulates, unitary-evolution, measurement, observables, no-cloning, uncertainty-relation, density-matrix]
series: "quantum-computing"
series_order: 14
teaches: [qc-postulates, qc-state-postulate, qc-global-phase, qc-relative-phase, qc-unitary-evolution, qc-projective-measurement, qc-observables, qc-composite-systems, qc-no-cloning, qc-state-discrimination, qc-uncertainty-relation, qc-density-matrix]
mentions: [qc-larmor-precession, qc-entanglement, qc-decoherence, qc-quantum-key-distribution, qc-interpretations]
prerequisites: [stern-gerlach-and-the-qubit, wavefunctions-tunnelling-and-two-levels, tensor-products-and-many-qubits, matrices-as-transformations, probability-and-the-born-rule]
merged_from: []
---

Quantum mechanics has reached us in pieces. The Schrödinger equation gave states that are vectors and change in time by a unitary matrix. The Stern-Gerlach magnets taught us that measuring means choosing a basis: the atom comes out along one of its vectors, picked at random with the Born probabilities, and stays there. Tensor products described two systems at once. This chapter states these pieces as four general rules, the postulates of quantum mechanics, and then derives from them four results that the rest of the series leans on: quantum states cannot be copied, overlapping states cannot be told apart, the spreads of two incompatible quantities obey a trade-off, and a state we are unsure of needs a new object, the density matrix.

**Prerequisites:** [the Stern-Gerlach chapter](/stern-gerlach-and-the-qubit) for spin states such as $\ket{+x}$, [the Schrödinger equation](/the-schrodinger-equation) and [wavefunctions as vectors](/wavefunctions-tunnelling-and-two-levels), [Hermitian and unitary matrices](/matrices-as-transformations#hermitian-unitary) with their [spectral decomposition](/matrices-as-transformations#spectral), [the Born rule](/probability-and-the-born-rule#born-rule) and [tensor products](/tensor-products-and-many-qubits).

## Why a theory rests on postulates {#why-postulates}

Physics likes to build a whole subject on a short list of assumptions. Newtonian mechanics rests on three laws of motion. Classical electromagnetism rests on four equations, in the compact form Oliver Heaviside gave to Maxwell's theory. A **postulate** is such a starting rule: it is assumed, everything else is deduced from it, and the theory is judged by whether the deductions agree with experiment.

Quantum mechanics needs four postulates. The first fixes what we mean by the state of a system, the second governs how that state develops, the third covers measurement, and the fourth handles systems built from parts. No experiment has yet contradicted them.

None of the four is new to you. Each takes a case worked out in an earlier chapter and states it for every system (Figure 1). The particle in a box and the two-level systems gave states as vectors that evolve by $e^{-i\hat{H}t/\hbar}$. The Stern-Gerlach magnets gave the measurement rule. Tensor products gave the rule for composite systems.

![Diagram. Left, three earlier topics in boxes: the Schrödinger equation, Stern-Gerlach magnets and tensor products. Arrows lead from the Schrödinger equation to postulate 1, state (a unit vector), and postulate 2, evolution (a unitary U); from the magnets to postulate 3, measurement (the Born rule); and from tensor products to postulate 4, composites (the tensor product). A dashed outline groups the four postulates, and an arrow leads down to four results derived from them: no cloning of unknown states, no perfect distinguishing, the uncertainty relation and the density matrix.](figures/postulates-map.svg)

*Figure 1. Each postulate generalises a case from an earlier chapter; the four results below follow from them.*

The second half of the chapter shows how much the four rules already contain. The density matrix at the end is the tool that the later chapters on noise and error correction work with.

<Quiz id="q1" />

## Postulate 1: the state {#state}

> [!DEFINITION] Postulate 1 (state)
> To each isolated physical system belongs a **Hilbert space** $\mathcal{H}$, a complex vector space equipped with an inner product. Any state the system can be in is given by a vector $\ket{\psi}$ of length 1 in $\mathcal{H}$, and multiplying that vector by a phase factor $e^{i\alpha}$ gives no new state.

The word *isolated* matters. A system that exchanges energy or information with its surroundings is part of a bigger system, and the last section of the chapter shows what happens then. The set of all vectors $e^{i\alpha}\ket{\psi}$ is called a **ray**, so strictly speaking a physical state is a ray rather than one vector.

Three examples cover everything in this series.

- **A qubit**: $\mathcal{H} = \mathbb{C}^2$ and $\ket{\psi} = \alpha\ket{0} + \beta\ket{1}$ with $|\alpha|^2 + |\beta|^2 = 1$. An electron spin is one, with $\ket{0} = \ket{+z}$ and $\ket{1} = \ket{-z}$.
- **A particle on a line**: the state is a wavefunction $\psi(x)$ with $\int |\psi(x)|^2\,dx = 1$, and the inner product is $\braket{\phi|\psi} = \int \phi^*(x)\,\psi(x)\,dx$. This space has infinitely many dimensions.
- **Several qubits**: $n$ qubits live in $\mathbb{C}^{2^n}$, so three qubits already need 8 complex amplitudes.

Because $\mathcal{H}$ is a vector space, the **superposition principle** comes for free: if $\ket{\psi_1}$ and $\ket{\psi_2}$ are states, then $a\ket{\psi_1} + b\ket{\psi_2}$, rescaled to length 1, is a state too. You have used it already when you added energy eigenstates of the particle in a box, and when $\ket{+z}$ and $\ket{-z}$ combined into $\ket{+x} = (\ket{0} + \ket{1})/\sqrt{2}$.

A superposition is one definite vector. The state $\ket{+x}$ is the state of an atom whose spin points along $+x$, and a magnet turned along $x$ sends every such atom up. Up and down are uncertain only when we ask the $z$ question. Phrases such as "the atom is in two states at once" describe it badly, because the atom is in exactly one state, which happens to be a combination of the two $z$ states.

### Global phase cannot be seen {#global-phase}

Every prediction of quantum mechanics is a probability of the form $|\braket{\phi|\psi}|^2$, as Postulate 3 will say. Multiply the state by $e^{i\alpha}$ and the prediction does not move:

$$
|\braket{\phi|e^{i\alpha}\psi}|^2 = |e^{i\alpha}|^2\,|\braket{\phi|\psi}|^2 = |\braket{\phi|\psi}|^2 ,
$$

because $|e^{i\alpha}| = 1$. The factor also survives evolution unchanged: a unitary $U$ is linear, so $U(e^{i\alpha}\ket{\psi}) = e^{i\alpha}\,U\ket{\psi}$. A **global phase** rides along forever and never shows up in any experiment, which is why Postulate 1 counts $e^{i\alpha}\ket{\psi}$ and $\ket{\psi}$ as the same state.

A **relative phase** is a different matter. Compare

$$
\ket{+x} = \frac{\ket{0} + \ket{1}}{\sqrt{2}}, \qquad \ket{-x} = \frac{\ket{0} - \ket{1}}{\sqrt{2}} .
$$

Both give 50/50 in a $z$ magnet. A magnet along $x$, however, sends every $\ket{+x}$ atom up and every $\ket{-x}$ atom down, so the two are told apart with certainty. The only difference is the sign of one component relative to the other. By contrast, $-\ket{+x} = e^{i\pi}\ket{+x}$ flips both signs at once and is the same state as $\ket{+x}$. The rule to remember: a factor that multiplies the whole vector is invisible, and a factor that multiplies one component relative to the others is physics.

<Quiz id="q2" />

## Postulate 2: evolution {#evolution}

> [!DEFINITION] Postulate 2 (evolution)
> The state of an isolated system changes in time by a unitary operator: $\ket{\psi(t_2)} = U(t_2, t_1)\ket{\psi(t_1)}$, where $U$ depends only on the two times. When the Hamiltonian $\hat{H}$ does not depend on time, $U = e^{-i\hat{H}(t_2 - t_1)/\hbar}$, the solution of $i\hbar\,\frac{d}{dt}\ket{\psi} = \hat{H}\ket{\psi}$.

**Why unitary?** Whatever measurement we make, its probabilities must add to 1, now and later. A state of length 1 must therefore still have length 1 after any stretch of time. The matrices chapter showed that a unitary matrix keeps every inner product, so it certainly keeps lengths. The converse holds too: a linear map that keeps the length of every vector satisfies $U^\dagger U = I$. So the single demand that probabilities always add to 1 forces evolution to be unitary.

> [!DEEPER] Going deeper: why keeping lengths forces unitarity
> Suppose $\|U\ket{\psi}\| = \|\ket{\psi}\|$ for every $\ket{\psi}$. Then $\braket{\psi|U^\dagger U|\psi} = \braket{\psi|\psi}$, so the matrix $N = U^\dagger U - I$ has $\braket{\psi|N|\psi} = 0$ for every vector. Test two kinds of vector built from any $\ket{a}$ and $\ket{b}$.
>
> - With $\ket{\psi} = \ket{a} + \ket{b}$, the terms $\braket{a|N|a}$ and $\braket{b|N|b}$ vanish and leave $\braket{a|N|b} + \braket{b|N|a} = 0$.
> - With $\ket{\psi} = \ket{a} + i\ket{b}$, the bra is $\bra{a} - i\bra{b}$, and the same expansion leaves $i\braket{a|N|b} - i\braket{b|N|a} = 0$, that is $\braket{a|N|b} - \braket{b|N|a} = 0$.
>
> Adding the two gives $\braket{a|N|b} = 0$ for all $\ket{a}, \ket{b}$, so every matrix element of $N$ is zero and $U^\dagger U = I$. Two tests are needed because a matrix element is a complex number: one test pins down the real part, the other the imaginary part. Over the real numbers, one test would be enough.

**Why does $e^{-i\hat{H}t/\hbar}$ qualify?** The Hamiltonian is Hermitian, so it has real eigenvalues $E_k$ and an orthonormal eigenbasis, $\hat{H} = \sum_k E_k \ket{E_k}\bra{E_k}$. A function of $\hat{H}$ acts on each eigenvalue, so

$$
U(t) = \sum_k e^{-iE_k t/\hbar}\,\ket{E_k}\bra{E_k} .
$$

Each factor $e^{-iE_k t/\hbar}$ has modulus 1 because $E_k$ is real. Multiplying out,

$$
\begin{aligned}
U^\dagger U &= \sum_{k,l} e^{i(E_k - E_l)t/\hbar}\,\ket{E_k}\braket{E_k|E_l}\bra{E_l}\\
&= \sum_k \ket{E_k}\bra{E_k} = I ,
\end{aligned}
$$

using orthonormality ($\braket{E_k|E_l}$ is 1 when $k = l$ and 0 otherwise) and then completeness. If an energy had an imaginary part, its factor would shrink or grow exponentially with time, and the total probability would leak away or climb above 1. This is the physical reason the Hamiltonian must be Hermitian.

### A spin precessing in a magnetic field {#precession}

Place an electron in a field of strength $B$ pointing along $z$. Its Hamiltonian is $\hat{H} = \frac{\hbar\omega}{2} Z$, where $\omega = \gamma B$ is the **Larmor frequency** and $\gamma$ is a constant of the electron. The basis states are the energy eigenstates, $\ket{0}$ with energy $+\hbar\omega/2$ and $\ket{1}$ with $-\hbar\omega/2$, so

$$
U(t) = \begin{pmatrix} e^{-i\omega t/2} & 0 \\ 0 & e^{i\omega t/2} \end{pmatrix} .
$$

Start the spin along $+x$:

$$
\begin{aligned}
U(t)\ket{+x} &= \tfrac{1}{\sqrt{2}}\big(e^{-i\omega t/2}\ket{0} + e^{i\omega t/2}\ket{1}\big)\\
&= e^{-i\omega t/2}\,\tfrac{1}{\sqrt{2}}\big(\ket{0} + e^{i\omega t}\ket{1}\big) .
\end{aligned}
$$

The prefactor is a global phase, so we drop it. The relative phase $e^{i\omega t}$ is what changes. At $\omega t = \pi/2$ the state is $(\ket{0} + i\ket{1})/\sqrt{2} = \ket{+y}$, at $\omega t = \pi$ it is $\ket{-x}$, and after a full turn, $\omega t = 2\pi$, the state returns to $\ket{+x}$. Seen from above, the spin direction rotates about the field with angular frequency $\omega$, as a small classical magnet would (Figure 2).

![A circle in the x-y plane seen from above, with the field along z out of the page shown as a dot in a ring at the centre. Blue arrows from the centre point right to |+x⟩ at t = 0, up to |+y⟩ at ωt = π/2 and left to |−x⟩ at ωt = π. A red curved arrow labelled ω runs outside the circle from right through top to left. Below: p(0) = p(1) = 1/2 at every time.](figures/precession.svg)

*Figure 2. Larmor precession: the spin direction turns about the field while the z statistics stay 50/50.*

A $z$ measurement never notices any of this: $p(0) = |e^{-i\omega t/2}/\sqrt{2}|^2 = 1/2$ at every moment. Only a measurement along a horizontal axis sees the turning. Larmor precession is the physics behind $z$-rotation quantum gates on spin qubits, and the precession of proton spins is the signal an MRI scanner picks up.

The program builds $U(t)$ from the spectral form, confirms it is unitary at each time and follows the probabilities. It also tests a matrix that is invertible but not unitary. This program, like the others in the chapter, is a small NumPy model written for learning; real work uses tested quantum software libraries.

```python title="precession.py"
import numpy as np

Z = np.diag([1.0, -1.0])
plus_x = np.array([1, 1]) / np.sqrt(2)
plus_y = np.array([1, 1j]) / np.sqrt(2)

def U(wt):                          # exp(-iHt/hbar) for H = (hbar w / 2) Z, via the spectral form
    E, V = np.linalg.eigh(Z / 2)    # energies in units of hbar w: -1/2 and +1/2
    return V @ np.diag(np.exp(-1j * E * wt)) @ V.conj().T

print("wt/pi  p(0)  p(+x)  p(+y)")
for k in range(5):                  # w t = 0, pi/2, pi, 3pi/2, 2pi
    u = U(k * np.pi / 2)
    assert np.allclose(u.conj().T @ u, np.eye(2))      # unitary at every time
    psi = u @ plus_x
    p0 = abs(psi[0]) ** 2
    px, py = abs(np.vdot(plus_x, psi)) ** 2, abs(np.vdot(plus_y, psi)) ** 2
    print(f"{k / 2:5.1f}  {p0:.2f}  {px:5.2f}  {py:5.2f}")
print("U(2 pi) = -I:", np.allclose(U(2 * np.pi), -np.eye(2)))

M = np.array([[1.0, 1.0], [0.0, 1.0]])                 # invertible, but is it unitary?
print(f"det M = {np.linalg.det(M):.0f}, length of M|1> = {np.linalg.norm(M @ [0, 1]):.3f},",
      "unitary:", np.allclose(M.T @ M, np.eye(2)))
```

```text id="precession-out"
wt/pi  p(0)  p(+x)  p(+y)
  0.0  0.50   1.00   0.50
  0.5  0.50   0.50   1.00
  1.0  0.50   0.00   0.50
  1.5  0.50   0.50   0.00
  2.0  0.50   1.00   0.50
U(2 pi) = -I: True
det M = 1, length of M|1> = 1.414, unitary: False
```

After a full turn $U = -I$, a global phase, so the state is physically back where it started. The last line is a warning about a tempting mistake. The matrix $M = \begin{pmatrix} 1 & 1 \\ 0 & 1 \end{pmatrix}$ has determinant 1 and an inverse, yet it sends $\ket{1}$ to a vector of length $\sqrt{2}$, whose probabilities would add to 2. Invertible is not enough. No isolated system evolves by $M$, and no quantum gate can be built from it.

<Quiz id="q3" />

## Postulate 3: measurement {#measurement}

> [!DEFINITION] Postulate 3 (measurement)
> Every measurement comes with an orthonormal basis $\{\ket{k}\}$, one basis vector for each possible result. If the system is in $\ket{\psi}$, the result $k$ appears with probability $p(k) = |\braket{k|\psi}|^2$, and right after it is seen the system's state is $\ket{k}$.

The probabilities add to 1 because the basis is complete:

$$
\begin{aligned}
\sum_k p(k) &= \sum_k \braket{\psi|k}\braket{k|\psi}\\
&= \bra{\psi}\Big(\sum_k \ket{k}\bra{k}\Big)\ket{\psi}\\
&= \braket{\psi|\psi} = 1 .
\end{aligned}
$$

In pictures, each amplitude is the shadow that $\ket{\psi}$ casts on one basis vector, and each probability is the squared length of that shadow (Figure 3). The rule also has a projector form, with $P_k = \ket{k}\bra{k}$:

$$
p(k) = \bra{\psi}P_k\ket{\psi}, \qquad \ket{\psi} \to \frac{P_k\ket{\psi}}{\sqrt{p(k)}} .
$$

The projector form has one advantage. If the apparatus lumps several basis vectors into one outcome, $P_k$ becomes the sum of their projectors, which projects onto the space they span, and the same two formulas still hold. Postulate 4 uses exactly this.

**Observables.** A measuring device shows a number $a_k$ for outcome $k$. Package the basis and the numbers into one operator,

$$
A = \sum_k a_k \ket{k}\bra{k} .
$$

This $A$ is Hermitian, its eigenvectors are the measurement basis, and its eigenvalues are the possible readings. Conversely, every Hermitian operator has real eigenvalues and an orthonormal eigenbasis, so every Hermitian operator defines a measurement. That is why Hermitian operators are called **observables**: the spin components $S_x = \frac{\hbar}{2}X$, $S_y = \frac{\hbar}{2}Y$ and $S_z = \frac{\hbar}{2}Z$ are examples, and so is the Hamiltonian, which measures energy.

The mean reading follows from the definition of expectation:

$$
\begin{aligned}
\langle A \rangle &= \sum_k a_k\,p(k) = \sum_k a_k \braket{\psi|k}\braket{k|\psi}\\
&= \bra{\psi}A\ket{\psi} .
\end{aligned}
$$

In the same way $\langle A^2 \rangle = \sum_k a_k^2\,p(k) = \bra{\psi}A^2\ket{\psi}$, and the spread of the readings is $\Delta A$, with $(\Delta A)^2 = \langle A^2 \rangle - \langle A \rangle^2$.

### Measuring X on a tilted state {#tilted}

Take the real state $\ket{\psi} = \cos\frac{\theta}{2}\ket{0} + \sin\frac{\theta}{2}\ket{1}$ with $\theta = 60°$, so $\ket{\psi} = 0.866\ket{0} + 0.5\ket{1}$. In a $Z$ measurement, $p(0) = 0.75$ and $p(1) = 0.25$.

![A unit circle with horizontal axis |0⟩ and vertical axis |1⟩. A blue arrow |ψ⟩ at 30° above the |0⟩ axis; dashed lines from its tip meet the axes at 0.866 and 0.5. Dashed green lines through the centre at plus and minus 45° mark the |+⟩ and |−⟩ directions. Below: for Z, p(0) = 0.866² = 0.75 and p(1) = 0.5² = 0.25; for X, p(+) = 0.966² = 0.933.](figures/projection.svg)

*Figure 3. Amplitudes are projections onto the basis vectors; measuring X projects onto the tilted pair |+⟩, |−⟩.*

Now measure $X$, whose eigenvectors are $\ket{\pm} = (\ket{0} \pm \ket{1})/\sqrt{2}$ with eigenvalues $\pm 1$. The amplitude for $+1$ is $\braket{+|\psi} = (\cos\frac{\theta}{2} + \sin\frac{\theta}{2})/\sqrt{2}$, so

$$
\begin{aligned}
p(+1) &= \tfrac{1}{2}\big(\cos\tfrac{\theta}{2} + \sin\tfrac{\theta}{2}\big)^2\\
&= \tfrac{1}{2}\big(1 + 2\sin\tfrac{\theta}{2}\cos\tfrac{\theta}{2}\big) = \tfrac{1}{2}(1 + \sin\theta),
\end{aligned}
$$

and $p(-1) = \frac{1}{2}(1 - \sin\theta)$. The mean is $\langle X \rangle = p(+1) - p(-1) = \sin\theta$. The matrix formula agrees: $X$ swaps the two components, so $\bra{\psi}X\ket{\psi} = 2\sin\frac{\theta}{2}\cos\frac{\theta}{2} = \sin\theta$. For $\theta = 60°$ this gives $p(+1) = \frac{1}{2}(1 + 0.866) = 0.933$ and $\langle X \rangle = 0.866$. Since $X^2 = I$, $\langle X^2 \rangle = 1$ and $\Delta X = \sqrt{1 - 0.866^2} = 0.5$. After the outcome $+1$ the qubit is in $\ket{+}$, whatever $\theta$ was: the measurement has thrown the tilt away.

### Measuring in another basis {#basis-change}

Most quantum hardware can measure only in the $Z$ basis. To measure $X$ on such a device, apply the Hadamard matrix $H$ first and then measure $Z$. Since $H\ket{+} = \ket{0}$, $H\ket{-} = \ket{1}$ and $H^\dagger = H$,

$$
|\braket{0|H\psi}|^2 = |\braket{H0|\psi}|^2 = |\braket{+|\psi}|^2 ,
$$

so outcome 0 after $H$ occurs exactly as often as outcome $+1$ of $X$. Every algorithm later in the series ends this way, with a change of basis followed by a standard measurement. The program measures the tilted state both ways.

```python title="measure.py"
import numpy as np

X = np.array([[0.0, 1.0], [1.0, 0.0]])
Z = np.diag([1.0, -1.0])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)

theta = np.radians(60)
psi = np.array([np.cos(theta / 2), np.sin(theta / 2)])    # 0.866|0> + 0.5|1>

def measure(A, psi):                # Postulate 3 for an observable A
    a, V = np.linalg.eigh(A)        # outcomes (eigenvalues) and the basis (eigenvectors)
    p = np.abs(V.conj().T @ psi) ** 2                     # Born rule, one amplitude per basis vector
    assert np.isclose(p.sum(), 1)
    return a[::-1], p[::-1]         # list the outcome +1 first

for name, A in [("Z", Z), ("X", X)]:
    a, p = measure(A, psi)
    mean = p @ a
    spread = np.sqrt(p @ a**2 - mean**2)
    print(f"{name}: p(+1) = {p[0]:.3f}, p(-1) = {p[1]:.3f}, mean = {mean:.3f}, spread = {spread:.3f}")

print(f"<psi|X|psi> = {psi @ X @ psi:.3f}, sin(theta) = {np.sin(theta):.3f}")
print("H, then Z:", np.round(np.abs(H @ psi) ** 2, 3))    # same numbers as measuring X
```

```text id="measure-out"
Z: p(+1) = 0.750, p(-1) = 0.250, mean = 0.500, spread = 0.866
X: p(+1) = 0.933, p(-1) = 0.067, mean = 0.866, spread = 0.500
<psi|X|psi> = 0.866, sin(theta) = 0.866
H, then Z: [0.933 0.067]
```

### Compatible and incompatible observables {#compatible}

Two observables $A$ and $B$ are **compatible** when they commute, $AB = BA$. A theorem of linear algebra says that commuting Hermitian operators share an orthonormal eigenbasis. One measurement in that shared basis then gives both readings, and measuring $A$ leaves the statistics of $B$ untouched. The $Z$ of one qubit and the $Z$ of another qubit are a compatible pair.

$X$ and $Z$ are not: $XZ = -ZX$, and no vector is an eigenvector of both. The Stern-Gerlach experiments showed what that costs. Atoms filtered to spin up along $z$, sent through an $x$ magnet and then through a $z$ magnet again, come out 50/50: the $x$ measurement erased the $z$ result. How sharply two incompatible observables can be fixed at the same time is the subject of the [uncertainty relation](#uncertainty).

<Quiz id="q4" />

## Postulate 4: composite systems {#composite}

> [!DEFINITION] Postulate 4 (composite systems)
> The Hilbert space of a system made of parts $A$ and $B$ is the tensor product $\mathcal{H}_A \otimes \mathcal{H}_B$. If the parts are prepared independently in $\ket{\psi_A}$ and $\ket{\psi_B}$, the joint state is $\ket{\psi_A} \otimes \ket{\psi_B}$.

For two qubits the joint space is $\mathbb{C}^4$, and a general state has four amplitudes,

$$
\ket{\Psi} = \sum_{a,b} c_{ab}\,\ket{a} \otimes \ket{b} .
$$

Product states are special. Multiplying out $(\alpha_0\ket{0} + \alpha_1\ket{1}) \otimes (\beta_0\ket{0} + \beta_1\ket{1})$ gives $c_{ab} = \alpha_a\beta_b$, so a product always has $c_{00}c_{11} = c_{01}c_{10}$. A joint state picked at random almost never satisfies that equation. A joint state that cannot be written as a product is **entangled**; such states get a chapter of their own.

### Measuring one qubit of two {#one-of-two}

Suppose we measure only the first qubit, in the $Z$ basis. Outcome $a$ lumps together the two basis vectors $\ket{a}\otimes\ket{0}$ and $\ket{a}\otimes\ket{1}$, so its projector is $P_a = \ket{a}\bra{a} \otimes I$, and

$$
P_a\ket{\Psi} = \ket{a} \otimes \sum_b c_{ab}\ket{b} .
$$

The measurement rule then gives the probability and the state afterwards:

$$
\begin{aligned}
p(a) &= \|P_a\ket{\Psi}\|^2 = \sum_b |c_{ab}|^2 ,\\
\ket{\Psi} &\to \ket{a} \otimes \frac{\sum_b c_{ab}\ket{b}}{\sqrt{p(a)}} .
\end{aligned}
$$

The probability is the marginal you would expect from the joint distribution $|c_{ab}|^2$. The first qubit collapses to $\ket{a}$, and the second is left in a renormalised state that can depend on $a$.

**A product state.** For $\ket{+}\otimes\ket{+} = \frac{1}{2}(\ket{00} + \ket{01} + \ket{10} + \ket{11})$, outcome 0 has $p = \frac{1}{4} + \frac{1}{4} = \frac{1}{2}$, and the state afterwards is

$$
\ket{0} \otimes \frac{\frac{1}{2}(\ket{0} + \ket{1})}{1/\sqrt{2}} = \ket{0} \otimes \ket{+} .
$$

The second qubit is exactly what it was before, and the same holds for outcome 1.

**An entangled state.** For $(\ket{00} + \ket{11})/\sqrt{2}$, the only amplitudes are $c_{00} = c_{11} = 1/\sqrt{2}$. Outcome 0 has probability $\frac{1}{2}$ and leaves $\ket{00}$; outcome 1 has probability $\frac{1}{2}$ and leaves $\ket{11}$. The second qubit was never touched, yet it now has a definite value equal to the first result. What this correlation can and cannot be used for is a central question of the entanglement chapter.

<details><summary>Full program: measuring the first of two qubits</summary>

```python title="two_qubits.py"
import numpy as np

s = 1 / np.sqrt(2)
states = {"|+>|+>": np.array([0.5, 0.5, 0.5, 0.5]),           # amplitudes c00, c01, c10, c11
          "Bell": np.array([s, 0, 0, s]),
          "third": np.array([0.5, 0.5, 0.5j, -0.5])}
names = {"|0>": np.array([1, 0]), "|1>": np.array([0, 1]), "|+>": np.array([s, s]),
         "|->": np.array([s, -s]), "|+y>": np.array([s, 1j * s])}

def name_of(v):                     # which named state is v, up to a global phase?
    return next(n for n, w in names.items() if np.isclose(abs(np.vdot(w, v)), 1))

for label, c in states.items():
    assert np.isclose(np.linalg.norm(c), 1)
    c = c.reshape(2, 2)             # c[a, b]: a for the first qubit, b for the second
    product = np.isclose(c[0, 0] * c[1, 1] - c[0, 1] * c[1, 0], 0)
    print(f"{label}: product state: {product}")
    for a in (0, 1):
        p = np.sum(np.abs(c[a]) ** 2)                         # p(a) = sum over b of |c_ab|^2
        rest = c[a] / np.sqrt(p)                              # second qubit, renormalised
        print(f"   first qubit {a}: p = {p:.2f}, second qubit left in {name_of(rest)}")
```

```text id="two-qubits-out"
|+>|+>: product state: True
   first qubit 0: p = 0.50, second qubit left in |+>
   first qubit 1: p = 0.50, second qubit left in |+>
Bell: product state: False
   first qubit 0: p = 0.50, second qubit left in |0>
   first qubit 1: p = 0.50, second qubit left in |1>
third: product state: False
   first qubit 0: p = 0.50, second qubit left in |+>
   first qubit 1: p = 0.50, second qubit left in |+y>
```

</details>

The third state in the program, $\frac{1}{2}(\ket{00} + \ket{01} + i\ket{10} - \ket{11})$, is entangled too: the second qubit ends in $\ket{+}$ or in $\ket{+y}$, depending on the first result.

<Quiz id="q5" />

## Quantum states cannot be copied {#no-cloning}

Copying is the cheapest operation in classical computing. A wire forks and the bit is now in two places; backups, caches and error correction by majority vote all depend on it. Quantum mechanics forbids the analogue.

> [!DEFINITION] Cloner
> A unitary $U$ on two systems, together with a fixed blank state $\ket{s}$, such that $U(\ket{\psi} \otimes \ket{s}) = \ket{\psi} \otimes \ket{\psi}$ for every state $\ket{\psi}$.

> [!THEOREM] No-cloning
> No cloner exists, even for a single qubit.

The theorem was published by Wootters and Zurek, and independently by Dieks, in 1982. The proof uses only the fact that unitaries keep inner products. Feed the cloner two states $\ket{\psi}$ and $\ket{\phi}$ and compare the inner products before and after:

$$
\begin{aligned}
\text{before: } & \braket{\psi|\phi}\,\braket{s|s} = \braket{\psi|\phi} ,\\
\text{after: } & \braket{\psi|\phi}\,\braket{\psi|\phi} = \braket{\psi|\phi}^2 .
\end{aligned}
$$

So $x = \braket{\psi|\phi}$ must satisfy $x = x^2$, which leaves only $x = 0$ or $x = 1$. One machine can copy two states only if they are orthogonal or identical. Copying $\ket{0}$ and $\ket{1}$ is fine, and that is all classical copying needs. A machine that copies both of them, however, fails on $\ket{+}$, because $\braket{0|+} = 1/\sqrt{2}$ is neither 0 nor 1.

Linearity gives a second proof that shows how the failure looks. The controlled-NOT matrix, which flips the second qubit when the first is 1, copies basis states into a blank $\ket{0}$: $\ket{00} \to \ket{00}$ and $\ket{10} \to \ket{11}$. Being linear, it must send $\ket{+}\otimes\ket{0} = (\ket{00} + \ket{10})/\sqrt{2}$ to the first line below, while two copies of $\ket{+}$ would be the second:

$$
\begin{aligned}
U\ket{+}\ket{0} &= \tfrac{1}{\sqrt{2}}\big(\ket{00} + \ket{11}\big) ,\\
\ket{+}\ket{+} &= \tfrac{1}{2}\big(\ket{00} + \ket{01} + \ket{10} + \ket{11}\big) .
\end{aligned}
$$

The two differ. Instead of two copies of $\ket{+}$, the output is an entangled pair.

```python title="no_cloning.py"
import numpy as np

k0, k1 = np.array([1.0, 0.0]), np.array([0.0, 1.0])
plus = (k0 + k1) / np.sqrt(2)
CNOT = np.array([[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 0, 1], [0, 0, 1, 0]])
assert np.allclose(CNOT.T @ CNOT, np.eye(4))   # a legal (unitary) machine

def clone(psi):                     # flips the blank |0> exactly when the input is |1>
    return CNOT @ np.kron(psi, k0)

for name, psi in [("|0>", k0), ("|1>", k1), ("|+>", plus)]:
    out, want = clone(psi), np.kron(psi, psi)
    print(f"{name}: got {np.round(out, 3)}  wanted {np.round(want, 3)}"
          f"  match {abs(np.vdot(want, out)) ** 2:.2f}")

x = np.vdot(k0, plus)               # the overlap before and after copying
print(f"<0|+> = {x:.3f}, but a cloner needs it to equal its square {x * x:.3f}")
```

```text id="no-cloning-out"
|0>: got [1. 0. 0. 0.]  wanted [1. 0. 0. 0.]  match 1.00
|1>: got [0. 0. 0. 1.]  wanted [0. 0. 0. 1.]  match 1.00
|+>: got [0.707 0.    0.    0.707]  wanted [0.5 0.5 0.5 0.5]  match 0.50
<0|+> = 0.707, but a cloner needs it to equal its square 0.500
```

The theorem forbids copying an *unknown* state. A known state can be prepared as often as you like: if you know a qubit is $\ket{+n}$ for a given direction $n$, you rotate fresh qubits into $\ket{+n}$. Two consequences shape the rest of the series. Error correction cannot keep three copies of a qubit and take a majority vote, so the error-correction chapter spreads the information over an entangled block instead. And an eavesdropper on a quantum channel cannot copy the photons passing by and measure the copies later, which is one root of quantum key distribution.

<Quiz id="q6" />

## Non-orthogonal states cannot be told apart {#distinguishing}

Suppose someone hands you a qubit and promises it is in one of two known states, $\ket{\psi_1}$ or $\ket{\psi_2}$. If the two are orthogonal, measuring in a basis that contains both answers the question every time. If they overlap, no measurement can.

> [!THEOREM] Indistinguishability
> If $\braket{\psi_1|\psi_2} \ne 0$, no measurement identifies with certainty which of the two states was given.

Any procedure ends by announcing "1" or "2", so its outcomes split into two groups $S_1$ and $S_2$. Their projectors $Q_1 = \sum_{k \in S_1} P_k$ and $Q_2 = \sum_{k \in S_2} P_k$ project onto orthogonal subspaces, so $Q_1Q_2 = 0$. Certainty on $\ket{\psi_1}$ means $\bra{\psi_1}Q_1\ket{\psi_1} = \|Q_1\ket{\psi_1}\|^2 = 1$, so no part of $\ket{\psi_1}$ lies outside the subspace and $Q_1\ket{\psi_1} = \ket{\psi_1}$. In the same way $Q_2\ket{\psi_2} = \ket{\psi_2}$. Then

$$
\braket{\psi_1|\psi_2} = \bra{\psi_1}Q_1\,Q_2\ket{\psi_2} = 0 ,
$$

which contradicts the assumption.

For an atom prepared as $\ket{+z}$ or $\ket{+x}$, a $z$ magnet never mistakes $\ket{+z}$ but sends $\ket{+x}$ up half the time. The best magnet is tilted perpendicular to the line halfway between the two spin directions: 45° from $z$ on the side away from $x$. It is right 0.854 of the time, better than even but short of certain, and it leaves the atom along its own axis, so the original state is gone. Quantum key distribution rests on this limitation: a spy who cannot tell the sender's states apart cannot read them without leaving errors behind.

**Problem.** A qubit is $\ket{0}$ or $\ket{+}$ with equal prior probability. You measure $Z$. What can you conclude from each outcome, and how often is your best guess right?

> [!SOLUTION] Show solution
>
> 1. The likelihoods are $P(1 \mid \ket{0}) = 0$ and $P(1 \mid \ket{+}) = |\braket{1|+}|^2 = \frac{1}{2}$, so outcome 1 proves the state was $\ket{+}$.
> 2. Outcome 0 is ambiguous, with $P(0 \mid \ket{0}) = 1$ and $P(0 \mid \ket{+}) = \frac{1}{2}$. Bayes' rule gives
>
>    $$
>    P(\ket{0} \mid 0) = \frac{\frac{1}{2} \cdot 1}{\frac{1}{2} \cdot 1 + \frac{1}{2} \cdot \frac{1}{2}} = \frac{2}{3},
>    $$
>
>    and $P(\ket{+} \mid 0) = \frac{1}{3}$, so the best guess on outcome 0 is $\ket{0}$.
> 3. Guessing $\ket{0}$ on 0 and $\ket{+}$ on 1 is right with probability $\frac{1}{2} \cdot 1 + \frac{1}{2} \cdot \frac{1}{2} = \frac{3}{4}$, below the 0.854 of the tilted magnet and below certainty.

<details><summary>Full program: the z magnet against the best tilted magnet</summary>

```python title="distinguish.py"
import numpy as np

z_up = np.array([1.0, 0.0])                       # |+z> = |0>
x_up = np.array([1.0, 1.0]) / np.sqrt(2)          # |+x> = |+>

# Strategy 1: measure along z. Outcome 1 proves |+x>; on outcome 0, Bayes picks the likelier state.
like0 = np.array([abs(z_up[0]) ** 2, abs(x_up[0]) ** 2])    # P(outcome 0 | |0>), P(outcome 0 | |+>)
post0 = 0.5 * like0 / np.sum(0.5 * like0)
print(f"after outcome 0: P(|0>) = {post0[0]:.3f}, P(|+>) = {post0[1]:.3f}")
print(f"magnet along z: right {0.5 * 1 + 0.5 * abs(x_up[1]) ** 2:.3f} of the time")

# Strategy 2: a magnet tilted to polar angle beta in the x-z plane; "up" means guess |+z>.
def success(beta):
    up = np.array([np.cos(beta / 2), np.sin(beta / 2)])     # |+n>
    down = np.array([-np.sin(beta / 2), np.cos(beta / 2)])  # |-n>
    return 0.5 * abs(up @ z_up) ** 2 + 0.5 * abs(down @ x_up) ** 2

betas = np.radians(np.arange(-180, 180.5, 0.5))
best = betas[np.argmax([success(b) for b in betas])]
print(f"best tilt {np.degrees(best):.1f} degrees: right {success(best):.3f} of the time")
overlap = abs(z_up @ x_up)
print(f"(1 + sqrt(1 - overlap^2)) / 2 = {(1 + np.sqrt(1 - overlap ** 2)) / 2:.3f}")
```

```text id="distinguish-out"
after outcome 0: P(|0>) = 0.667, P(|+>) = 0.333
magnet along z: right 0.750 of the time
best tilt -45.0 degrees: right 0.854 of the time
(1 + sqrt(1 - overlap^2)) / 2 = 0.854
```

</details>

> [!DEEPER] Going deeper: the best possible guess
> The last line of the program is a formula found by Carl Helstrom. For two equally likely pure states, no measurement of any kind does better than $\frac{1}{2}\big(1 + \sqrt{1 - |\braket{\psi_1|\psi_2}|^2}\big)$. With overlap $1/\sqrt{2}$ that is $\frac{1}{2}(1 + 1/\sqrt{2}) = 0.854$, the value the scan over magnet angles found. The bound reaches 1 exactly when the overlap is 0, the orthogonal case.

## The uncertainty relation {#uncertainty}

The compatible-observables discussion left a question open: if $A$ and $B$ do not commute, how sharp can both be in the same state? The answer is a short inequality.

> [!THEOREM] Robertson uncertainty relation
> For any state and any two observables $A$ and $B$,
>
> $$
> \Delta A\,\Delta B \ge \tfrac{1}{2}\,\big|\langle [A, B] \rangle\big| ,
> $$
>
> where $[A, B] = AB - BA$ is the commutator.

H. P. Robertson proved it in this form in 1929. The proof is in the box below; the main path needs only the statement.

**Spin components.** The spin matrices satisfy $[S_x, S_y] = i\hbar S_z$, so

$$
\Delta S_x\,\Delta S_y \ge \tfrac{\hbar}{2}\,|\langle S_z \rangle| .
$$

In the state $\ket{0} = \ket{+z}$, $\langle S_z \rangle = \hbar/2$ and the bound is $\hbar^2/4$. The spreads are easy to find: $\langle S_x \rangle = \frac{\hbar}{2}\bra{0}X\ket{0} = 0$ and $\langle S_x^2 \rangle = \frac{\hbar^2}{4}\bra{0}X^2\ket{0} = \hbar^2/4$, so $\Delta S_x = \hbar/2$, and in the same way $\Delta S_y = \hbar/2$. Their product is $\hbar^2/4$, exactly the bound. A spin pointing along $z$ is as sharp in $x$ and $y$ as quantum mechanics allows.

**A tilted state.** For the real state $\cos\frac{\theta}{2}\ket{0} + \sin\frac{\theta}{2}\ket{1}$ and the pair $Z$, $X$, $\langle Z \rangle = \cos^2\frac{\theta}{2} - \sin^2\frac{\theta}{2} = \cos\theta$, and the measurement section gave $\langle X \rangle = \sin\theta$. Since $Z^2 = X^2 = I$,

$$
\begin{aligned}
\Delta Z &= |\sin\theta|, \qquad \Delta X = |\cos\theta|,\\
\Delta Z\,\Delta X &= \tfrac{1}{2}|\sin 2\theta| .
\end{aligned}
$$

The commutator is $[X, Z] = -2iY$, so the bound is $|\langle Y \rangle|$, which is 0 for every real state. Figure 4 shows what that allows. At $\theta = 0$ the state is $\ket{0}$, $Z$ is perfectly sharp and $X$ is as spread as it can be; at $\theta = 90°$ the roles swap. The product reaches zero at 0°, 90° and 180°. The relation is a lower bound only, and when the commutator has zero mean it allows a zero product.

![Curves against the tilt θ from 0° to 180°. Blue, ΔZ = |sin θ|: zero at both ends and 1 at 90°. Red, ΔX = |cos θ|: 1 at both ends and zero at 90°. Green dashed: their product, peaking at 0.5 at 45° and 135° and zero at 0°, 90° and 180°.](figures/spreads.svg)

*Figure 4. When one spread is zero the other is at its largest; the product dips to zero three times.*

**What it does not say.** A common reading is that the inequality describes a clumsy instrument that disturbs what it measures. The relation is a property of the state. Prepare many copies of $\ket{\psi}$, measure $A$ on some of them and $B$ on the others, and the spreads of the two separate lists of readings obey the bound. No single copy is measured twice. Heisenberg's original argument in 1927 pictured a disturbance, a photon kicking an electron, and disturbance is real (the $z$, $x$, $z$ magnet sequence shows it), but it is a separate effect from this inequality.

> [!DEEPER] Going deeper: proving the relation in three steps
> 1. **Shift to zero mean.** Let $\bar{A} = A - \langle A \rangle I$ and $\bar{B} = B - \langle B \rangle I$. Both are Hermitian with mean zero, $\langle \bar{A}^2 \rangle = (\Delta A)^2$, $\langle \bar{B}^2 \rangle = (\Delta B)^2$ and $[\bar{A}, \bar{B}] = [A, B]$, because multiples of $I$ commute with everything.
> 2. **Cauchy-Schwarz.** For any vectors, $|\braket{f|g}|^2 \le \braket{f|f}\braket{g|g}$. (Set $\ket{h} = \ket{f} - \frac{\braket{g|f}}{\braket{g|g}}\ket{g}$; then $0 \le \braket{h|h} = \braket{f|f} - |\braket{g|f}|^2/\braket{g|g}$.) With $\ket{f} = \bar{A}\ket{\psi}$ and $\ket{g} = \bar{B}\ket{\psi}$ this reads $|\langle \bar{A}\bar{B} \rangle|^2 \le (\Delta A)^2(\Delta B)^2$.
> 3. **Real and imaginary parts.** Write $\bar{A}\bar{B} = \frac{1}{2}[\bar{A}, \bar{B}] + \frac{1}{2}\{\bar{A}, \bar{B}\}$, where $\{\bar{A}, \bar{B}\} = \bar{A}\bar{B} + \bar{B}\bar{A}$. The anticommutator is Hermitian, so its mean is real; the commutator is anti-Hermitian, so its mean is purely imaginary. Hence
>
>    $$
>    \begin{aligned}
>    |\langle \bar{A}\bar{B} \rangle|^2 &= \tfrac{1}{4}\langle \{\bar{A}, \bar{B}\} \rangle^2 + \tfrac{1}{4}|\langle [A, B] \rangle|^2\\
>    &\ge \tfrac{1}{4}|\langle [A, B] \rangle|^2 .
>    \end{aligned}
>    $$
>
> Combining steps 2 and 3 and taking square roots gives the relation.

<details><summary>Full program: spreads, bounds and a random test of the relation</summary>

```python title="uncertainty.py"
import numpy as np

X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]], dtype=complex)

def mean(A, psi):
    return np.vdot(psi, A @ psi).real

def spread(A, psi):                 # Delta A = sqrt(<A^2> - <A>^2)
    return np.sqrt(max(mean(A @ A, psi) - mean(A, psi) ** 2, 0.0))

def bound(A, B, psi):               # Robertson: (1/2) |<[A, B]>|
    return 0.5 * abs(np.vdot(psi, (A @ B - B @ A) @ psi))

# Spin components in units of hbar: S = sigma / 2, state |0> = |+z>
Sx, Sy, Sz = X / 2, Y / 2, Z / 2
k0 = np.array([1, 0], dtype=complex)
print(f"|0>: dSx = {spread(Sx, k0):.2f}, dSy = {spread(Sy, k0):.2f},"
      f" product {spread(Sx, k0) * spread(Sy, k0):.2f}, bound {bound(Sx, Sy, k0):.2f}")

# The tilted real state cos(t/2)|0> + sin(t/2)|1>, observables Z and X
print("theta  dZ    dX    product  bound")
for deg in (0, 30, 45, 60, 90, 135, 180):
    t = np.radians(deg)
    psi = np.array([np.cos(t / 2), np.sin(t / 2)], dtype=complex)
    dz, dx = spread(Z, psi), spread(X, psi)
    assert np.isclose(dz, abs(np.sin(t))) and np.isclose(dx, abs(np.cos(t)))
    print(f"{deg:5d}  {dz:.3f} {dx:.3f} {dz * dx:.3f}    {bound(X, Z, psi):.3f}")

# Robertson holds for random states and random Hermitian matrices (3 levels)
rng = np.random.default_rng(2026)
worst = np.inf
for _ in range(10000):
    M, N = rng.normal(size=(2, 3, 3)) + 1j * rng.normal(size=(2, 3, 3))
    A, B = M + M.conj().T, N + N.conj().T
    psi = rng.normal(size=3) + 1j * rng.normal(size=3)
    psi /= np.linalg.norm(psi)
    worst = min(worst, spread(A, psi) * spread(B, psi) - bound(A, B, psi))
print(f"10000 random cases: smallest (product - bound) = {worst:.4f} >= 0: {worst >= -1e-12}")
```

```text id="uncertainty-out"
|0>: dSx = 0.50, dSy = 0.50, product 0.25, bound 0.25
theta  dZ    dX    product  bound
    0  0.000 1.000 0.000    0.000
   30  0.500 0.866 0.433    0.000
   45  0.707 0.707 0.500    0.000
   60  0.866 0.500 0.433    0.000
   90  1.000 0.000 0.000    0.000
  135  0.707 0.707 0.500    0.000
  180  0.000 1.000 0.000    0.000
10000 random cases: smallest (product - bound) = 0.0054 >= 0: True
```

</details>

<Quiz id="q7" />

## Mixed states and the density matrix {#density-matrix}

So far we always knew the state vector. Now picture a machine that flips a fair coin and emits $\ket{0}$ on heads and $\ket{1}$ on tails. What is the state of the qubit it hands you?

The tempting answer is $\ket{+} = (\ket{0} + \ket{1})/\sqrt{2}$, since it too gives 50/50 in a $Z$ measurement. It is wrong, and an $X$ measurement shows why. The state $\ket{+}$ gives $+1$ every time. The machine's qubit is $\ket{0}$ or $\ket{1}$, each of which gives $+1$ half the time, so overall $+1$ comes up only half the time. Our uncertainty here is ordinary classical ignorance about which vector was prepared, and no single state vector describes it.

> [!DEFINITION] Density matrix
> A source that prepares $\ket{\psi_i}$ with probability $p_i$ is described by
>
> $$
> \rho = \sum_i p_i \ket{\psi_i}\bra{\psi_i} .
> $$
>
> The state is **pure** if $\rho = \ket{\psi}\bra{\psi}$ for one vector and **mixed** otherwise. The off-diagonal entries of $\rho$ are called **coherences**.

The Born rule carries over through one identity, $\bra{\phi}M\ket{\phi} = \mathrm{Tr}(M\ket{\phi}\bra{\phi})$, which you can check by writing out the trace in a basis. Averaging over the source,

$$
\begin{aligned}
p(k) &= \sum_i p_i \bra{\psi_i}P_k\ket{\psi_i} = \mathrm{Tr}(P_k\,\rho) ,\\
\langle A \rangle &= \mathrm{Tr}(A\,\rho), \qquad \rho \to U\rho\,U^\dagger \text{ in time.}
\end{aligned}
$$

Every density matrix is Hermitian, has $\mathrm{Tr}\,\rho = 1$ and is positive semidefinite, since $\bra{\phi}\rho\ket{\phi} = \sum_i p_i |\braket{\phi|\psi_i}|^2 \ge 0$. The reverse also holds: a Hermitian, positive semidefinite matrix of trace 1 always describes some source, since its eigenvalues can serve as the probabilities and its eigenvectors as the states.

**Mixture against superposition.** The coin machine and the pure state $\ket{+}$ give

$$
\begin{aligned}
\rho_{\text{mix}} &= \tfrac{1}{2}\ket{0}\bra{0} + \tfrac{1}{2}\ket{1}\bra{1} = \tfrac{1}{2}I,\\
\rho_+ &= \tfrac{1}{2}\begin{pmatrix} 1 & 1 \\ 1 & 1 \end{pmatrix} .
\end{aligned}
$$

The projector for outcome $+1$ of $X$ is $\ket{+}\bra{+} = \rho_+$ itself, so

$$
\begin{aligned}
\mathrm{Tr}(\rho_+\rho_{\text{mix}}) &= \mathrm{Tr}\,\tfrac{1}{4}\begin{pmatrix} 1 & 1 \\ 1 & 1 \end{pmatrix} = \tfrac{1}{2},\\
\mathrm{Tr}(\rho_+\rho_+) &= \mathrm{Tr}\,\tfrac{1}{4}\begin{pmatrix} 2 & 2 \\ 2 & 2 \end{pmatrix} = 1 .
\end{aligned}
$$

The two matrices have the same diagonal, which is why $Z$ cannot tell them apart. The difference sits in the coherences, the $\frac{1}{2}$ entries off the diagonal of $\rho_+$. Coherences are what interference needs, and the mixture has none. Noise from the environment wipes coherences out, which is the subject of the later chapter on decoherence.

**A purity test.** A pure state has $\rho^2 = \ket{\psi}\braket{\psi|\psi}\bra{\psi} = \rho$, so $\mathrm{Tr}\,\rho^2 = 1$. A mixed state has eigenvalues $\lambda_j \ge 0$ that add to 1 with at least two of them nonzero, so $\mathrm{Tr}\,\rho^2 = \sum_j \lambda_j^2 < 1$. For the coin machine, $\mathrm{Tr}\big[(\tfrac{1}{2}I)^2\big] = \mathrm{Tr}(\tfrac{1}{4}I) = \tfrac{1}{2}$.

**Different sources, same matrix.** A second machine emits $\ket{+}$ or $\ket{-}$ with probability $\frac{1}{2}$ each. Its density matrix is

$$
\tfrac{1}{2}\cdot\tfrac{1}{2}\begin{pmatrix} 1 & 1 \\ 1 & 1 \end{pmatrix} + \tfrac{1}{2}\cdot\tfrac{1}{2}\begin{pmatrix} 1 & -1 \\ -1 & 1 \end{pmatrix} = \tfrac{1}{2}I ,
$$

the same as the coin machine's (Figure 5). Since every prediction is a trace taken against $\rho$, the two machines are indistinguishable by any experiment whatsoever. Everything observable is contained in $\rho$, and the list of states a source "really" prepares is not unique.

![Two boxes at the top: machine A emits |0⟩ or |1⟩ with probability 1/2 each; machine B emits |+⟩ or |−⟩ with probability 1/2 each. Arrows from both lead to one box holding the density matrix with 0.5 and 0 in the first row and 0 and 0.5 in the second. Below: same ρ, no measurement tells the machines apart.](figures/two-machines.svg)

*Figure 5. Two different sources with one density matrix are indistinguishable by any measurement.*

```python title="density.py"
import numpy as np

k0, k1 = np.array([1.0, 0.0]), np.array([0.0, 1.0])
plus, minus = (k0 + k1) / np.sqrt(2), (k0 - k1) / np.sqrt(2)

def rho(ensemble):                  # sum of p |psi><psi| over the ensemble
    return sum(p * np.outer(v, v.conj()) for p, v in ensemble)

machines = {"0 or 1": rho([(0.5, k0), (0.5, k1)]),
            "+ or -": rho([(0.5, plus), (0.5, minus)]),
            "always +": rho([(1.0, plus)])}
P_plus = np.outer(plus, plus)       # projector for the outcome +1 of X

for name, r in machines.items():
    assert np.isclose(np.trace(r), 1) and np.all(np.linalg.eigvalsh(r) >= -1e-12)
    print(f"{name:>8}: rho = {np.round(r, 2).tolist()}")
    print(f"{'':>8}  p(+1) = {np.trace(P_plus @ r):.2f}, Tr(rho^2) = {np.trace(r @ r):.2f}")
print("the two mixed machines give the same rho:",
      np.allclose(machines["0 or 1"], machines["+ or -"]))
```

```text id="density-out"
  0 or 1: rho = [[0.5, 0.0], [0.0, 0.5]]
          p(+1) = 0.50, Tr(rho^2) = 0.50
  + or -: rho = [[0.5, 0.0], [0.0, 0.5]]
          p(+1) = 0.50, Tr(rho^2) = 0.50
always +: rho = [[0.5, 0.5], [0.5, 0.5]]
          p(+1) = 1.00, Tr(rho^2) = 1.00
the two mixed machines give the same rho: True
```

> [!DEEPER] Going deeper: what the state "is"
> The postulates say how to compute; they do not say what a state vector is. The interpretations of quantum mechanics answer differently and predict the same outcomes for every experiment. In the Copenhagen view of Bohr and Heisenberg, the state is a tool for predicting measurement results. In Hugh Everett's many-worlds view, there is no collapse at all: Postulates 1, 2 and 4 are kept, and a measurement simply correlates the measured system with the measuring device and with whoever reads it, each outcome living on in its own branch. Bohmian mechanics keeps particles at definite positions, steered by the wavefunction, and pays for it with non-local influences. QBism reads the state as an agent's degrees of belief. Decoherence, treated in a later chapter, accounts for the fact that nobody sees interference between outcomes that differ on a large scale; all the interpretations accept it, and it does not choose among them. This series needs only the operational postulates.

<Quiz id="q8" />

## A last exercise: a lopsided machine {#last-exercise}

A machine emits $\ket{0}$ with probability $\frac{3}{4}$ and $\ket{+}$ with probability $\frac{1}{4}$. Find its density matrix, test it for purity, and find the probability of $+1$ in an $X$ measurement.

> [!SOLUTION] Show solution
>
> 1. With $\ket{0}\bra{0} = \begin{pmatrix} 1 & 0 \\ 0 & 0 \end{pmatrix}$ and $\rho_+$ from above,
>
>    $$
>    \begin{aligned}
>    \rho &= \tfrac{3}{4}\begin{pmatrix} 1 & 0 \\ 0 & 0 \end{pmatrix} + \tfrac{1}{8}\begin{pmatrix} 1 & 1 \\ 1 & 1 \end{pmatrix}\\
>    &= \begin{pmatrix} 7/8 & 1/8 \\ 1/8 & 1/8 \end{pmatrix} .
>    \end{aligned}
>    $$
>
>    The trace is $7/8 + 1/8 = 1$, as it must be.
> 2. The purity is the sum of the squared entries of this real symmetric matrix:
>
>    $$
>    \begin{aligned}
>    \mathrm{Tr}\,\rho^2 &= \tfrac{49}{64} + \tfrac{1}{64} + \tfrac{1}{64} + \tfrac{1}{64}\\
>    &= \tfrac{52}{64} = \tfrac{13}{16} = 0.8125 < 1 ,
>    \end{aligned}
>    $$
>
>    so the state is mixed.
> 3. With the projector $\rho_+$, $p(+1) = \mathrm{Tr}(\rho_+\rho) = \frac{1}{2}\big(\frac{7}{8} + \frac{1}{8} + \frac{1}{8} + \frac{1}{8}\big) = \frac{5}{8}$.
> 4. A check by the source: $\ket{0}$ gives $+1$ half the time and $\ket{+}$ always, so $p(+1) = \frac{3}{4} \cdot \frac{1}{2} + \frac{1}{4} \cdot 1 = \frac{5}{8}$.

Every two-by-two density matrix can be drawn as a point in a ball, pure states on its surface and mixed states inside, with $\frac{1}{2}I$ at the centre. That picture, the Bloch sphere, is the next chapter.

## Sources {#sources}

- H. P. Robertson, "The Uncertainty Principle", *Physical Review* 34, 163 (1929).
- W. K. Wootters and W. H. Zurek, "A single quantum cannot be cloned", *Nature* 299, 802 (1982).
- D. Dieks, "Communication by EPR devices", *Physics Letters A* 92, 271 (1982).
- H. Everett, "'Relative State' Formulation of Quantum Mechanics", *Reviews of Modern Physics* 29, 454 (1957).
- W. Heisenberg, "Über den anschaulichen Inhalt der quantentheoretischen Kinematik und Mechanik", *Zeitschrift für Physik* 43, 172 (1927).
- C. W. Helstrom, *Quantum Detection and Estimation Theory*, Academic Press (1976).
