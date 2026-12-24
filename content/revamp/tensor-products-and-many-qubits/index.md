---
title: "Tensor Products and Why n Qubits Need 2^n Numbers"
slug: "tensor-products-and-many-qubits"
date: "2026-12-24"
updated: "2026-12-24"
description: "How the tensor product joins bits and qubits into one system: the Kronecker product and its ordering convention, two-qubit states, product and entangled states with the determinant test, gates on many qubits and CNOT, why describing n qubits takes 2^n complex numbers, and what one part of an entangled pair looks like."
tags: [quantum-computing, tensor-product, kronecker-product, two-qubit-states, entanglement, bell-states, cnot, state-vector-memory, holevo-bound]
series: "quantum-computing"
series_order: 9
teaches: [qc-tensor-product, qc-qubit-ordering-convention, qc-two-qubit-states, qc-product-and-entangled-states, qc-determinant-test-for-entanglement, qc-kronecker-product-of-matrices, qc-mixed-product-rule, qc-cnot-gate, qc-n-qubit-states, qc-cost-of-state-vectors, qc-holevo-bound, qc-marginals-of-joint-states]
mentions: [qc-born-rule, qc-bell-states, qc-partial-trace, qc-tensor-networks, qc-measurement-postulate, qc-global-and-relative-phase, qc-hadamard-gate]
prerequisites: [probability-and-the-born-rule, matrices-as-transformations, vectors-and-dirac-notation, randomness-and-reversible-computing]
merged_from: []
---

One bit has two possible values, and two bits have four. The rule behind that small step from two to four is the subject of this chapter, because quantum mechanics joins systems with the same rule, called the tensor product. With it you can write down the state of two, three or fifty qubits, build a quantum gate that acts on one qubit inside a larger register, and recognise the states called entangled, which have no description qubit by qubit. The same rule explains the title: describing $n$ qubits takes $2^n$ complex numbers, a count that outgrows every classical computer after a few dozen qubits.

The chapter uses probability vectors from [randomness and reversible computing](/randomness-and-reversible-computing), kets and brackets from [vectors and Dirac notation](/vectors-and-dirac-notation), matrices and unitaries from [matrices as transformations](/matrices-as-transformations), and independence and the Born rule from [the previous chapter](/probability-and-the-born-rule). The programs are short NumPy models written for learning; serious quantum simulators rest on the same arithmetic in tested libraries.

## Two bits, four states {#two-bits}

A register of $n$ classical bits holds a string of $n$ zeros and ones. One bit has 2 strings, 0 and 1. A second bit can be 0 or 1 whatever the first bit is, so each of the 2 old strings splits into 2 new ones, and we get 00, 01, 10 and 11. A third bit splits each of these again, which gives 8 strings, and $n$ bits have $2^n$. Every extra bit doubles the count.

So the counts multiply. Four is $2 \times 2$, and it only happens to equal $2 + 2$. The reason is that every value of the first bit can be combined with every value of the second; with three bits the difference shows, since $2 \times 2 \times 2 = 8$ while $2 + 2 + 2 = 6$.

At any moment a classical register sits in exactly one of its $2^n$ strings. We may not know which one, and then we describe what we know with probabilities. A random bit is described by a probability vector

$$
\vec p = \begin{pmatrix} p_0 \\ p_1 \end{pmatrix}, \qquad p_0 + p_1 = 1,
$$

where $p_0$ is the probability of reading 0 and $p_1$ the probability of reading 1. A fair coin, with heads written as 0 and tails as 1, is $\vec p = (\tfrac12, \tfrac12)^T$.

Two random bits need a probability for each of the four strings, so their description is a vector with four entries that add up to 1,

$$
\vec P = (P_{00}, P_{01}, P_{10}, P_{11})^T .
$$

Here $P_{01}$ is the probability that the first bit is 0 and the second is 1. This raises the question the rest of the chapter answers: if the first bit has its own vector $\vec p$ and the second has $\vec q$, how is the four-entry $\vec P$ built from the two-entry vectors?

<Quiz id="q1" />

## Independent bits and the Kronecker product {#kronecker}

The simplest case is two bits that are independent, meaning that the value of one gives no information about the value of the other. The [probability chapter](/probability-and-the-born-rule) turned that into a formula: the probability of a joint outcome is the product of the separate probabilities. With $\vec p$ for the first bit and $\vec q$ for the second,

$$
P_{ab} = p_a\, q_b .
$$

Writing the four entries out in order shows a pattern:

$$
\vec P = \begin{pmatrix} p_0 q_0 \\ p_0 q_1 \\ p_1 q_0 \\ p_1 q_1 \end{pmatrix}
= \begin{pmatrix} p_0\, \vec q \\ p_1\, \vec q \end{pmatrix}.
$$

The top half is the whole vector $\vec q$ scaled by $p_0$, and the bottom half is $\vec q$ scaled by $p_1$. That is the recipe: replace each entry of $\vec p$ by that entry times all of $\vec q$, then stack the blocks. The result is still a probability vector, because the double sum factors:

$$
\sum_{a,b} p_a q_b = \Big(\sum_a p_a\Big)\Big(\sum_b q_b\Big) = 1 \cdot 1 = 1 .
$$

> [!DEFINITION] Kronecker (tensor) product of vectors
> For $\vec u \in \mathbb{C}^m$ and $\vec v \in \mathbb{C}^n$, the product $\vec u \otimes \vec v \in \mathbb{C}^{mn}$ is the column made of the blocks $u_0 \vec v, u_1 \vec v, \dots, u_{m-1}\vec v$, stacked from top to bottom. Its entry for the pair $(i, j)$ is $u_i v_j$, and counting positions from 0 it sits at position $i n + j$. When $\vec v$ has two entries, that position is $2i + j$.

The index $i$ of the first vector is the slow one: it changes once per block. The index $j$ of the second vector is the fast one and runs through every value inside each block. Physicists say tensor product, and people who work with explicit arrays say Kronecker product; in this series they mean the same thing and share the symbol $\otimes$. The length of the result is the product of the lengths, $m \times n$, which for two bits is $2 \times 2 = 4$.

![On the left a column p with entries p0 and p1, the tensor-product symbol, a column q with entries q0 and q1, and an equals sign. Then a column of four boxes holding p0 q0, p0 q1, p1 q0 and p1 q1, with the strings 00, 01, 10, 11 and the indices 0, 1, 2, 3 written to their right. Braces on the left of the boxes group the top two as p0 times q and the bottom two as p1 times q.](figures/kron-vectors.svg)

*Figure 1. Building p ⊗ q: a whole copy of q is scaled by p₀, another by p₁, and the two copies are stacked.*

