---
title: "Grover's Search"
slug: "grovers-search"
date: "2026-12-24"
updated: "2026-12-24"
description: "How Grover's algorithm finds one marked input among N with about the square root of N queries: two reflections that make a rotation, inversion about the mean, why running too long hurts, many solutions, amplitude amplification, the matching lower bound, and what it all means for keys and hashes."
tags: [quantum-computing, grover, amplitude-amplification, quantum-search, oracle, bbbv, key-search, hash-functions]
series: "quantum-computing"
series_order: 23
teaches: [qc-unstructured-search, qc-grover-oracle-reflection, qc-grover-algorithm, qc-grover-geometry, qc-grover-iteration-count, qc-inversion-about-mean, qc-grover-overshoot, qc-diffusion-circuit, qc-grover-multiple-solutions, qc-bbht-unknown-m, qc-amplitude-amplification, qc-bbbv-lower-bound, qc-grover-key-search, qc-grover-parallelism, qc-quantum-hash-attacks]
mentions: [qc-phase-oracle, qc-phase-kickback, qc-uniform-superposition, qc-hadamard, qc-global-phase, qc-toffoli, qc-quantum-counting, qc-phase-estimation, qc-deutsch-jozsa, qc-simon, qc-logical-qubits, birthday-bound, exhaustive-key-search, qrom, lattice-sieving]
prerequisites: [deutsch-jozsa-and-simon, the-quantum-circuit-model, superposition-and-interference, tensor-products-and-many-qubits, what-makes-a-problem-hard]
merged_from: []
---

Suppose a function on $n$-bit strings answers yes for exactly one input and no for all the others, and the only way to learn about it is to call it. A classical computer can do nothing better than try inputs one at a time. In 1996 Lov Grover found a quantum algorithm that finds the special input with about $\sqrt N$ calls, where $N = 2^n$ is the number of inputs. The toy program near the end of this chapter recovers a 16-bit key from its SHA-256 digest with 201 calls, where a classical search needs about 32,768 on average.

The gain is only quadratic, much smaller than the exponential gains of Simon's algorithm or Shor's, but it applies to every search problem because it asks nothing of the function except that a circuit can compute it. That generality is the reason Grover's algorithm decides how long the keys of symmetric ciphers and the outputs of hash functions must be once quantum computers exist.

