---
title: "Superposition, Interference and Amplitudes"
slug: "superposition-and-interference"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why quantum mechanics adds amplitudes where ordinary chance adds probabilities: the Mach-Zehnder interferometer, the bomb tester, coins against beam splitters, global and relative phase, a superposition over every input, phase kickback, and the four steps every quantum algorithm follows."
tags: [quantum-computing, superposition, interference, mach-zehnder, relative-phase, phase-kickback, oracle, hadamard]
series: "quantum-computing"
series_order: 16
teaches: [qc-mach-zehnder, qc-interference-principle, qc-interaction-free-measurement, qc-amplitudes-vs-probabilities, qc-relative-phase, qc-uniform-superposition, qc-quantum-parallelism, qc-phase-kickback, qc-phase-oracle, qc-interference-design]
mentions: [qc-global-phase, qc-hadamard, qc-born-rule, qc-tensor-product, qc-reversible-circuits, qc-deutsch-algorithm, qc-phase-estimation, qc-delayed-choice, qc-quantum-eraser]
prerequisites: [the-bloch-sphere, postulates-of-quantum-mechanics, tensor-products-and-many-qubits, randomness-and-reversible-computing]
merged_from: []
---

A quantum state gives every outcome a complex number, its amplitude, and the Born rule turns amplitudes into probabilities by taking squared moduli. Until now we have applied that rule to one state at a time. This chapter follows amplitudes through several steps in a row and meets the behaviour that separates quantum mechanics from ordinary chance: when an outcome can be reached by more than one route, the amplitudes of the routes are added first and squared afterwards, so they can cancel. That cancellation is called interference. It explains a photon that never arrives at one of two detectors, a test that finds a live bomb without touching it, and the plan behind every quantum algorithm later in the series.

**Prerequisites:** the Hadamard matrix and the states $\ket{+}$ and $\ket{-}$ from [the Bloch sphere](/the-bloch-sphere), measurement and global phase from [the postulates](/postulates-of-quantum-mechanics), tensor products from [many qubits](/tensor-products-and-many-qubits), and reversible circuits from [randomness and reversible computing](/randomness-and-reversible-computing).

## A photon with two paths {#two-paths}

The cleanest place to watch amplitudes add is an interferometer. The Mach-Zehnder interferometer in Figure 1 sends light into a half-silvered mirror, the first beam splitter, which reflects half of the light and lets the other half through. The two beams travel along separate arms, an upper one and a lower one, bounce off ordinary mirrors and meet again at a second beam splitter. Two detectors, $D_0$ and $D_1$, wait behind it.

Now dim the source until a single photon passes through at a time. A photon cannot be divided, so each one makes exactly one detector click. A detector placed in either arm right after the first splitter would fire on half of the photons: each arm has probability $\tfrac{1}{2}$.

![A Mach-Zehnder interferometer. A photon enters from the left at the first beam splitter BS1. One beam goes up to a mirror and then right along the upper arm, labelled |0⟩; the other goes right along the lower arm, labelled |1⟩, through a phase shifter φ, to a mirror that sends it up. Both beams meet at the second beam splitter BS2, with detector D0 to its right and detector D1 above it.](figures/mach-zehnder.svg)

*Figure 1. The Mach-Zehnder interferometer. The phase shifter in the lower arm is used from the next section on.*

**The path is a qubit.** The question "which arm is the photon in?" has two possible answers, so the path is a qubit. Write $\ket{0}$ for the upper arm and $\ket{1}$ for the lower arm, and let the photon start in $\ket{0}$. A balanced beam splitter turns each input into an equal superposition of both outputs, and a convenient matrix for it is the Hadamard matrix:

$$
\begin{aligned}
B = H &= \frac{1}{\sqrt{2}}\begin{pmatrix} 1 & 1\\ 1 & -1 \end{pmatrix},\\
H\ket{0} &= \ket{+}, \quad H\ket{1} = \ket{-}.
\end{aligned}
$$

Two features of a real apparatus change no prediction. Optics books often write a physical splitter as $\frac{1}{\sqrt{2}}\begin{pmatrix} 1 & i\\ i & 1 \end{pmatrix}$, because a reflection adds a quarter turn of phase. That matrix differs from $H$ only in how the phases of the ports are labelled, and its one visible effect is which detector earns the name $D_0$. The mirrors add the same phase to both arms, which multiplies the whole state by a single number of modulus 1. That is a global phase, and a global phase changes no probability, so we leave the mirrors out of the model.

**Following the amplitudes.** After the first splitter the photon is in $H\ket{0} = \tfrac{1}{\sqrt{2}}\ket{0} + \tfrac{1}{\sqrt{2}}\ket{1}$. Quantum operations are linear, so the second splitter acts on each part separately and the results are added:

$$
\begin{aligned}
HH\ket{0} &= \tfrac{1}{2}\big(\ket{0} + \ket{1}\big) + \tfrac{1}{2}\big(\ket{0} - \ket{1}\big)\\
&= \big(\tfrac{1}{2} + \tfrac{1}{2}\big)\ket{0} + \big(\tfrac{1}{2} - \tfrac{1}{2}\big)\ket{1}\\
&= \ket{0}.
\end{aligned}
$$

The photon reaches $D_0$ with probability $|1|^2 = 1$, and $D_1$ never fires. Each detector can be reached by two routes, one through each arm. For $D_0$ both routes carry the amplitude $+\tfrac{1}{2}$, and they reinforce each other, which is called constructive interference. For $D_1$ the routes carry $+\tfrac{1}{2}$ and $-\tfrac{1}{2}$ and cancel exactly, which is called **destructive interference**.