**Two coins.** Let the first coin be fair, $\vec p = (\tfrac12, \tfrac12)^T$, and the second biased towards heads, $\vec q = (\tfrac34, \tfrac14)^T$. If they are tossed independently,

$$
\vec p \otimes \vec q =
\begin{pmatrix} \tfrac12 \cdot \tfrac34 \\[2pt] \tfrac12 \cdot \tfrac14 \\[2pt] \tfrac12 \cdot \tfrac34 \\[2pt] \tfrac12 \cdot \tfrac14 \end{pmatrix}
= \begin{pmatrix} 3/8 \\ 1/8 \\ 3/8 \\ 1/8 \end{pmatrix}.
$$

The probability that the first coin shows heads and the second tails is the entry for the string 01, at position 1, which is $\tfrac18$. The entries add up to $\tfrac88 = 1$.

**Which end is first.** The recipe fixes an ordering, and this series uses it throughout. The leftmost symbol of a string such as 01 belongs to the first system, the first factor of the product, which carries the slow index. So the leftmost bit is the most significant bit of the position: the string $ab$ sits at position $2a + b$, and the strings 00, 01, 10, 11 are positions 0, 1, 2, 3, in increasing binary order. When circuits are drawn, the first system is the top wire.

> [!WARNING]
> Some software and some textbooks use the opposite convention. Qiskit, for example, numbers its qubits from the right, so qubit 0 is the rightmost symbol of a string. A $4 \times 4$ matrix copied from a source with the other convention will look scrambled, with rows and columns permuted. Before reading anyone's matrices, check which end they call first.

The program builds the product by hand from the recipe, compares it with NumPy's `np.kron`, and checks that entry $(a, b)$ sits at position $2a + b$. It uses exact fractions so that the probabilities print as $\tfrac38$ rather than 0.375.

```python title="kron_vec.py"
# The Kronecker product of two vectors, built by hand and checked against NumPy.
from fractions import Fraction as F
import numpy as np

def kron(u, v):
    """Blocks u[0]*v, u[1]*v, ... stacked: u[i]*v[j] lands at index i*len(v) + j."""
    return [ui * vj for ui in u for vj in v]

p = [F(1, 2), F(1, 2)]            # first coin: fair (index 0 = heads, 1 = tails)
q = [F(3, 4), F(1, 4)]            # second coin: heads with probability 3/4
P = kron(p, q)

for a in range(2):
    for b in range(2):
        idx = 2 * a + b
        assert P[idx] == p[a] * q[b]
        print(f"state {a}{b}  index {idx}  P = {P[idx]}")
print("sum of entries:", sum(P))

as_float = lambda xs: [float(x) for x in xs]
assert np.allclose(np.kron(as_float(p), as_float(q)), as_float(P))

u, v = [1, 2, 3], [10, 20]
print("u (x) v =", kron(u, v), " length", len(u), "x", len(v), "=", len(kron(u, v)))
print("v (x) u =", kron(v, u))
```

```text output-of="kron_vec"
state 00  index 0  P = 3/8
state 01  index 1  P = 1/8
state 10  index 2  P = 3/8
state 11  index 3  P = 1/8
sum of entries: 1
u (x) v = [10, 20, 20, 40, 30, 60]  length 3 x 2 = 6
v (x) u = [10, 20, 30, 20, 40, 60]
```

The last two lines go beyond bits. A vector with 3 entries times one with 2 entries has 6, in three blocks $1 \cdot \vec v$, $2 \cdot \vec v$, $3 \cdot \vec v$. Swapping the factors gives the same six numbers in a different order, an early sign that the order of the factors matters.

<Quiz id="q2" />

## Two qubits in Dirac notation {#two-qubits}

The same recipe joins qubits. Take the one-qubit basis kets $|0\rangle = (1, 0)^T$ and $|1\rangle = (0, 1)^T$ and define the two-qubit basis kets as their products, $|ab\rangle = |a\rangle \otimes |b\rangle$. For example,

$$
\begin{aligned}
|0\rangle \otimes |0\rangle &= (1 \cdot 1,\ 1 \cdot 0,\ 0 \cdot 1,\ 0 \cdot 0)^T\\ &= (1, 0, 0, 0)^T ,
\end{aligned}
$$

and the four basis kets are

$$
\begin{aligned}
|00\rangle &= (1, 0, 0, 0)^T, & |01\rangle &= (0, 1, 0, 0)^T,\\
|10\rangle &= (0, 0, 1, 0)^T, & |11\rangle &= (0, 0, 0, 1)^T.
\end{aligned}
$$

Each has a single 1, at position $2a + b$. They have length 1 and any two of them are orthogonal, so they form an orthonormal basis of $\mathbb{C}^4$, the computational basis of two qubits.

Any unit vector in $\mathbb{C}^4$ is a valid state of two qubits. In this basis it reads

$$
\begin{aligned}
|\psi\rangle &= \alpha_{00}|00\rangle + \alpha_{01}|01\rangle\\
&\quad + \alpha_{10}|10\rangle + \alpha_{11}|11\rangle,
\end{aligned}
$$

with $\sum_{ab} |\alpha_{ab}|^2 = 1$. By the Born rule, measuring both qubits gives the outcome $ab$ with probability $|\alpha_{ab}|^2$. Why nature follows this rule is an experimental question that the quantum-mechanics part of the series takes up; here it is the bridge between amplitudes and what we observe. Compare the two descriptions. A classical joint state is four probabilities: real, non-negative, adding up to 1. A quantum joint state is four amplitudes: complex numbers whose squared moduli add up to 1. Amplitudes can carry signs and phases and can cancel when added, which probabilities cannot.

**The product of two one-qubit states.** Let $|\phi\rangle = a|0\rangle + b|1\rangle$ and $|\chi\rangle = c|0\rangle + d|1\rangle$. The recipe gives

$$
\begin{aligned}
|\phi\rangle \otimes |\chi\rangle &= (ac,\ ad,\ bc,\ bd)^T\\
&= ac|00\rangle + ad|01\rangle\\
&\quad + bc|10\rangle + bd|11\rangle .
\end{aligned}
$$

This is what you get by multiplying out the brackets $(a|0\rangle + b|1\rangle)(c|0\rangle + d|1\rangle)$, provided you keep each pair of kets in its order. Multiplying out brackets works because $\otimes$ follows the rules of multiplication for scalars and sums. For any number $\lambda$,

$$
\begin{aligned}
(\lambda u) \otimes v &= u \otimes (\lambda v) = \lambda\,(u \otimes v),\\
(u_1 + u_2) \otimes v &= u_1 \otimes v + u_2 \otimes v,
\end{aligned}
$$