**Prerequisites:** [the circuit model](/the-quantum-circuit-model) for multi-qubit quantum gates and uncomputation, [phase kickback](/superposition-and-interference#kickback) for phase oracles, [Hadamard layers on many qubits](/tensor-products-and-many-qubits#n-qubits), and the promise problems of [Deutsch, Jozsa and Simon](/deutsch-jozsa-and-simon).

## The search problem {#problem}

Let $N = 2^n$ and let $f:\{0,1\}^n \to \{0,1\}$ be a function with $f(w) = 1$ for a single string $w$, the **winner** (or marked item), and $f(x) = 0$ for every other $x$. A **query** is one evaluation of $f$, and the cost of a search is the number of queries it makes.

A classical query tests one candidate. If the answer is no, it tells you that this candidate is wrong and nothing at all about where $w$ is. The best plan is therefore to test candidates in some order until one says yes. When $w$ is equally likely to be anywhere, this takes about $N/2$ queries on average. In the worst case it takes $N - 1$, because after $N - 1$ refusals the untested item must be the winner. With $N = 4$ the winner is found on the first, second or third query, or is the item left after three refusals, so the average is

$$
\frac{1 + 2 + 3 + 3}{4} = \frac{9}{4}.
$$

Randomness does not help. Against a winner placed uniformly at random, each query rules out at most one candidate, so after $q$ queries a randomised strategy succeeds with probability at most $(q+1)/N$. Any classical method, deterministic or randomised, needs $\Theta(N)$ queries on average.

A quantum computer may query $f$ on a superposition of inputs. As in the chapter on [phase kickback](/superposition-and-interference#kickback), the standard oracle $\ket{x}\ket{y} \mapsto \ket{x}\ket{y \oplus f(x)}$ with its target qubit in $\ket{-}$ acts on the input register as the **phase oracle**

$$
O_f\ket{x} = (-1)^{f(x)}\ket{x}.
$$

It leaves every loser alone and multiplies the winner by $-1$. The same operator can be written with a projector:

$$
O_f = I - 2\ket{w}\!\bra{w}.
$$

To check, apply it to a basis state. For the winner, $O_f\ket{w} = \ket{w} - 2\ket{w}\braket{w|w} = -\ket{w}$. For any other $x$, $\braket{w|x} = 0$, so $O_f\ket{x} = \ket{x}$. Both forms agree on every basis state, so they are the same operator.

The projector form shows what $O_f$ does geometrically. Any state splits into a component along $\ket{w}$ and a part orthogonal to it. $O_f$ reverses the first and keeps the second, so it is a **reflection**: a mirror whose surface is everything orthogonal to $\ket{w}$. Applying it twice gives back the original state, $O_f^2 = I$.

> [!WARNING]
> Grover's algorithm is often called a search of an unsorted database, and the picture misleads. To search $N$ stored records, a quantum computer would first have to load them into a memory it can read in superposition, and loading $N$ records takes at least $N$ steps, which is more than the $\sqrt N$ queries the search saves. Grover's algorithm pays off when $f$ is computed by a small circuit with no table behind it. "Does this key decrypt the intercepted ciphertext to the known plaintext?" is such a function.

The Deutsch-Jozsa and Simon problems come with a promise that $f$ has a special structure (constant or balanced, or a hidden period), and their algorithms use that promise to win exponentially. Grover's problem carries no promise at all. The price of that generality is a smaller gain, about $\sqrt N$ queries in place of about $N$, and the reward is that it applies to every search problem. Recovering the key of a symmetric cipher and inverting a hash function are both search problems, which is why this chapter ends with them.

<Quiz id="q1" />

## Grover's algorithm in three steps {#algorithm}

The algorithm uses one $n$-qubit register, plus the oracle's target qubit, which stays in $\ket{-}$ throughout, and three steps.

1. **Spread out.** Start in $\ket{0^n}$ and apply H to every qubit. This gives the uniform superposition
   $$
   \ket{s} = H^{\otimes n}\ket{0^n} = \frac{1}{\sqrt N}\sum_{x} \ket{x}.
   $$
   Every candidate has amplitude $1/\sqrt N$, so measuring now would find the winner with probability $1/N$.
2. **Amplify.** Apply the **Grover iterate** $G = D\,O_f$ a total of $k$ times. Each application calls the oracle once and then the **diffusion operator**
   $$
   D = 2\ket{s}\!\bra{s} - I .
   $$
3. **Measure** all $n$ qubits.

The right number of repetitions, derived in the next section, is

$$
k \approx \frac{\pi}{4}\sqrt N .
$$

For $N = 2^{16} = 65{,}536$ that is about 201 iterations.

![A quantum circuit. A bundle of n wires starts in the state zero to the n on the left, passes a box labelled H tensor n, then enters a dashed box labelled "repeat k times" that contains two boxes in sequence, O sub f and then D. The bundle ends in a measurement meter on the right whose result is the n-bit string x.](figures/grover-circuit.svg)

*Figure 1. Grover's algorithm: a Hadamard layer, k rounds of oracle then diffusion, and one measurement.*

The diffusion operator is also a reflection. Write it as

$$
D = -\left(I - 2\ket{s}\!\bra{s}\right).
$$

The operator in the brackets reverses the component along $\ket{s}$ and keeps everything orthogonal to it, exactly as $O_f$ does for $\ket{w}$. The extra minus sign multiplies the whole state by $-1$, a global phase that no measurement can detect. So $D$ acts as a reflection through the line of $\ket{s}$: it keeps the component along $\ket{s}$ and reverses the rest.

Grover's algorithm is therefore a product of two reflections, repeated. Everything about it, from the number of steps to the danger of running too long, follows from that one fact.

The order of the two reflections matters. $D$ leaves $\ket{s}$ unchanged, so if the first round applied $D$ before the oracle, that first $D$ would do nothing and one round would be wasted. The iterate always starts with the oracle.

## The two-dimensional picture {#plane}

The state lives in a space of $N$ dimensions, which is hard to picture. Grover's algorithm never leaves a flat plane inside it, and in that plane the whole algorithm is a rotation.

Separate the winner from the other items. Write

$$
\ket{s'} = \frac{1}{\sqrt{N-1}}\sum_{x \ne w} \ket{x}
$$

for the equal superposition of the $N - 1$ losers, scaled to length 1. Then

$$
\ket{s} = \frac{1}{\sqrt N}\ket{w} + \sqrt{\frac{N-1}{N}}\,\ket{s'} .
$$

The vectors $\ket{w}$ and $\ket{s'}$ are orthonormal, because they share no basis state and each has length 1, and the squared coefficients add up to $1/N + (N-1)/N = 1$. Define the angle $\theta$ by

$$
\sin\theta = \frac{1}{\sqrt N}, \qquad \cos\theta = \sqrt{\frac{N-1}{N}} ,
$$

so that $\ket{s} = \sin\theta\,\ket{w} + \cos\theta\,\ket{s'}$. Draw $\ket{s'}$ along the horizontal axis and $\ket{w}$ along the vertical one. The start state is a unit vector at angle $\theta$ above the horizontal. For large $N$ the angle is small, $\theta \approx 1/\sqrt N$ radians, so the algorithm starts almost on the loser axis. For $N = 4$, $\sin\theta = 1/2$ and $\theta = 30°$.

**Why the state stays in the plane.** The start state $\ket{s}$ lies in the plane spanned by $\ket{w}$ and $\ket{s'}$. The oracle maps the plane to itself: it fixes $\ket{s'}$ and negates $\ket{w}$. The diffusion operator does too, because $D\ket{v} = 2\braket{s|v}\ket{s} - \ket{v}$ is a combination of $\ket{s}$ and $\ket{v}$, both in the plane. Every state the algorithm reaches is therefore of the form

$$
\ket{\psi} = \cos\varphi\,\ket{s'} + \sin\varphi\,\ket{w},
$$

a unit vector at angle $\varphi$ above the loser axis, and the algorithm is fully described by what happens to $\varphi$.

- **The oracle** negates the $\ket{w}$ component, which sends $\varphi$ to $-\varphi$. It is the mirror along the horizontal axis.
- **The diffusion operator** keeps the component along $\ket{s}$ and reverses the perpendicular one. It is the mirror along the line at angle $\theta$, and it sends $\varphi$ to $2\theta - \varphi$.
- **Both together** send $\varphi$ to $-\varphi$ and then to $2\theta - (-\varphi) = \varphi + 2\theta$.

One Grover iteration rotates the state by $2\theta$ towards the winner. Two mirrors at angle $\theta$ to each other always make a rotation by twice that angle.

> [!PROOF]
> A line through the origin at angle $\theta$ and a unit vector at angle $\varphi$: the vector sits $\varphi - \theta$ beyond the line, so its mirror image sits $\varphi - \theta$ on the other side, at angle $\theta - (\varphi - \theta) = 2\theta - \varphi$. The diffusion operator is this mirror because it fixes $\ket{s}$, the direction of the line, and negates every vector perpendicular to it: if $\braket{s|\chi} = 0$, then $D\ket{\chi} = 2\ket{s}\braket{s|\chi} - \ket{\chi} = -\ket{\chi}$. A common slip is to write the image as $\varphi + 2\theta$. A single reflection reverses orientation, so it can never be a rotation; the rotation appears only when the two reflections are composed.

![A plane with the loser state s-prime on the horizontal axis and the winner w on the vertical axis, and part of the unit circle. The start state s is drawn at a small angle theta above the horizontal, with a dashed mirror line through it. The oracle reflects s to O_f s at angle minus theta below the axis. Diffusion reflects that through the dashed line to G s at angle three theta. Arcs mark theta, minus theta and three theta; a note says each further iteration adds two theta.](figures/grover-plane.svg)

*Figure 2. One Grover iteration in the plane of the winner and the losers. The angle is drawn larger than it is for any real search.*

**How many iterations.** The start is at angle $\theta$, and each iteration adds $2\theta$, so after $k$ iterations the angle is $(2k+1)\theta$. Measuring then finds the winner with probability

$$
P_k = \sin^2\big((2k+1)\theta\big).
$$

The best moment to stop is when the state points almost straight at $\ket{w}$, that is when $(2k+1)\theta \approx \pi/2$:

$$
k \approx \frac{\pi}{4\theta} - \frac{1}{2} \approx \frac{\pi}{4}\sqrt N .
$$

Since $k$ must be a whole number, take the integer nearest to $\pi/(4\theta) - 1/2$. Rounding moves $k$ by at most one half, which moves the final angle by at most $\theta$, so the final angle lies within $\theta$ of $\pi/2$ and the success probability is at least

$$
\sin^2\!\left(\frac{\pi}{2} - \theta\right) = \cos^2\theta = 1 - \frac{1}{N}.
$$

**The smallest real example.** Take $N = 4$ and winner $w = 10$. Here $\theta = 30°$, and one iteration takes the angle to $3\theta = 90°$, so $P_1 = \sin^2 90° = 1$. One query finds the winner with certainty, where the classical average was $9/4$ queries. The program below follows the four amplitudes, ordered $\ket{00}, \ket{01}, \ket{10}, \ket{11}$.

```python title="grover4.py"
# Grover's search on two qubits (N = 4), a small state-vector model for learning.
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
N, w = 4, 0b10                         # four items; the winner is |10>
s = np.kron(H, H) @ np.eye(N)[0]       # |s> = H(x)H |00>
oracle = np.eye(N) - 2 * np.outer(np.eye(N)[w], np.eye(N)[w])
diffusion = 2 * np.outer(s, s) - np.eye(N)


def show(label, psi):
    print(f"{label:13}", " ".join(f"{a:+.3f}" for a in np.round(psi, 3) + 0.0))


psi = s
show("start", psi)
psi = oracle @ psi
show("after oracle", psi)
psi = diffusion @ psi
show("after D", psi)
print("P(winner) =", round(psi[w] ** 2, 6))
assert np.allclose(psi, np.eye(N)[w])  # the state is exactly |10>
```

```text id="grover4-out"
start         +0.500 +0.500 +0.500 +0.500
after oracle  +0.500 +0.500 -0.500 +0.500
after D       +0.000 +0.000 +1.000 +0.000
P(winner) = 1.0
```

The oracle turns one of the four equal amplitudes negative, and one diffusion step moves all the amplitude onto $\ket{10}$. The next section explains what $D$ did to the numbers.

<Quiz id="q2" />

## Inversion about the mean {#mean}

The plane explains why the algorithm works. The individual amplitudes show how, and give a second description of $D$ that is easy to compute by hand.

Write a state as $\ket{\psi} = \sum_x a_x\ket{x}$ with real amplitudes, and let $\mu = \frac{1}{N}\sum_x a_x$ be their mean. The overlap with the uniform superposition is

$$
\braket{s|\psi} = \sum_x \frac{1}{\sqrt N}\,a_x = \sqrt N\,\mu .
$$

Substituting into the definition of $D$,

$$
\begin{aligned}
D\ket{\psi} &= 2\ket{s}\braket{s|\psi} - \ket{\psi}\\
&= 2\sqrt N\,\mu \cdot \frac{1}{\sqrt N}\sum_x \ket{x} - \sum_x a_x\ket{x}\\
&= \sum_x (2\mu - a_x)\ket{x}.
\end{aligned}
$$

The diffusion operator replaces every amplitude $a$ by $2\mu - a$. If an amplitude was $d$ above the mean, afterwards it is $d$ under it, and one that was $d$ under ends $d$ over. This is **inversion about the mean**.

Now watch one iteration. Once the oracle has acted, the losers are positive and the winner alone is negative. The mean is a little below the losers' common value, because one term of the sum is negative. The losers sit just above the mean, so they land just below it and shrink a little. The winner sits far below the mean, so it lands far above it. In the example with $N = 4$ the oracle gave $(\tfrac12, \tfrac12, -\tfrac12, \tfrac12)$. The mean is

$$
\mu = \tfrac14\left(\tfrac12 + \tfrac12 - \tfrac12 + \tfrac12\right) = \tfrac14 ,
$$

so each $\tfrac12$ becomes $2 \cdot \tfrac14 - \tfrac12 = 0$ and the $-\tfrac12$ becomes $2 \cdot \tfrac14 + \tfrac12 = 1$. That is the state $\ket{10}$ the program printed.

With more items, one round is not enough, and each repeat grows the winner and shrinks the losers further. Take $N = 8$ with winner $w = 5$, so $\sin\theta = 1/\sqrt 8$ and $\theta = 20.70°$. By the plane picture, after $k$ iterations the winner has amplitude $\sin((2k+1)\theta)$ and each of the seven losers has $\cos((2k+1)\theta)/\sqrt 7$. The program runs the iterate as a matrix and checks both formulas at every step.

```python title="grover8.py"
# Grover's search on three qubits (N = 8, winner |101>), compared with the rotation formula.
import numpy as np

N, w = 8, 5
s = np.full(N, 1 / np.sqrt(N))                 # H(x)H(x)H |000>
oracle = np.diag([-1.0 if x == w else 1.0 for x in range(N)])
G = (2 * np.outer(s, s) - np.eye(N)) @ oracle  # oracle first, then D
theta = np.arcsin(1 / np.sqrt(N))
print(f"theta = {np.degrees(theta):.2f} degrees")
print(" k  angle    P(win)  winner   loser")
psi = s
for k in range(5):
    angle = (2 * k + 1) * theta
    print(f"{k:2} {np.degrees(angle):6.1f}  {psi[w] ** 2:6.3f}  "
          f"{psi[w]:+.3f}  {psi[0]:+.3f}")
    assert np.isclose(psi[w], np.sin(angle))
    assert np.isclose(psi[0], np.cos(angle) / np.sqrt(N - 1))
    psi = G @ psi
best = round(np.pi / (4 * theta) - 0.5)
print("best k =", best)
```

```text id="grover8-out"
theta = 20.70 degrees
 k  angle    P(win)  winner   loser
 0   20.7   0.125  +0.354  +0.354
 1   62.1   0.781  +0.884  +0.177
 2  103.5   0.945  +0.972  -0.088
 3  144.9   0.330  +0.575  -0.309
 4  186.3   0.012  -0.110  -0.376
best k = 2
```

The best number of iterations is the integer nearest to $\pi/(4\theta) - 1/2 = 2.17 - 0.5 = 1.67$, which is 2, and it gives success probability 0.945. After two iterations the loser amplitudes have even turned slightly negative. Figure 3 draws the first four rows.

![Four bar charts side by side, for k equals 0, 1, 2 and 3 Grover iterations with N equal to 8, on a shared vertical scale from minus 0.5 to 1. Each chart has eight bars; the winner, item 5, is drawn in amber and labelled with its amplitude: 0.354, 0.884, 0.972 and 0.575. The seven loser bars shrink from 0.354 to small positive values, then become negative.](figures/mean-bars.svg)

*Figure 3. Amplitudes for N = 8 after k iterations. The winner grows for two rounds and then falls back.*

## Running too long {#overcooking}

The last rows of the table show something no classical search does. After the best $k$, the success probability falls: 0.330 at $k = 3$ and 0.012 at $k = 4$. At $k = 4$ the winner's amplitude is negative, because the angle $186.3°$ has passed $180°$: the state has rotated past $\ket{w}$ and on past $-\ket{s'}$.

Since $P_k = \sin^2((2k+1)\theta)$, the success probability is periodic in $k$. Past the optimum the state rotates beyond the winner and the probability drops, and it is almost zero when $(2k+1)\theta$ reaches $\pi$, near $k \approx \pi/(2\theta)$. This is often called overcooking the search. A program like the last one runs $N = 64$ for 25 values of $k$ and prints a probability for each.

<details><summary>Full program: success probability for N = 64</summary>

```python title="overcook64.py"
# Success probability against the number of Grover iterations for N = 64 (six qubits).
import numpy as np

N, w = 64, 37
s = np.full(N, 1 / np.sqrt(N))
oracle = np.diag([-1.0 if x == w else 1.0 for x in range(N)])
G = (2 * np.outer(s, s) - np.eye(N)) @ oracle
theta = np.arcsin(1 / np.sqrt(N))
print(f"theta = {np.degrees(theta):.2f} degrees")
psi, P = s, []
for k in range(25):
    P.append(psi[w] ** 2)
    assert np.isclose(P[-1], np.sin((2 * k + 1) * theta) ** 2)
    psi = G @ psi
for k0 in range(0, 25, 5):
    print(" ".join(f"{k:2}:{P[k]:.3f}" for k in range(k0, k0 + 5)))
peak = int(np.argmax(P[:12]))
print(f"peak at k = {peak}, P = {P[peak]:.3f}; "
      f"lowest at k = {int(np.argmin(P[:20]))}")
```

</details>

```text id="overcook64-out"
theta = 7.18 degrees
 0:0.016  1:0.135  2:0.344  3:0.591  4:0.816
 5:0.964  6:0.997  7:0.907  8:0.718  9:0.475
10:0.238 11:0.066 12:0.000 13:0.058 14:0.224
15:0.458 16:0.703 17:0.897 18:0.994 19:0.970
20:0.829 21:0.608 22:0.360 23:0.147 24:0.020
peak at k = 6, P = 0.997; lowest at k = 12
```

The peak at $k = 6$ matches $\frac{\pi}{4}\sqrt{64} = 6.28$. At $k = 12$ the probability is almost zero, and by $k = 18$ it has climbed back to 0.994 as the state comes round the circle again. That second peak is of no use: to stop there you would have to know where it is, and then you could have stopped at the first.

![A line plot of the success probability against the number of iterations k from 0 to 24, for N equal to 64. The curve rises from near 0 to a peak of 0.997 at k equals 6, marked with a dot, falls to almost 0 at k equals 12, also marked, then rises again to a second peak near k equals 18 and falls towards 0 at k equals 24.](figures/overcook.svg)

*Figure 4. Success probability for N = 64. Stopping at the right k matters as much as running long enough.*

Classically, more guesses can only raise your chance of having found the winner. In Grover's algorithm extra iterations make the answer worse. Picking $k$ therefore requires knowing both $N$ and how many winners there are. A [later section](#many) deals with a search where the number of winners is unknown.

<Quiz id="q3" />

## Building the diffusion operator {#diffusion-circuit}

The oracle is part of the problem: someone hands you a circuit for $f$. The diffusion operator is part of the algorithm, so you must build it from quantum gates. It turns out to be cheap.

Because $\ket{s} = H^{\otimes n}\ket{0^n}$ and the Hadamard layer is its own inverse ($H^{\otimes n}H^{\otimes n} = I$), the identity can be written as $H^{\otimes n} I H^{\otimes n}$, and

$$
D = H^{\otimes n}\left(2\ket{0^n}\!\bra{0^n} - I\right)H^{\otimes n}.
$$

The operator in the middle multiplies $\ket{0^n}$ by $+1$ and every other basis state by $-1$. Up to a global sign it is $I - 2\ket{0^n}\!\bra{0^n}$, which flips the phase of the all-zeros state and of nothing else.

A phase flip on one basis state is easy to build:

1. Apply X to every qubit. This turns $\ket{0^n}$ into $\ket{1^n}$ and permutes the other basis states among themselves.
2. Apply Z to one qubit, controlled on all the others being 1. This multiplies $\ket{1^n}$ by $-1$ and leaves every other basis state alone.
3. Apply X to every qubit again.

Sandwiched between Hadamard layers, these steps implement $H^{\otimes n}(I - 2\ket{0^n}\!\bra{0^n})H^{\otimes n} = I - 2\ket{s}\!\bra{s} = -D$. The circuit gives $-D$, and since the sign is global, the measured probabilities are those of $D$.

![A three-qubit circuit. Each of the three wires passes an H box, then an X box. Then a vertical line joins two filled control dots on the top two wires to a Z box on the bottom wire. Then each wire passes another X box and another H box. A brace under the circuit says it equals minus D.](figures/diffusion-circuit.svg)

*Figure 5. The diffusion operator on three qubits, built from H, X and one doubly controlled Z.*

A short program builds this circuit as a product of $8 \times 8$ matrices, compares it with $2\ket{s}\!\bra{s} - I$, and confirms that the 13 quantum gates give exactly $-D$.

<details><summary>Full program and output: the diffusion circuit as matrices</summary>

```python title="diffusion_circuit.py"
# The three-qubit diffusion operator built from H, X and one CCZ gate, checked against 2|s><s| - I.
import numpy as np
from functools import reduce

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
X = np.array([[0, 1], [1, 0]])
n, N = 3, 8


def on_all(g):                       # the same one-qubit gate on every wire
    return reduce(np.kron, [g] * n)


CCZ = np.diag([1] * (N - 1) + [-1])  # -1 only on |111>
middle = on_all(X) @ CCZ @ on_all(X)
print("X CCZ X diagonal:", np.diag(middle).astype(int))
circuit = on_all(H) @ middle @ on_all(H)
s = on_all(H) @ np.eye(N)[0]
D = 2 * np.outer(s, s) - np.eye(N)
print("circuit == -D:", np.allclose(circuit, -D))
print("gates:", 4 * n + 1, "(H, X, CCZ, X, H)")
```

```text id="diffusion-out"
X CCZ X diagonal: [-1  1  1  1  1  1  1  1]
circuit == -D: True
gates: 13 (H, X, CCZ, X, H)
```

</details>

For $n$ qubits the circuit has $4n$ single-qubit quantum gates and one Z with $n - 1$ controls. As the [circuit model](/the-quantum-circuit-model) showed, a multi-controlled Z can be built from $O(n)$ Toffoli gates with a few ancilla qubits. So the gate count of the diffusion operator is $O(n)$, negligible beside any oracle worth searching, such as a full AES circuit.

<Quiz id="q4" />

## Several winners, and an unknown number of them {#many}

Many searches have more than one solution. Suppose $M$ of the $N$ inputs are winners. Redefine the two directions of the plane as the uniform superpositions over winners and over losers:

$$
\begin{aligned}
\ket{w} &= \frac{1}{\sqrt M}\sum_{f(x)=1}\ket{x},\\
\ket{s'} &= \frac{1}{\sqrt{N-M}}\sum_{f(x)=0}\ket{x}.
\end{aligned}
$$

The start state becomes

$$
\begin{aligned}
\ket{s} &= \sqrt{\frac{M}{N}}\,\ket{w} + \sqrt{\frac{N-M}{N}}\,\ket{s'},\\
\sin\theta &= \sqrt{\frac{M}{N}} .
\end{aligned}
$$

Nothing else changes. The oracle negates every winner, so it reflects about $\ket{s'}$; the diffusion operator reflects about $\ket{s}$; each iteration rotates by $2\theta$. The best number of iterations is

$$
k \approx \frac{\pi}{4}\sqrt{\frac{N}{M}} ,
$$

so more winners need fewer iterations. The winners' amplitudes stay equal to each other throughout, by symmetry, so the final measurement returns one of the $M$ winners uniformly at random.

**Guessing $M$ wrongly overshoots.** Take $N = 64$ with $M = 4$ winners. Then $\sin\theta = 1/4$, $\theta = 14.48°$, and the integer nearest to $\pi/(4\theta) - 1/2$ is 3. A searcher who assumed a single winner would compute $\theta = 7.18°$ and run 6 iterations, twice as many, and would overshoot.

<details><summary>Full program: four winners among 64</summary>

```python title="many.py"
# Grover with M = 4 winners among N = 64, and the cost of guessing M wrongly.
import numpy as np

N, winners = 64, [3, 17, 40, 58]
s = np.full(N, 1 / np.sqrt(N))
oracle = np.diag([-1.0 if x in winners else 1.0 for x in range(N)])
G = (2 * np.outer(s, s) - np.eye(N)) @ oracle


def run(k):                          # probabilities after k iterations
    psi = np.linalg.matrix_power(G, k) @ s
    return psi ** 2


for M in (4, 1):                     # the true M, then a wrong guess
    theta = np.arcsin(np.sqrt(M / N))
    k = round(np.pi / (4 * theta) - 0.5)
    p = run(k)
    print(f"assume M = {M}: k = {k}, P(some winner) = {p[winners].sum():.3f}")
print("each winner:", np.round(run(3)[winners], 3))
theta = np.arcsin(np.sqrt(len(winners) / N))
for m in (2, 3, 8, 32):              # k drawn uniformly from 0 .. m-1
    avg = np.mean([run(k)[winners].sum() for k in range(m)])
    bbht = 0.5 - np.sin(4 * m * theta) / (4 * m * np.sin(2 * theta))
    assert np.isclose(avg, bbht)
    print(f"m = {m:2}: average success {avg:.3f}")
```

</details>

```text id="many-out"
assume M = 4: k = 3, P(some winner) = 0.961
assume M = 1: k = 6, P(some winner) = 0.020
each winner: [0.24 0.24 0.24 0.24]
m =  2: average success 0.268
m =  3: average success 0.481
m =  8: average success 0.437
m = 32: average success 0.487
```

With the right $M$ the search succeeds with probability 0.961, shared equally among the four winners. With the wrong guess it succeeds with probability 0.020, worse than the $4/64$ chance of measuring a winner without any iterations at all.

**When $M$ is unknown**, $\theta$ is unknown, and $k$ cannot be chosen directly. Boyer, Brassard, Høyer and Tapp (BBHT) showed in 1998 that randomness repairs this. Pick $k$ uniformly at random from $\{0, 1, \dots, m-1\}$. Averaged over that choice, the success probability is

$$
\bar P_m = \frac12 - \frac{\sin(4m\theta)}{4m\sin 2\theta},
$$

which is at least $1/4$ as soon as $m \ge 1/\sin 2\theta$ and approaches $1/2$ when $m$ is much larger. Their algorithm starts with $m = 1$, runs Grover with a random $k$, checks the answer with one more query, and if it failed, multiplies $m$ by a constant factor (they used $6/5$) and tries again. The expected total number of queries stays $O(\sqrt{N/M})$, with no knowledge of $M$. The last four lines of the output show the average for $N = 64$ and $M = 4$, where $1/\sin 2\theta = 2.07$, and the program checks each against the formula.

The other remedy is to measure $\theta$ first. In the plane, $G$ is a rotation by $2\theta$, so its eigenvalues there are $e^{2i\theta}$ and $e^{-2i\theta}$. Phase estimation, a later chapter of this series, reads off $\theta$ from those eigenvalues, and then $M = N\sin^2\theta$. This is called **quantum counting**.

<Quiz id="q5" />

## Amplitude amplification {#amplification}

Look back at what the analysis used. It needed a start state with overlap $\sin\theta$ with the good part, a reflection that negates the good part, and a reflection about the start state. It never used that the start state was uniform, or that the good part was spanned by basis states. So the same rotation works for any quantum algorithm.

> [!DEFINITION] Amplitude amplification
> Let $\mathcal A$ be a unitary circuit with no measurements, and split the state space into a good subspace and a bad subspace so that
> $$
> \mathcal A\ket{0} = \sin\theta\,\ket{\text{good}} + \cos\theta\,\ket{\text{bad}}.
> $$
> Let $O$ be the reflection that negates the good subspace and fixes the bad one. The amplification iterate is
> $$
> G = \mathcal A\left(2\ket{0}\!\bra{0} - I\right)\mathcal A^\dagger O .
> $$

The factor $\mathcal A(2\ket{0}\!\bra{0} - I)\mathcal A^\dagger$ equals $2\mathcal A\ket{0}\!\bra{0}\mathcal A^\dagger - I$, the reflection about the start state $\mathcal A\ket{0}$, so the same geometry applies: $G$ rotates by $2\theta$ towards the good subspace, and $O(1/\theta)$ iterations reach it. Grover's algorithm is the case $\mathcal A = H^{\otimes n}$.

Let $p = \sin^2\theta$ be the probability that running $\mathcal A$ and measuring gives a good outcome. Repeating $\mathcal A$ classically until success takes $1/p$ runs on average. Amplitude amplification needs about $\pi/(4\theta) \approx \pi/(4\sqrt p)$ iterations, each running $\mathcal A$ and $\mathcal A^\dagger$ once. For $p = 1/100$, repetition takes 100 runs on average, while amplification reaches success probability 0.995 after 7 iterations.

The circuit $\mathcal A$ must contain no measurements, because the iterate runs it backwards as $\mathcal A^\dagger$, and a measurement cannot be undone. A classical randomised algorithm can be brought into this form by replacing each coin flip with a qubit in $\ket{+}$ and running the rest of the algorithm as a reversible circuit.

The consequence is broad. Whenever a randomised classical procedure produces answers that can be verified, its repetition count drops quadratically. Amplitude amplification is used this way as a subroutine inside other quantum algorithms, including some quantum attacks on lattice problems.

<Quiz id="q6" />

## No search can do better {#optimality}

Could a cleverer quantum algorithm search in fewer than about $\sqrt N$ queries? The answer is no.

> [!THEOREM] BBBV lower bound
> A quantum algorithm that outputs the single marked input out of $N$, succeeding with probability $1/2$ or more whichever input is marked, must make $\Omega(\sqrt N)$ oracle queries.

Bennett, Bernstein, Brassard and Vazirani proved it in 1997. The idea of the proof is that one query can move only the amplitude sitting on the marked item, and a state spread over $N$ items has only about $1/\sqrt N$ there, so telling the marked case from the unmarked one takes about $\sqrt N$ queries.

> [!DEEPER] Going deeper
> **The proof idea.** Compare two runs of the same algorithm: one with the oracle that marks $w$, and one with an oracle that marks nothing (the identity). Between queries the two runs apply the same quantum gates. Let $\alpha_{x,i}$ be the amplitude on input $x$ just before query $i$ in the unmarked run. Swapping the identity for $O_w$ at one query changes the state by at most $2|\alpha_{w,i}|$, because the two oracles differ only on $\ket{w}$. After $t$ queries the two final states differ by at most $2\sum_{i<t}|\alpha_{w,i}|$.
>
> Now average over $w$. At each query the squared amplitudes add up to 1, so by the Cauchy-Schwarz inequality $\sum_w |\alpha_{w,i}| \le \sqrt N$. The average distance between the marked run and the unmarked run is therefore at most $2t\sqrt N / N = 2t/\sqrt N$.
>
> On the other side, the unmarked run outputs each $w$ with some probability, and these probabilities add up to 1, so for most $w$ it outputs $w$ rarely. The marked run must output $w$ with probability at least $1/2$. Two states that give such different output probabilities are a constant distance apart, so $2t/\sqrt N$ must be at least a constant, and $t = \Omega(\sqrt N)$.

Zalka tightened the constant in 1999: no algorithm can succeed with high probability using noticeably fewer than $\frac{\pi}{4}\sqrt N$ queries, so Grover's algorithm is optimal including its constant.

Three consequences follow.

- **The quadratic gain is a ceiling.** No quantum algorithm searches an unstructured space exponentially faster. Any larger speed-up must exploit structure in $f$, as Simon's and Shor's algorithms do.
- **NP-complete problems do not fall to brute force.** A formula with $n$ variables has $2^n$ assignments, and a Grover search over them takes about $2^{n/2}$ steps, which is still exponential. Relative to an oracle, NP is not contained in BQP, the class of problems a quantum computer solves efficiently with bounded error (see [P and NP](/what-makes-a-problem-hard#p-and-np)). The phrase "relative to an oracle" matters: the result rules out speed-ups that treat the problem as a black box, and leaves open algorithms that use its structure.
- **Symmetric cryptography survives.** Grover's algorithm reduces the security of ciphers and hash functions without destroying it, and the lower bound guarantees that no other generic quantum attack does better.

<Quiz id="q7" />

## Grover against keys and hashes {#crypto}

Classical exhaustive key search, covered in the [chapter on attacks on block ciphers](/attacks-on-block-ciphers#key-search), tries keys until one decrypts a known ciphertext correctly. Grover's algorithm does the same search in superposition.

**The oracle for a key.** For a block cipher with a $k$-bit key, the search space has $N = 2^k$ keys. Given a known plaintext $P$ and its ciphertext $C$, let $f(K) = 1$ when $E_K(P) = C$. A circuit computes $E_K(P)$ reversibly, compares it with $C$, flips the phase on a match, and uncomputes the cipher. For [AES-128](/aes-rijndael) the key and the block are both 128 bits, so about one wrong key in the whole space also maps $P$ to $C$; a second known pair rules out such false positives. The search then takes about $\frac{\pi}{4}2^{k/2}$ cipher evaluations, which for AES-128 is $\frac{\pi}{4}2^{64} \approx 1.4 \times 10^{19}$.

The program below does the same thing at toy size. It is for learning only; real systems use vetted cryptographic libraries. The secret is a 16-bit key, and the attacker sees only the SHA-256 digest of the key with a fixed prefix.

```python title="key_search.py"
# Grover search for a 16-bit key, given its SHA-256 digest. A toy for learning:
# the simulation stores all 2^16 amplitudes and hashes every key to build the oracle.
import hashlib
import numpy as np

def h(key):
    return hashlib.sha256(b"salt:" + key.to_bytes(2, "big")).digest()

target = h(0xBEEF)                      # the digest the attacker sees
n = 16
N = 2 ** n
sign = np.array([-1.0 if h(x) == target else 1.0 for x in range(N)])
theta = np.arcsin(np.sqrt(np.sum(sign < 0) / N))
k = round(np.pi / (4 * theta) - 0.5)
psi = np.full(N, 1 / np.sqrt(N))        # uniform superposition
for _ in range(k):
    psi = sign * psi                    # oracle: flip the sign of the winner
    psi = 2 * psi.mean() - psi          # diffusion: inversion about the mean
guess = int(np.argmax(psi ** 2))
print(f"N = {N}, winners = {np.sum(sign < 0)}, iterations k = {k}")
print(f"P(success) = {psi[guess] ** 2:.6f}, key = {guess:#06x}")
print("digest matches:", h(guess) == target)
print(f"classical average: about {N // 2} guesses")
```

```text id="key-search-out"
N = 65536, winners = 1, iterations k = 201
P(success) = 0.999988, key = 0xbeef
digest matches: True
classical average: about 32768 guesses
```

The program applies the diffusion operator as inversion about the mean, which needs no matrix. Its success probability is above the guarantee $1 - 1/N$ from the [plane picture](#plane). The simulation hashes all 65,536 keys to build its table of signs, and a classical computer holding that table could simply look the key up. A quantum computer would instead evaluate the hash circuit once per iteration on the whole superposition, which is the point of the algorithm.

**Iterations are sequential.** Each Grover iteration acts on the state the previous one produced, so no two of them can run at the same time. The claim that "$2^{64}$ operations are feasible, since classical clusters do that" mixes two different quantities: classical clusters reach $2^{64}$ by doing many operations side by side, while Grover's $2^{64}$ is a chain of steps that each wait for the last. Published resource estimates for a reversible AES-128 circuit come to a T-gate count in the tens of thousands and a depth of a few thousand layers. Take 3,000 layers per iteration and an optimistic logical clock of 1 MHz. The search then takes $1.4 \times 10^{19} \times 3000 / 10^6 \approx 4.3 \times 10^{16}$ seconds, or about 1.4 billion years.

**Parallel machines help only by a square root.** Classical key search is embarrassingly parallel: $p$ machines that split the keys finish $p$ times sooner with the same total work. With Grover, $p$ machines that each search $N/p$ keys need time

$$
\frac{\pi}{4}\sqrt{\frac{N}{p}} = \frac{T_{\text{single}}}{\sqrt p},
$$

and their total work is

$$
p \cdot \frac{\pi}{4}\sqrt{\frac{N}{p}} = \frac{\pi}{4}\sqrt{Np},
$$

which grows with $p$. With $p = 2^{20}$ machines the wall time falls by a factor of $2^{10} = 1024$ while the work summed over all machines grows by that factor too. The $\sqrt N$ of Grover's algorithm is a depth, and spending more hardware buys back depth only slowly.

The fairer question is therefore the cost when the depth is capped. If no machine may run more than $T$ iterations in sequence, setting $\frac{\pi}{4}\sqrt{N/p} = T$ gives

$$
p = \left(\frac{\pi}{4}\right)^2\frac{N}{T^2}, \qquad p\,T = \left(\frac{\pi}{4}\right)^2\frac{N}{T}.
$$

For AES-128 with $T = 2^{40}$, this needs about $2^{47.3}$ machines and $2^{87.3}$ iterations in total, far more than $2^{64}$. NIST's evaluation criteria for the post-quantum standards use exactly this kind of model: cost is depth times width, with a cap called MAXDEPTH on the longest sequential computation, suggested between $2^{40}$ and $2^{96}$ quantum gates. Categories 1, 3 and 5 of NIST's scheme ask that breaking a scheme cost no less than recovering an AES key of 128, 192 or 256 bits respectively. Under that model AES-128 keeps more than half of its 128 bits of security in the exponent, while AES-256 remains hopelessly expensive to attack. Doubling the key length is enough to restore the full margin. A later chapter in this series works through the numbers for each category.

**Hash functions.** Inverting a hash, that is, producing some input that maps to a given $n$-bit output $y$, is a search with $f(x) = 1$ when $H(x) = y$, so Grover lowers the cost from $2^n$ to about $2^{n/2}$. For SHA-256 that is $2^{128}$. Collisions are different. The classical [birthday attack](/probability-for-cryptographers#birthday) already needs only $2^{n/2}$ evaluations. A quantum method for collisions due to Brassard, Høyer and Tapp uses $2^{n/3}$ queries, about $2^{85.3}$ for SHA-256, but it needs a table of $2^{n/3}$ entries that the quantum computer reads in superposition, and such a memory is much harder to build than the cheap classical memory a birthday attack uses. The practical response is longer outputs: SHA-256 keeps $2^{128}$ against quantum preimage search, and SHA-384 or SHA3-384 are the choice where stronger collision resistance is wanted, since the quantum collision bound for a 384-bit output is $2^{128}$. Hash function design is covered in [the chapter on hash functions](/hash-functions-and-merkle-damgard).

> [!NOTE]
> Grover's algorithm appears in cryptographic research in three main places. First, the NIST categories above encode its cost with MAXDEPTH. Second, attacks on lattice problems combine classical algorithms with it: a quantum sieve runs in about $2^{0.265n}$ time in the lattice dimension $n$, against $2^{0.292n}$ for the best classical sieve, and amplitude amplification can speed up the search through a lattice enumeration tree; how much these gains survive once depth is costed is debated. Third, security proofs in the quantum random oracle model let the adversary query the hash in superposition, and their bounds typically grow as $q^2/2^n$ for $q$ queries where the classical bound was $q/2^n$. With $q = 2^{64}$ and $n = 256$, the classical bound is $2^{-192}$ and the quantum one $2^{-128}$.

**What has been run.** Two- and three-qubit Grover searches, with $N = 4$ and $N = 8$, have been run since 1998 on nuclear magnetic resonance, photons, trapped ions and superconducting circuits. The results match the theory, with success probabilities limited by errors in the quantum gates. An attack on AES-128 needs thousands of [error-corrected logical qubits](/quantum-error-correction) and about $2^{64}$ sequential iterations. These estimates count resources; they make no prediction of when such a machine might exist.

<Quiz id="q8" />

## A last exercise {#exercise}

For which fraction of winners $M/N$ does a single Grover iteration find a winner with certainty? Check your answer with inversion about the mean for $N = 8$ and $M = 2$.

> [!SOLUTION] Show solution
> 1. After one iteration the angle is $3\theta$, so $P_1 = \sin^2 3\theta$. This equals 1 when $3\theta = 90°$, that is $\theta = 30°$.
> 2. With $\sin\theta = \sqrt{M/N}$ this means $M/N = \sin^2 30° = 1/4$. The case $N = 4$, $M = 1$ from earlier is one example.
> 3. For $N = 8$ and $M = 2$, every amplitude starts at $1/\sqrt 8$. The oracle makes the two winners $-1/\sqrt 8$, so the mean is
>    $$
>    \mu = \frac{6 - 2}{8} \cdot \frac{1}{\sqrt 8} = \frac{1}{2\sqrt 8}.
>    $$
> 4. Each loser becomes $2\mu - 1/\sqrt 8 = 0$ and each winner becomes $2\mu + 1/\sqrt 8 = 2/\sqrt 8 = 1/\sqrt 2$.
> 5. Each winner is measured with probability $1/2$, so a winner is found with probability 1.

The next chapter builds the quantum Fourier transform, the tool behind phase estimation, which in turn counts the winners of a Grover search.

## Sources {#sources}

- L. K. Grover, "A fast quantum mechanical algorithm for database search", Proceedings of the 28th ACM Symposium on Theory of Computing (STOC), 1996, pages 212-219.
- C. H. Bennett, E. Bernstein, G. Brassard and U. Vazirani, "Strengths and weaknesses of quantum computing", SIAM Journal on Computing 26(5), 1997, pages 1510-1523.
- C. Zalka, "Grover's quantum searching algorithm is optimal", Physical Review A 60, 1999, page 2746.
- M. Boyer, G. Brassard, P. Høyer and A. Tapp, "Tight bounds on quantum searching", Fortschritte der Physik 46(4-5), 1998, pages 493-505.
- G. Brassard, P. Høyer, M. Mosca and A. Tapp, "Quantum amplitude amplification and estimation", Contemporary Mathematics 305, 2002, pages 53-74.
- G. Brassard, P. Høyer and A. Tapp, "Quantum cryptanalysis of hash and claw-free functions", LATIN 1998, LNCS 1380, pages 163-169.
- NIST, "Submission Requirements and Evaluation Criteria for the Post-Quantum Cryptography Standardization Process", December 2016, Section 4.A.5.