> [!DEFINITION] The interference principle
> The amplitude of an outcome is the sum, over all routes that lead to it, of the amplitude of each route, and the amplitude of a route is the product of the amplitudes of its steps. The probability is taken once, at the end, as the squared modulus of the total.

A minus sign on one route is enough to remove an outcome completely. The section on [coins and amplitudes](#coins) shows that no model that gives each arm an ordinary probability can do this.

<Quiz id="q1" />

## Adding a phase shifter {#phase-shifter}

Put a thin glass plate in the lower arm. Light is slower in glass, so a photon in the lower arm gains an extra phase $\varphi$ compared with the upper arm. The plate is a **phase shifter**,

$$
P(\varphi) = \begin{pmatrix} 1 & 0\\ 0 & e^{i\varphi} \end{pmatrix},
$$

which leaves the upper amplitude alone and multiplies the lower one by $e^{i\varphi}$. The photon now meets $H$, then $P(\varphi)$, then $H$:

$$
\begin{aligned}
HP(\varphi)H\ket{0} &= H\,\tfrac{1}{\sqrt{2}}\big(\ket{0} + e^{i\varphi}\ket{1}\big)\\
&= \tfrac{1 + e^{i\varphi}}{2}\ket{0} + \tfrac{1 - e^{i\varphi}}{2}\ket{1}.
\end{aligned}
$$

To turn the amplitude at $D_0$ into a probability, multiply it by its complex conjugate ($|z|^2 = zz^*$):

$$
\begin{aligned}
\Pr(D_0) &= \frac{(1 + e^{i\varphi})(1 + e^{-i\varphi})}{4} = \frac{2 + 2\cos\varphi}{4}\\
&= \cos^2\frac{\varphi}{2}.
\end{aligned}
$$

The middle step uses $e^{i\varphi} + e^{-i\varphi} = 2\cos\varphi$ and the last uses $1 + \cos\varphi = 2\cos^2(\varphi/2)$. The same steps give $\Pr(D_1) = \sin^2(\varphi/2)$, and the two probabilities add to 1. A few settings show what the formula means.

- At $\varphi = 0$ the plate does nothing and every photon goes to $D_0$.
- At $\varphi = \pi$ (180°, a delay of half a wavelength) $\Pr(D_1) = \sin^2 90° = 1$, and every photon goes to $D_1$.
- At $\varphi = \pi/2$, a quarter turn, $e^{i\varphi} = i$ and the amplitudes are $\tfrac{1+i}{2}$ and $\tfrac{1-i}{2}$. Each has squared modulus $(1^2 + 1^2)/4 = \tfrac{1}{2}$, which agrees with $\cos^2(\pi/4) = \tfrac{1}{2}$. The two amplitudes have the same size and different phases. The setting $\varphi = 3\pi/2$ (270°) gives the amplitudes $\tfrac{1-i}{2}$ and $\tfrac{1+i}{2}$, which also send half the photons to each detector, so $D_0$ and $D_1$ cannot tell the two settings apart, yet they are different states, and a later quantum gate could separate them.

Every photon still makes exactly one detector click. The plate changes only the odds of which one, and turning it through a range of phases traces the fringes of Figure 2.

![Two curves against the phase φ from 0 to 720 degrees. The probability at D0, a solid blue curve, starts at 1, falls to 0 at 180 degrees, returns to 1 at 360, falls to 0 at 540 and returns to 1 at 720. The probability at D1, a dashed red curve, is its mirror image, 0 where the blue curve is 1. The curves cross at 0.5 at 90, 270, 450 and 630 degrees.](figures/fringes.svg)

*Figure 2. Interference fringes. At every phase the two probabilities add to 1.*

**The phase does not move the photon between arms.** Just after the plate the lower-arm amplitude is $e^{i\varphi}/\sqrt{2}$, whose squared modulus is $\tfrac{1}{2}$ for every $\varphi$. A detector placed in either arm would see no effect of the plate at all. What the plate changes is the relative phase between the arms, and the second splitter converts that relative phase into a difference between $D_0$ and $D_1$.

> [!WARNING]
> A phase on one arm leaves the probability of finding the photon in that arm unchanged. It changes what happens when the two arms are recombined.

The program below models each component as a matrix and checks the fringe formula at several phases. Like every simulator in this series it is a small model for learning; real quantum software uses tested libraries. It also tries the symmetric splitter of the optics books, which sends every photon to the other output port: the same physics with the detector names swapped.

```python title="mz.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)      # balanced beam splitter
ket0 = np.array([1, 0], dtype=complex)            # photon enters in the upper arm

def P(phi):                                       # phase shifter in the lower arm
    return np.diag([1, np.exp(1j * phi)])

for deg in (0, 60, 90, 180, 270, 360):
    phi = np.radians(deg)
    inside = P(phi) @ H @ ket0                    # between the shifter and the second splitter
    lower = abs(inside[1]) ** 2                   # chance of finding the photon in the lower arm
    p0, p1 = abs(H @ inside) ** 2
    assert np.isclose(p0, np.cos(phi / 2) ** 2) and np.isclose(p0 + p1, 1)
    print(f"phi {deg:3d} deg: P(D0) {p0:.3f}  P(D1) {p1:.3f}  lower arm {lower:.2f}")

B = np.array([[1, 1j], [1j, 1]]) / np.sqrt(2)     # the symmetric splitter of optics books
q0, q1 = abs(B @ B @ ket0) ** 2
print(f"symmetric splitters, no shifter: port 0 {q0:.3f}  port 1 {q1:.3f}")
```

```text id="mz-out"
phi   0 deg: P(D0) 1.000  P(D1) 0.000  lower arm 0.50
phi  60 deg: P(D0) 0.750  P(D1) 0.250  lower arm 0.50
phi  90 deg: P(D0) 0.500  P(D1) 0.500  lower arm 0.50
phi 180 deg: P(D0) 0.000  P(D1) 1.000  lower arm 0.50
phi 270 deg: P(D0) 0.500  P(D1) 0.500  lower arm 0.50
phi 360 deg: P(D0) 1.000  P(D1) 0.000  lower arm 0.50
symmetric splitters, no shifter: port 0 0.000  port 1 1.000
```

<Quiz id="q2" />

## Blocking one path {#blocking}

Now block the lower arm with an opaque screen. The screen absorbs the photon whenever the photon is in the lower arm, which happens with probability $\tfrac{1}{2}$. A photon that is not absorbed must have been in the upper arm, so just before the second splitter its state is $\ket{0}$, and the splitter sends it to $D_0$ or $D_1$ with probability $\tfrac{1}{2}$ each.

| Outcome | Both open | Lower arm blocked |
|---|---|---|
| absorbed | 0 | 1/2 |
| $D_0$ | 1 | 1/4 |
| $D_1$ | 0 | 1/4 |

With the lower arm blocked, $D_1$ fires on a quarter of the photons. Taking away one of the routes to $D_1$ made $D_1$ click more often. A model in which the photon simply takes one arm or the other, each with probability $\tfrac{1}{2}$, cannot behave like this: in such a model a screen can only remove clicks. This is the first clear evidence that amplitudes are a different kind of quantity from probabilities. The screen leaves a record of the arm the photon took, called **which-path information**, and once the arm is recorded there are no longer two routes to add.

**The bomb tester.** Avshalom Elitzur and Lev Vaidman turned this into a puzzle in 1993. A factory makes bombs whose trigger is so sensitive that a single photon touching it sets the bomb off. A fraction of the bombs are faulty: they have no trigger at all, and light passes them untouched. Call these duds. How can you find a live bomb without setting it off? A classical test has to touch the trigger, which destroys every live bomb it finds.

Place the trigger in the lower arm of an interferometer with no phase shifter and send in one photon.

- A dud changes nothing. The photon reaches $D_0$ with probability 1.
- A live bomb acts like the screen. It explodes with probability $\tfrac{1}{2}$, the photon reaches $D_0$ with probability $\tfrac{1}{4}$, and it reaches $D_1$ with probability $\tfrac{1}{4}$.

A dud never produces a click at $D_1$, so a click at $D_1$ proves that the bomb is live. On that run the photon cannot have touched the trigger, because a touch would have set the bomb off. Learning about an object in this way, without any particle interacting with it, is called an **interaction-free measurement**. One live bomb in four is identified this way. A click at $D_0$ settles nothing, and that bomb can be tested again.

The full program below computes the three probabilities from amplitudes and then sends one photon at each of 10000 live bombs. About half of the bombs explode, and about a quarter of them, 2521 in this run, are identified by a click at $D_1$.

<details><summary>Full program: the screen, the dud and the live bomb</summary>

```python title="block.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
ket0 = np.array([1, 0], dtype=complex)

def blocked():
    """The lower arm holds a screen or a live bomb: it absorbs the |1> part."""
    mid = H @ ket0
    p_hit = abs(mid[1]) ** 2                      # the photon is found in the lower arm
    survivor = np.array([mid[0], 0]) / abs(mid[0])    # otherwise it is in the upper arm
    p0, p1 = (1 - p_hit) * abs(H @ survivor) ** 2
    return p_hit, p0, p1

p0, p1 = abs(H @ H @ ket0) ** 2                   # a dud: both arms open
print(f"dud bomb:  boom 0.00  D0 {p0:.2f}  D1 {p1:.2f}")
print("live bomb: boom %.2f  D0 %.2f  D1 %.2f" % blocked())

rng = np.random.default_rng(2026)                 # one photon at each of 10000 live bombs
results = rng.choice(["boom", "D0", "D1"], size=10_000, p=blocked())
for name in ("boom", "D0", "D1"):
    print(f"{name:>4}: {np.sum(results == name):5d} of 10000")
```

```text id="block-out"
dud bomb:  boom 0.00  D0 1.00  D1 0.00
live bomb: boom 0.50  D0 0.25  D1 0.25
boom:  4935 of 10000
  D0:  2544 of 10000
  D1:  2521 of 10000
```

</details>

The success rate of one in four can be improved. In 1995 Paul Kwiat, Harald Weinfurter, Thomas Herzog, Anton Zeilinger and Mark Kasevich showed that splitting the test into many small steps, each turning the photon's state a little, pushes the probability of identifying a live bomb without an explosion as close to 1 as you like. The method uses the quantum Zeno effect, and its analysis is beyond this chapter.

Notice also what made the difference. The mere possibility that the photon could take the lower arm changes what happens to a photon that took the upper one, because possibilities that lead to the same detector interfere.

<Quiz id="q3" />

## Coins versus amplitudes {#coins}

Why do amplitudes need signs at all? Compare the interferometer with a model built from ordinary probability. Imagine a marble in place of the photon, and at each splitter a fair coin toss deciding whether the marble goes up or down. The marble's state is a **probability vector** $\mathbf{p} = (p_0, p_1)^T$, the chance of each path, and a coin splitter is the matrix

$$
M = \begin{pmatrix} 1/2 & 1/2\\ 1/2 & 1/2 \end{pmatrix}.
$$

Two coin splitters in a row give

$$
M^2 = \begin{pmatrix} \tfrac{1}{4} + \tfrac{1}{4} & \tfrac{1}{4} + \tfrac{1}{4}\\[2pt] \tfrac{1}{4} + \tfrac{1}{4} & \tfrac{1}{4} + \tfrac{1}{4} \end{pmatrix} = M .
$$

The second toss cannot undo the first, and the marble ends at $D_0$ or $D_1$ with probability $\tfrac{1}{2}$ each. Two Hadamards instead give

$$
H^2 = \frac{1}{2}\begin{pmatrix} 1 + 1 & 1 - 1\\ 1 - 1 & 1 + 1 \end{pmatrix} = I,
$$

because each off-diagonal entry is $1\cdot 1 + 1\cdot(-1) = 0$. Put the two matrices side by side: $2M$ has rows $(1, 1)$ and $(1, 1)$, while $\sqrt{2}H$ has rows $(1, 1)$ and $(1, -1)$. The two models differ by a single minus sign in the bottom row, and that sign is the whole difference between a random process and an interference effect.

Figure 3 draws the two routes to $D_1$ in each model. With coins each route has probability $\tfrac{1}{2}\cdot\tfrac{1}{2} = \tfrac{1}{4}$, and the routes add to $\tfrac{1}{4} + \tfrac{1}{4} = \tfrac{1}{2}$. With amplitudes the route through the upper arm has $(+\tfrac{1}{\sqrt{2}})(+\tfrac{1}{\sqrt{2}}) = +\tfrac{1}{2}$ and the route through the lower arm has $(+\tfrac{1}{\sqrt{2}})(-\tfrac{1}{\sqrt{2}}) = -\tfrac{1}{2}$, so they add to 0.

![Two route diagrams from the source to D1, one above the other. Top, coins: the source splits to the upper and lower arm with probability 1/2 on each edge, and each arm goes to D1 with probability 1/2; the total is 1/4 + 1/4 = 1/2. Bottom, amplitudes: the edges carry +1/√2, +1/√2 and +1/√2, and the edge from the lower arm to D1 carries −1/√2, drawn in red; the total is 1/2 − 1/2 = 0.](figures/routes.svg)

*Figure 3. The same two routes to D1, weighted by probabilities (top) and by amplitudes (bottom).*

> [!IMPORTANT] Probabilities versus amplitudes
> For a random process, $\Pr(\text{outcome}) = \sum_{\text{routes}} \Pr(\text{route})$, a sum of terms that are never negative. In quantum mechanics, $\Pr(\text{outcome}) = \big|\sum_{\text{routes}} \text{amplitude}(\text{route})\big|^2$. Because the squaring comes after the sum, terms can cancel.

**Two kinds of state vector.** A probability vector has non-negative real entries that add to 1, and it evolves by stochastic matrices, whose columns are probability vectors. An amplitude vector has complex entries whose squared moduli add to 1, and it evolves by unitary matrices. The difference shows most clearly in reversibility. A unitary $U$ always has the inverse $U^{-1} = U^\dagger$, which is unitary as well, so every quantum step can be undone by another quantum step. A stochastic matrix has a stochastic inverse only when it is a permutation matrix, which means there was no randomness in it to begin with. A splitter that lets the marble go straight on with probability 0.9, for example, has the inverse

$$
\begin{pmatrix} 0.9 & 0.1\\ 0.1 & 0.9 \end{pmatrix}^{-1}
= \begin{pmatrix} 1.125 & -0.125\\ -0.125 & 1.125 \end{pmatrix},
$$

and its negative entries are not probabilities. The photon after one splitter is therefore a puzzle for the coin picture. Measured in the arm basis it looks perfectly random, yet it is in the definite state $\ket{+}$, and a second splitter returns it to $\ket{0}$ with certainty.

> [!DEEPER] Going deeper: why random steps cannot be undone
> Let $S$ and $T$ be stochastic $n \times n$ matrices with $TS = I$. Every entry is non-negative, so each off-diagonal entry $(TS)_{ij} = \sum_k T_{ik}S_{kj} = 0$ forces $T_{ik} = 0$ whenever $S_{kj} > 0$ and $i \ne j$. Column $k$ of $T$ adds to 1, so for such a $k$ it is the unit vector $\mathbf{e}_j$. If column $j$ of $S$ had two non-zero entries, at rows $k$ and $k'$, then columns $k$ and $k'$ of $T$ would both equal $\mathbf{e}_j$, and $T$ could not be invertible. So each column of $S$ has a single non-zero entry, equal to 1, and different columns use different rows: $S$ is a permutation.

The full program below repeats the comparison numerically, including the inverse of the biased splitter.

<details><summary>Full program: coin splitters against beam splitters</summary>

```python title="coins.py"
import numpy as np

M = np.array([[0.5, 0.5], [0.5, 0.5]])            # a fair coin chooses the path
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)      # a beam splitter
start = np.array([1.0, 0.0])

def show(name, A):
    rows = np.round(A, 9) + 0.0                   # print -0.000 as 0.000
    print(name, "  ".join("[" + " ".join(f"{v:6.3f}" for v in r) + "]" for r in rows))

show("M @ M =", M @ M)
show("H @ H =", H @ H)
print("marble at D0, D1:", M @ M @ start, "  photon at D0, D1:", np.round(abs(H @ H @ start) ** 2, 9) + 0)

# the two routes to D1: through the upper arm, then through the lower arm
coin = [M[0, 0] * M[1, 0], M[1, 0] * M[1, 1]]
amp = [H[0, 0] * H[1, 0], H[1, 0] * H[1, 1]]
print(f"coin routes to D1:      {coin[0]:+.2f} {coin[1]:+.2f}  total {sum(coin):.2f}")
print(f"amplitude routes to D1: {amp[0]:+.2f} {amp[1]:+.2f}  total {abs(sum(amp)):.2f}")

S = np.array([[0.9, 0.1], [0.1, 0.9]])            # a biased random splitter
show("inverse of S =", np.linalg.inv(S))
print("H undone by its conjugate transpose:", np.allclose(H.conj().T @ H, np.eye(2)))
```

```text id="coins-out"
M @ M = [ 0.500  0.500]  [ 0.500  0.500]
H @ H = [ 1.000  0.000]  [ 0.000  1.000]
marble at D0, D1: [0.5 0.5]   photon at D0, D1: [1. 0.]
coin routes to D1:      +0.25 +0.25  total 0.50
amplitude routes to D1: +0.50 -0.50  total 0.00
inverse of S = [ 1.125 -0.125]  [-0.125  1.125]
H undone by its conjugate transpose: True
```

</details>

<Quiz id="q4" />

## Arrows, global phase and relative phase {#phases}

**Amplitudes as arrows.** A complex number can be drawn as an arrow, a **phasor**, whose length is the modulus and whose direction is the phase. Adding amplitudes means placing arrows head to tail. Apart from the factor $\tfrac{1}{2}$, the amplitude at $D_0$ is the sum of two arrows of length 1 at an angle $\varphi$ to each other, and

$$
|1 + e^{i\varphi}|^2 = 2 + 2\cos\varphi .
$$

At $\varphi = 0$ the arrows point the same way and the squared length is 4, the largest possible. At $\varphi = \pi$ they point in opposite directions and the sum is 0. In between, the value slides smoothly from one to the other, which is the fringe of Figure 2. Probabilities behave like arrows that all point the same way, so they can only pile up.

**Global phase.** Multiplying the whole state by $e^{i\gamma}$ changes nothing that can be observed, because $|e^{i\gamma}\braket{k|\psi}|^2 = |\braket{k|\psi}|^2$ for every outcome $\ket{k}$ in every basis. That is why the mirrors could be dropped from the model.

**Relative phase.** Changing $\alpha\ket{0} + \beta\ket{1}$ into $\alpha\ket{0} + e^{i\varphi}\beta\ket{1}$ turns one amplitude relative to the other. In the basis $\{\ket{0}, \ket{1}\}$ this cannot be seen, since $|e^{i\varphi}\beta|^2 = |\beta|^2$, but other bases reveal it. The states $\ket{+}$ and $\ket{-}$ differ by a relative phase of $\pi$. Measured in the basis $\{\ket{0}, \ket{1}\}$ both give each outcome with probability $\tfrac{1}{2}$, and no number of such measurements tells them apart. Measured in the basis $\{\ket{+}, \ket{-}\}$,

$$
|\braket{+|+}|^2 = 1, \qquad |\braket{+|-}|^2 = \big|\tfrac{1}{2} - \tfrac{1}{2}\big|^2 = 0,
$$

so one measurement distinguishes them. The interferometer does exactly this: the plate creates a relative phase, and the second splitter changes the basis so that the phase becomes a difference in probabilities. A relative phase of $\pi$ is what separates "$D_0$ for certain" from "$D_1$ for certain".

> [!WARNING]
> The saying "phase is only bookkeeping" is true of global phase alone. Relative phases are physical. Once the sizes of the amplitudes are fixed, relative phases are what a quantum algorithm works with, and Shor's factoring algorithm, later in the series, ends by reading out a relative phase.

<Quiz id="q5" />

## A superposition over every input {#every-input}

With one qubit, interference is a curiosity. With many qubits it becomes a way to compute, and the first move is to spread amplitude over every possible input. Apply $H$ to each of $n$ qubits that start in $\ket{0}$:

$$
H^{\otimes n}\ket{0\cdots 0} = \ket{+}^{\otimes n}
= \frac{1}{\sqrt{2^n}}\sum_{x \in \{0,1\}^n} \ket{x}.
$$

Multiplying out the tensor product of the factors $\tfrac{1}{\sqrt{2}}(\ket{0} + \ket{1})$ picks either 0 or 1 from each factor, so every $n$-bit string $x$ appears exactly once, with coefficient $(1/\sqrt{2})^n$. There are $2^n$ terms, each with probability $2^{-n}$, and together they add to 1. For $n = 3$ the eight strings from 000 to 111 each have amplitude $2^{-3/2} = 1/\sqrt{8} \approx 0.3536$.

**Starting from any string.** One qubit in $\ket{x_i}$ gives $H\ket{x_i} = \tfrac{1}{\sqrt{2}}\sum_{y_i \in \{0,1\}} (-1)^{x_i y_i}\ket{y_i}$, because the minus sign in $H$ appears only when both bits are 1. The tensor product over all $n$ qubits multiplies the signs, and $(-1)^{x_1y_1}\cdots(-1)^{x_ny_n} = (-1)^{x\cdot y}$ with

$$
x \cdot y = x_1y_1 + \dots + x_ny_n \bmod 2 .
$$

So

$$
H^{\otimes n}\ket{x} = \frac{1}{\sqrt{2^n}}\sum_{y} (-1)^{x\cdot y}\ket{y}.
$$

For $x = 101$ and $y = 111$, $x \cdot y = 1 + 0 + 1 = 0 \bmod 2$ and the sign is $+$; for $y = 100$ it is $1$ and the sign is $-$. This sign formula drives the Deutsch-Jozsa algorithm later in the series. Since $H^2 = I$ on each qubit, $H^{\otimes n}H^{\otimes n} = I$ too: a second layer of Hadamards undoes the first.

**Evaluating a function on every input.** Let $f$ map $n$ bits to one bit. Any classical circuit for $f$ [can be made reversible](/randomness-and-reversible-computing), and the reversible version is a unitary on $n + 1$ qubits, the **bit oracle**

$$
U_f\ket{x}\ket{y} = \ket{x}\ket{y \oplus f(x)} .
$$

Feed $U_f$ the equal superposition of all inputs, with the output qubit set to $\ket{0}$. By linearity $U_f$ acts on every term at once:

$$
U_f\Big(\frac{1}{\sqrt{2^n}}\sum_{x}\ket{x}\ket{0}\Big)
= \frac{1}{\sqrt{2^n}}\sum_{x}\ket{x}\ket{f(x)} .
$$

One call has written $f(x)$ for all $2^n$ inputs into the state. This is called **quantum parallelism**.

**What a measurement returns.** Measuring this state gives one $x$, chosen uniformly at random, together with $f(x)$. The other $2^n - 1$ values are lost, because the measurement collapses the state, so the result is worth exactly one classical evaluation of $f$ at a random point. Preparing the state again and measuring again gives an independent outcome; by the Born rule each fresh copy is measured on its own, and the first result has no influence on the second.

> [!WARNING]
> "A quantum computer tries all the answers at once" is a misleading summary. The state does hold an amplitude for every input, but a measurement reads out only one random input. Quantum parallelism gives no speedup on its own. The advantage comes from later steps that make the amplitudes of unwanted answers cancel and those of the wanted answer reinforce, and that works only for problems with a suitable structure.

The program builds $H^{\otimes 3}$ as a Kronecker product, checks the sign formula for every pair of strings, and applies a bit oracle for the function that takes the AND of the first and last bits.

```python title="every_input.py"
import numpy as np
from itertools import product

n = 3
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
Hn = np.ones((1, 1))
for _ in range(n):
    Hn = np.kron(Hn, H)                           # H on each of the n qubits

strings = list(product([0, 1], repeat=n))         # 000, 001, ..., 111
for i, x in enumerate(strings):
    for j, y in enumerate(strings):               # the sign formula, entry by entry
        assert np.isclose(Hn[j, i], (-1) ** (np.dot(x, y) % 2) / np.sqrt(2 ** n))
print("sign formula holds for all", len(strings) ** 2, "pairs;",
      "H^n H^n = I:", np.allclose(Hn @ Hn, np.eye(2 ** n)))

uniform = Hn[:, 0]                                # H on each qubit of |000>
f = lambda x: x[0] & x[2]                         # a sample f: AND of the outer bits
state = np.zeros(2 ** (n + 1))                    # n input qubits, then one output qubit
for i, x in enumerate(strings):
    state[2 * i + f(x)] = uniform[i]              # U_f |x>|0> = |x>|f(x)>
for k in np.flatnonzero(state):
    print(f"|{int(k) >> 1:03b}>|{int(k) & 1}>  amplitude {state[k]:.4f}")

k = int(np.random.default_rng(7).choice(2 ** (n + 1), p=state ** 2))
print(f"one measurement: x = {k >> 1:03b}, f(x) = {k & 1}")
```

```text id="every-input-out"
sign formula holds for all 64 pairs; H^n H^n = I: True
|000>|0>  amplitude 0.3536
|001>|0>  amplitude 0.3536
|010>|0>  amplitude 0.3536
|011>|0>  amplitude 0.3536
|100>|0>  amplitude 0.3536
|101>|1>  amplitude 0.3536
|110>|0>  amplitude 0.3536
|111>|1>  amplitude 0.3536
one measurement: x = 101, f(x) = 1
```

<Quiz id="q6" />

## Phase kickback {#kickback}

So far a phase has been put on a state by a glass plate. A controlled operation can do it too, in a way that looks backwards at first: the phase ends up on the control qubit.

Let $U$ be a one-qubit quantum gate with an eigenvector $\ket{u}$, so that $U\ket{u} = e^{i\theta}\ket{u}$. Its controlled version, C-$U$, leaves both qubits alone if the control qubit is $\ket{0}$ and applies $U$ to the target qubit if the control is $\ket{1}$. Start with the control qubit in $\ket{+}$ and the target qubit in $\ket{u}$:

$$
\begin{aligned}
\text{C-}U\big(\ket{+}\ket{u}\big) &= \tfrac{1}{\sqrt{2}}\big(\ket{0}\ket{u} + \ket{1}U\ket{u}\big)\\
&= \tfrac{1}{\sqrt{2}}\big(\ket{0} + e^{i\theta}\ket{1}\big)\ket{u}.
\end{aligned}
$$

The target is unchanged, because an eigenvector only picks up a number. That number belongs to the branch in which $U$ acted, and that branch is labelled by the control's $\ket{1}$. A number multiplying one term of a product state can be moved onto either factor, so the phase now sits on the control as a relative phase. This is **phase kickback**.

A Hadamard on the control then turns the phase into a probability, just as the second splitter did: the control reads 0 with probability $\cos^2(\theta/2)$. The circuit of Figure 4 is an interferometer in disguise, with the control qubit in the role of the photon's path and the controlled-$U$ in the role of the glass plate. Quantum phase estimation, the core of Shor's algorithm, rests entirely on this effect.

![A two-wire circuit. The top wire starts in |0⟩, passes a Hadamard box H, reaches a black control dot, passes a second H box and ends in a measurement meter labelled Pr(0) = cos²(θ/2). The bottom wire starts in |u⟩, passes a box U joined to the control dot by a vertical line, and ends still in |u⟩. Between the boxes the top wire is labelled |+⟩ before the control dot and (|0⟩ + e^{iθ}|1⟩)/√2 after it.](figures/kickback.svg)

*Figure 4. Phase kickback. The eigenphase of U moves from the target to the control, and the second Hadamard reads it.*

**CNOT on $\ket{+}\ket{-}$.** CNOT is controlled-$X$, and $\ket{-}$ is an eigenvector of $X$ with eigenvalue $-1$, since $X\ket{-} = \tfrac{1}{\sqrt{2}}(\ket{1} - \ket{0}) = -\ket{-}$. Kickback gives

$$
\begin{aligned}
\text{CNOT}\big(\ket{+}\ket{-}\big) &= \tfrac{1}{\sqrt{2}}\big(\ket{0} - \ket{1}\big)\ket{-}\\
&= \ket{-}\ket{-}.
\end{aligned}
$$

The target is unchanged and the control has flipped from $\ket{+}$ to $\ket{-}$. The usual picture of CNOT, "copy the control onto the target", describes it in the basis $\{\ket{0}, \ket{1}\}$. In the basis $\{\ket{+}, \ket{-}\}$ the roles are swapped: the target acts as the control, and the control is the qubit that changes.

**From a bit oracle to a phase oracle.** Give the bit oracle $U_f$ an ancilla, an extra helper qubit, in $\ket{-}$. If $f(x) = 0$ the ancilla is left alone: $\tfrac{1}{\sqrt{2}}(\ket{0 \oplus 0} - \ket{1 \oplus 0}) = \ket{-}$. If $f(x) = 1$ it is flipped: $\tfrac{1}{\sqrt{2}}(\ket{1} - \ket{0}) = -\ket{-}$. Either way $U_f\ket{x}\ket{-} = (-1)^{f(x)}\ket{x}\ket{-}$, and by linearity

$$
\begin{aligned}
&U_f\Big(\sum_x \alpha_x\ket{x}\Big)\ket{-}\\
&\quad= \Big(\sum_x (-1)^{f(x)}\alpha_x\ket{x}\Big)\ket{-}.
\end{aligned}
$$

The ancilla comes out as it went in and can be set aside. What remains is a **phase oracle**, which writes $f$ into the signs of the amplitudes. The Deutsch-Jozsa algorithm and Grover's search both use it.

> [!WARNING]
> Kickback needs the target to be an eigenvector of $U$. With any other target state, control and target become entangled, the subject of the next chapter, and no clean phase lands on the control.

The program checks the kickback identity with $U = P(\pi/3)$ and the target $\ket{1}$, then the CNOT example and the phase oracle.

```python title="kickback.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
X = np.array([[0, 1], [1, 0]])
I2, O2 = np.eye(2), np.zeros((2, 2))
ket0, ket1 = np.eye(2)
plus, minus = H @ ket0, H @ ket1

def controlled(U):                                # control first, target second
    return np.block([[I2, O2], [O2, U]])

theta = np.pi / 3
U = np.diag([1, np.exp(1j * theta)])              # U|1> = e^{i theta} |1>
out = controlled(U) @ np.kron(plus, ket1)
kicked = np.kron((ket0 + np.exp(1j * theta) * ket1) / np.sqrt(2), ket1)
print("phase on the control, target still |1>:", np.allclose(out, kicked))
p0 = np.sum(abs(np.kron(H, I2) @ out)[:2] ** 2)   # H on the control, then read 0
print(f"P(control 0) = {p0:.4f}   cos^2(theta/2) = {np.cos(theta / 2) ** 2:.4f}")

print("CNOT |+>|-> = |->|->:", np.allclose(controlled(X) @ np.kron(plus, minus), np.kron(minus, minus)))
for fx in (0, 1):                                 # the bit oracle seen by one input x
    Uf = np.linalg.matrix_power(X, fx)            # flips the ancilla when f(x) = 1
    print(f"f(x) = {fx}: ancilla |-> comes back times {minus @ Uf @ minus:+.0f}")
```

```text id="kickback-out"
phase on the control, target still |1>: True
P(control 0) = 0.7500   cos^2(theta/2) = 0.7500
CNOT |+>|-> = |->|->: True
f(x) = 0: ancilla |-> comes back times +1
f(x) = 1: ancilla |-> comes back times -1
```

<Quiz id="q7" />

## Interference as a design principle {#design}

Every quantum algorithm in this series follows the same four steps.

1. **Spread.** Hadamards put amplitude on every input.
2. **Mark.** An oracle or another structured unitary writes the answer into relative phases.
3. **Interfere.** A second layer, Hadamards again or a quantum Fourier transform, makes the amplitudes of wrong outputs cancel and those of the wanted output add up.
4. **Measure.** A measurement now returns the desired answer with high probability.

The third step is the hard one. It works only when the phases written in the second step have a pattern that the second layer recognises, which is why quantum speedups exist for some problems and are absent for others.

**The smallest example.** A sealed box acts on one qubit by multiplying $\ket{0}$ by a sign $s_0 = \pm 1$ and $\ket{1}$ by a sign $s_1 = \pm 1$. The task is to decide if $s_0$ equals $s_1$. A classical test has to query the box on both inputs and compare, so it needs 2 queries. The four steps use one:

$$
\begin{aligned}
\ket{0} &\xrightarrow{H} \tfrac{1}{\sqrt{2}}\big(\ket{0} + \ket{1}\big)\\
&\xrightarrow{\text{box}} \tfrac{1}{\sqrt{2}}\big(s_0\ket{0} + s_1\ket{1}\big)\\
&\xrightarrow{H} \tfrac{s_0 + s_1}{2}\ket{0} + \tfrac{s_0 - s_1}{2}\ket{1}.
\end{aligned}
$$

If $s_0 = s_1$ the amplitude of $\ket{1}$ is 0 and the measurement gives 0 with certainty. If $s_0 \ne s_1$ the amplitude of $\ket{0}$ is 0 and it gives 1 with certainty. Figure 5 follows the case $s_0 = +1$, $s_1 = -1$: after the first $H$ both bars stand at $+1/\sqrt{2}$, the box turns the second bar negative, and after the second $H$ the bar for $\ket{0}$ has vanished, since $(1 - 1)/2 = 0$, while the bar for $\ket{1}$ has height $(1 + 1)/2 = 1$.

![Three small bar charts side by side, each with a bar for |0⟩ and a bar for |1⟩ above or below a zero line. After the first H, both bars reach up to 1/√2. After the box, the |0⟩ bar still reaches up to 1/√2 and the |1⟩ bar, in red, reaches down to −1/√2. After the second H, the |0⟩ bar is gone (height 0) and the |1⟩ bar reaches up to 1.](figures/design-bars.svg)

*Figure 5. Spread, mark, interfere for $s_0 = +1$ and $s_1 = -1$. Measuring now gives 1 with certainty.*

This is Deutsch's algorithm in miniature. David Deutsch described it in 1985 as the first task on which a quantum computer beats a classical one, and the version shown here, which always succeeds, is due to Richard Cleve, Artur Ekert, Chiara Macchiavello and Michele Mosca in 1998. Later chapters build on it. The Deutsch-Jozsa algorithm extends the same circuit to $n$ qubits, and Grover's and Shor's algorithms keep the four steps while replacing the second layer of Hadamards with richer interference patterns.

```python title="same_or_different.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
start = np.array([1.0, 0.0])

for s0, s1 in [(1, 1), (-1, -1), (1, -1), (-1, 1)]:
    box = np.diag([s0, s1])                       # one query to the sealed box
    psi = np.round(H @ box @ H @ start, 12) + 0.0     # spread, mark, interfere
    p1 = abs(psi[1]) ** 2                         # then measure
    answer = "same" if p1 < 0.5 else "different"
    print(f"s0 {s0:+d}, s1 {s1:+d}: amplitudes {psi[0]:+.2f} {psi[1]:+.2f}"
          f"  P(1) = {p1:.2f}  -> {answer}")
    assert answer == ("same" if s0 == s1 else "different")
```

```text id="same-out"
s0 +1, s1 +1: amplitudes +1.00 +0.00  P(1) = 0.00  -> same
s0 -1, s1 -1: amplitudes -1.00 +0.00  P(1) = 0.00  -> same
s0 +1, s1 -1: amplitudes +0.00 +1.00  P(1) = 1.00  -> different
s0 -1, s1 +1: amplitudes +0.00 -1.00  P(1) = 1.00  -> different
```

> [!DEEPER] Going deeper: delayed choice and the quantum eraser
> John Wheeler posed a sharper form of the puzzle in 1978. Suppose the choice of inserting the second splitter or leaving it out is taken only after the photon has passed the first one. If the photon chose at the first splitter whether to travel both arms like a wave or one arm like a particle, a late decision should catch it out. In 2007 Vincent Jacques, Alain Aspect, Jean-François Roch and colleagues ran the experiment with single photons and a fast switch. Interference appeared exactly when the second splitter was in place at the moment the photon arrived, whenever that had been decided, as quantum mechanics predicts. The photon makes no decision at the first splitter; its amplitudes evolve until a measurement is made.
>
> A related experiment, the quantum eraser, stores which-path information in a second system and then erases it by measuring that system in another basis. Interference reappears within the groups of runs sorted by the outcome of the erasing measurement, and never in the overall counts at the detectors, so nothing is signalled to the past. In both experiments, as with the [Stern-Gerlach magnets](/stern-gerlach-and-the-qubit), "which path did it take?" is a question about a measurement you could make, and it has no answer that was fixed in advance.

<Quiz id="q8" />

## A last exercise: two arbitrary phases {#exercise}

Replace the sealed box by one that multiplies $\ket{0}$ by $e^{i\theta_0}$ and $\ket{1}$ by $e^{i\theta_1}$, for any angles. Show that the probability of measuring 1 after the second Hadamard depends only on $\theta_1 - \theta_0$, and find the differences for which the outcome is certain.

> [!SOLUTION] Show solution
> 1. Factor out the phase of $\ket{0}$: the state after the box is $e^{i\theta_0}\tfrac{1}{\sqrt{2}}\big(\ket{0} + e^{i(\theta_1 - \theta_0)}\ket{1}\big)$. The factor in front is a global phase and changes no probability.
> 2. What remains is the interferometer with a phase shifter set to $\varphi = \theta_1 - \theta_0$, so
>
>    $$
>    \Pr(1) = \sin^2\frac{\theta_1 - \theta_0}{2}.
>    $$
>
> 3. The outcome is certain when this is 0 or 1: a difference of 0 (or any multiple of $2\pi$) gives 0 for certain, and a difference of $\pi$ (plus any multiple of $2\pi$) gives 1 for certain. The sign box is the special case in which the difference is 0 or $\pi$.