and the same holds for a sum in the second slot. Each rule follows from the entry formula: entry $(i, j)$ of every side is $\lambda u_i v_j$, or $(u_{1,i} + u_{2,i})\, v_j$. A product that is linear in each slot separately is called bilinear.

In one respect $\otimes$ differs from multiplying numbers: it does not commute. The products $|0\rangle \otimes |1\rangle = (0, 1, 0, 0)^T$ and $|1\rangle \otimes |0\rangle = (0, 0, 1, 0)^T$ have the same entries in different places. Swapping the factors swaps which system is which, so the two results are related by a reordering of entries and are different vectors.

**Brackets of products.** Inner products of product vectors split into one bracket per system.

> [!THEOREM] Brackets factorise
> For vectors $u, u'$ of one system and $v, v'$ of the other, $\langle u \otimes v | u' \otimes v'\rangle = \langle u | u'\rangle\, \langle v | v'\rangle$.

> [!PROOF]
> Entry $(i, j)$ of $u \otimes v$ is $u_i v_j$. The bracket conjugates the entries of the first vector, so
> $$
> \begin{aligned}
> &\langle u \otimes v | u' \otimes v'\rangle\\
> &\quad= \sum_{i,j} (u_i v_j)^*\, u'_i v'_j\\
> &\quad= \Big(\sum_i u_i^* u'_i\Big)\Big(\sum_j v_j^* v'_j\Big).
> \end{aligned}
> $$
> The two sums are $\langle u|u'\rangle$ and $\langle v|v'\rangle$.

Two consequences follow at once. The product of two unit vectors is a unit vector, since its squared length is $1 \cdot 1$. And if $u \perp u'$, then $u \otimes v \perp u' \otimes v'$ whatever $v$ and $v'$ are, since one factor of the bracket is 0. That is why the four kets $|ab\rangle$ are orthonormal: $\langle ab | a'b'\rangle = \langle a|a'\rangle\langle b|b'\rangle$ is 1 when both labels match and 0 otherwise. For the Hadamard kets of [the vectors chapter](/vectors-and-dirac-notation), write $|{+}0\rangle = |+\rangle \otimes |0\rangle$ and similarly $|{-}0\rangle$; then $\langle {+}0 | {-}0\rangle = \langle + | - \rangle \langle 0|0\rangle = 0 \cdot 1 = 0$.

<details><summary>Full program: two-qubit kets and the rules of the tensor product</summary>

```python title="two_qubit.py"
# Two-qubit kets as Kronecker products, and the rules that the tensor product obeys.
import numpy as np

k0, k1 = np.array([1, 0], dtype=complex), np.array([0, 1], dtype=complex)
plus, minus = (k0 + k1) / np.sqrt(2), (k0 - k1) / np.sqrt(2)

for a, ka in enumerate([k0, k1]):
    for b, kb in enumerate([k0, k1]):
        print(f"|{a}{b}> =", [int(x.real) for x in np.kron(ka, kb)])
print("|0>(x)|1> equals |1>(x)|0>:", np.array_equal(np.kron(k0, k1), np.kron(k1, k0)))

a, b, c, d = 0.6, 0.8j, 1 / np.sqrt(2), -1j / np.sqrt(2)
phi, chi = a * k0 + b * k1, c * k0 + d * k1
assert np.allclose(np.kron(phi, chi), [a * c, a * d, b * c, b * d])   # (ac, ad, bc, bd)

lam = 2 - 1j                                                          # bilinearity
assert np.allclose(np.kron(lam * phi, chi), np.kron(phi, lam * chi))
assert np.allclose(np.kron(phi + plus, chi), np.kron(phi, chi) + np.kron(plus, chi))

u, u2, v, v2 = phi, plus, chi, k1                                     # any four vectors
lhs = np.vdot(np.kron(u, v), np.kron(u2, v2))                         # vdot conjugates its first argument
rhs = np.vdot(u, u2) * np.vdot(v, v2)
print(f"<u(x)v|u'(x)v'> = {lhs:.4f}   <u|u'><v|v'> = {rhs:.4f}")
print(f"<phi(x)chi|phi(x)chi> = {np.vdot(np.kron(phi, chi), np.kron(phi, chi)).real:.4f}")
print(f"|<+0|-0>| = {abs(np.vdot(np.kron(plus, k0), np.kron(minus, k0))):.4f}")
```

```text output-of="two_qubit"
|00> = [1, 0, 0, 0]
|01> = [0, 1, 0, 0]
|10> = [0, 0, 1, 0]
|11> = [0, 0, 0, 1]
|0>(x)|1> equals |1>(x)|0>: False
<u(x)v|u'(x)v'> = 0.4000+0.3000j   <u|u'><v|v'> = 0.4000+0.3000j
<phi(x)chi|phi(x)chi> = 1.0000
|<+0|-0>| = 0.0000
```

</details>

<Quiz id="q3" />

## Product states and entangled states {#entangled}

Some two-qubit states are built from one state per qubit, and some are not. The difference is the most important idea in this chapter.

> [!DEFINITION] Product state and entangled state
> We call a state of two qubits a **product state** when it equals $|\phi\rangle \otimes |\chi\rangle$ for one-qubit states $|\phi\rangle$ and $|\chi\rangle$. A state that cannot be written this way is **entangled**.

Every product of unit vectors is a unit vector in $\mathbb{C}^4$. The converse fails, and the standard example is the Bell state

$$
|\Phi^+\rangle = \frac{1}{\sqrt2}\big(|00\rangle + |11\rangle\big).
$$

> [!THEOREM] The Bell state is entangled
> There are no complex numbers $a, b, c, d$ with $|\Phi^+\rangle = (a|0\rangle + b|1\rangle) \otimes (c|0\rangle + d|1\rangle)$.

> [!PROOF]
> The product is $(ac, ad, bc, bd)^T$ and $|\Phi^+\rangle = (\tfrac{1}{\sqrt2}, 0, 0, \tfrac{1}{\sqrt2})^T$. Equality needs $ac = \tfrac{1}{\sqrt2}$, $ad = 0$, $bc = 0$ and $bd = \tfrac{1}{\sqrt2}$. From $ad = 0$, either $a = 0$ or $d = 0$. If $a = 0$ then $ac = 0$, and if $d = 0$ then $bd = 0$. Each case contradicts one of the required equalities.

Measuring $|\Phi^+\rangle$ gives 00 or 11, each with probability $\tfrac12$, and never 01 or 10. The two qubits always agree, yet there is no state of the first qubit and state of the second whose product is $|\Phi^+\rangle$. A pair of qubits is therefore more than two separate qubits placed side by side.

