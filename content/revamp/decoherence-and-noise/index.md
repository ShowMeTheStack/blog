---
title: "Decoherence and Noise"
slug: "decoherence-and-noise"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a qubit goes wrong: bit flips, phase flips and small rotations, decoherence as entanglement with the environment, the relaxation and dephasing times and why the second can be at most twice the first, the depolarising channel, and how a measurement turns a continuum of errors into a few discrete ones."
tags: [quantum-computing, decoherence, noise, density-matrix, relaxation, dephasing, amplitude-damping, depolarising-channel, error-digitisation]
series: "quantum-computing"
series_order: 18
teaches: [qc-error-catalogue, qc-phase-flip-error, qc-continuous-errors, qc-system-environment-model, qc-decoherence, qc-populations-and-coherences, qc-t1-t2, qc-amplitude-damping, qc-pure-dephasing, qc-t2-bound, qc-depolarising-channel, qc-classical-repetition-code, qc-objections-to-quantum-error-correction, qc-pauli-expansion, qc-error-digitisation, qc-encoding-versus-cloning]
mentions: [qc-density-matrix, qc-partial-trace, qc-bloch-ball, qc-pauli-matrices, qc-gates-as-rotations, qc-hadamard-gate, qc-cnot-gate, qc-no-cloning, qc-coherence-to-gate-ratio, qc-shor-algorithm, qc-bit-flip-code]
prerequisites: [entanglement-and-bells-theorem, postulates-of-quantum-mechanics, the-bloch-sphere, tensor-products-and-many-qubits, superposition-and-interference]
merged_from: []
---

