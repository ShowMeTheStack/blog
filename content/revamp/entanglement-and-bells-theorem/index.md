---
title: "Entanglement and Bell's Theorem"
slug: "entanglement-and-bells-theorem"
date: "2026-12-24"
updated: "2026-12-24"
description: "How two qubits come to share one state: the Bell states, correlations that hold in every basis, the CHSH inequality that no local hidden-variable model can beat, the partial trace and no-signalling, superdense coding, teleportation, and why quantum key distribution is a different thing from post-quantum cryptography."
tags: [quantum-computing, entanglement, bell-states, bells-theorem, chsh-inequality, partial-trace, superdense-coding, teleportation, bb84, quantum-key-distribution]
series: "quantum-computing"
series_order: 17
teaches: [qc-bell-states, qc-bell-basis, qc-bell-circuit, qc-rotated-basis-correlations, qc-correlation-function, qc-local-hidden-variables, qc-bells-theorem, qc-chsh-inequality, qc-tsirelson-bound, qc-bell-tests-and-loopholes, qc-partial-trace, qc-purity-test-for-entanglement, qc-no-signalling, qc-monogamy-of-entanglement, qc-superdense-coding, qc-teleportation, qc-bb84, qc-intercept-resend-attack, qc-privacy-amplification, qc-e91, qc-qkd-versus-pqc]
mentions: [qc-tensor-product, qc-product-and-entangled-states, qc-determinant-test-for-entanglement, qc-cnot-gate, qc-hadamard-gate, qc-density-matrix, qc-bloch-ball, qc-half-angle-law, qc-mutually-unbiased-bases, qc-no-cloning, qc-holevo-bound, qc-device-independent-cryptography, qc-post-quantum-cryptography, qc-decoherence]
prerequisites: [superposition-and-interference, the-bloch-sphere, postulates-of-quantum-mechanics, stern-gerlach-and-the-qubit, tensor-products-and-many-qubits]
merged_from: []
---