**Products are rare.** Counting free parameters shows how rare. One qubit, $a|0\rangle + b|1\rangle$, has two complex numbers, which is 4 real numbers. Normalisation fixes one of them, and the global phase, which [no measurement can see](/complex-numbers-and-phase), removes another, so a one-qubit state has 2 real parameters. A product state therefore has $2 + 2 = 4$. A general two-qubit state has 4 complex amplitudes, or 8 real numbers, and the same two reductions leave $2 \cdot 4 - 2 = 6$. The product states form a 4-parameter slice of a 6-parameter space, much as a sheet of paper sits in a room, and a state picked at random is entangled with probability 1.

**A quick test for two qubits.** Arrange the amplitudes in a $2 \times 2$ matrix, rows labelled by the first qubit and columns by the second:

$$
M = \begin{pmatrix} \alpha_{00} & \alpha_{01} \\ \alpha_{10} & \alpha_{11} \end{pmatrix}.
$$

For a product state $(a, b)^T \otimes (c, d)^T$ this matrix is

$$
M = \begin{pmatrix} ac & ad \\ bc & bd \end{pmatrix}
= \begin{pmatrix} a \\ b \end{pmatrix}\begin{pmatrix} c & d \end{pmatrix},
$$

a column times a row, the outer product of the two factors. Its determinant is $ac \cdot bd - ad \cdot bc = 0$. The converse also holds, which turns the determinant into a test.

> [!THEOREM] Determinant test
> The amplitudes of a state of two qubits describe a product state exactly when $\alpha_{00}\alpha_{11} - \alpha_{01}\alpha_{10} = 0$.

> [!PROOF]
> The forward direction is the calculation above. For the converse, suppose the determinant is 0.
> 1. If the first row of $M$ is zero, then $|\psi\rangle = \alpha_{10}|10\rangle + \alpha_{11}|11\rangle = |1\rangle \otimes (\alpha_{10}|0\rangle + \alpha_{11}|1\rangle)$.
> 2. Otherwise the first row has a nonzero entry, and we look for a number $\lambda$ with (second row) $= \lambda \cdot$ (first row). When $\alpha_{00} \neq 0$, the choice $\lambda = \alpha_{10}/\alpha_{00}$ works: $\lambda\alpha_{00} = \alpha_{10}$, and $\lambda\alpha_{01} = \alpha_{10}\alpha_{01}/\alpha_{00} = \alpha_{11}$ because the determinant is 0.
> 3. If $\alpha_{00} = 0$, then $\alpha_{01} \neq 0$, and the determinant reduces to $-\alpha_{01}\alpha_{10} = 0$, so $\alpha_{10} = 0$. Take $\lambda = \alpha_{11}/\alpha_{01}$; then $\lambda\alpha_{00} = 0 = \alpha_{10}$ and $\lambda\alpha_{01} = \alpha_{11}$.
> 4. In both cases $M = (1, \lambda)^T (\alpha_{00}, \alpha_{01})$, so $|\psi\rangle = (|0\rangle + \lambda|1\rangle) \otimes (\alpha_{00}|0\rangle + \alpha_{01}|1\rangle)$. Dividing the first factor by its length and multiplying the second by the same length makes both factors unit vectors.

Here is the test on four states.

- $|\Phi^+\rangle$: $\tfrac{1}{\sqrt2}\cdot\tfrac{1}{\sqrt2} - 0 \cdot 0 = \tfrac12 \neq 0$, entangled, as the theorem showed.
- $\tfrac12(|00\rangle + |01\rangle + |10\rangle + |11\rangle)$: $\tfrac12 \cdot \tfrac12 - \tfrac12 \cdot \tfrac12 = 0$, a product. It is $|+\rangle \otimes |+\rangle$.
- $\tfrac{1}{\sqrt2}(|01\rangle + |10\rangle)$: $0 \cdot 0 - \tfrac{1}{\sqrt2}\cdot\tfrac{1}{\sqrt2} = -\tfrac12$, entangled. This is another Bell state, $|\Psi^+\rangle$.
- $\tfrac{1}{\sqrt2}(|00\rangle + |10\rangle)$: $\tfrac{1}{\sqrt2}\cdot 0 - 0 \cdot \tfrac{1}{\sqrt2} = 0$, a product. It is $|+\rangle \otimes |0\rangle$.

The second and third states show that the number of terms is no guide. Four terms can be a product, and two terms can be entangled. The test itself belongs to two qubits; for three or more qubits there are several ways to split the system and no single determinant decides, a matter for the entanglement chapter.

The program applies the test and, for each product state, rebuilds the two factors exactly as steps 1 to 4 of the proof do, then checks that their Kronecker product returns the original amplitudes.

```python title="det_test.py"
# The determinant test for two-qubit product states, with the factors recovered.
import numpy as np

r = 1 / np.sqrt(2)
states = {                                   # amplitudes (a00, a01, a10, a11)
    "Phi+":            [r, 0, 0, r],
    "(00+01+10+11)/2": [0.5, 0.5, 0.5, 0.5],
    "Psi+":            [0, r, r, 0],
    "(00+10)/sqrt2":   [r, 0, r, 0],
}

def factor(alpha, tol=1e-12):
    """Return (first, second) with first (x) second == alpha, or None if entangled."""
    M = np.array(alpha, dtype=float).reshape(2, 2)   # row = first qubit, column = second
    if abs(M[0, 0] * M[1, 1] - M[0, 1] * M[1, 0]) > tol:
        return None
    if np.allclose(M[0], 0):                         # top row zero: first qubit is |1>
        return np.array([0.0, 1.0]), M[1]
    j = 0 if abs(M[0, 0]) > tol else 1               # a nonzero entry of the top row
    return np.array([1.0, M[1, j] / M[0, j]]), M[0]  # bottom row = lambda * top row

for name, alpha in states.items():
    det = alpha[0] * alpha[3] - alpha[1] * alpha[2]
    f = factor(alpha)
    print(f"{name:16} det = {det:+.4f}  ", "entangled" if f is None else "product")
    if f is not None:
        assert np.allclose(np.kron(*f), alpha)
```

```text output-of="det_test"
Phi+             det = +0.5000   entangled
(00+01+10+11)/2  det = +0.0000   product
Psi+             det = -0.5000   entangled
(00+10)/sqrt2    det = +0.0000   product
```

<Quiz id="q4" />

## Quantum gates on two qubits {#operators}

A quantum gate that acts on one qubit of a pair still changes a vector with four entries, so on the pair it is a $4 \times 4$ matrix. Expecting a $2 \times 2$ matrix here is a common slip. The $4 \times 4$ matrix comes from the same Kronecker recipe, applied to matrices.