The chapter on entanglement ended with a warning: a qubit that [touches its environment](/entanglement-and-bells-theorem#environment) becomes entangled with it, and then the qubit alone is in a mixed state. This chapter turns that remark into a working model of noise. We list the ways a single qubit can go wrong, watch an environment destroy a superposition with nothing more than a controlled rotation, define the two decay times that every hardware paper quotes, and compare them with what a long algorithm needs. The gap is enormous, and the chapter closes with the observation that makes quantum error correction possible at all: a well-chosen measurement turns a continuum of errors into a short list of discrete ones.

The tools are the [density matrix](/postulates-of-quantum-mechanics#density-matrix), the [partial trace](/entanglement-and-bells-theorem#partial-trace) and the [Bloch ball](/the-bloch-sphere#mixed-states). The programs are small NumPy models written for learning; real quantum software is built on tested simulation libraries.

## What can go wrong with one qubit {#catalogue}

A classical bit is easy to protect, and it helps to see why. In a memory cell the two values 0 and 1 are separated by a large energy barrier, so a thermal kick strong enough to flip the bit is so rare that a well-built cell might wait longer than the age of the universe for one. When a flip does happen there is only one thing it can be: the 0 became a 1 or the reverse. And the bit can be read as often as we like without changing it, so a parity check over a block of bits finds a rare flip cheaply.

A qubit $\ket\psi=\alpha\ket0+\beta\ket1$, with $|\alpha|^2+|\beta|^2=1$, has none of these advantages. Its states form a continuous sphere, so there is no barrier between a state and its slightly rotated neighbour. There are many kinds of error, and reading the qubit disturbs it. Here is the catalogue, with $\ket\psi=0.6\ket0+0.8\ket1$ as the running example.

1. **Bit flip**, the Pauli matrix $X$. It swaps the two amplitudes: $X\ket\psi=0.8\ket0+0.6\ket1$. This is the quantum version of the classical flip.
2. **Phase flip**, the Pauli matrix $Z$. It changes the sign of the $\ket1$ amplitude: $Z\ket\psi=0.6\ket0-0.8\ket1$.
3. **Bit-and-phase flip**, $Y=iXZ$. It does both, up to a global phase: $Y\ket\psi=-i\,(0.8\ket0-0.6\ket1)$.
4. **Small rotation**, such as $R_x(\epsilon)$ for a tiny angle $\epsilon$. A control pulse that is slightly too long or too strong does this.
5. **Amplitude damping**: energy leaks out of the qubit into its surroundings, so $\ket1$ decays towards $\ket0$.
6. **Dephasing**: the surroundings learn whether the qubit is 0 or 1, and the relative phase between the two amplitudes is scrambled.

The phase flip deserves a closer look, because it has no classical counterpart. The probabilities of reading 0 and 1 are $0.6^2=0.36$ and $0.8^2=0.64$ before the error and the same afterwards, so no computational-basis measurement can detect it. Even so, the state has changed completely. In the $\{\ket+,\ket-\}$ basis, where $\ket\pm=(\ket0\pm\ket1)/\sqrt2$, the phase flip sends $\ket+$ to $\ket-$, which is a full flip in that basis. Any algorithm that relies on interference, and every interesting one does, is ruined by it.

The last three items differ from the first three in two ways. Small rotations form a continuum: there is one for every angle, so the errors cannot be listed one by one the way a classical code lists its bit flips. That was the first great worry about quantum error correction, and the [section on digitisation](#digitisation) answers it. Amplitude damping and dephasing are not unitary operations on the qubit at all, so describing them needs the qubit's surroundings, which the next section supplies.

![Three Bloch spheres seen side on, with 0 at the top and 1 at the bottom. In the first, a bit flip X reflects the blue state vector through the equator, so the red vector points as far below the equator as the blue one pointed above it. In the second, a phase flip Z mirrors the vector left to right and keeps its height, so the probabilities of 0 and 1 do not change. In the third, a small rotation moves the vector by a small angle; there are infinitely many such errors.](figures/bloch-errors.svg)

*Figure 1. Three errors as motions of the Bloch vector: $X$ turns the sphere half a turn about the $x$ axis, $Z$ half a turn about the $z$ axis, and a small rotation moves the state a little (drawn about the $y$ axis to keep it in the page).*

On the [Bloch sphere](/the-bloch-sphere#rotations), $X$ and $Z$ are half turns. The $X$ half turn about the $x$ axis reflects a state in the page through the equator, and the $Z$ half turn about the vertical axis keeps the height of the vector, which is why the probabilities of 0 and 1 survive it.

One more identity changes how we think about protection. The Hadamard operation $H$ exchanges the two kinds of flip:

$$
HXH=Z,\qquad HZH=X.
$$

A phase flip is a bit flip seen in the Hadamard basis. A scheme that protects only against bit flips can therefore be defeated by a change of basis, because a Hadamard anywhere in the circuit turns the unprotected kind of error into the protected kind and back. A quantum code has to handle bit flips and phase flips together, and the whole continuum of small errors as well.

The program applies the first four errors and a small rotation of $\epsilon=0.2$ radians to $\ket\psi$ and prints the probabilities in both bases.

```python title="errors.py"
import numpy as np

# Five errors acting on psi = 0.6|0> + 0.8|1>, and two basis-change identities.
I = np.eye(2)
X = np.array([[0, 1], [1, 0]])
Z = np.array([[1, 0], [0, -1]])
Y = 1j * X @ Z                                 # Y = iXZ
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
eps = 0.2                                      # a small angle, in radians
RX = np.cos(eps / 2) * I - 1j * np.sin(eps / 2) * X
plus, minus = H @ [1, 0], H @ [0, 1]

psi = np.array([0.6, 0.8])
for name, E in [("none", I), ("X", X), ("Z", Z), ("Y", Y), ("Rx(0.2)", RX)]:
    out = E @ psi
    p0, p1 = abs(out) ** 2
    pplus = abs(np.vdot(plus, out)) ** 2
    print(f"{name:8s} P(0) = {p0:.4f}  P(1) = {p1:.4f}  P(+) = {pplus:.4f}")

print("Y = [[0, -i], [i, 0]]:", np.allclose(Y, [[0, -1j], [1j, 0]]))
print("HXH = Z:", np.allclose(H @ X @ H, Z), "  HZH = X:", np.allclose(H @ Z @ H, X))
print("Z|+> = |->:", np.allclose(Z @ plus, minus))
```

```text id="errors-out"
none     P(0) = 0.3600  P(1) = 0.6400  P(+) = 0.9800
X        P(0) = 0.6400  P(1) = 0.3600  P(+) = 0.9800
Z        P(0) = 0.3600  P(1) = 0.6400  P(+) = 0.0200
Y        P(0) = 0.6400  P(1) = 0.3600  P(+) = 0.0200
Rx(0.2)  P(0) = 0.3628  P(1) = 0.6372  P(+) = 0.9800
Y = [[0, -i], [i, 0]]: True
HXH = Z: True   HZH = X: True
Z|+> = |->: True
```

Read the table by columns. A computational-basis check sees $X$ and $Y$ but is blind to $Z$, while a check in the $\{\ket+,\ket-\}$ basis sees $Z$ and $Y$ and is blind to $X$. The small rotation shifts $P(0)$ only slightly, from 0.36 to 0.3628, which is exactly the kind of error that no finite list seems able to capture.

> [!WARNING]
> A common picture of quantum noise is "classical bit flips, plus some phases on top". The phase flip alone breaks that picture: it is invisible to the measurement that would catch a classical flip, it does as much damage as a bit flip, and it comes in a continuous family together with the small rotations.

<Quiz id="q1" />

<Quiz id="q2" />

## A qubit meets its environment {#environment}

The postulates say that a closed system evolves by a unitary matrix, and a unitary is reversible. How can a qubit then lose information? The answer is that a real qubit is never closed. The qubit together with everything it touches evolves unitarily; the qubit alone does not.

The smallest model of "everything it touches" is a single extra qubit $E$, the environment, that starts in $\ket{0_E}$. Suppose the interaction makes $E$ record, perfectly or partly, whether the qubit is 0 or 1:

$$
\begin{aligned}
\ket0\ket{0_E} &\mapsto \ket0\ket{e_0},\\
\ket1\ket{0_E} &\mapsto \ket1\ket{e_1},
\end{aligned}
$$

where $\ket{e_0}$ and $\ket{e_1}$ are normalised states of $E$. By linearity the qubit $\alpha\ket0+\beta\ket1$ becomes the joint state

$$
\ket\Psi=\alpha\ket0\ket{e_0}+\beta\ket1\ket{e_1}.
$$

This joint state is pure, and the evolution that made it could in principle be reversed. The trouble is that $E$ is out of our reach: it stands for stray photons, lattice vibrations and nearby atoms. Everything we can learn about the qubit alone is in its reduced density matrix, which the partial trace gives. Expand the projector $\ket\Psi\bra\Psi$ into four terms and trace out $E$ using $\mathrm{Tr}\,\ket{e_i}\bra{e_j}=\langle e_j|e_i\rangle$:

$$
\begin{aligned}
\rho ={}& |\alpha|^2\ket0\bra0+|\beta|^2\ket1\bra1\\
&+\alpha\beta^*\langle e_1|e_0\rangle\ket0\bra1\\
&+\alpha^*\beta\langle e_0|e_1\rangle\ket1\bra0.
\end{aligned}
$$

Write $\gamma=\langle e_1|e_0\rangle$ for the overlap of the two environment states; it satisfies $|\gamma|\le1$. As a matrix,

$$
\rho=\begin{pmatrix}|\alpha|^2 & \gamma\,\alpha\beta^*\\ \gamma^*\alpha^*\beta & |\beta|^2\end{pmatrix}.
$$

> [!DEFINITION] Populations and coherences
> The diagonal entries of a density matrix are its **populations**, the probabilities of reading 0 and 1. The off-diagonal entries are its **coherences**; they carry the relative phase and are what interference uses.

Set this beside $\ket\psi\bra\psi$, the density matrix the untouched qubit would have: it is the same matrix with $\gamma=1$. The interaction leaves the populations alone and multiplies the coherences by $\gamma$. Three cases show the range.

- **The environment learns nothing.** If $\ket{e_1}=\ket{e_0}$, then $\gamma=1$ and $\rho$ is the original pure state. No harm is done.
- **The environment learns everything.** If the interaction is a CNOT from the qubit onto $E$, then $\ket{e_0}=\ket{0_E}$ and $\ket{e_1}=\ket{1_E}$ are orthogonal, $\gamma=0$, and $\rho=\mathrm{diag}(|\alpha|^2,|\beta|^2)$. The qubit has become a biased classical coin.
- **The environment learns a little.** If the interaction is a controlled $R_y(2\theta)$, which turns $E$ only when the qubit is 1, then $\ket{e_1}=\cos\theta\ket{0_E}+\sin\theta\ket{1_E}$ and $\gamma=\cos\theta$. The coherences shrink but do not vanish.

![A circuit with two wires. The top wire carries the qubit alpha times 0 plus beta times 1, the bottom wire an environment qubit E that starts in 0. A control dot on the qubit wire drives a rotation Ry(2 theta) on E, so E turns only when the qubit is 1. The environment wire is then struck through as lost, and the qubit is left in a density matrix rho whose populations are unchanged and whose coherences are multiplied by cos theta.](figures/environment-circuit.svg)

*Figure 2. The one-qubit environment. A controlled rotation copies a little of the qubit's 0-or-1 information into $E$; losing $E$ costs the qubit a factor $\cos\theta$ in its coherences.*

Take $\ket+$, with $\alpha=\beta=1/\sqrt2$, and let the environment learn everything. Then $\rho=\mathrm{diag}(\tfrac12,\tfrac12)=I/2$, and the outcome $+$ of a $\{\ket+,\ket-\}$ measurement has probability $\mathrm{Tr}(\ket+\bra+\rho)=\tfrac12$. The superposition that gave $+$ with certainty now gives a fair coin in every basis. With a partial interaction, the same calculation gives $P(+)=\tfrac12+\mathrm{Re}\,\rho_{01}=\tfrac12(1+\gamma)$ for real $\gamma$. The program builds the joint state for four angles, traces out $E$ and prints what is left.

```python title="environment.py"
import numpy as np

# A qubit (left) and a one-qubit environment E (right). If the qubit is 1,
# E is turned by Ry(2*theta); then E is traced out.
def cry(theta):
    c, s = np.cos(theta), np.sin(theta)
    U = np.eye(4)
    U[2:, 2:] = [[c, -s], [s, c]]              # acts only on |1>|e>
    return U

def reduced(Psi):                              # rho[i, j] = sum over e of Psi[i, e] Psi[j, e]*
    M = Psi.reshape(2, 2)
    return M @ M.conj().T

plus = np.array([1, 1]) / np.sqrt(2)
for deg in [0, 30, 60, 90]:
    rho = reduced(cry(np.radians(deg)) @ np.kron(plus, [1, 0]))   # E starts in |0>
    print(f"theta = {deg:2d}  gamma = {np.cos(np.radians(deg)):.4f}  rho01 = {rho[0, 1]:.4f}"
          f"  P(+) = {plus @ rho @ plus:.4f}  purity = {np.trace(rho @ rho):.4f}"
          f"  diagonal {np.round(np.diag(rho), 4).tolist()}")
U = cry(np.radians(60))
print("joint evolution reversible (U^T U = 1):", np.allclose(U.T @ U, np.eye(4)))
```

```text id="environment-out"
theta =  0  gamma = 1.0000  rho01 = 0.5000  P(+) = 1.0000  purity = 1.0000  diagonal [0.5, 0.5]
theta = 30  gamma = 0.8660  rho01 = 0.4330  P(+) = 0.9330  purity = 0.8750  diagonal [0.5, 0.5]
theta = 60  gamma = 0.5000  rho01 = 0.2500  P(+) = 0.7500  purity = 0.6250  diagonal [0.5, 0.5]
theta = 90  gamma = 0.0000  rho01 = 0.0000  P(+) = 0.5000  purity = 0.5000  diagonal [0.5, 0.5]
joint evolution reversible (U^T U = 1): True
```

At $\theta=60^\circ$ the overlap is $\gamma=0.5$, the coherence has fallen from 0.5 to 0.25 and $P(+)$ from 1 to 0.75, while the diagonal stays at one half each. The purity $\mathrm{Tr}\,\rho^2=\tfrac12(1+\gamma^2)$ falls from 1, a pure state, to one half, the [maximally mixed state](/postulates-of-quantum-mechanics#density-matrix).

**The Bloch picture.** Writing $\rho=\tfrac12(I+\vec r\cdot\vec\sigma)$, the Bloch components satisfy $r_x+ir_y=2\rho_{10}$ and $r_z=\rho_{00}-\rho_{11}$. A real $\gamma$ multiplies $r_x$ and $r_y$ by $\gamma$ and leaves $r_z$ alone, so the sphere of pure states is squeezed sideways into an ellipsoid around the vertical axis. Equatorial states such as $\ket+$ drift inwards, towards the centre of the ball. The poles $\ket0$ and $\ket1$ do not move at all, since they have no coherence to lose; the environment learning "0" about a qubit that was certainly 0 changes nothing.

> [!IMPORTANT]
> Decoherence is entanglement with something we cannot reach. Nothing irreversible happened to the joint system: the information about the relative phase still exists, spread into $E$. A superposition whose phase is stored in an inaccessible system behaves, for every measurement we can actually make, like a classical mixture.

The same model explains measurement. From the qubit's point of view, a measuring device is an environment that learns everything, the case $\gamma=0$, and the qubit is left as a classical coin with the Born probabilities. It also explains why building a qubit starts with isolation: every coupling to the outside world is a possible environment, and a later chapter on hardware shows how each platform keeps its qubits apart from the rest of the world.

<Quiz id="q3" />

## The two decay times {#decay-times}

A real environment is not one qubit that interacts once. It is a huge system that nudges the qubit a little in every short interval. Suppose each interval of length $\delta t$ multiplies the coherence by $1-\delta t/T_\phi$ for some time constant $T_\phi$. After $k=t/\delta t$ intervals the factor is

$$
\Bigl(1-\frac{\delta t}{T_\phi}\Bigr)^{t/\delta t}\;\longrightarrow\;e^{-t/T_\phi}
\quad\text{as }\delta t\to0.
$$

With $T_\phi=100$ µs and nudges every 1 µs, the factor after 100 µs is $0.99^{100}\approx0.3660$, already close to $1/e\approx0.3679$. Many small independent nudges give exponential decay, and this is why decay times are quoted as time constants of exponentials. Two experiments define the two that matter.

> [!DEFINITION] Relaxation time
> The relaxation time $T_1$ is defined by this experiment: prepare $\ket1$, wait a time $t$, measure. The probability of still reading 1 falls as $P(1)=e^{-t/T_1}$. The qubit gives its energy to the environment and drifts to $\ket0$, the north pole of the Bloch sphere.

> [!DEFINITION] Dephasing time
> The dephasing time $T_2$ is defined by this experiment: prepare $\ket+$, wait a time $t$, measure in the $\{\ket+,\ket-\}$ basis. The probability of $+$ falls towards one half as $P(+)=\tfrac12+\tfrac12e^{-t/T_2}$. Its excess over one half measures how much coherence is left.

![Two plots against time. Left: the probability of reading 1 after preparing 1 falls from 1 as e to the minus t over T1; at t equal to T1 a red dot marks 1/e, about 0.37. Right: after preparing plus, the chance of getting plus in the plus-minus basis falls from 1 towards one half as one half plus one half e to the minus t over T2; a dashed red line at one half is labelled no information left.](figures/decay-curves.svg)

*Figure 3. The two experiments. Energy relaxation drives $P(1)$ to zero; dephasing drives $P(+)$ to one half, a coin toss that carries no information.*

**Amplitude damping.** Energy loss has a simple environment model. The ground state is left alone, and the excited state hands its energy to $E$ with probability $p$:

$$
\begin{aligned}
\ket0\ket{0_E} &\mapsto \ket0\ket{0_E},\\
\ket1\ket{0_E} &\mapsto \sqrt{1-p}\,\ket1\ket{0_E}+\sqrt p\,\ket0\ket{1_E}.
\end{aligned}
$$

Applied to $\alpha\ket0+\beta\ket1$, the joint state is $\ket a\ket{0_E}+\ket b\ket{1_E}$, with $\ket a=\alpha\ket0+\beta\sqrt{1-p}\ket1$ and $\ket b=\beta\sqrt p\ket0$. The environment states $\ket{0_E}$ and $\ket{1_E}$ are orthogonal, so tracing out $E$ keeps only the matching terms, $\rho=\ket a\bra a+\ket b\bra b$:

$$
\rho=\begin{pmatrix}|\alpha|^2+p|\beta|^2 & \sqrt{1-p}\,\alpha\beta^*\\ \sqrt{1-p}\,\alpha^*\beta & (1-p)|\beta|^2\end{pmatrix}.
$$

The population of $\ket1$ falls from $|\beta|^2$ to $(1-p)|\beta|^2$, and the lost weight appears on $\ket0$. The coherence is multiplied by $\sqrt{1-p}$. For $\ket\psi=0.6\ket0+0.8\ket1$ and $p=0.5$, the population of $\ket1$ halves from 0.64 to 0.32, the population of $\ket0$ rises from 0.36 to 0.68, and the coherence falls from $0.6\times0.8=0.48$ to about 0.3394.

To turn this into a time dependence, set $1-p=e^{-t/T_1}$. The population of $\ket1$ then decays as $e^{-t/T_1}$, as the $T_1$ experiment requires, and the coherence as $\sqrt{e^{-t/T_1}}=e^{-t/2T_1}$. Energy loss alone therefore destroys coherence, at half the rate at which it empties $\ket1$. Any additional pure dephasing, the kind modelled in the previous section with time constant $T_\phi$, multiplies the coherence by a further $e^{-t/T_\phi}$, and the two exponents add:

$$
\frac1{T_2}=\frac1{2T_1}+\frac1{T_\phi}.
$$

Since $1/T_\phi\ge0$, it follows that $T_2\le 2T_1$, with equality exactly when there is no pure dephasing. With $T_1=100$ µs and $T_\phi=200$ µs, the rates add as $\tfrac1{200}+\tfrac1{200}=\tfrac1{100}$ per µs, so $T_2=100$ µs. Without the pure dephasing, $T_2$ would reach its ceiling of 200 µs. A reported $T_2$ larger than twice $T_1$ is a sign of a mistake in the measurement or in the report.

The program builds the amplitude-damping state from its environment model, compares it with the formula, follows a qubit with $T_1=100$ µs, and checks the limit from the start of this section.

```python title="damping.py"
import numpy as np

# Amplitude damping: |0>|0_E> stays; |1>|0_E> -> sqrt(1-p)|1>|0_E> + sqrt(p)|0>|1_E>.
def damp(a, b, p):
    Psi = np.array([a, b * np.sqrt(p), b * np.sqrt(1 - p), 0])   # |q e> = 00, 01, 10, 11
    M = Psi.reshape(2, 2)
    return M @ M.conj().T                                      # trace out E

a, b, p = 0.6, 0.8, 0.5
rho = damp(a, b, p)
formula = [[a * a + p * b * b, np.sqrt(1 - p) * a * b],
           [np.sqrt(1 - p) * a * b, (1 - p) * b * b]]
print("rho =", np.round(rho, 4).tolist(), " formula agrees:", np.allclose(rho, formula))

T1 = 100.0                                                     # microseconds
for t in [0, 50, 100, 200]:
    r = damp(0, 1, 1 - np.exp(-t / T1))                        # start in |1>, wait t
    print(f"t = {t:3d} us  P(1) = {r[1, 1]:.4f}")
s = 1 / np.sqrt(2)
r = damp(s, s, 1 - np.exp(-1.0))                               # |+> after t = T1
print(f"|+> at t = T1: coherence {r[0, 1]:.4f}, (1/2)e^(-1/2) = {0.5 * np.exp(-0.5):.4f}")
steps = int(T1)                                                # 100 nudges of 1 us
print(f"(1 - 1/100)^100 = {(1 - 1 / steps) ** steps:.4f}   1/e = {np.exp(-1):.4f}")
```

```text id="damping-out"
rho = [[0.68, 0.3394], [0.3394, 0.32]]  formula agrees: True
t =   0 us  P(1) = 1.0000
t =  50 us  P(1) = 0.6065
t = 100 us  P(1) = 0.3679
t = 200 us  P(1) = 0.1353
|+> at t = T1: coherence 0.3033, (1/2)e^(-1/2) = 0.3033
(1 - 1/100)^100 = 0.3660   1/e = 0.3679
```

**What the Bloch ball looks like.** Both kinds of noise shrink the sphere of pure states into an ellipsoid inside the ball, but differently. Pure dephasing multiplies $r_x$ and $r_y$ by $\gamma$ and keeps $r_z$: the ellipsoid is squeezed towards the vertical axis and still touches both poles. Amplitude damping sends $(r_x,r_y,r_z)$ to $(\sqrt{1-p}\,r_x,\ \sqrt{1-p}\,r_y,\ p+(1-p)r_z)$. The sideways axes shrink by $\sqrt{1-p}$, the vertical axis by $1-p$, and the centre moves up by $p$, so the ellipsoid is pulled towards $\ket0$ and touches only that pole. Every state is heading for the ground state.

![Three side views of the Bloch sphere, with 0 at the top and the x axis to the right. Left: the full circle of pure states. Middle: after dephasing with gamma 0.46 the circle becomes an ellipse squeezed towards the vertical axis that still touches both poles. Right: after amplitude damping with p 0.5 the states form a smaller ellipse pulled up towards the 0 pole; it touches 0 and nothing else.](figures/bloch-squash.svg)

*Figure 4. Where the pure states go. Dephasing with $\gamma=0.46$ narrows the sphere sideways; amplitude damping with $p=0.5$ shrinks it and pulls it towards $\ket0$.*

<Quiz id="q4" />

<Quiz id="q5" />

## How long real qubits last {#real-qubits}

Typical values, as of December 2026, show how different the platforms are. These numbers improve every year, so treat them as a snapshot.

- **Superconducting transmons** in large processors have $T_1$ from about 70 µs to a few hundred µs. Google's 105-qubit Willow processor, used for its error-correction experiments, reported a mean $T_1$ of 68 µs. Single research devices have passed 1 ms since late 2025.
- **Trapped ions** have $T_1$ of hours for practical purposes, and $T_2$ of seconds.
- **Neutral atoms** in optical tweezers reach $T_2$ of seconds.
- **Spins in silicon** reach $T_2$ of milliseconds when the silicon is isotopically purified, so that few nuclear spins remain to disturb them.

Raw times mean little on their own, because the platforms also differ in how fast their operations are. A two-qubit quantum gate takes tens of nanoseconds on a transmon and tens to hundreds of microseconds on ions. The useful figure is the ratio of $T_2$ to the duration of one operation, which says how many operations fit inside one coherence time. A qubit with $T_2=100$ µs and 50 ns operations has a ratio of 2000; an ion with $T_2=1$ s and 100 µs operations has a ratio of $10^4$. Across today's platforms the ratio is usually between $10^3$ and $10^5$. Each operation lets roughly the fraction duration$/T_2$ of the coherence leak away, so the error per operation is roughly $10^{-3}$ to $10^{-5}$.

Now compare that with what a large algorithm needs. Running Shor's algorithm against a cryptographic key needs a gate count of about $10^9$ to $10^{12}$, depending on the key and the circuit. A computation whose operations fail at a rate of $10^{-3}$ to $10^{-5}$ can expect to run for about $10^3$ to $10^5$ operations before something goes wrong. The mismatch is a factor of $10^9/10^5=10^4$ in the best case and $10^{12}/10^3=10^9$ in the worst. No plausible improvement of the qubits alone closes a gap of four to nine orders of magnitude. It needs a different idea, error correction, which is where the rest of this chapter is heading.

## The depolarising channel {#depolarising}

Most theoretical analyses of error correction use one simple noise model in place of the detailed physics, and the error counting in the next chapter will too. In the **depolarising channel**, a qubit is left alone with probability $1-p$ and hit by $X$, $Y$ or $Z$ with probability $p/3$ each:

$$
\begin{aligned}
\rho\mapsto{}&(1-p)\rho+\tfrac p3\bigl(X\rho X+Y\rho Y+Z\rho Z\bigr)\\
={}&\bigl(1-\tfrac{4p}3\bigr)\rho+\tfrac{4p}3\cdot\tfrac I2.
\end{aligned}
$$

The second line says that the channel mixes the state with the maximally mixed state $I/2$. To see why the two lines agree, write $\rho=\tfrac12(I+r_xX+r_yY+r_zZ)$ and use the fact that conjugating by one Pauli matrix keeps that matrix and flips the sign of the other two: $XXX=X$, $XYX=-Y$, $XZX=-Z$, and likewise for $Y$ and $Z$. Each component $r_k$ is kept by one of the three conjugations and flipped by two, so

$$
X\rho X+Y\rho Y+Z\rho Z=\tfrac12\bigl(3I-\vec r\cdot\vec\sigma\bigr).
$$

Adding $(1-p)\rho$ gives a Bloch vector multiplied by $1-p-p/3=1-4p/3$. The depolarising channel shrinks the whole Bloch sphere uniformly towards its centre, with no preferred direction. With $p=0.15$ the factor is $1-0.2=0.8$, so the Bloch vector $(0.6,0,0.8)$ becomes $(0.48,0,0.64)$.

<details><summary>Full program: the depolarising channel on four Bloch vectors, with its output</summary>

```python title="depolarise.py"
import numpy as np

# The depolarising channel: nothing with probability 1-p, X, Y or Z with p/3 each.
I = np.eye(2)
X = np.array([[0, 1], [1, 0]])
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]])

def depolarise(rho, p):
    return (1 - p) * rho + p / 3 * (X @ rho @ X + Y @ rho @ Y + Z @ rho @ Z)

def bloch(rho):                                # r_k = Tr(sigma_k rho)
    return np.round([np.trace(P @ rho).real for P in (X, Y, Z)], 4) + 0.0

p = 0.15
for r in [(0, 0, 1), (1, 0, 0), (0.6, 0, 0.8), (0.3, -0.4, 0.5)]:
    rho = (I + r[0] * X + r[1] * Y + r[2] * Z) / 2
    out = depolarise(rho, p)
    same = np.allclose(out, (1 - 4 * p / 3) * rho + (4 * p / 3) * I / 2)
    print(f"r = {r} -> {bloch(out).tolist()}   (1-4p/3)rho + (4p/3)I/2: {same}")
print("XXX = X, XYX = -Y, XZX = -Z:",
      np.allclose(X @ X @ X, X), np.allclose(X @ Y @ X, -Y), np.allclose(X @ Z @ X, -Z))
```

```text id="depolarise-out"
r = (0, 0, 1) -> [0.0, 0.0, 0.8]   (1-4p/3)rho + (4p/3)I/2: True
r = (1, 0, 0) -> [0.8, 0.0, 0.0]   (1-4p/3)rho + (4p/3)I/2: True
r = (0.6, 0, 0.8) -> [0.48, 0.0, 0.64]   (1-4p/3)rho + (4p/3)I/2: True
r = (0.3, -0.4, 0.5) -> [0.24, -0.32, 0.4]   (1-4p/3)rho + (4p/3)I/2: True
XXX = X, XYX = -Y, XZX = -Z: True True True
```

</details>

The program above checks the identity on four Bloch vectors, and each comes out 0.8 times as long whatever its direction. That symmetry is what makes the model convenient: an error-correction analysis needs only one number, $p$.

<Quiz id="q6" />

## Two objections to quantum error correction {#objections}

Classical engineering has a standard answer to unreliable parts: redundancy. Store each bit three times, and when reading, take the majority vote. If each copy flips independently with probability $p$, the vote is wrong only when two or three copies flip, which happens with probability

$$
3p^2(1-p)+p^3=3p^2-2p^3.
$$

For $p=0.01$ that is $0.000298$, about 34 times smaller than the error of a single unprotected bit. Copying and voting turns a small error rate into a much smaller one.

Two objections seem to rule out the same trick for qubits.

1. **Errors are continuous.** A classical bit can only flip. A qubit can turn through an arbitrary angle about an arbitrary axis, so there is no finite list of errors to detect and undo. Correcting an error of $0.2$ radians seems to need a measurement precise enough to tell it from $0.21$ radians, and then a correction just as precise.
2. **Copies are forbidden, and so is looking.** The [no-cloning theorem](/postulates-of-quantum-mechanics#no-cloning) says that no physical process turns an unknown $\ket\psi$ into $\ket\psi\ket\psi\ket\psi$. Even with copies, comparing them would mean measuring them, and measuring a qubit collapses the superposition we were trying to protect.

In the mid-1990s, arguments of this kind persuaded many physicists that a large quantum computer could never be built. William Unruh showed in 1995 how quickly coupling to an environment destroys the coherence a computation needs, and Serge Haroche and Jean-Michel Raimond asked in 1996 whether quantum computing was a dream or a nightmare. Both objections have answers, and both answers rest on one idea: measure a property of the qubits that reveals the error and nothing about the encoded state.

## Measurement makes errors discrete {#digitisation}

The first ingredient is a fact of linear algebra. Any $2\times2$ matrix $E$ can be written as a combination of the identity and the three Pauli matrices:

$$
E=e_0I+e_1X+e_2Y+e_3Z.
$$

The four matrices span the four-dimensional space of $2\times2$ complex matrices because they are linearly independent, and the coefficients are easy to find: since $\mathrm{Tr}(\sigma_i\sigma_j)=2\delta_{ij}$ for $\sigma_0=I$ and the three Paulis, multiplying by $\sigma_k$ and taking the trace leaves $e_k=\tfrac12\mathrm{Tr}(\sigma_kE)$. For the arbitrary matrix with rows $(1,2)$ and $(3,4)$, the coefficients are $e_0=\tfrac52$, $e_1=\tfrac52$, $e_2=-\tfrac i2$ and $e_3=-\tfrac32$; adding the four terms back gives the matrix again. The rotation $R_x(\epsilon)=e^{-i\epsilon X/2}$ needs only two of them:

$$
R_x(\epsilon)=\cos\tfrac\epsilon2\,I-i\sin\tfrac\epsilon2\,X.
$$

<details><summary>Full program: Pauli coefficients of a matrix and of a small rotation, with its output</summary>

```python title="pauli.py"
import numpy as np

# Any 2x2 matrix is e0*I + e1*X + e2*Y + e3*Z, with e_k = Tr(P_k E) / 2.
I = np.eye(2)
X = np.array([[0, 1], [1, 0]])
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]])
PAULI = [I, X, Y, Z]

gram = np.array([[np.trace(P @ Q) for Q in PAULI] for P in PAULI])
print("Tr(P_i P_j) = 2 if i = j, else 0:", np.allclose(gram, 2 * np.eye(4)))

def expand(E):
    return [np.trace(P @ E) / 2 for P in PAULI]

def show(c):
    return " ".join(f"{z.real:+.4f}{z.imag:+.4f}i" for z in c)

E = np.array([[1, 2], [3, 4]])
print("E = [[1, 2], [3, 4]]:", show(expand(E)))
print("rebuilt from the four terms:", np.allclose(sum(c * P for c, P in zip(expand(E), PAULI)), E))
eps = 0.2
RX = np.cos(eps / 2) * I - 1j * np.sin(eps / 2) * X
print("Rx(0.2):", show(expand(RX)))
```

```text id="pauli-out"
Tr(P_i P_j) = 2 if i = j, else 0: True
E = [[1, 2], [3, 4]]: +2.5000+0.0000i +2.5000+0.0000i +0.0000-0.5000i -1.5000+0.0000i
rebuilt from the four terms: True
Rx(0.2): +0.9950+0.0000i +0.0000-0.0998i +0.0000+0.0000i +0.0000+0.0000i
```

</details>

The second ingredient is a protected state $\ket{\bar\psi}$ built so that $\ket{\bar\psi}$ and its bit-flipped version $X\ket{\bar\psi}$ lie in two orthogonal subspaces. Then one measurement can ask "is the state in the first subspace or the second?" without asking anything about $\ket{\bar\psi}$ itself. The three-qubit encoding below has this property, and the next chapter builds the measurement from parity checks.

Now let a small rotation hit the protected state:

$$
R_x(\epsilon)\ket{\bar\psi}=\cos\tfrac\epsilon2\,\ket{\bar\psi}-i\sin\tfrac\epsilon2\,X\ket{\bar\psi}.
$$

The result is a superposition of "no error" and "a full bit flip", one term in each subspace. The measurement must pick one:

- with probability $\cos^2(\epsilon/2)$ it reports "no error", and the state collapses to exactly $\ket{\bar\psi}$;
- with probability $\sin^2(\epsilon/2)$ it reports "bit flip", and the state collapses to exactly $X\ket{\bar\psi}$, which one $X$ undoes.

For $\epsilon=0.2$ the two probabilities are about 0.990033 and 0.009967. In both cases the state that comes out is the original, and nobody needed to know $\epsilon$. The continuous error has become a discrete one, a full flip or nothing, because it was measured. This is the answer to the first objection, and it needs no infinitely precise measurement or correction.

The program encodes two different states, applies the rotation to the first of the three qubits, carries out the subspace measurement and the fix, and reports the fidelity with the original, the number $|\langle\text{original}|\text{result}\rangle|^2$, which is 1 exactly when the two states are the same.

```python title="digitise.py"
import numpy as np

# Encode a|0> + b|1> as a|000> + b|111>, turn the left qubit by a small Rx(eps),
# then ask only "no error, or X on the left qubit?" by projecting onto two subspaces.
X = np.array([[0, 1], [1, 0]])
X0 = np.kron(X, np.eye(4))                     # X on the left qubit
P_none = np.diag([1, 0, 0, 0, 0, 0, 0, 1])     # span of |000>, |111>
P_x0 = np.diag([0, 0, 0, 1, 1, 0, 0, 0])       # span of |011>, |100>
eps = 0.2
RX0 = np.cos(eps / 2) * np.eye(8) - 1j * np.sin(eps / 2) * X0

for a, b in [(0.6, 0.8), (0.8, -0.6)]:
    code = np.zeros(8)
    code[0], code[7] = a, b                    # a|000> + b|111>
    hit = RX0 @ code
    for name, P, fix in [("no error", P_none, np.eye(8)), ("X on left", P_x0, X0)]:
        prob = np.vdot(hit, P @ hit).real
        after = fix @ P @ hit / np.sqrt(prob)
        fid = abs(np.vdot(code, after)) ** 2
        print(f"a = {a}, b = {b}: {name:9s} prob {prob:.6f}  fidelity after fix {fid:.6f}")
print(f"cos^2(eps/2) = {np.cos(eps / 2) ** 2:.6f}   sin^2(eps/2) = {np.sin(eps / 2) ** 2:.6f}")
```

```text id="digitise-out"
a = 0.6, b = 0.8: no error  prob 0.990033  fidelity after fix 1.000000
a = 0.6, b = 0.8: X on left prob 0.009967  fidelity after fix 1.000000
a = 0.8, b = -0.6: no error  prob 0.990033  fidelity after fix 1.000000
a = 0.8, b = -0.6: X on left prob 0.009967  fidelity after fix 1.000000
cos^2(eps/2) = 0.990033   sin^2(eps/2) = 0.009967
```

The outcome probabilities are the same for both encoded states. The measurement learns which error happened and nothing about $\alpha$ and $\beta$, which is exactly why it does no damage.

**Every error is a sum of Paulis.** The same reasoning covers every error on one qubit, including the non-unitary ones. A general interaction with the environment takes $\ket{\bar\psi}\ket e$ to a sum of terms $E_m\ket{\bar\psi}\ket{e_m}$; expanding each $E_m$ in Paulis and collecting terms gives

$$
\begin{aligned}
&I\ket{\bar\psi}\ket{f_0}+X\ket{\bar\psi}\ket{f_1}\\
&+Y\ket{\bar\psi}\ket{f_2}+Z\ket{\bar\psi}\ket{f_3}
\end{aligned}
$$

for some unnormalised environment states $\ket{f_k}$. A code that can tell the four cases apart collapses this sum onto one of them, and then a single Pauli operation repairs the qubit. A code that corrects $X$, $Y$ and $Z$ on any one qubit therefore corrects every single-qubit error, amplitude damping and dephasing included. Quantum codes can work with a short, fixed list of Pauli errors, just as classical codes work with a list of bit flips.

<Quiz id="q7" />

## Spreading a state over three qubits {#encoding}

The second objection was about copying. The protected state used above is

$$
\alpha\ket0+\beta\ket1\;\mapsto\;\alpha\ket{000}+\beta\ket{111},
$$

made by two [CNOT operations](/tensor-products-and-many-qubits#operators) from the first qubit onto two fresh qubits in $\ket0$. The first CNOT gives $\alpha\ket{00}+\beta\ket{11}$ on two qubits, the second extends the pattern to three. The map is linear, and quantum mechanics allows every linear map that a unitary circuit can carry out. No-cloning forbids something else, the map $\ket\psi\mapsto\ket\psi\ket\psi\ket\psi$, which is not linear because its output depends on $\alpha$ and $\beta$ cubically.

The difference is visible in the amplitudes. Three genuine copies would be

$$
\begin{aligned}
&(\alpha\ket0+\beta\ket1)^{\otimes3}\\
&=\alpha^3\ket{000}+\beta^3\ket{111}\\
&+\alpha^2\beta\,(\ket{001}+\ket{010}+\ket{100})\\
&+\alpha\beta^2\,(\ket{011}+\ket{101}+\ket{110}).
\end{aligned}
$$

For $\alpha=0.6$ and $\beta=0.8$, the amplitude of $\ket{001}$ in the copies is $0.6^2\times0.8=0.288$, while the encoded state has no $\ket{001}$ term at all; its only amplitudes are 0.6 on $\ket{000}$ and 0.8 on $\ket{111}$. The encoding spreads one qubit's worth of information over an entangled three-qubit state. No qubit holds $\ket\psi$ on its own.

That also explains which measurements are allowed. Measuring a single qubit of $\alpha\ket{000}+\beta\ket{111}$ gives 0 with probability $|\alpha|^2$, which is 0.36 in the example, and collapses the whole state to $\ket{000}$: the encoding is gone. A joint question such as "do the first two qubits agree?" is different. Both $\ket{000}$ and $\ket{111}$ answer yes, so the answer reveals nothing about $\alpha$ and $\beta$, while a bit flip on one of the two qubits changes the answer to no. Checking agreement without learning the state is how the next chapter answers the second objection.

> [!WARNING]
> The three-qubit encoding is easy to misread as "three copies of the qubit". The copies would be the product state $\ket\psi^{\otimes3}$, which no-cloning forbids; the code is the entangled state $\alpha\ket{000}+\beta\ket{111}$, which two CNOTs make from any input.

<Quiz id="q8" />

## A last exercise {#exercise}

A qubit is measured to have $T_1=120$ µs and $T_2=90$ µs. Find its pure-dephasing time $T_\phi$. Then a sequence of quantum gates lasting 9 µs is applied to $\ket+$: how likely is the outcome $+$ at the end, counting only the loss of coherence and ignoring all other errors?

> [!SOLUTION] Show solution
> 1. Check the bound first: $2T_1=240$ µs and $T_2=90$ µs, so $T_2\le2T_1$ holds and the data are consistent.
> 2. Solve the rate equation for the pure-dephasing rate:
>
>    $$
>    \begin{aligned}
>    \frac1{T_\phi}&=\frac1{T_2}-\frac1{2T_1}\\
>    &=\frac1{90}-\frac1{240}=\frac{5}{720}.
>    \end{aligned}
>    $$
>
>    So $T_\phi=144$ µs.
> 3. The decay of $\ket+$ follows $T_2$, which already contains both pure dephasing and the effect of relaxation. After $t=9$ µs the coherence of $\ket+$ is multiplied by $e^{-t/T_2}=e^{-0.1}\approx0.9048$.
> 4. The probability of $+$ is $\tfrac12+\tfrac12e^{-0.1}\approx0.9524$, so about one run in 21 already gives the wrong answer from the loss of coherence alone.

The next chapter, on [quantum error correction](/quantum-error-correction), builds the measurements this chapter promised: parity checks on three qubits against bit flips, then the Shor code against both kinds of flip, and finally the surface code.