The chapter on [tensor products](/tensor-products-and-many-qubits#entangled) showed that some two-qubit states cannot be written as one state for each qubit, and called them entangled. That was a fact about algebra. This chapter is about what entanglement does. We build an entangled pair with two operations, watch its halves agree in every measurement basis, and prove with Bell's theorem that no account in which each half carries pre-written answers can produce that agreement. Then we look at one half alone, find that it carries no usable signal, and spend pairs as a resource: to send two bits with one qubit, to move an unknown state without moving the qubit, and to share secret keys.

## Making an entangled pair {#making-a-pair}

Everything later in the series that beats a classical computer, from teleportation to error correction, starts by entangling qubits, and the standard way to do it takes only two operations. We fix the convention first: in a circuit the top wire carries the first qubit, which is written leftmost inside a ket and counts as the high-order bit. So $\ket{10}$ means the top qubit is 1 and the bottom one is 0.

Start from $\ket{00}$ and apply the Hadamard to the top wire. The top qubit becomes $\tfrac{1}{\sqrt2}(\ket0+\ket1)$ and the bottom one is untouched:

$$
(H\otimes I)\ket{00}=\tfrac{1}{\sqrt2}\big(\ket{00}+\ket{10}\big).
$$

Now apply the [CNOT](/tensor-products-and-many-qubits#operators) with the top qubit as control. It flips the bottom qubit only in the branch where the top qubit is 1, so $\ket{10}$ becomes $\ket{11}$ and $\ket{00}$ stays as it is:

$$
\mathrm{CNOT}\,\tfrac{1}{\sqrt2}\big(\ket{00}+\ket{10}\big)=\tfrac{1}{\sqrt2}\big(\ket{00}+\ket{11}\big).
$$

The result is the most famous state in quantum information, and it has three siblings.

> [!DEFINITION] Bell states and the Bell basis
> $$
> \begin{aligned}
> \ket{\Phi^\pm}&=\tfrac{1}{\sqrt2}\big(\ket{00}\pm\ket{11}\big),\\
> \ket{\Psi^\pm}&=\tfrac{1}{\sqrt2}\big(\ket{01}\pm\ket{10}\big).
> \end{aligned}
> $$
> These four vectors are orthonormal. Together they make up the Bell basis of the space of two qubits.

![A two-wire circuit. The top wire starts in a and passes through a box labelled H; then a dot on the top wire is joined by a vertical line to a circle with a plus on the bottom wire, which starts in b. On the right a table lists the four inputs and the Bell state each one produces: 00 gives Phi plus, 01 gives Psi plus, 10 gives Phi minus and 11 gives Psi minus.](figures/bell-circuit.svg)

*Figure 1. The Bell circuit and what it does to each basis input.*

Running the circuit on each of the remaining basis inputs gives each of the remaining Bell states. Take $\ket{11}$: the Hadamard gives $\tfrac{1}{\sqrt2}(\ket{01}-\ket{11})$, and the CNOT turns $\ket{11}$ into $\ket{10}$, which leaves $\ket{\Psi^-}$. Orthonormality is a short check. Each Bell state has two amplitudes of squared size $\tfrac12$, so its length is 1. A $\Phi$ state and a $\Psi$ state share no basis ket, so their inner product is 0, and the two $\Phi$ states share both kets with opposite relative signs, so theirs is $\tfrac12(1-1)=0$; the two $\Psi$ states work the same way. Because the circuit is unitary, running it backwards (the CNOT first, then the Hadamard on the top wire) sends each Bell state back to the basis ket it came from. Superdense coding and teleportation later in the chapter use that reversed circuit to tell the four Bell states apart.

**Why $\ket{\Phi^+}$ is not a product.** Suppose it were $(a_0\ket0+a_1\ket1)\otimes(b_0\ket0+b_1\ket1)$. Multiplying out and matching the four amplitudes requires

$$
\begin{aligned}
a_0b_0&=\tfrac{1}{\sqrt2}, & a_0b_1&=0,\\
a_1b_0&=0, & a_1b_1&=\tfrac{1}{\sqrt2}.
\end{aligned}
$$

The second equation needs $a_0=0$, which breaks the first, or $b_1=0$, which breaks the fourth. No choice works. The pattern is worth remembering: a missing cross term forces a factor to vanish, and that factor then wipes out one of the diagonal terms. It is the [determinant test](/tensor-products-and-many-qubits#entangled) in disguise, since $c_{00}c_{11}-c_{01}c_{10}=\tfrac12$ is not zero.

A state that can be written as $\ket a\otimes\ket b$ is a **product state**; every other state is **entangled**. For an entangled pair neither qubit has a state vector of its own, and describing one qubit alone gives nothing better than a coin toss, as the [partial trace](#partial-trace) section will make precise. Erwin Schrödinger, who gave entanglement its name in 1935, called it the characteristic trait of quantum mechanics.

The program below builds the circuit as a matrix, prints the Bell state each input produces, and samples 1000 measurements of $\ket{\Phi^+}$ in the computational basis. Like every simulator in this series it is a small model for learning; real quantum software uses tested libraries.

```python title="bell.py"
import numpy as np

# Two qubits: amplitudes of |00>, |01>, |10>, |11>. The top wire is the left bit.
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
CNOT = np.array([[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 0, 1], [0, 0, 1, 0]])
BELL = CNOT @ np.kron(H, np.eye(2)) + 0.0     # H on the top wire, then CNOT

for col, name in enumerate(["Phi+", "Psi+", "Phi-", "Psi-"]):
    v = BELL[:, col]                          # the output for input |col> = 00, 01, 10, 11
    c = v[0] * v[3] - v[1] * v[2]             # zero exactly for product states
    amps = " ".join(f"{a:+.4f}" for a in v)
    print(f"|{col:02b}> -> {name}: {amps}   c00*c11 - c01*c10 = {c:+.2f}")

print("Bell states orthonormal:", np.allclose(BELL.T @ BELL, np.eye(4)))
print("reverse circuit sends Phi- to |10>:", np.allclose(BELL.T @ BELL[:, 2], [0, 0, 1, 0]))

rng = np.random.default_rng(17)             # seeded, so every run gives the same shots
phi = BELL[:, 0]
shots = rng.choice(4, size=1000, p=phi ** 2 / np.sum(phi ** 2))
counts = np.bincount(shots, minlength=4)
print("1000 shots of Phi+:", "  ".join(f"{i:02b}: {n}" for i, n in enumerate(counts)))
```

```text id="bell-out"
|00> -> Phi+: +0.7071 +0.0000 +0.0000 +0.7071   c00*c11 - c01*c10 = +0.50
|01> -> Psi+: +0.0000 +0.7071 +0.7071 +0.0000   c00*c11 - c01*c10 = -0.50
|10> -> Phi-: +0.7071 +0.0000 +0.0000 -0.7071   c00*c11 - c01*c10 = -0.50
|11> -> Psi-: +0.0000 +0.7071 -0.7071 +0.0000   c00*c11 - c01*c10 = +0.50
Bell states orthonormal: True
reverse circuit sends Phi- to |10>: True
1000 shots of Phi+: 00: 503  01: 0  10: 0  11: 497
```

Every output has $c_{00}c_{11}-c_{01}c_{10}=\pm\tfrac12$, the largest size the expression can reach, and the shots split between 00 and 11 with no 01 or 10 at all.

<Quiz id="q1" />

## Correlations in every basis {#correlations}

Give the top qubit of $\ket{\Phi^+}$ to Alice and the bottom one to Bob, and let them walk apart. If both measure in the computational basis (the $Z$ basis), the outcomes are 00 or 11, each with probability $\tfrac12$, and never 01 or 10. Each sees a random bit, and the two bits are always equal.

That alone is unremarkable. A referee could toss a coin, write the result on two cards, seal them in envelopes and post one to each player. Each player opens a random bit, and the two bits always match. Sealed envelopes reproduce everything the $Z$ basis shows.

The difference appears in another basis. Rewritten in the $X$ basis $\{\ket+,\ket-\}$, the same state reads

$$
\ket{\Phi^+}=\tfrac{1}{\sqrt2}\big(\ket{{+}{+}}+\ket{{-}{-}}\big),
$$

so the results in the $X$ basis are again random and again identical. No pair of envelopes can manage that. Each card carries a bit for one basis only, and the [Stern-Gerlach chapter](/stern-gerlach-and-the-qubit#magnets-in-a-row) showed that a qubit with a definite $Z$ value gives a random $X$ value. If the referee sent qubits in $\ket{00}$ or $\ket{11}$ instead of cards, $X$ measurements would agree only half the time.

**Problem.** Check the $X$-basis form of $\ket{\Phi^+}$.

> [!SOLUTION] Show solution
> 1. Substitute $\ket0=\tfrac{1}{\sqrt2}(\ket++\ket-)$ and $\ket1=\tfrac{1}{\sqrt2}(\ket+-\ket-)$ into each pair:
> $$
> \begin{aligned}
> \ket{00}&=\tfrac12\big(\ket{{+}{+}}+\ket{{+}{-}}\\
> &\qquad+\ket{{-}{+}}+\ket{{-}{-}}\big),\\
> \ket{11}&=\tfrac12\big(\ket{{+}{+}}-\ket{{+}{-}}\\
> &\qquad-\ket{{-}{+}}+\ket{{-}{-}}\big).
> \end{aligned}
> $$
> 2. Add them: the mixed terms $\ket{{+}{-}}$ and $\ket{{-}{+}}$ cancel, and $\ket{00}+\ket{11}=\ket{{+}{+}}+\ket{{-}{-}}$.
> 3. Divide by $\sqrt2$ to get $\ket{\Phi^+}=\tfrac{1}{\sqrt2}(\ket{{+}{+}}+\ket{{-}{-}})$.

**Measuring at any angle.** A measurement basis whose Bloch axis lies in the $x$-$z$ plane can be written with one angle $\theta$:

$$
\begin{aligned}
\ket\theta&=\cos\theta\,\ket0+\sin\theta\,\ket1,\\
\ket{\theta^\perp}&=-\sin\theta\,\ket0+\cos\theta\,\ket1,
\end{aligned}
$$

and we record outcome $+1$ for $\ket\theta$ and $-1$ for $\ket{\theta^\perp}$. The angle $\theta=0$ is the $Z$ basis and $\theta=45^\circ$ is the $X$ basis. On the [Bloch sphere](/the-bloch-sphere#two-angles) the state $\ket\theta$ sits at polar angle $2\theta$, so $\theta=90^\circ$ points to the opposite pole and gives $\ket1$. Books that label measurements by their Bloch angle write every formula below with $\theta/2$ in place of $\theta$, so check which convention a source uses before comparing numbers.

Let Alice measure at $\theta_A$ and Bob at $\theta_B$. The amplitude for both seeing $+1$ is the inner product of $\ket{\theta_A}\otimes\ket{\theta_B}$ with $\ket{\Phi^+}$, which picks out the $\ket{00}$ and $\ket{11}$ parts:

$$
\begin{aligned}
&\tfrac{1}{\sqrt2}\big(\cos\theta_A\cos\theta_B+\sin\theta_A\sin\theta_B\big)\\
&\quad=\tfrac{1}{\sqrt2}\cos(\theta_A-\theta_B).
\end{aligned}
$$

Both seeing $-1$ gives $(-\sin\theta_A)(-\sin\theta_B)+\cos\theta_A\cos\theta_B$ over $\sqrt2$, the same value. For mixed outcomes, $\cos\theta_A(-\sin\theta_B)+\sin\theta_A\cos\theta_B=\sin(\theta_A-\theta_B)$, so each mixed amplitude is $\pm\tfrac{1}{\sqrt2}\sin(\theta_A-\theta_B)$. Squaring and adding, with $\Delta=\theta_A-\theta_B$,

$$
\begin{aligned}
P(\text{same})&=\cos^2\Delta,\\
P(\text{different})&=\sin^2\Delta.
\end{aligned}
$$

Only the difference of the two angles matters. On the same axis the results always agree; at $45^\circ$ apart they agree half the time; at $90^\circ$ apart they always disagree.

> [!DEFINITION] Correlation
> For outcomes $\pm1$, the correlation is $E(\theta_A,\theta_B)=P(\text{same})-P(\text{different})$, the average of the product of the two outcomes. It is $+1$ when the results are always equal, $-1$ when they are always opposite and 0 when they are unrelated. For $\ket{\Phi^+}$,
> $$
> E=\cos^2\Delta-\sin^2\Delta=\cos2\Delta .
> $$

A friendly example: at $\Delta=30^\circ$ the players agree with probability $\cos^2 30^\circ=\tfrac34$, and $E=\cos60^\circ=\tfrac12$.

The same numbers come out if we follow the measurements one at a time. When Alice sees $+1$ at $\theta_A$, the pair collapses to $\ket{\theta_A}\otimes\ket{\theta_A}$, so Bob now holds $\ket{\theta_A}$ and sees $+1$ at $\theta_B$ with probability $\cos^2(\theta_A-\theta_B)$. Perfect agreement on matching settings in the $Z$ basis proves nothing quantum, since envelopes manage it. Agreement in every basis at once is the first sign that something else is going on.

<Quiz id="q2" />

## Bertlmann's socks {#socks}

John Bell liked to tell a story about his colleague Reinhold Bertlmann, who always wore socks of two different colours. If you see that his left sock is pink, you know at once that the right one is not pink, however far away it is. Nothing travels between the socks: Bertlmann chose them in the morning. Could entangled qubits be the same? Picture each qubit leaving the source with a list of instructions that gives the answer, $+1$ or $-1$, for every angle at which it might be measured. Agreement at equal angles is then easy: give both qubits the same list.

> [!DEFINITION] Local hidden-variable model
> The source picks a hidden variable $\lambda$ with probability $p(\lambda)$, and the outcomes are functions $A(\theta_A,\lambda)$ and $B(\theta_B,\lambda)$ with values $\pm1$. **Realism**: $\lambda$ settles in advance what the result would be at every setting, whether or not that setting is used. **Locality**: the function $A$ ignores Bob's choice of angle, and $B$ ignores Alice's. The correlation is
> $$
> E(\theta_A,\theta_B)=\sum_\lambda p(\lambda)A(\theta_A,\lambda)B(\theta_B,\lambda).
> $$

Here is a concrete model that does well. The source draws an axis $\lambda$ uniformly between $0^\circ$ and $180^\circ$ and gives it to both qubits. Each qubit answers $+1$ if its measurement angle is within $45^\circ$ of $\lambda$ (counting angles modulo $180^\circ$) and $-1$ otherwise. The $+1$ arcs of two settings $\Delta$ apart overlap in $90^\circ-\Delta$, and so do the $-1$ arcs, so for $0\le\Delta\le90^\circ$ the players agree with probability $1-\Delta/90^\circ$: a straight line from 1 down to 0, and back up to 1 at $180^\circ$.

![A graph of probability against the angle difference from 0 to 180 degrees. A solid curve cos squared starts at 1, falls to 0 at 90 and rises back to 1 at 180. A second solid curve sin squared does the opposite. A dashed V-shaped line, the local model's agreement, runs straight from 1 at 0 to 0 at 90 and back to 1 at 180. The dashed line meets the cos squared curve at 0, 45, 90, 135 and 180 degrees; the curve lies above the line for small differences and below it on either side of 90.](figures/correlation.svg)

*Figure 2. Probability of agreement for the Bell pair (solid) and for the shared-axis model (dashed).*

The model matches quantum mechanics at $0^\circ$, $45^\circ$, $90^\circ$, $135^\circ$ and $180^\circ$, and misses everywhere in between. At $22.5^\circ$ it agrees with probability 0.75 where the pair agrees with probability $\cos^2 22.5^\circ\approx0.854$, and at $67.5^\circ$ it gives 0.25 where the pair gives about 0.146. One could hope that a cleverer list would bend the line into the curve. Bell proved in 1964 that it cannot.

> [!THEOREM] Bell's theorem
> No local hidden-variable model reproduces $E=\cos2\Delta$ at all pairs of angles.

Perfect agreement at equal angles is no evidence against such models, because the shared list explains it. The content of the theorem lies in the unequal angles, and the next section turns it into an inequality that an experiment can test.

<Quiz id="q3" />

## The CHSH inequality {#chsh}

John Clauser, Michael Horne, Abner Shimony and Richard Holt gave Bell's argument the form experimenters use, in 1969. Alice chooses one of two settings, $a$ or $a'$, Bob one of $b$ or $b'$, and they combine four correlations:

$$
S=E(a,b)-E(a,b')+E(a',b)+E(a',b').
$$

> [!THEOREM] CHSH inequality
> In every local hidden-variable model, $|S|\le2$.

> [!PROOF]
> Fix $\lambda$ and write $A=A(a,\lambda)$, $A'=A(a',\lambda)$, $B=B(b,\lambda)$, $B'=B(b',\lambda)$, all $\pm1$. Then
> $$
> \begin{aligned}
> &AB-AB'+A'B+A'B'\\
> &\quad=A(B-B')+A'(B+B').
> \end{aligned}
> $$
> Either $B=B'$, so the first bracket is 0 and the second is $\pm2$, or $B=-B'$, so the second bracket is 0 and the first is $\pm2$. For every $\lambda$ the sum is $+2$ or $-2$. The correlations are averages with weights $p(\lambda)\ge0$ that add to 1, so $S$ is an average of numbers in $[-2,2]$ and lies in $[-2,2]$ itself.

Now take the Bell pair with $a=0^\circ$, $a'=45^\circ$, $b=22.5^\circ$ and $b'=67.5^\circ$. Using $E=\cos2(\theta_A-\theta_B)$,

$$
\begin{aligned}
E(a,b)&=\cos(-45^\circ)=\tfrac{1}{\sqrt2},\\
E(a,b')&=\cos(-135^\circ)=-\tfrac{1}{\sqrt2},\\
E(a',b)&=\cos45^\circ=\tfrac{1}{\sqrt2},\\
E(a',b')&=\cos(-45^\circ)=\tfrac{1}{\sqrt2},
\end{aligned}
$$

and so

$$
S=\tfrac{4}{\sqrt2}=2\sqrt2\approx2.83>2.
$$

![A quarter circle with four arrows from its centre. Alice's arrows, drawn in blue, point at 0 degrees (a) and 45 degrees (a prime). Bob's arrows, drawn in amber, point at 22.5 degrees (b) and 67.5 degrees (b prime). Neighbouring arrows are 22.5 degrees apart, and a is 67.5 degrees from b prime.](figures/chsh-angles.svg)

*Figure 3. The CHSH settings. On the Bloch sphere each axis sits at twice the angle drawn.*

Figure 3 shows why these angles work. Three of the pairs, $(a,b)$, $(a',b)$ and $(a',b')$, are $22.5^\circ$ apart, where the quantum curve of Figure 2 lies above the local line. The fourth pair, $(a,b')$, is $67.5^\circ$ apart, where the curve dips under the line, and this correlation is subtracted in $S$. All four gaps push $S$ the same way. The shared-axis model, for comparison, has $E=\tfrac12$ at $22.5^\circ$ and $E=-\tfrac12$ at $67.5^\circ$, so its $S$ is $\tfrac32+\tfrac12=2$: it reaches the bound and stops there.

No quantum state does better than $2\sqrt2$. Boris Tsirelson proved in 1980 that this is the largest value of $S$ any quantum state and measurements can reach, and it is called the **Tsirelson bound**. The program computes every correlation from the state vector and also tries all sixteen fixed answer lists, which are the only deterministic local strategies; mixtures of them are averages and cannot exceed the best one.

```python title="chsh.py"
import numpy as np
from itertools import product

PHI = np.array([1, 0, 0, 1]) / np.sqrt(2)


def obs(t):                          # +1 on |t>, -1 on |t perp>, angle t in degrees
    r = np.radians(t)
    up, dn = np.array([np.cos(r), np.sin(r)]), np.array([-np.sin(r), np.cos(r)])
    return np.outer(up, up) - np.outer(dn, dn)


def E(ta, tb):                       # average of the product of the two outcomes
    return PHI @ np.kron(obs(ta), obs(tb)) @ PHI


for d in [0, 22.5, 45, 67.5, 90]:
    local = 1 - d / 45               # the shared-axis model, for 0 <= d <= 90
    print(f"diff {d:4}: quantum E {E(d, 0):+.4f}  cos(2d) {np.cos(np.radians(2 * d)):+.4f}  local E {local:+.4f}")

a, a2, b, b2 = 0, 45, 22.5, 67.5
S = E(a, b) - E(a, b2) + E(a2, b) + E(a2, b2)
print(f"quantum S = {S:.4f}   2*sqrt(2) = {2 * np.sqrt(2):.4f}")
best = max(abs(A * B - A * B2 + A2 * B + A2 * B2) for A, A2, B, B2 in product([1, -1], repeat=4))
print("largest |S| over all 16 fixed answer lists:", best)
```

```text id="chsh-out"
diff    0: quantum E +1.0000  cos(2d) +1.0000  local E +1.0000
diff 22.5: quantum E +0.7071  cos(2d) +0.7071  local E +0.5000
diff   45: quantum E +0.0000  cos(2d) +0.0000  local E +0.0000
diff 67.5: quantum E -0.7071  cos(2d) -0.7071  local E -0.5000
diff   90: quantum E -1.0000  cos(2d) -1.0000  local E -1.0000
quantum S = 2.8284   2*sqrt(2) = 2.8284
largest |S| over all 16 fixed answer lists: 2
```

> [!DEEPER] Going deeper
> Spread the settings evenly: $a=0$, $b=t$, $a'=2t$, $b'=3t$. Three pairs are $t$ apart and one is $3t$ apart, so $S(t)=3\cos2t-\cos6t$. Its derivative $-6\sin2t+6\sin6t$ vanishes at $t=22.5^\circ$, where $S=2\sqrt2$, the best value in the family. Tsirelson's general proof writes the CHSH combination as an operator $C=A\otimes(B-B')+A'\otimes(B+B')$ with $A^2=A'^2=B^2=B'^2=I$. Then $C^2=4I-[A,A']\otimes[B,B']$, each commutator has size at most 2, so $C^2$ has size at most 8, and $|S|=|\langle C\rangle|\le\sqrt8=2\sqrt2$.

**What the theorem rules out.** Any theory whose results are written down ahead of time, and which lets each result depend only on the setting at its own station, fails to match the entangled pair. So one of the two assumptions has to go, possibly both: predetermined answers, or influences confined to each station. Quantum mechanics gives up the first. Before a measurement there is no answer waiting to be read off, and yet the answers that appear are correlated.

A common misreading is that the two particles send each other messages. They do not. Nothing Bob can measure on his own changes when Alice changes her setting; the correlation appears only when the two lists of results are brought together over an ordinary channel and compared. The [partial trace](#partial-trace) section proves this.

<Quiz id="q4" />

## Bell tests in the laboratory {#experiments}

Each Bell experiment has to rule out ordinary explanations, called loopholes, as well as show $S>2$. The **locality loophole**: if a setting could be known at the other station before the far measurement ends, a light-speed signal could coordinate the results, so settings must be chosen late and far apart. The **detection loophole**: real detectors miss photons, and if the missed ones are not a fair sample, a local model can fake a violation among those detected. The **freedom-of-choice loophole**: the settings must be independent of whatever the source did.

The first test, by Stuart Freedman and John Clauser in 1972, used photon pairs emitted by calcium atoms and found a violation. Alain Aspect, Jean Dalibard and Gérard Roger in 1982 switched the analyser settings while the photons were in flight, which closed the locality loophole in spirit. Their switches followed a periodic schedule rather than a random one, and the detection loophole remained, because so many photons went undetected that a fair-sampling assumption was still needed.

The decisive round came in 2015, when three independent teams each closed the locality and detection loopholes in a single experiment. In Delft, electron spins in diamond sat 1.3 km apart; groups at NIST and in Vienna used entangled photons. Each team saw a violation. The Delft p-value was 0.039, while the two photon experiments reached p-values under $10^{-6}$. The freedom-of-choice loophole was narrowed by fast random setting choices but cannot be closed completely by any experiment. In 2022 Alain Aspect, John Clauser and Anton Zeilinger shared the Nobel Prize in Physics for these experiments.

Today a Bell violation is a standard laboratory measurement, and it has turned into a tool. In device-independent cryptography, a measured violation is the guarantee: two parties can trust a key even from devices they did not build, because no local model, and so no pre-programmed device, could have faked the statistics.

<Quiz id="q5" />

## One half of a pair: the partial trace {#partial-trace}

Alice's qubit has no state vector, yet she can still predict her own statistics. The object that holds them is a [density matrix](/postulates-of-quantum-mechanics#density-matrix), and the operation that produces it from the pair is the partial trace.

> [!DEFINITION] Partial trace
> For a state $\rho$ of the pair, Alice's **reduced state** is
> $$
> \rho_A=\mathrm{Tr}_B\,\rho=\sum_j\big(I\otimes\bra j\big)\,\rho\,\big(I\otimes\ket j\big),
> $$
> for any orthonormal basis $\{\ket j\}$ of Bob's qubit. In practice, $\mathrm{Tr}_B(M\otimes N)=M\,\mathrm{Tr}\,N$: wherever Bob's slot holds $\ket b\bra{b'}$, replace it by the number $\langle b'|b\rangle$.

For the Bell pair, $\rho=\ket{\Phi^+}\bra{\Phi^+}$, and with Alice's factor written first,

$$
\begin{aligned}
\rho=\tfrac12\big(&\ket0\bra0\otimes\ket0\bra0\\
{}+{}&\ket0\bra1\otimes\ket0\bra1\\
{}+{}&\ket1\bra0\otimes\ket1\bra0\\
{}+{}&\ket1\bra1\otimes\ket1\bra1\big).
\end{aligned}
$$

Tracing out Bob turns the first and last of Bob's factors into $\langle0|0\rangle=\langle1|1\rangle=1$ and the middle ones into $\langle1|0\rangle=\langle0|1\rangle=0$, so

$$
\rho_A=\tfrac12\big(\ket0\bra0+\ket1\bra1\big)=\tfrac12 I .
$$

This is the maximally mixed state, which sits at the centre of the [Bloch ball](/the-bloch-sphere#mixed-states). In every basis Alice sees $+1$ and $-1$ with probability $\tfrac12$ each. Her half is pure noise, even though the pair as a whole is perfectly correlated.

**Purity as a test.** The purity $\mathrm{Tr}\,\rho^2$ is 1 for a pure state and smaller for a mixed one. For the Bell half it is $\mathrm{Tr}(\tfrac14 I)=\tfrac12$. For a product state the reduced state is pure: $\mathrm{Tr}_B(\ket\psi\bra\psi\otimes\ket\phi\bra\phi)=\ket\psi\bra\psi\,\langle\phi|\phi\rangle=\ket\psi\bra\psi$. In between, take $0.6\ket{00}+0.8\ket{11}$. The same steps give $\rho_A=0.36\ket0\bra0+0.64\ket1\bra1$, with purity $0.36^2+0.64^2=0.5392$. For $\alpha\ket{00}+\beta\ket{11}$ in general the reduced state is pure only when $\alpha$ or $\beta$ is 0, which is exactly when the state is a product.

> [!THEOREM] Purity of a reduced state
> For a two-qubit state $\sum_{jk}c_{jk}\ket{jk}$,
> $$
> \mathrm{Tr}\,\rho_A^2=1-2\,\big|c_{00}c_{11}-c_{01}c_{10}\big|^2 .
> $$
> So a pure two-qubit state is entangled exactly when its reduced state is mixed, exactly when $c_{00}c_{11}\ne c_{01}c_{10}$.

The determinant test from the tensor-products chapter now has a physical meaning. For $\ket{\Phi^+}$ the bracket is $\tfrac12$ and the purity is $1-2\cdot\tfrac14=\tfrac12$; for the example it is $0.48$, and $1-2(0.48)^2=0.5392$ again.

> [!DEEPER] Going deeper
> Put the amplitudes in a matrix $M$ with entries $c_{jk}$. Then $\rho_A=MM^\dagger$, a $2\times2$ matrix with trace 1 and determinant $|\det M|^2$. Any $2\times2$ matrix $X$ with eigenvalues $x_1, x_2$ has $\mathrm{Tr}\,X^2=x_1^2+x_2^2=(\mathrm{Tr}\,X)^2-2\det X$, which gives $1-2|c_{00}c_{11}-c_{01}c_{10}|^2$.

**No-signalling.** Suppose Bob measures his qubit in some basis $\{\ket k\}$ and tells nobody the result. Averaged over his outcomes, the pair is now

$$
\rho'=\sum_k\big(I\otimes\ket k\bra k\big)\,\rho\,\big(I\otimes\ket k\bra k\big).
$$

> [!THEOREM] No-signalling
> $\mathrm{Tr}_B\,\rho'=\rho_A$: whatever Bob measures, Alice's reduced state, and with it every probability she can measure, stays the same.

> [!PROOF]
> Take the partial trace of $\rho'$ in any basis $\{\ket j\}$. The term for $j$ and $k$ carries the scalars $\langle j|k\rangle\langle k|j\rangle=|\langle j|k\rangle|^2$, and summing over $j$ gives 1 by completeness. What remains is $\sum_k(I\otimes\bra k)\,\rho\,(I\otimes\ket k)$, the partial trace of $\rho$ taken in Bob's measurement basis, which is $\rho_A$ because the partial trace does not depend on the basis.

So Bob cannot send Alice a single bit by choosing what to measure. The correlations are real, yet they deliver no information until the two lists meet over a normal communication link, and that is how Bell's theorem lives alongside relativity.

**Monogamy.** One more property, stated here without proof, matters for cryptography. If Alice and Bob share exactly $\ket{\Phi^+}$, no third system can share entanglement with either qubit, because the pair is in a pure state so it is a product with the rest of the world. More generally, the more strongly Alice's qubit is entangled with Bob's, the more weakly it can be entangled with a third system. A key-distribution protocol uses this: if Alice and Bob measure $S$ close to $2\sqrt2$, any eavesdropper is nearly uncorrelated with their results, and at exactly $2\sqrt2$ not correlated at all.

<details><summary>Full program: reduced states, the purity formula and no-signalling</summary>

```python title="ptrace.py"
import numpy as np


def reduced_A(psi):                  # Tr_B |psi><psi| for a two-qubit state
    M = psi.reshape(2, 2)            # M[j, k] = amplitude of |jk>
    return M @ M.conj().T


def purity(rho):
    return np.trace(rho @ rho).real


STATES = {"Phi+": np.array([1, 0, 0, 1]) / np.sqrt(2),
          "0.6|00> + 0.8|11>": np.array([0.6, 0, 0, 0.8]),
          "|+>|0>": np.array([1, 0, 1, 0]) / np.sqrt(2)}
for name, psi in STATES.items():
    rho, c = reduced_A(psi), psi[0] * psi[3] - psi[1] * psi[2]
    print(f"{name:18} diag {rho[0, 0]:.2f} {rho[1, 1]:.2f}  purity {purity(rho):.4f}  1 - 2|c|^2 {1 - 2 * c * c:.4f}")

rng = np.random.default_rng(7)       # the formula on 1000 random complex states
ok = True
for _ in range(1000):
    v = rng.normal(size=4) + 1j * rng.normal(size=4)
    v /= np.linalg.norm(v)
    c = v[0] * v[3] - v[1] * v[2]
    ok = ok and np.isclose(purity(reduced_A(v)), 1 - 2 * abs(c) ** 2)
print("purity formula holds on 1000 random states:", ok)

r = np.radians(30)                   # Bob measures 0.6|00> + 0.8|11> at 30 degrees and tells no one
psi = STATES["0.6|00> + 0.8|11>"]
rho = np.outer(psi, psi)
after = sum(np.kron(np.eye(2), np.outer(k, k)) @ rho @ np.kron(np.eye(2), np.outer(k, k))
            for k in [np.array([np.cos(r), np.sin(r)]), np.array([-np.sin(r), np.cos(r)])])
alice = after.reshape(2, 2, 2, 2).trace(axis1=1, axis2=3)
print("Alice before:", np.round(reduced_A(psi), 4).tolist(), " after:", (np.round(alice, 4) + 0.0).tolist())
```

```text id="ptrace-out"
Phi+               diag 0.50 0.50  purity 0.5000  1 - 2|c|^2 0.5000
0.6|00> + 0.8|11>  diag 0.36 0.64  purity 0.5392  1 - 2|c|^2 0.5392
|+>|0>             diag 0.50 0.50  purity 1.0000  1 - 2|c|^2 1.0000
purity formula holds on 1000 random states: True
Alice before: [[0.36, 0.0], [0.0, 0.64]]  after: [[0.36, 0.0], [0.0, 0.64]]
```

</details>

<Quiz id="q6" />

## Superdense coding {#superdense}

[Holevo's bound](/tensor-products-and-many-qubits#memory) says that one qubit sent on its own carries at most one classical bit. A Bell pair shared in advance doubles that. Alice holds the top qubit of $\ket{\Phi^+}$ and Bob the bottom one. To send two bits, Alice applies $I$, $X$, $Z$ or $XZ$ to her half for 00, 01, 10 or 11. Writing a subscript $A$ for an operator that acts on Alice's qubit alone,

$$
\begin{aligned}
I_A\ket{\Phi^+}&=\ket{\Phi^+},\\
X_A\ket{\Phi^+}&=\tfrac{1}{\sqrt2}\big(\ket{10}+\ket{01}\big)=\ket{\Psi^+},\\
Z_A\ket{\Phi^+}&=\tfrac{1}{\sqrt2}\big(\ket{00}-\ket{11}\big)=\ket{\Phi^-},\\
(XZ)_A\ket{\Phi^+}&=\tfrac{1}{\sqrt2}\big(\ket{10}-\ket{01}\big)=-\ket{\Psi^-}.
\end{aligned}
$$

The minus sign on the last line is a global phase and changes no measurement. The four states are the orthonormal Bell basis, so they can be told apart perfectly. Alice posts her one qubit to Bob, who runs the reversed Bell circuit (the CNOT, then the Hadamard on the first qubit) and measures: $\ket{\Phi^+}$ gives 00, $\ket{\Psi^+}$ gives 01, $\ket{\Phi^-}$ gives 10 and $\ket{\Psi^-}$ gives 11. One qubit travelled, one Bell pair was used up, and two bits arrived.

Nothing here beats no-signalling. Bob's half of the pair, waiting in his laboratory, is $\tfrac12 I$ whatever Alice does to hers, and he learns the bits only when her qubit arrives.

<details><summary>Full program: the four encodings and Bob's decoding</summary>

```python title="superdense.py"
import numpy as np

I, X, Z = np.eye(2), np.array([[0, 1], [1, 0]]), np.diag([1, -1])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
CNOT = np.array([[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 0, 1], [0, 0, 1, 0]])
PHI = np.array([1, 0, 0, 1]) / np.sqrt(2)     # Alice holds the first qubit, Bob the second
DECODE = np.kron(H, I) @ CNOT                 # Bob: CNOT, then H on the first qubit

for bits, op in [("00", I), ("01", X), ("10", Z), ("11", X @ Z)]:
    sent = np.kron(op, I) @ PHI + 0.0         # Alice acts on her half only (+ 0.0 clears -0.0)
    probs = np.abs(DECODE @ sent) ** 2
    got = format(int(np.argmax(probs)), "02b")
    amps = " ".join(f"{a:+.4f}" for a in sent)
    print(f"Alice encodes {bits}: {amps}  ->  Bob reads {got} with probability {probs.max():.2f}")

bob = np.outer(PHI, PHI).reshape(2, 2, 2, 2).trace(axis1=0, axis2=2)
print("Bob's half on its own:", np.round(bob, 2).tolist())
```

```text id="superdense-out"
Alice encodes 00: +0.7071 +0.0000 +0.0000 +0.7071  ->  Bob reads 00 with probability 1.00
Alice encodes 01: +0.0000 +0.7071 +0.7071 +0.0000  ->  Bob reads 01 with probability 1.00
Alice encodes 10: +0.7071 +0.0000 +0.0000 -0.7071  ->  Bob reads 10 with probability 1.00
Alice encodes 11: +0.0000 -0.7071 +0.7071 +0.0000  ->  Bob reads 11 with probability 1.00
Bob's half on its own: [[0.5, 0.0], [0.0, 0.5]]
```

</details>

## Teleportation {#teleportation}

Now the reverse trade. Alice holds a qubit in an unknown state $\ket\psi=\alpha\ket0+\beta\ket1$ and wants Bob to have it. She cannot measure $\alpha$ and $\beta$ and phone them over: one measurement yields one random bit and destroys the rest, and the [no-cloning theorem](/postulates-of-quantum-mechanics#no-cloning) forbids making copies to measure. With one shared Bell pair and two classical bits, she can move the state anyway.

Number the qubits in the order (unknown, Alice's half, Bob's half). The start is

$$
\begin{aligned}
\ket{\Psi_0}=\tfrac{1}{\sqrt2}\big(&\alpha\ket{000}+\alpha\ket{011}\\
{}+{}&\beta\ket{100}+\beta\ket{111}\big).
\end{aligned}
$$

Alice applies a CNOT from qubit 1 onto qubit 2, which flips the middle bit wherever the first bit is 1:

$$
\begin{aligned}
\ket{\Psi_1}=\tfrac{1}{\sqrt2}\big(&\alpha\ket{000}+\alpha\ket{011}\\
{}+{}&\beta\ket{110}+\beta\ket{101}\big).
\end{aligned}
$$

Then she applies the Hadamard to qubit 1. Expanding $\ket0\to\tfrac{1}{\sqrt2}(\ket0+\ket1)$ and $\ket1\to\tfrac{1}{\sqrt2}(\ket0-\ket1)$ and grouping by Alice's two qubits gives

$$
\begin{aligned}
\ket{\Psi_2}=\tfrac12\big[\,&\ket{00}(\alpha\ket0+\beta\ket1)\\
{}+{}&\ket{01}(\alpha\ket1+\beta\ket0)\\
{}+{}&\ket{10}(\alpha\ket0-\beta\ket1)\\
{}+{}&\ket{11}(\alpha\ket1-\beta\ket0)\,\big].
\end{aligned}
$$

Alice measures her two qubits and gets $m_1m_2$. Each outcome has probability $\tfrac14$, and Bob's qubit is left in the matching bracket:

| Alice sees | Bob holds | Bob applies |
|---|---|---|
| 00 | $\ket\psi$ | nothing |
| 01 | $X\ket\psi$ | $X$ |
| 10 | $Z\ket\psi$ | $Z$ |
| 11 | $XZ\ket\psi$ | $X$, then $Z$ |

She sends the two bits by any ordinary means, and Bob applies $X$ if $m_2=1$ and then $Z$ if $m_1=1$. Each bracket is $\ket\psi$ with its labels swapped, its sign flipped, or both, which is why Pauli corrections always suffice. The order matters only up to a global phase: $ZX(XZ\ket\psi)=\ket\psi$, while the other order gives $XZ(XZ\ket\psi)=-\ket\psi$, the same physical state.

![A circuit with three wires. The top wire carries the unknown state psi; the middle and bottom wires together carry the Bell pair Phi plus. A CNOT runs from the top wire to the middle wire, then an H box sits on the top wire. The top and middle wires end in measurement meters whose classical double wires, labelled m1 and m2, run down to boxes on the bottom wire: m2 controls an X box and m1 controls a Z box after it. The bottom wire leaves on the right as psi.](figures/teleport-circuit.svg)

*Figure 4. Teleportation. Double lines carry classical bits.*

Three facts keep the protocol honest. Alice's outcomes are uniformly random whatever $\alpha$ and $\beta$ are, so she learns nothing about $\ket\psi$, as no-cloning requires. Her own qubit ends in $\ket{m_1}$, so the state has been moved, and no copy remains with her. And until the two bits arrive, Bob's qubit is an equal mixture of the four brackets, which is $\tfrac12 I$: he has noise, and nothing has gone faster than light. Teleportation is the basic move of quantum networks, and fault-tolerant machines use it to shift logical qubits around. Like superdense coding, it consumes one Bell pair each time.

The program teleports $\ket\psi=0.6\ket0+0.8i\ket1$, checks every branch and averages Bob's qubit over Alice's outcomes.

```python title="teleport.py"
import numpy as np

I, X, Z = np.eye(2), np.array([[0, 1], [1, 0]]), np.diag([1, -1])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
CNOT = np.array([[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 0, 1], [0, 0, 1, 0]])

psi = np.array([0.6, 0.8j])                   # the unknown state; Alice never looks at it
phi = np.array([1, 0, 0, 1]) / np.sqrt(2)     # Alice's half, Bob's half
state = np.kron(psi, phi)                     # qubit order: unknown, Alice, Bob
state = np.kron(CNOT, I) @ state              # CNOT from qubit 1 onto qubit 2
state = np.kron(H, np.eye(4)) @ state         # H on qubit 1

bob_avg = np.zeros((2, 2), complex)
for m in range(4):                            # Alice's outcome m1 m2
    m1, m2 = m >> 1, m & 1
    branch = state[2 * m: 2 * m + 2]          # Bob's amplitudes in that branch
    p = np.vdot(branch, branch).real
    bob = branch / np.sqrt(p)
    bob_avg += p * np.outer(bob, bob.conj())
    fixed = np.linalg.matrix_power(Z, m1) @ np.linalg.matrix_power(X, m2) @ bob
    print(f"Alice sees {m1}{m2}: probability {p:.2f}, corrected qubit equals psi: {np.allclose(fixed, psi)}")
print("Bob's qubit before the bits arrive is I/2:", np.allclose(bob_avg, I / 2))
```

```text id="teleport-out"
Alice sees 00: probability 0.25, corrected qubit equals psi: True
Alice sees 01: probability 0.25, corrected qubit equals psi: True
Alice sees 10: probability 0.25, corrected qubit equals psi: True
Alice sees 11: probability 0.25, corrected qubit equals psi: True
Bob's qubit before the bits arrive is I/2: True
```

<Quiz id="q7" />

## Quantum key distribution is not post-quantum cryptography {#qkd}

Two different things share the word quantum here. **Quantum key distribution** (QKD) uses quantum physics to give two parties a shared secret key. **Post-quantum cryptography** (PQC) is ordinary software built on mathematical problems that nobody knows how to solve efficiently, even with a quantum computer; later chapters of this series cover its standards.

**BB84.** Charles Bennett and Gilles Brassard proposed the first QKD protocol in 1984. It needs no entanglement, only the fact that a qubit prepared in one basis answers randomly when measured in the other.

1. Alice chooses a bit at random and, independently, one of the two bases $Z$ and $X$, then sends $\ket0$ or $\ket1$ in the $Z$ basis, $\ket+$ or $\ket-$ in the $X$ basis.
2. Bob picks a random basis of his own and measures.
3. Over a public channel they announce their bases (never the bits) and keep only the rounds where the bases match. This **sifting** keeps about half the rounds.
4. They compare a random sample of the kept bits in public. If the sample agrees, the remaining kept bits are the key; errors reveal an eavesdropper.

Without an eavesdropper, Bob's bit equals Alice's in every kept round. Here are eight rounds:

| Round | Alice's bit | Alice's basis | Sent | Bob's basis | Bob's result | Key bit |
|---|---|---|---|---|---|---|
| 1 | 1 | $X$ | $\ket-$ | $X$ | 1 | 1 |
| 2 | 0 | $Z$ | $\ket0$ | $X$ | random | discarded |
| 3 | 0 | $X$ | $\ket+$ | $Z$ | random | discarded |
| 4 | 0 | $X$ | $\ket+$ | $X$ | 0 | 0 |
| 5 | 1 | $Z$ | $\ket1$ | $Z$ | 1 | 1 |
| 6 | 1 | $Z$ | $\ket1$ | $X$ | random | discarded |
| 7 | 0 | $X$ | $\ket+$ | $X$ | 0 | 0 |
| 8 | 0 | $Z$ | $\ket0$ | $Z$ | 0 | 0 |

Five rounds survive, and the key is 1, 0, 1, 0, 0. In the discarded rounds Bob's result is a fair coin, unrelated to Alice's bit.

**Intercept and resend.** Suppose Eve measures every qubit in a random basis and sends on what she saw. With probability $\tfrac12$ she picks Alice's basis and the qubit passes undisturbed. Otherwise she sends a state of the wrong basis. For example, Alice sends $\ket0$, Eve measures in the $X$ basis and forwards $\ket+$ or $\ket-$, and Bob, measuring in $Z$, gets a random bit that is wrong half the time. Every kept bit is therefore wrong with probability

$$
\tfrac12\cdot0+\tfrac12\cdot\tfrac12=\tfrac14 .
$$

A sample of $n$ kept bits shows no error with probability $(3/4)^n$, so Eve is caught with probability $1-(3/4)^n$. For $n=100$ that is $1-3\times10^{-13}$. Subtler attacks produce fewer errors, but a theorem we do not prove here says that any information Eve gains causes some errors. If errors show up, the two parties throw the key away, or they apply **privacy amplification**, classical processing that compresses the key (for example by hashing it to a shorter string) until Eve's partial knowledge of it is negligible.

```python title="bb84.py"
import numpy as np

rng = np.random.default_rng(84)               # seeded, so every run is the same
KETS = {"Z": np.eye(2), "X": np.array([[1, 1], [1, -1]]) / np.sqrt(2)}   # columns: bit 0, bit 1


def measure(state, basis):                    # Born rule in a basis; the state collapses
    bit = int(rng.random() >= abs(KETS[basis][:, 0] @ state) ** 2)
    return bit, KETS[basis][:, bit]


def bb84(n, eve):
    kept = errors = 0
    for _ in range(n):
        bit, a_basis, b_basis = rng.integers(2), rng.choice(["Z", "X"]), rng.choice(["Z", "X"])
        qubit = KETS[a_basis][:, bit]
        if eve:                               # intercept, measure in a random basis, resend
            _, qubit = measure(qubit, rng.choice(["Z", "X"]))
        result, _ = measure(qubit, b_basis)
        if a_basis == b_basis:                # sifting keeps matching bases only
            kept, errors = kept + 1, errors + (result != bit)
    print(f"{'with Eve' if eve else 'no Eve':8}: kept {kept} of {n}, error rate {errors / kept:.3f}")


bb84(4000, eve=False)
bb84(4000, eve=True)
print(f"chance that 100 sampled bits all agree while Eve listens: {0.75 ** 100:.1e}")
```

```text id="bb84-out"
no Eve  : kept 2005 of 4000, error rate 0.000
with Eve: kept 2043 of 4000, error rate 0.245
chance that 100 sampled bits all agree while Eve listens: 3.2e-13
```

**E91.** Artur Ekert proposed a protocol built on Bell pairs in 1991. Each pair is split, one qubit travelling to Alice and its partner to Bob, and each of them measures in a basis picked at random. Rounds with matching bases give key bits, and the other combinations feed a CHSH test. A value of $S$ near $2\sqrt2$ shows, through monogamy, that any third party is only weakly correlated with the results.

**Why QKD does not replace PQC.** QKD is genuine technology: commercial systems exist, and several countries run metropolitan QKD networks. Its limits are practical and fundamental.

- It needs a dedicated quantum channel, a fibre or a line of sight with single-photon sources and detectors, and it cannot be routed over the internet. In fibre it reaches a few hundred kilometres unless trusted relay nodes or future quantum repeaters extend it.
- It only distributes keys. It does not sign anything, authenticate a software update or prove which server you are talking to; those are jobs for [digital signatures](/digital-signatures-and-rsa-signatures) and [public-key infrastructure](/certificates-and-pki).
- The public channel must be authenticated, or Eve simply sits in the middle and runs the protocol separately with each side, the [man-in-the-middle attack](/man-in-the-middle-kems-and-forward-secrecy). Authentication uses a classical signature or a [MAC](/macs-and-hmac), so post-quantum signatures are needed anyway.
- Its security is physical. The proofs assume ideal single-photon sources and detectors, and real hardware has side channels; detector blinding, in which bright light takes over the receiver's detectors, has been demonstrated against commercial systems. As of December 2026 the national security agencies of the UK, the USA, France and Germany do not endorse QKD for government use and recommend PQC.

Post-quantum cryptography works differently. It is a software change built on fresh mathematical problems, lattices among them, runs on the computers and networks that exist, and covers key exchange, encryption and signatures. QKD may complement it on a few special high-value links.

<Quiz id="q8" />

## When the third party is the environment {#environment}

Monogamy has a darker side. A qubit in a real machine touches stray photons, vibrations and neighbouring atoms, and each touch can entangle it a little with its surroundings. By monogamy, whatever entanglement the qubit shares with the environment is entanglement it cannot share with the rest of the computer, and tracing out the environment turns its pure state into a mixed one. That process is decoherence, and the next chapter, on [decoherence and noise](/decoherence-and-noise), measures how fast it happens.