> [!DEFINITION] Kronecker product of two matrices
> Let $A$ be $m \times m$ and $B$ be $n \times n$. Then $A \otimes B$ has size $mn \times mn$, and its block in block row $i$ and block column $j$ is $A_{ij} B$. For $2 \times 2$ matrices,
> $$
> A \otimes B = \begin{pmatrix} A_{00} B & A_{01} B \\ A_{10} B & A_{11} B \end{pmatrix}.
> $$
> Entry by entry, $(A \otimes B)_{(i,k),(j,l)} = A_{ij} B_{kl}$, where the row pair $(i, k)$ stands for row $in + k$ and the column pair $(j, l)$ for column $jn + l$.

Take the bit flip $X$, the phase flip $Z$, the Hadamard matrix $H$ and the identity $I$ from [the matrices chapter](/matrices-as-transformations):

$$
\begin{gathered}
X = \begin{pmatrix} 0 & 1 \\ 1 & 0 \end{pmatrix},\quad
Z = \begin{pmatrix} 1 & 0 \\ 0 & -1 \end{pmatrix},\\
H = \tfrac{1}{\sqrt2}\begin{pmatrix} 1 & 1 \\ 1 & -1 \end{pmatrix}.
\end{gathered}
$$

Applying the block rule gives

$$
X \otimes I = \begin{pmatrix} 0 & I \\ I & 0 \end{pmatrix}
= \begin{pmatrix} 0&0&1&0 \\ 0&0&0&1 \\ 1&0&0&0 \\ 0&1&0&0 \end{pmatrix},
$$

$$
I \otimes X = \begin{pmatrix} X & 0 \\ 0 & X \end{pmatrix}
= \begin{pmatrix} 0&1&0&0 \\ 1&0&0&0 \\ 0&0&0&1 \\ 0&0&1&0 \end{pmatrix},
$$

$Z \otimes Z = \mathrm{diag}(1, -1, -1, 1)$, and

$$
H \otimes H = \frac12\begin{pmatrix} 1&1&1&1 \\ 1&-1&1&-1 \\ 1&1&-1&-1 \\ 1&-1&-1&1 \end{pmatrix}.
$$

Check that $X \otimes I$ flips the first qubit. Applied to $|00\rangle = (1, 0, 0, 0)^T$ it returns its first column, $(0, 0, 1, 0)^T = |10\rangle$: the first qubit flipped and the second is still 0. In the same way $I \otimes X$ flips the second qubit.

> [!THEOREM] Mixed product rule
> $(A \otimes B)(u \otimes v) = Au \otimes Bv$, and for matrices, $(A \otimes B)(C \otimes D) = AC \otimes BD$.

> [!PROOF]
> Entry $(i, k)$ of the left side of the first rule is
> $$
> \begin{aligned}
> &\sum_{j,l} A_{ij} B_{kl}\, u_j v_l\\
> &\quad= \Big(\sum_j A_{ij} u_j\Big)\Big(\sum_l B_{kl} v_l\Big)\\
> &\quad= (Au)_i\,(Bv)_k ,
> \end{aligned}
> $$
> which is entry $(i, k)$ of $Au \otimes Bv$. Column $(j, l)$ of $C \otimes D$ is the product of column $j$ of $C$ and column $l$ of $D$, so applying the first rule column by column gives the second.

Three facts follow, and circuits rely on all of them.

1. Quantum gates on different qubits commute: $(A \otimes I)(I \otimes B) = A \otimes B = (I \otimes B)(A \otimes I)$. That is why a circuit diagram can draw them in the same column.
2. The adjoint splits: $(A \otimes B)^\dagger = A^\dagger \otimes B^\dagger$, since conjugate-transposing swaps $(i, k)$ with $(j, l)$ in both factors at once.
3. A tensor product of unitaries is unitary: $(A \otimes B)^\dagger(A \otimes B) = A^\dagger A \otimes B^\dagger B = I \otimes I = I_4$.

**CNOT.** The controlled-NOT gate flips the second qubit, the target, exactly when the first qubit, the control, is 1. It sends $|00\rangle \mapsto |00\rangle$, $|01\rangle \mapsto |01\rangle$, $|10\rangle \mapsto |11\rangle$ and $|11\rangle \mapsto |10\rangle$. The columns of its matrix are these images:

$$
\mathrm{CNOT} = \begin{pmatrix} 1&0&0&0 \\ 0&1&0&0 \\ 0&0&0&1 \\ 0&0&1&0 \end{pmatrix}
= \begin{pmatrix} I & 0 \\ 0 & X \end{pmatrix}.
$$

In Dirac notation, $\mathrm{CNOT} = |0\rangle\langle 0| \otimes I + |1\rangle\langle 1| \otimes X$: if the control is 0 do nothing to the target, if it is 1 apply $X$. This is a sum of two Kronecker products, and no single $A \otimes B$ equals it. Every $2 \times 2$ block of $A \otimes B$ is a multiple $A_{ij}B$ of the same matrix $B$, but the top-left block of CNOT is $I$ and the bottom-right block is $X$, and no number turns $I$ into $X$. Not every two-qubit quantum gate is a product of one-qubit gates.

This matters because the mixed product rule says a product of one-qubit quantum gates turns a product state into a product state: $(A \otimes B)(u \otimes v) = Au \otimes Bv$. One-qubit gates alone can never create entanglement. Making it takes a gate that is not a product, such as CNOT.

![Two horizontal wires with time flowing from left to right; the upper wire carries qubit one and the lower wire qubit two, and both begin in ket 0. The upper wire passes through a box H, then a filled control dot joined by a vertical line to a target circle with a plus on the bottom wire. Dashed lines mark three moments with the state written under each: ket 00 at the start, (ket 00 plus ket 10) over root 2 after H, and (ket 00 plus ket 11) over root 2, which equals Phi plus, at the end.](figures/bell-circuit.svg)

*Figure 2. H followed by CNOT turns the product state |00⟩ into the entangled Bell state.*

Follow Figure 2. Both qubits start in $|0\rangle$. Applying $H \otimes I$ makes $|+\rangle \otimes |0\rangle = \tfrac{1}{\sqrt2}(|00\rangle + |10\rangle)$, still a product. CNOT leaves $|00\rangle$ alone and turns $|10\rangle$ into $|11\rangle$, so the output is $\tfrac{1}{\sqrt2}(|00\rangle + |11\rangle) = |\Phi^+\rangle$. The input was a product and the output is not.

```python title="gates.py"
# Two-qubit gates as Kronecker products of 2x2 matrices, and CNOT making Phi+.
import numpy as np

I = np.eye(2)
X = np.array([[0, 1], [1, 0]])
Z = np.array([[1, 0], [0, -1]])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
P0, P1 = np.diag([1, 0]), np.diag([0, 1])             # |0><0| and |1><1|
CNOT = np.kron(P0, I) + np.kron(P1, X)

def rows(M):
    return " ".join("(" + " ".join(f"{x:g}" for x in r) + ")" for r in M)

print("X(x)I:  ", rows(np.kron(X, I)))
print("I(x)X:  ", rows(np.kron(I, X)))
print("Z(x)Z diagonal:", np.diag(np.kron(Z, Z)).tolist())
print("2 H(x)H:", rows(np.rint(2 * np.kron(H, H)).astype(int)))
print("CNOT:   ", rows(CNOT))

ket0 = np.array([1, 0])
HI, IH = np.kron(H, I), np.kron(I, H)
assert np.allclose(HI @ IH, IH @ HI) and np.allclose(HI @ IH, np.kron(H, H))
assert np.allclose(HI @ np.kron(ket0, ket0), np.kron(H @ ket0, ket0))   # mixed product rule
U = np.kron(H, X)
print("H(x)X is unitary:", np.allclose(U.conj().T @ U, np.eye(4)))
print("CNOT (H(x)I) |00> =", [round(float(x), 4) for x in CNOT @ HI @ np.kron(ket0, ket0)])
```

```text output-of="gates"
X(x)I:   (0 0 1 0) (0 0 0 1) (1 0 0 0) (0 1 0 0)
I(x)X:   (0 1 0 0) (1 0 0 0) (0 0 0 1) (0 0 1 0)
Z(x)Z diagonal: [1, -1, -1, 1]
2 H(x)H: (1 1 1 1) (1 -1 1 -1) (1 1 -1 -1) (1 -1 -1 1)
CNOT:    (1 0 0 0) (0 1 0 0) (0 0 0 1) (0 0 1 0)
H(x)X is unitary: True
CNOT (H(x)I) |00> = [0.7071, 0.0, 0.0, 0.7071]
```

The last line is $|\Phi^+\rangle$, with $\tfrac{1}{\sqrt2} \approx 0.7071$ on $|00\rangle$ and $|11\rangle$.

<Quiz id="q5" />

## Three qubits and beyond {#n-qubits}

Nothing new is needed for more qubits. Three qubits have the 8 basis kets $|abc\rangle = |a\rangle \otimes |b\rangle \otimes |c\rangle$, from $|000\rangle$ to $|111\rangle$, and $|abc\rangle$ has its 1 at position $4a + 2b + c$. Brackets are unnecessary in a triple product, because $(u \otimes v) \otimes w$ and $u \otimes (v \otimes w)$ both have the entry $u_i v_j w_k$ at the same position. The tensor product is associative.

A state of $n$ qubits is a unit vector with $2^n$ amplitudes, one for each string $x$ of $n$ bits:

$$
|\psi\rangle = \sum_{x \in \{0,1\}^n} \alpha_x |x\rangle, \qquad \sum_x |\alpha_x|^2 = 1 .
$$

The string $x$, read as a binary number with its leftmost bit most significant, is the position of $\alpha_x$ in the column.

A quantum gate $A$ on qubit $k$ alone is the product with $A$ in slot $k$ and identities everywhere else,

$$
I \otimes \cdots \otimes I \otimes A \otimes I \otimes \cdots \otimes I ,
$$

a $2^n \times 2^n$ matrix. On 10 qubits a one-qubit operation is a $1024 \times 1024$ matrix, although a simulator never builds it: it applies $A$ to the pairs of amplitudes that differ only in bit $k$.

The most used many-qubit operation is $H^{\otimes n}$, $H$ applied to every qubit. Since $H|0\rangle = |+\rangle = \tfrac{1}{\sqrt2}(|0\rangle + |1\rangle)$, the mixed product rule gives

$$
\begin{aligned}
H^{\otimes n}|0\cdots 0\rangle &= (H|0\rangle) \otimes \cdots \otimes (H|0\rangle)\\
&= |+\rangle^{\otimes n} = 2^{-n/2} \sum_{x \in \{0,1\}^n} |x\rangle .
\end{aligned}
$$

To see the last step, multiply out the $n$ brackets $\tfrac{1}{\sqrt2}(|0\rangle + |1\rangle)$. Each term picks $|0\rangle$ or $|1\rangle$ from every bracket, so there is one term per string, each with coefficient $(\tfrac{1}{\sqrt2})^n$. For three qubits every one of the 8 amplitudes is $1/\sqrt8 \approx 0.3536$. This uniform superposition has $2^n$ terms and is still a product state, so a large number of terms does not mean entanglement here either. Many quantum algorithms begin with exactly this state.

<details><summary>Full program: an operation on one qubit of many, and H on every qubit</summary>

```python title="nqubits.py"
# A gate on qubit k of n qubits, and H on every qubit applied to |00...0>.
from functools import reduce
import numpy as np

I = np.eye(2)
X = np.array([[0, 1], [1, 0]])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)

def kron_all(items):
    return reduce(np.kron, items)

def on_qubit(A, k, n):
    """A on qubit k (k = 0 is the leftmost symbol, the top wire), I on the others."""
    return kron_all([A if j == k else I for j in range(n)])

u, v, w = np.array([1, 2]), np.array([3, -1]), np.array([0.5, 2])
assert np.allclose(np.kron(np.kron(u, v), w), np.kron(u, np.kron(v, w)))   # no brackets needed

n = 3
zero = kron_all([np.array([1.0, 0.0])] * n)                                 # |000>
print("X on qubit 1 sends |000> to", format(int(np.argmax(on_qubit(X, 1, n) @ zero)), "03b"))
state = kron_all([H] * n) @ zero
print("H(x)H(x)H |000> =", " ".join(f"{x:.4f}" for x in state))
print(f"1/sqrt(8) = {1 / np.sqrt(8):.4f}")
layers = on_qubit(H, 0, n) @ on_qubit(H, 1, n) @ on_qubit(H, 2, n)
print("one H at a time gives the same matrix:", np.allclose(layers, kron_all([H] * n)))
print("H on qubit 4 of 10 has shape", on_qubit(H, 4, 10).shape)
```

```text output-of="nqubits"
X on qubit 1 sends |000> to 010
H(x)H(x)H |000> = 0.3536 0.3536 0.3536 0.3536 0.3536 0.3536 0.3536 0.3536
1/sqrt(8) = 0.3536
one H at a time gives the same matrix: True
H on qubit 4 of 10 has shape (1024, 1024)
```

</details>

## The price of writing it down {#memory}

A state of $n$ qubits has $2^n$ complex amplitudes. A computer stores a complex number as two 64-bit floating-point numbers, 16 bytes, so writing the state down takes $16 \cdot 2^n$ bytes. In the table, memory is counted in multiples of 1024, so 16 kB means $16 \cdot 2^{10}$ bytes.

| Qubits | Amplitudes | Memory | For scale |
|---|---|---|---|
| 10 | 1024 | 16 kB | a page of text |
| 20 | $1.0 \times 10^6$ | 16 MB | a phone photo |
| 30 | $1.1 \times 10^9$ | 16 GB | fills a laptop |
| 40 | $1.1 \times 10^{12}$ | 16 TB | needs a big server |
| 50 | $1.1 \times 10^{15}$ | 16 PB | too much for any supercomputer |
| 60 | $1.2 \times 10^{18}$ | 16 EB | over 1000 times what the biggest machines of 2026 hold |
| 300 | $2.0 \times 10^{90}$ | | exceeds the roughly $10^{80}$ atoms of the observable universe |

Each extra qubit doubles the memory, and every ten qubits multiply it by $2^{10} = 1024$, roughly a thousand. For 30 qubits the amplitudes need $2^{30} \times 16 = 16 \cdot 2^{30}$ bytes, which is 16 GB. One caution about units: the table follows the common habit of writing GB for $2^{30}$ bytes (strictly GiB), and $16 \cdot 2^{30}$ bytes is about 17.18 billion bytes, so a source that counts in powers of 1000 will print slightly larger numbers.

![A plot of memory in bytes on a logarithmic axis, from 1 byte to a zettabyte with ticks at kB, MB, GB, TB, PB and EB, against the number of qubits n from 0 to 64. The line 16 times 2 to the n bytes rises straight across the plot. A dashed green line at 16 GB, labelled laptop, meets it at n = 30. A dashed orange line at about 13 PB, labelled largest supercomputers, meets it near n = 49.5.](figures/memory-plot.svg)

*Figure 3. On a logarithmic axis, doubling at every step is a straight line. It crosses a laptop's memory at 30 qubits and the largest machines just before 50.*

The orange line in Figure 3 sits at about 13 PB, the order of the total memory of the largest supercomputers in 2026. The state of 50 qubits no longer fits, and from there each extra qubit doubles a cost that is already out of reach. The program prints the table's numbers.

```python title="memory.py"
# Memory to write down the state of n qubits: 2**n complex amplitudes, 16 bytes each.
UNITS = ["bytes", "kB", "MB", "GB", "TB", "PB", "EB"]

def human(nbytes):
    """Write a byte count with prefixes that step by 1024."""
    i = 0
    while nbytes >= 1024 and i < len(UNITS) - 1:
        nbytes /= 1024
        i += 1
    return f"{nbytes:g} {UNITS[i]}"

for n in [10, 20, 30, 31, 40, 50, 60]:
    amps = 2 ** n
    print(f"{n:3} qubits  {amps:.3e} amplitudes  {human(16 * amps)}")

big = 2 ** 300
print(f"300 qubits  {big:.3e} amplitudes ({len(str(big))} decimal digits)")
print(f"16 GB in decimal: {16 * 2 ** 30 / 1e9:.2f} billion bytes")
```

```text output-of="memory"
 10 qubits  1.024e+03 amplitudes  16 kB
 20 qubits  1.049e+06 amplitudes  16 MB
 30 qubits  1.074e+09 amplitudes  16 GB
 31 qubits  2.147e+09 amplitudes  32 GB
 40 qubits  1.100e+12 amplitudes  16 TB
 50 qubits  1.126e+15 amplitudes  16 PB
 60 qubits  1.153e+18 amplitudes  16 EB
300 qubits  2.037e+90 amplitudes (91 decimal digits)
16 GB in decimal: 17.18 billion bytes
```

**Who pays the $2^n$.** The exponential is the cost to a classical computer of describing the state, simulating it or predicting what it will do. Nature does not pay it. Fifty atoms held in a trap are simply in their joint state, and no table of $2^{50}$ numbers is kept anywhere. A quantum computer works in the gap between describing a system and being one, which makes it a powerful resource but a subtle one. Two limits come with it. The amplitudes cannot be read out: measuring $n$ qubits returns one string of $n$ bits and destroys the rest of the state, and the interference chapters show how algorithms work around this. And entanglement by itself does not guarantee a speed-up, a point the chapter on the limits of quantum computing returns to.

A common misreading of the table is that $n$ qubits store $2^n$ bits. They do not. Holevo's theorem, published by Alexander Holevo in 1973, says that $n$ qubits can carry at most $n$ bits of classical information that a receiver can retrieve, however the qubits are prepared and however they are measured. Describing a state of $n$ qubits takes exponentially many numbers, which is what makes simulation hard, but it gives no exponential memory.

<Quiz id="q6" />

<Quiz id="q7" />

## Looking at one part of a whole {#marginals}

Often we care about one part of a larger system. Classically, the distribution of the first bit alone, its **marginal**, comes from summing the joint probabilities over the second bit:

$$
p_0 = P_{00} + P_{01}, \qquad p_1 = P_{10} + P_{11} .
$$

For a product distribution $\vec p \otimes \vec q$ the marginal gives back the original vector, since $P_{00} + P_{01} = p_0 q_0 + p_0 q_1 = p_0(q_0 + q_1) = p_0$.

Knowing both marginals is not enough to recover the joint distribution, though. Compare a correlated pair of bits that always agree, $(\tfrac12, 0, 0, \tfrac12)$, with an independent pair of fair bits, $(\tfrac14, \tfrac14, \tfrac14, \tfrac14)$. In both, the first bit has marginal $(\tfrac12 + 0,\ 0 + \tfrac12) = (\tfrac12, \tfrac12)$ in the correlated case and $(\tfrac14 + \tfrac14,\ \tfrac14 + \tfrac14) = (\tfrac12, \tfrac12)$ in the independent case, and the second bit behaves the same way. Each bit on its own is a fair coin in both, yet the correlated pair never disagrees while the independent pair disagrees half the time. The marginals have lost the correlation, so identical marginals are no evidence of independence.

![Two tables of joint probabilities, rows for bit a and columns for bit b, each with a row of column sums and a column of row sums. Left, titled Correlated: 1/2 in the cells where a equals b, 0 in the other two. Right, titled Independent: 1/4 in every cell. Every row sum and column sum in both tables is 1/2.](figures/marginal-tables.svg)

*Figure 4. Different joint distributions, identical marginals.*

The quantum version works the same way through the Born rule. If we measure only the first qubit, the probability of reading 0 is the total probability of all outcomes whose first bit is 0:

$$
\Pr[\text{first qubit} = 0] = |\alpha_{00}|^2 + |\alpha_{01}|^2 .
$$

For $|\Phi^+\rangle$ this is $|\tfrac{1}{\sqrt2}|^2 + 0 = \tfrac12$, and the second qubit gives $\tfrac12$ in the same way. Each qubit alone looks like a fair coin, while measuring both always gives agreement, 00 or 11. Perfect agreement together with parts that look random on their own is the typical signature of entanglement. In this one measurement $|\Phi^+\rangle$ looks just like the correlated coins of Figure 4; the difference shows up when the qubits are measured in other bases, which the entanglement chapter takes up. What happens to the second qubit after only the first has been measured is a postulate of quantum mechanics, stated in the postulates chapter. The quantum analogue of a marginal, a description of one qubit on its own, is called the partial trace and also arrives with entanglement.

The description cost depends on entanglement too. A product state of $n$ qubits needs only 2 numbers per qubit, $2n$ in all, against $2^n$ for a general state: for 50 qubits, 100 numbers instead of about $1.1 \times 10^{15}$.

> [!DEEPER] Going deeper
> The $2^n$ is a worst case. Many states that matter in physics and chemistry carry limited entanglement, and they compress. A matrix product state stores an $n$-qubit state as a chain of small matrices, one per qubit, whose size grows with the entanglement across each cut of the chain rather than with $2^n$. Methods of this kind, called tensor networks, are among the most used tools for simulating quantum systems on ordinary machines, and they are used to test claims of quantum advantage: when an experiment produces states with little entanglement, a tensor network can often reproduce its results on ordinary computers. They are not a universal escape. States with a lot of entanglement across every cut do not compress, and for those the full $2^n$ returns.

<details><summary>Full program: marginals, and one qubit of Φ⁺</summary>

```python title="marginals.py"
# Marginals of joint distributions, and the first qubit of Phi+.
from fractions import Fraction as F
import numpy as np

def marginals(P):
    """P = (P00, P01, P10, P11). Return the distributions of the first and second bit."""
    first = [P[0] + P[1], P[2] + P[3]]       # sum over the second bit
    second = [P[0] + P[2], P[1] + P[3]]      # sum over the first bit
    return first, second

show = lambda xs: "(" + ", ".join(str(x) for x in xs) + ")"
h, q = F(1, 2), F(1, 4)
corr, ind = [h, 0, 0, h], [q, q, q, q]
for name, P in [("correlated", corr), ("independent", ind)]:
    a, b = marginals(P)
    print(f"{name:12} first bit {show(a)}  second bit {show(b)}")
print("the two joint vectors are equal:", corr == ind)

p, s = [F(1, 3), F(2, 3)], [F(3, 4), F(1, 4)]
print("first-bit marginal of p (x) s equals p:", marginals([x * y for x in p for y in s])[0] == p)

phi = np.array([1, 0, 0, 1]) / np.sqrt(2)                # Phi+
pr = np.abs(phi) ** 2
print(f"Pr[first qubit = 0] = {pr[0] + pr[1]:.4f}   Pr[second qubit = 0] = {pr[0] + pr[2]:.4f}")
print(f"Pr[the two qubits disagree] = {pr[1] + pr[2]:.4f}")
```

```text output-of="marginals"
correlated   first bit (1/2, 1/2)  second bit (1/2, 1/2)
independent  first bit (1/2, 1/2)  second bit (1/2, 1/2)
the two joint vectors are equal: False
first-bit marginal of p (x) s equals p: True
Pr[first qubit = 0] = 0.5000   Pr[second qubit = 0] = 0.5000
Pr[the two qubits disagree] = 0.0000
```

</details>

<Quiz id="q8" />

## A last exercise {#exercise}

Take the two-qubit state

$$
|\psi\rangle = \tfrac12\big(|00\rangle + i|01\rangle + |10\rangle + i|11\rangle\big).
$$

Decide whether it is a product state and, if it is, find the factors. Find the probability that the first qubit reads 0. Then apply CNOT and decide whether the result is entangled.

> [!SOLUTION] Show solution
> 1. The determinant is $\alpha_{00}\alpha_{11} - \alpha_{01}\alpha_{10} = \tfrac12 \cdot \tfrac{i}{2} - \tfrac{i}{2} \cdot \tfrac12 = 0$, so the state is a product.
> 2. The first row of $M$ is $(\tfrac12, \tfrac{i}{2})$ and the second row equals it, so $\lambda = \alpha_{10}/\alpha_{00} = 1$ and
>    $$
>    \begin{aligned}
>    |\psi\rangle &= (|0\rangle + |1\rangle) \otimes \tfrac12(|0\rangle + i|1\rangle)\\
>    &= |+\rangle \otimes \tfrac{1}{\sqrt2}(|0\rangle + i|1\rangle).
>    \end{aligned}
>    $$
>    Multiplying out the brackets returns the four terms of $|\psi\rangle$.
> 3. $\Pr[\text{first qubit} = 0] = |\tfrac12|^2 + |\tfrac{i}{2}|^2 = \tfrac14 + \tfrac14 = \tfrac12$, as it must be for the factor $|+\rangle$.
> 4. CNOT swaps $|10\rangle$ and $|11\rangle$ and leaves the other two alone, giving $\tfrac12\big(|00\rangle + i|01\rangle + i|10\rangle + |11\rangle\big)$.
> 5. Its determinant is $\tfrac12 \cdot \tfrac12 - \tfrac{i}{2} \cdot \tfrac{i}{2} = \tfrac14 + \tfrac14 = \tfrac12 \neq 0$, so the output is entangled. CNOT entangled the pair because the control was in the superposition $|+\rangle$ and the target $\tfrac{1}{\sqrt2}(|0\rangle + i|1\rangle)$ is changed by $X$. A control in $|0\rangle$ or $|1\rangle$ would leave a product state, and so would a target in $|+\rangle$, which $X$ leaves unchanged.

The mathematics of many qubits is now in place: vectors, matrices, probabilities and the tensor product that joins them. The next chapter asks why physics needed any of it, starting with the experiments that [classical physics could not explain](/why-classical-physics-failed).

## Sources {#sources}

- A. S. Holevo, "Bounds for the quantity of information transmitted by a quantum communication channel", *Problems of Information Transmission* 9(3), 1973, pages 177-183.
- M. A. Nielsen and I. L. Chuang, *Quantum Computation and Quantum Information*, 10th anniversary edition, Cambridge University Press, 2010, chapter 2 (tensor products and composite systems) and chapter 4 (CNOT and multi-qubit quantum gates).
- IBM Quantum documentation, "Bit-ordering in the Qiskit SDK", for the right-to-left qubit numbering.
