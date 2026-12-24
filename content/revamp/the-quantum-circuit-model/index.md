---
title: "The Quantum Circuit Model"
slug: "the-quantum-circuit-model"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to read a quantum circuit and turn it into a matrix, the standard gate library, controlled gates and the Toffoli gate built from CNOTs, universal gate sets and the T-count, oracles and uncomputation, deferred measurement, why Clifford circuits are easy to simulate, and what the class BQP says about speed-up."
tags: [quantum-computing, quantum-circuits, cnot, toffoli, universality, solovay-kitaev, oracles, gottesman-knill, bqp]
series: "quantum-computing"
series_order: 21
teaches: [qc-circuit-diagrams, qc-circuit-matrix-order, qc-gate-library, qc-swap-and-cz, qc-controlled-gates, qc-circuit-identities, qc-pauli-propagation, qc-toffoli-decomposition, qc-t-count, qc-universal-gate-sets, qc-solovay-kitaev, qc-uncomputation-and-interference, qc-bit-oracle, qc-query-complexity, qc-deferred-measurement, qc-clifford-group, qc-gottesman-knill, qc-bqp]
mentions: [qc-qubit-ordering-convention, qc-cnot-gate, qc-gates-as-rotations, qc-euler-decomposition, qc-pauli-matrices, qc-toffoli-universality, qc-bennett-uncomputation, qc-phase-kickback, qc-phase-oracle, qc-bpp, qc-p-and-np, qc-bell-states, qc-density-matrix, qc-stabiliser-codes]
prerequisites: [tensor-products-and-many-qubits, the-bloch-sphere, randomness-and-reversible-computing, superposition-and-interference, what-makes-a-problem-hard, quantum-error-correction]
merged_from: []
---

Every algorithm in the rest of this series is written as a quantum circuit: a few wires, a row of quantum gates, and measurements at the end. This chapter teaches that language. It shows how to read a diagram and turn it into a matrix, collects the standard gates and the identities between them, and asks how few kinds of gate a machine needs. It then covers how a classical function gets inside a quantum computer as an oracle, why measurements can always be moved to the end, why some circuits full of entanglement are still easy to simulate, and what the class BQP says about quantum speed-up.

**Prerequisites:** the [qubit ordering convention](/tensor-products-and-many-qubits#kronecker) and [two-qubit quantum gates](/tensor-products-and-many-qubits#operators), [gates as rotations](/the-bloch-sphere#rotations) and the [Euler decomposition](/the-bloch-sphere#euler), [reversible gates and uncomputation](/randomness-and-reversible-computing#garbage), [phase kickback](/superposition-and-interference#kickback), and [P and NP](/what-makes-a-problem-hard#p-and-np).

## Reading a circuit diagram {#reading}

A circuit diagram is a score for qubits. Each horizontal line, called a wire, is one qubit, and time runs from left to right. A box on one wire is a one-qubit gate. A quantum gate on two qubits is drawn with a symbol on each wire and a vertical line joining them. A meter is a measurement in the computational basis; after it the wire carries a classical bit, which is drawn as a double line.

![A circuit on two wires labelled q0 and q1, each starting in the state 0. In step 1 a box H sits on q0. In step 2 a CNOT has its control dot on q0 and its target circle on q1. In step 3 a box T sits on q0 and a box X on q1 in the same column. Each wire then enters a meter and continues as a double line. Below, the circuit's matrix is written as T tensor X, times CNOT, times H tensor I, acting on the ket 00, with a note that the matrix reads from right to left.](figures/circuit-e1.svg)

*Figure 1. A two-qubit circuit and its matrix. The quantum gate applied first stands rightmost in the product.*

To turn a picture into algebra you need the ordering convention, and this series uses the one from the [tensor-product chapter](/tensor-products-and-many-qubits#kronecker). The top wire is $q_0$. It is the left factor of every tensor product and the most significant bit of every basis label:

$$
\ket{q_0 q_1} = \ket{q_0} \otimes \ket{q_1},
$$

with the basis states $\ket{00}, \ket{01}, \ket{10}, \ket{11}$ as the unit columns in that order. Acting with $A$ on $q_0$ while $q_1$ is left alone is the $4 \times 4$ matrix $A \otimes I$; acting with $B$ on $q_1$ only gives $I \otimes B$; and one-qubit quantum gates stacked in a single column combine into $A \otimes B$.

The order of a product is the part that trips people up. If a circuit applies $U_1$ and then $U_2$, the state becomes $U_2 (U_1 \ket{\psi})$, so its matrix is $U_2 U_1$. The circuit reads left to right and the matrix reads right to left. For Figure 1 the state just before the meters is

$$
(T \otimes X)\, \mathrm{CNOT}\, (H \otimes I)\, \ket{00}.
$$

By hand: $H \otimes I$ gives $(\ket{00} + \ket{10})/\sqrt{2}$; the CNOT flips $q_1$ in the second term, giving the Bell state $(\ket{00} + \ket{11})/\sqrt{2}$; then $T \otimes X$ flips $q_1$ in both terms and puts the phase $e^{i\pi/4}$ on the term with $q_0 = 1$:

$$
\frac{1}{\sqrt{2}}\left(\ket{01} + e^{i\pi/4}\ket{10}\right).
$$

The measurement gives 01 or 10, each with probability $\tfrac{1}{2}$. The phase from $T$ is real but invisible to this measurement. The program below builds the same matrix with NumPy. Like every program in this series it is a small model written for learning; real work uses an established quantum software library.

```python title="circuit.py"
import numpy as np

I2 = np.eye(2)
X = np.array([[0, 1], [1, 0]])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
T = np.diag([1, np.exp(1j * np.pi / 4)])
P0, P1 = np.diag([1, 0]), np.diag([0, 1])        # |0><0| and |1><1|

# q0 is the top wire and the left factor of every Kronecker product
CNOT = np.kron(P0, I2) + np.kron(P1, X)          # control q0, target q1
U = np.kron(T, X) @ CNOT @ np.kron(H, I2)        # the first gate sits rightmost

psi = U @ np.array([1, 0, 0, 0])                 # start in |00>
for i, a in enumerate(psi):
    if abs(a) > 1e-12:
        z = complex(round(a.real, 4) + 0.0, round(a.imag, 4) + 0.0)
        print(f"|{i:02b}>  amplitude {z:.4f}  probability {abs(a)**2:.2f}")

# The same physical CNOT when the top wire is the LEAST significant bit
CNOT_other = np.kron(I2, P0) + np.kron(X, P1)
print("this chapter's CNOT:")
print(CNOT.real.astype(int))
print("top wire least significant:")
print(CNOT_other.real.astype(int))
```

```text output-of="circuit"
|01>  amplitude 0.7071+0.0000j  probability 0.50
|10>  amplitude 0.5000+0.5000j  probability 0.50
this chapter's CNOT:
[[1 0 0 0]
 [0 1 0 0]
 [0 0 0 1]
 [0 0 1 0]]
top wire least significant:
[[1 0 0 0]
 [0 0 0 1]
 [0 0 1 0]
 [0 1 0 0]]
```

The amplitude $0.5 + 0.5i$ is $e^{i\pi/4}/\sqrt{2}$. The last two matrices describe one and the same physical CNOT, control on the top wire. Some software, Qiskit for example, numbers qubits from the right, so the top wire $q_0$ carries the lowest-order bit and its ket $\ket{q_1 q_0}$ is this chapter's $\ket{q_0 q_1}$. Under that convention the CNOT's matrix has its rows and columns permuted. Neither convention is wrong, but mixing them gives wrong answers, and many reports that a simulator "gives the wrong result" come down to this. Before trusting a matrix in a paper or a library, find the sentence that fixes the qubit order.

<Quiz id="q1" />

## The library of quantum gates {#gate-library}

A handful of one-qubit quantum gates have names, and the same names appear in every paper. The [Bloch-sphere chapter](/the-bloch-sphere#rotations) showed that every one-qubit gate is, up to a global phase, a rotation of the sphere. The table lists each named gate with its matrix and its rotation.

| Name | Matrix | Rotation |
|---|---|---|
| $X$ | $\begin{pmatrix} 0 & 1\\ 1 & 0 \end{pmatrix}$ | $\pi$ about $x$ |
| $Y$ | $\begin{pmatrix} 0 & -i\\ i & 0 \end{pmatrix}$ | $\pi$ about $y$ |
| $Z$ | $\begin{pmatrix} 1 & 0\\ 0 & -1 \end{pmatrix}$ | $\pi$ about $z$ |
| $H$ | $\frac{1}{\sqrt{2}}\begin{pmatrix} 1 & 1\\ 1 & -1 \end{pmatrix}$ | $\pi$ about $\frac{x+z}{\sqrt{2}}$ |
| $S$ | $\begin{pmatrix} 1 & 0\\ 0 & i \end{pmatrix}$ | $\pi/2$ about $z$ |
| $T$ | $\begin{pmatrix} 1 & 0\\ 0 & e^{i\pi/4} \end{pmatrix}$ | $\pi/4$ about $z$ |

The rotations by an arbitrary angle $\theta$ complete the set:

$$
\begin{aligned}
R_x(\theta) &= \begin{pmatrix} \cos\frac{\theta}{2} & -i\sin\frac{\theta}{2}\\ -i\sin\frac{\theta}{2} & \cos\frac{\theta}{2} \end{pmatrix},\\[4pt]
R_y(\theta) &= \begin{pmatrix} \cos\frac{\theta}{2} & -\sin\frac{\theta}{2}\\ \sin\frac{\theta}{2} & \cos\frac{\theta}{2} \end{pmatrix},\\[4pt]
R_z(\theta) &= \begin{pmatrix} e^{-i\theta/2} & 0\\ 0 & e^{i\theta/2} \end{pmatrix}.
\end{aligned}
$$

All of these matrices are unitary. If you meet a quantum gate you do not remember, check $U^\dagger U = I$ before using it. The phase gates are powers of one another: $T^2 = \mathrm{diag}(1, e^{i\pi/2}) = S$ and $S^2 = Z$. For historical reasons $T$ is also called the $\pi/8$ gate, because $T = e^{i\pi/8}\,\mathrm{diag}(e^{-i\pi/8}, e^{i\pi/8})$, which puts $\pi/8$ on the diagonal once a global phase is taken out. It still rotates the sphere by $\pi/4$.

**Two-qubit gates.** The CNOT from the [tensor-product chapter](/tensor-products-and-many-qubits#operators) maps $\ket{c}\ket{t}$ to $\ket{c}\ket{t \oplus c}$. With the control on top its matrix is the identity block followed by an $X$ block, as the program printed. Two more two-qubit quantum gates appear constantly.

The **controlled-Z** gate applies the quantum gate $Z$ to the target when the control is 1. Since $Z\ket{t} = (-1)^t\ket{t}$, it multiplies $\ket{c}\ket{t}$ by $(-1)^{ct}$, so only $\ket{11}$ changes sign:

$$
\mathrm{CZ} = \mathrm{diag}(1, 1, 1, -1).
$$

The product $ct$ does not care which bit is which, so CZ has no preferred control. It is drawn as two dots joined by a line.

The two-qubit quantum gate **SWAP** maps $\ket{a}\ket{b}$ to $\ket{b}\ket{a}$. Three CNOTs make it, with the middle one pointing upwards. Follow a basis state: the first CNOT gives $\ket{a}\ket{a \oplus b}$, the second, controlled by the bottom wire, gives $\ket{a \oplus a \oplus b}\ket{a \oplus b} = \ket{b}\ket{a \oplus b}$, and the third gives $\ket{b}\ket{a \oplus b \oplus b} = \ket{b}\ket{a}$. A circuit that is right on the four basis states is right on every superposition of them, by linearity.

![Three circuit identities, one per row. Top row: the SWAP symbol, two crosses joined by a line, equals three CNOTs in a row with the control on the top wire, then on the bottom wire, then on the top wire again. Middle row: the controlled-Z, two dots joined by a line, equals a CNOT with control on top whose target wire has an H box before it and an H box after it. Bottom row: a CNOT with its control on the bottom wire equals a CNOT with its control on top, surrounded by H boxes on both wires before and after.](figures/identities.svg)

*Figure 2. SWAP from three CNOTs, CZ from a CNOT and two Hadamards, and a CNOT turned upside down by four Hadamards.*

**Controlled-U.** For any one-qubit quantum gate $U$, the controlled gate applies $U$ to the target exactly when the control is 1:

$$
C(U) = \ket{0}\!\bra{0} \otimes I + \ket{1}\!\bra{1} \otimes U = \begin{pmatrix} I & 0\\ 0 & U \end{pmatrix}.
$$

It is unitary whenever $U$ is. The two projectors are orthogonal and add up to $I$, so the cross terms of $C(U)^\dagger C(U)$ vanish and what is left is $\ket{0}\!\bra{0} \otimes I + \ket{1}\!\bra{1} \otimes U^\dagger U = I$. CNOT is $C(X)$ and CZ is $C(Z)$.

<Quiz id="q2" />

## Controlled operations from CNOTs {#controlled-u}

A real device offers a fixed menu: arbitrary one-qubit quantum gates and one kind of entangling two-qubit gate, as the [hardware chapter](/building-a-quantum-computer) described. A controlled-$U$ for an arbitrary $U$ must be built from that menu, and it takes only two CNOTs.

Start from the Euler decomposition $U = e^{i\alpha} R_z(\beta) R_y(\gamma) R_z(\delta)$ and define three one-qubit quantum gates

$$
\begin{aligned}
A &= R_z(\beta)\, R_y(\gamma/2),\\
B &= R_y(-\gamma/2)\, R_z\big(-(\delta+\beta)/2\big),\\
C &= R_z\big((\delta-\beta)/2\big).
\end{aligned}
$$

Their product $ABC$ is the identity: the two $R_y$ factors cancel, and the three $z$-angles add up to $\beta - (\delta+\beta)/2 + (\delta-\beta)/2 = 0$. The other product we need uses two facts: $X R_y(\theta) X = R_y(-\theta)$ and $X R_z(\theta) X = R_z(-\theta)$. Conjugating by $X$ reverses the rotations inside $B$, and the angles then add up to

$$
A X B X C = R_z(\beta)\, R_y(\gamma)\, R_z(\delta) = e^{-i\alpha} U.
$$

The circuit applies $C$, a CNOT, $B$, a second CNOT and $A$ to the target wire, and the phase gate $\mathrm{diag}(1, e^{i\alpha})$ to the control. When the control is 0, neither CNOT fires, the target sees $ABC = I$ and the phase gate does nothing. When the control is 1, both CNOTs fire, the target sees $AXBXC = e^{-i\alpha}U$, and the phase gate contributes $e^{i\alpha}$, which leaves exactly $U$. So a controlled version of any one-qubit quantum gate costs two CNOTs and four one-qubit gates, whatever $U$ is.

> [!DEEPER] Going deeper: why conjugating by X reverses a rotation
> The Pauli matrices anticommute: $XYX = -Y$ and $XZX = -Z$. Since $R_y(\theta) = \cos\frac{\theta}{2}\, I - i\sin\frac{\theta}{2}\, Y$, conjugation by $X$ flips the sign of the $Y$ term and gives $\cos\frac{\theta}{2}\, I + i\sin\frac{\theta}{2}\, Y = R_y(-\theta)$. The same argument works for $Z$. On the Bloch sphere, $X$ is a half turn about the $x$ axis, which turns the $y$ and $z$ axes upside down, so a rotation about either of them is seen running backwards.
>
> The program below picks four angles, builds $U$, $A$, $B$ and $C$, and compares the circuit's $4 \times 4$ matrix with the block matrix of $C(U)$.

<details><summary>Full program: a controlled quantum gate from two CNOTs</summary>

```python title="controlled_u.py"
import numpy as np

def Rz(t): return np.diag([np.exp(-1j * t / 2), np.exp(1j * t / 2)])
def Ry(t): return np.array([[np.cos(t / 2), -np.sin(t / 2)], [np.sin(t / 2), np.cos(t / 2)]])

al, be, ga, de = 0.3, 0.5, 1.2, -0.4               # any four angles will do
U = np.exp(1j * al) * Rz(be) @ Ry(ga) @ Rz(de)      # Euler form of a one-qubit gate

A = Rz(be) @ Ry(ga / 2)
B = Ry(-ga / 2) @ Rz(-(de + be) / 2)
C = Rz((de - be) / 2)
X, I2 = np.array([[0, 1], [1, 0]]), np.eye(2)
P0, P1 = np.diag([1, 0]), np.diag([0, 1])
CNOT = np.kron(P0, I2) + np.kron(P1, X)
phase = np.diag([1, np.exp(1j * al)])               # on the control wire

circuit = np.kron(phase, A) @ CNOT @ np.kron(I2, B) @ CNOT @ np.kron(I2, C)
CU = np.kron(P0, I2) + np.kron(P1, U)               # the block matrix [[I, 0], [0, U]]
print("ABC = I:", np.allclose(A @ B @ C, I2))
print("e^(i al) AXBXC = U:", np.allclose(np.exp(1j * al) * A @ X @ B @ X @ C, U))
print("circuit = C(U):", np.allclose(circuit, CU))
```

```text output-of="controlled_u"
ABC = I: True
e^(i al) AXBXC = U: True
circuit = C(U): True
```

</details>

## Circuit identities {#identities}

Identities between small circuits let you simplify a circuit, move quantum gates past one another, and see how an error travels. The most used one comes from multiplying three matrices. Write $H = M/\sqrt{2}$ with $M = \begin{pmatrix} 1 & 1\\ 1 & -1 \end{pmatrix}$; then

$$
\begin{aligned}
MX &= \begin{pmatrix} 1 & 1\\ 1 & -1 \end{pmatrix}\begin{pmatrix} 0 & 1\\ 1 & 0 \end{pmatrix} = \begin{pmatrix} 1 & 1\\ -1 & 1 \end{pmatrix},\\
HXH &= \tfrac{1}{2}\begin{pmatrix} 1 & 1\\ -1 & 1 \end{pmatrix}\begin{pmatrix} 1 & 1\\ 1 & -1 \end{pmatrix}\\
&= \tfrac{1}{2}\begin{pmatrix} 2 & 0\\ 0 & -2 \end{pmatrix} = Z.
\end{aligned}
$$

Because $H^2 = I$, multiplying $HXH = Z$ by $H$ on both sides gives $HZH = X$. For $Y = iXZ$ the result picks up a sign: $HYH = i\,(HXH)(HZH) = iZX = -iXZ = -Y$. The geometry explains all three. $H$ turns the sphere by half a revolution about the diagonal axis $(x+z)/\sqrt{2}$. That rotation carries the $x$ axis onto the $z$ axis and back, and points the $y$ axis the other way. Conjugating any rotation by $H$ moves its axis the same way, so for example $H R_x(\theta) H = R_z(\theta)$.

**CZ from CNOT.** Sandwich the CNOT's target between Hadamards. In block form the control projectors are untouched by $I \otimes H$, so

$$
\begin{aligned}
&(I \otimes H)\,\mathrm{CNOT}\,(I \otimes H)\\
&\quad= \ket{0}\!\bra{0} \otimes HH + \ket{1}\!\bra{1} \otimes HXH\\
&\quad= \ket{0}\!\bra{0} \otimes I + \ket{1}\!\bra{1} \otimes Z\\
&\quad= \mathrm{CZ}.
\end{aligned}
$$

**Turning a CNOT around.** Read the same identity backwards: $\mathrm{CNOT}_{0\to1} = (I \otimes H)\,\mathrm{CZ}\,(I \otimes H)$, where the subscript names control and target. Surround it with $H \otimes H$. The Hadamards on the bottom wire cancel, leaving $(H \otimes I)\,\mathrm{CZ}\,(H \otimes I)$. CZ is symmetric, so this is CZ with Hadamards around the top wire, which is a CNOT whose target is the top wire:

$$
(H \otimes H)\,\mathrm{CNOT}_{0\to1}\,(H \otimes H) = \mathrm{CNOT}_{1\to0}.
$$

In the Hadamard basis, control and target trade places. This is [phase kickback](/superposition-and-interference#kickback) written as an identity, and it is why a "target" can change the phase of its "control".

**Paulis passing through a CNOT.** Moving a Pauli matrix from one side of a CNOT to the other changes it in a definite way:

$$
\begin{aligned}
\mathrm{CNOT}\,(X \otimes I) &= (X \otimes X)\,\mathrm{CNOT},\\
\mathrm{CNOT}\,(I \otimes Z) &= (Z \otimes Z)\,\mathrm{CNOT}.
\end{aligned}
$$

An $X$ on the control before the CNOT is the same as $X$ on both wires after it. A $Z$ on the target before the CNOT is the same as $Z$ on both wires after it. An $X$ on the target and a $Z$ on the control pass through unchanged. Note the directions: bit flips spread from control to target and phase flips spread from target to control. This is how a single fault spreads into two through the CNOTs of an error-correction circuit, the problem that the [error-correction chapter](/quantum-error-correction) designs around.

<details><summary>Full program: checking every identity of this section</summary>

```python title="identities.py"
import numpy as np

I2 = np.eye(2)
X, Y, Z = np.array([[0, 1], [1, 0]]), np.array([[0, -1j], [1j, 0]]), np.diag([1, -1])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
S = np.diag([1, 1j])
P0, P1 = np.diag([1, 0]), np.diag([0, 1])
k = np.kron
CNOT = k(P0, I2) + k(P1, X)                  # control q0
CNOT_rev = k(I2, P0) + k(X, P1)              # control q1
CZ, SWAP = np.diag([1, 1, 1, -1]), np.eye(4)[[0, 2, 1, 3]]
bell = np.array([1, 0, 0, 1]) / np.sqrt(2)

checks = {
    "HXH = Z": (H @ X @ H, Z), "HZH = X": (H @ Z @ H, X), "HYH = -Y": (H @ Y @ H, -Y),
    "S X S^dag = Y": (S @ X @ S.conj().T, Y),
    "(I x H) CNOT (I x H) = CZ": (k(I2, H) @ CNOT @ k(I2, H), CZ),
    "(H x H) CNOT (H x H) = reversed CNOT": (k(H, H) @ CNOT @ k(H, H), CNOT_rev),
    "three CNOTs = SWAP": (CNOT @ CNOT_rev @ CNOT, SWAP),
    "CNOT (X x I) = (X x X) CNOT": (CNOT @ k(X, I2), k(X, X) @ CNOT),
    "CNOT (I x Z) = (Z x Z) CNOT": (CNOT @ k(I2, Z), k(Z, Z) @ CNOT),
    "XX stabilises the Bell state": (k(X, X) @ bell, bell),
    "ZZ stabilises the Bell state": (k(Z, Z) @ bell, bell),
}
for name, (lhs, rhs) in checks.items():
    print(f"{name:38s} {np.allclose(lhs, rhs)}")
```

```text output-of="identities"
HXH = Z                                True
HZH = X                                True
HYH = -Y                               True
S X S^dag = Y                          True
(I x H) CNOT (I x H) = CZ              True
(H x H) CNOT (H x H) = reversed CNOT   True
three CNOTs = SWAP                     True
CNOT (X x I) = (X x X) CNOT            True
CNOT (I x Z) = (Z x Z) CNOT            True
XX stabilises the Bell state           True
ZZ stabilises the Bell state           True
```

</details>

<Quiz id="q3" />

## Toffoli and its T-count {#toffoli}

The Toffoli, or controlled-controlled-NOT, flips its target when both controls are 1:

$$
\mathrm{Toffoli}\ket{a}\ket{b}\ket{c} = \ket{a}\ket{b}\ket{c \oplus ab}.
$$

The [reversible-computing chapter](/randomness-and-reversible-computing#toffoli-universal) showed that it is universal for reversible classical logic. As an $8 \times 8$ matrix it is the permutation that exchanges $\ket{110}$ and $\ket{111}$, so it is unitary and therefore a legitimate quantum gate. Hardware, however, offers only one- and two-qubit gates, so a Toffoli must be compiled. Figure 3 shows the standard decomposition.

![The Toffoli gate on wires q0, q1 and q2, drawn as two control dots and a target circle, equals a circuit of quantum gates in thirteen columns. On the target wire q2: H, a CNOT from q1, T dagger, a CNOT from q0, T, a CNOT from q1, T dagger, a CNOT from q0, T, then H. Meanwhile q1 receives a T in the same column as the last T on q2, then q0 controls a CNOT onto q1, then T on q0 and T dagger on q1 in one column, then a second CNOT from q0 onto q1. The caption line counts 6 CNOTs, 2 H gates and 7 T-type gates.](figures/toffoli.svg)

*Figure 3. A Toffoli compiled into CNOTs, Hadamards and T-type quantum gates.*

The program applies the fifteen quantum gates of Figure 3 one by one, each new gate multiplying from the left, and compares the result with the Toffoli permutation.

```python title="toffoli.py"
import numpy as np
from functools import reduce

w = np.exp(1j * np.pi / 4)
G = {"H": np.array([[1, 1], [1, -1]]) / np.sqrt(2),
     "T": np.diag([1, w]), "Tdg": np.diag([1, np.conj(w)])}

def one(g, q):                    # one-qubit gate g on wire q of three (q0 on the left)
    return reduce(np.kron, [G[g] if i == q else np.eye(2) for i in range(3)])

def cnot(c, t):                   # CNOT as a permutation of the basis states 000..111
    M = np.zeros((8, 8))
    for x in range(8):
        y = x ^ (((x >> (2 - c)) & 1) << (2 - t))
        M[y, x] = 1
    return M

steps = [("H", 2), (1, 2), ("Tdg", 2), (0, 2), ("T", 2), (1, 2), ("Tdg", 2), (0, 2),
         ("T", 1), ("T", 2), ("H", 2), (0, 1), ("T", 0), ("Tdg", 1), (0, 1)]
U = np.eye(8)
for a, b in steps:                # each new gate multiplies on the left
    U = (one(a, b) if isinstance(a, str) else cnot(a, b)) @ U

TOFFOLI = np.eye(8)[[0, 1, 2, 3, 4, 5, 7, 6]]      # swaps |110> and |111>
print("circuit equals Toffoli exactly:", np.allclose(U, TOFFOLI))
names = [a if isinstance(a, str) else "CNOT" for a, b in steps]
print("CNOT:", names.count("CNOT"), " H:", names.count("H"),
      " T-type:", names.count("T") + names.count("Tdg"))
```

```text output-of="toffoli"
circuit equals Toffoli exactly: True
CNOT: 6  H: 2  T-type: 7
```

The match is exact, with no leftover phase on any of the eight basis states. The circuit uses 6 CNOTs, 2 Hadamards and 7 gates that are $T$ or its inverse $T^\dagger = \mathrm{diag}(1, e^{-i\pi/4})$. Those 7 are the expensive part. On error-corrected hardware the Clifford quantum gates of a later section are cheap, while each $T$ needs a specially prepared "magic" state that must itself be purified, so $T$ is by far the most expensive gate. Papers on fault-tolerant algorithms therefore report two numbers: the **T-count**, the number of $T$-type gates, and the **T-depth**, the number of layers of them when $T$ gates on different wires in the same column count once. A Toffoli has T-count 7, and an arithmetic circuit built from thousands of Toffolis inherits seven times as many.

**Worked problem.** Follow the input $\ket{110}$ through Figure 3 and check that it leaves as $\ket{111}$ with no stray phase.

> [!SOLUTION] Show solution
> Both controls are 1, so every CNOT in Figure 3 fires. Track the target wire first; it starts in $\ket{0}$, and each CNOT onto it acts as $X$.
>
> 1. $H$: $(\ket{0} + \ket{1})/\sqrt{2}$.
> 2. CNOT from $q_1$: $(\ket{1} + \ket{0})/\sqrt{2}$, the same state.
> 3. $T^\dagger$: $(\ket{0} + e^{-i\pi/4}\ket{1})/\sqrt{2}$.
> 4. CNOT from $q_0$: $(\ket{1} + e^{-i\pi/4}\ket{0})/\sqrt{2}$.
> 5. $T$: $(e^{i\pi/4}\ket{1} + e^{-i\pi/4}\ket{0})/\sqrt{2}$.
> 6. CNOT from $q_1$: $(e^{i\pi/4}\ket{0} + e^{-i\pi/4}\ket{1})/\sqrt{2}$.
> 7. $T^\dagger$: $(e^{i\pi/4}\ket{0} + e^{-i\pi/2}\ket{1})/\sqrt{2}$.
> 8. CNOT from $q_0$: $(e^{i\pi/4}\ket{1} + e^{-i\pi/2}\ket{0})/\sqrt{2}$.
> 9. $T$: $(e^{i\pi/2}\ket{1} + e^{-i\pi/2}\ket{0})/\sqrt{2} = \tfrac{i}{\sqrt{2}}(\ket{1} - \ket{0})$.
> 10. $H$: the two $\ket{0}$ terms cancel and the $\ket{1}$ terms add, leaving $-i\ket{1}$.
>
> The target is now 1, as it should be, but it carries the phase $-i$. That is not an error, because the control wires have not been counted yet. The $T$ on $q_1$ gives $e^{i\pi/4}$. The next CNOT turns $q_1$ into $1 \oplus 1 = 0$, so the $T$ on $q_0$ gives $e^{i\pi/4}$ while the $T^\dagger$ on $q_1$ acts on a 0 and does nothing. The last CNOT restores $q_1$ to 1. The control wires contribute $e^{i\pi/4} \cdot e^{i\pi/4} = i$, and $i \cdot (-i) = 1$. The output is exactly $\ket{111}$.
>
> The method generalises: follow one basis state through one quantum gate at a time, keep every phase on every wire, and judge only at the end.

<Quiz id="q4" />

## Universal sets of quantum gates {#universality}

A quantum gate set is **universal** if circuits built from it can produce every unitary on any number of qubits, exactly or to any desired accuracy. Universality is what lets one machine run every algorithm.

> [!THEOREM] Exact universality
> Every unitary on $n$ qubits is exactly a product of CNOTs and one-qubit quantum gates.

> [!DEEPER] Going deeper: the outline of the proof
> First, every unitary on $d$ dimensions is a product of **two-level unitaries**, each of which acts on only two basis vectors and leaves the rest alone; elimination of matrix entries one at a time, much as in Gaussian elimination, produces them. Second, a two-level unitary acting on $\ket{s}$ and $\ket{t}$ is conjugated by CNOT and $X$ gates that walk $s$ towards $t$ one bit at a time, until $s$ and $t$ disagree in only one position. On that bit the gate is a one-qubit quantum gate controlled by all the other qubits. Third, many-controlled one-qubit gates are built from Toffolis, which are built from CNOTs and one-qubit gates, and from the controlled-$U$ construction of this chapter.

The theorem says nothing about cost, and the cost is huge. A generic $n$-qubit unitary has $4^n$ real parameters, and each quantum gate supplies only a few, so most unitaries need on the order of $4^n$ gates. For $n = 10$ that is already about a million. Useful algorithms are the rare unitaries with short circuits.

The theorem also uses every one-qubit quantum gate, which is a continuum: rotation angles can be any real number. A finite gate set gives only countably many circuits, so no finite set produces every one-qubit gate exactly. The best possible is approximation, and here there is a strong result.

> [!THEOREM] Solovay-Kitaev, for the quantum gate set H, T, CNOT
> For every one-qubit unitary $U$ and every $\varepsilon > 0$, some product of $O(\log^c(1/\varepsilon))$ quantum gates from $\{H, T\}$ lies within operator-norm distance $\varepsilon$ of $U$, once a suitable global phase is chosen. With CNOT added, the set $\{H, T, \mathrm{CNOT}\}$ is approximately universal.

Dawson and Nielsen's constructive version of the algorithm achieves $c \approx 3.97$, and number-theoretic methods developed for this particular gate set reach $c = 1$: about $3\log_2(1/\varepsilon)$ $T$ gates for a $z$-rotation. A cost polynomial in $\log(1/\varepsilon)$ is cheap. Asking for $d$ correct digits means $\varepsilon = 10^{-d}$, and $\log(1/\varepsilon)$ grows in proportion to $d$. Doubling the digits doubles the gate count when $c = 1$ and multiplies it by $2^{3.97} \approx 15.7$ when $c \approx 3.97$. A method whose cost grew like $1/\varepsilon$ would pay ten times more for every extra digit.

**Why T is needed.** Leave $T$ out and keep $H$ and $S$. The program multiplies these two quantum gates in every possible order and counts the distinct results, treating matrices that differ by a global phase as equal.

```python title="clifford.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
S = np.diag([1, 1j])
T = np.diag([1, np.exp(1j * np.pi / 4)])

def key(M):                       # the same key for matrices that differ by a global phase
    v = M.flatten()
    p = v[np.argmax(np.abs(v) > 1e-9)]
    v = np.round(v / (p / abs(p)), 6) + 0.0
    return tuple(np.concatenate([v.real, v.imag]) + 0.0)

def reachable(gates, longest):    # distinct products of at most `longest` gates
    seen, frontier, counts = {key(np.eye(2))}, [np.eye(2)], []
    for _ in range(longest):
        frontier, old = [], frontier
        for N in (g @ M for M in old for g in gates):
            if key(N) not in seen:
                seen.add(key(N))
                frontier.append(N)
        counts.append(len(seen))
    return counts

print("H and S:", reachable([H, S], 12))
print("H and T:", reachable([H, T], 12))
```

```text output-of="clifford"
H and S: [3, 6, 11, 16, 21, 24, 24, 24, 24, 24, 24, 24]
H and T: [3, 6, 11, 19, 32, 53, 84, 128, 189, 266, 363, 494]
```

$H$ and $S$ reach 24 distinct quantum gates and then stop: they generate a finite group, the one-qubit **Clifford group**. On the Bloch sphere both gates send the six points $\pm x, \pm y, \pm z$ to one another, and exactly 24 rotations do that, the rotations of a cube. With CNOT added the group is still finite on any number of qubits, so $\{H, S, \mathrm{CNOT}\}$ cannot approximate a generic rotation. $T$ turns $+x$ by $\pi/4$ to a point between $+x$ and $+y$, off the six points, and the count with $T$ keeps growing; the products fill the sphere densely, which is what the Solovay-Kitaev theorem needs.

<Quiz id="q5" />

## Classical computation inside a quantum computer {#classical-inside}

Quantum algorithms call classical subroutines: a modular multiplication in Shor's algorithm, a test of a candidate in Grover's. Each is packaged as a unitary that computes a function $f : \{0,1\}^n \to \{0,1\}^m$ reversibly:

$$
U_f \ket{x}\ket{y} = \ket{x}\ket{y \oplus f(x)}.
$$

$U_f$ permutes basis states and is its own inverse, so it is unitary. The [reversible-computing chapter](/randomness-and-reversible-computing#garbage) built such circuits classically: Toffolis for AND, CNOTs for copying and $X$ for NOT, with scratch bits called **ancillas**, and Bennett's recipe of computing $f(x)$ into the scratch, XORing it into $y$ with CNOTs, and running the first stage backwards to reset the scratch. The same circuit is a quantum circuit. A classical circuit of size $s$ for $f$ becomes a quantum circuit for $U_f$ of size $O(s)$ with $O(s)$ ancillas. Because the scratch ends in the fixed state $\ket{0\cdots0}$, it factors out of the state and can be reused. In particular, every classical computation runs on a quantum computer at a constant-factor cost, so whatever a classical computer does efficiently, a quantum computer also does efficiently.

In the classical setting uncomputation saves energy and memory. In the quantum setting it is essential, because leftover garbage is entangled with $x$. It records which branch of a superposition the computation went through, and branches that can be told apart no longer interfere. The smallest example has a scratch qubit that receives a copy of $x$, a quantum gate $Z$ on the scratch that stands for "use the result", and then either a second CNOT to uncompute or nothing.

```python title="garbage.py"
import numpy as np

I2, X, Z = np.eye(2), np.array([[0, 1], [1, 0]]), np.diag([1, -1])
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
P0, P1 = np.diag([1, 0]), np.diag([0, 1])
CNOT = np.kron(P0, I2) + np.kron(P1, X)          # q0 = x controls q1 = scratch
use = np.kron(I2, Z)                             # a phase that reads the scratch bit
start = np.kron(H @ [1, 0], [1, 0])              # x in (|0> + |1>)/sqrt 2, scratch |0>

def p_x_is_1(steps):
    psi = start
    for M in steps + [np.kron(H, I2)]:           # end with H on x
        psi = M @ psi
    return abs(psi[2]) ** 2 + abs(psi[3]) ** 2   # x = 1 is the lower half

print(f"compute, use, uncompute: P(x = 1) = {p_x_is_1([CNOT, use, CNOT]):.2f}")
print(f"compute, use, keep garbage: P(x = 1) = {p_x_is_1([CNOT, use]):.2f}")
```

```text output-of="garbage"
compute, use, uncompute: P(x = 1) = 1.00
compute, use, keep garbage: P(x = 1) = 0.50
```

After the CNOT and the $Z$, the state is $(\ket{00} - \ket{11})/\sqrt{2}$. Uncomputing turns it into $\tfrac{1}{\sqrt{2}}(\ket{0} - \ket{1})\ket{0}$: the scratch is clean, the minus sign sits on $x$ alone, and the final $H$ sends $x$ to $\ket{1}$ with certainty. Without uncomputation, $x$ stays entangled with its copy, its state is an even mixture of 0 and 1, and $H$ produces a coin toss. The minus sign is still in the state, but no measurement of $x$ alone can see it. Every algorithm in this series that calls a classical subroutine uses $U_f$ together with uncomputation.

## Oracles and query complexity {#oracles}

Many algorithms are stated for a function that is given as an **oracle**: a quantum gate you may apply but not look inside. The standard, or bit, oracle is $U_f$. By linearity, one application to a superposition of inputs computes $f$ on every branch:

$$
U_f \Big(\sum_x \alpha_x \ket{x}\Big)\ket{0} = \sum_x \alpha_x \ket{x}\ket{f(x)}.
$$

Every value $f(x)$ is now in the state, which sounds like doing $2^n$ evaluations for the price of one. Measuring, however, returns a single random pair $x, f(x)$, no more informative than one classical evaluation at a random input. The values can only be combined through interference, and designing that interference is what a quantum algorithm does.

For interference it is often more convenient to have the answer as a sign. The **phase oracle** is

$$
O_f \ket{x} = (-1)^{f(x)} \ket{x}
$$

for a one-bit $f$. Grover's search is built on it. It comes from the bit oracle with the target in $\ket{-} = (\ket{0} - \ket{1})/\sqrt{2}$:

$$
\begin{aligned}
U_f \ket{x}\ket{-} &= \tfrac{1}{\sqrt{2}}\big(\ket{x}\ket{f(x)}\\
&\qquad - \ket{x}\ket{1 \oplus f(x)}\big).
\end{aligned}
$$

If $f(x) = 0$ the bracket holds $\ket{0} - \ket{1}$; if $f(x) = 1$ it holds $\ket{1} - \ket{0} = -(\ket{0} - \ket{1})$. So $U_f\ket{x}\ket{-} = (-1)^{f(x)}\ket{x}\ket{-}$, and by linearity this holds for superpositions of $x$ too. The ancilla leaves exactly as it came in, and the sign now sits on the input register. The reason is that "XOR $f(x)$ into the target" means "apply $X^{f(x)}$ to it", and $\ket{-}$ is an eigenvector of $X$ with eigenvalue $-1$. This is the [phase kickback](/superposition-and-interference#kickback) of the interference chapter, and it drives Deutsch-Jozsa, Bernstein-Vazirani and Grover. Phase estimation and Shor's algorithm use the same mechanism with eigenvalues other than $\pm 1$.

**Query complexity** counts oracle calls and ignores every other quantum gate. That makes lower bounds provable, because an algorithm that has not queried the oracle enough times cannot know enough about $f$, however clever its other gates are. The notation varies between papers ($U_f$, $O_f$ and $\mathcal{O}_f$ for the bit oracle, and $O_f^{\pm}$ among others for the phase oracle), so check which one a paper means. In cryptography, an attacker who knows the circuit of a hash function can run $U_{\mathrm{Hash}}$ on superpositions, and security proofs for post-quantum schemes give the adversary exactly this power; that model is called the quantum random oracle model.

<Quiz id="q6" />

## Measurement can wait {#deferred}

Some circuits measure a qubit halfway through and use the result to decide whether to apply a later quantum gate. Such circuits can always be redrawn with every measurement at the end.

> [!THEOREM] Deferred measurement
> Suppose a qubit is measured partway through a circuit and the outcome decides whether later quantum gates are applied. The measurement may then be postponed until the circuit ends, provided each classically controlled gate is replaced by the same gate controlled by the qubit itself. The outcomes, their probabilities and the states left behind are unchanged.

![Two circuits on two wires joined by an equals sign. Left: the top wire enters a meter, and the double line leaving the meter runs down to a box U on the bottom wire. Right: the top wire carries a control dot joined by a single line to a box U on the bottom wire, and only afterwards enters a meter.](figures/deferred.svg)

*Figure 4. Measuring first and using the bit (left) gives the same statistics as a controlled quantum gate followed by the measurement (right).*

The proof is one line of algebra per side. Write the state before the measurement as $\alpha\ket{0}\ket{\phi_0} + \beta\ket{1}\ket{\phi_1}$. Measuring first gives 0 with probability $|\alpha|^2$, leaving $\ket{\phi_0}$, and 1 with probability $|\beta|^2$, after which $U$ is applied and leaves $U\ket{\phi_1}$. Deferring applies $C(U)$ first:

$$
\begin{aligned}
&C(U)\big(\alpha\ket{0}\ket{\phi_0} + \beta\ket{1}\ket{\phi_1}\big)\\
&\quad= \alpha\ket{0}\ket{\phi_0} + \beta\ket{1}\,U\ket{\phi_1}.
\end{aligned}
$$

Measuring the control now gives 0 with probability $|\alpha|^2$ and leaves $\ket{\phi_0}$, or 1 with probability $|\beta|^2$ and leaves $U\ket{\phi_1}$, exactly as before.

A companion rule, the **implicit measurement** principle, says that a qubit no longer used may be assumed to be measured. The [reduced state](/postulates-of-quantum-mechanics#density-matrix) of the other qubits, and so every statistic about them, does not depend on what happens to it. Together the two rules give a normal form used throughout theory: every circuit can be taken to start in $\ket{0\cdots0}$, apply one unitary, and measure every qubit at the end. Real machines still measure in mid-circuit, because error correction needs results quickly and deferral keeps qubits alive longer, but for analysis nothing is lost.

## Clifford circuits are easy to simulate {#gottesman-knill}

A circuit of $H$, $S$ and CNOT quantum gates can create entanglement across thousands of qubits, yet an ordinary computer can simulate it in polynomial time. The reason lies in what these gates do to the Pauli matrices.

> [!DEFINITION] Clifford group and stabilisers
> The **Clifford group** on $n$ qubits is generated by $H$, $S$ and CNOT. Conjugating a Pauli string (a tensor product of $I$, $X$, $Y$, $Z$, with a sign) by a Clifford quantum gate gives another Pauli string. A Pauli string $P$ **stabilises** a state $\ket{\psi}$ if $P\ket{\psi} = \ket{\psi}$.

Examples are $HXH = Z$, $SXS^\dagger = Y$ and $\mathrm{CNOT}\,(X \otimes I)\,\mathrm{CNOT} = X \otimes X$. Since a stabiliser $P$ of $\ket{\psi}$ gives the stabiliser $UPU^\dagger$ of $U\ket{\psi}$, one can follow the stabilisers instead of the amplitudes.

Take the Bell circuit, $H$ on $q_0$ and then a CNOT. The start $\ket{00}$ is stabilised by $ZI$ and $IZ$ (writing $ZI$ for $Z \otimes I$). The Hadamard turns $ZI$ into $XI$ and leaves $IZ$ alone. The CNOT turns $XI$ into $XX$, and turns $IZ$ into $ZZ$ by the propagation rule of the identities section. So $\ket{\Phi^+} = (\ket{00} + \ket{11})/\sqrt{2}$ is stabilised by $XX$ and $ZZ$. Checking directly, $XX\ket{\Phi^+} = (\ket{11} + \ket{00})/\sqrt{2}$ and $ZZ\ket{\Phi^+} = (\ket{00} + (-1)(-1)\ket{11})/\sqrt{2}$, both equal to $\ket{\Phi^+}$. Two Pauli strings have replaced four amplitudes.

In general a state made by a Clifford circuit from $\ket{0\cdots0}$ is pinned down by $n$ Pauli strings, each needing $2n$ bits (one $X$ bit and one $Z$ bit per qubit) plus a sign. That is $O(n^2)$ bits, and each quantum gate updates them in $O(n)$ steps. For 1000 qubits the description is about $2 \times 1000^2$ bits, or 250 kilobytes, where the amplitudes would need $2^{1000}$ complex numbers.

> [!THEOREM] Gottesman-Knill
> A circuit made of Clifford gates, preparation of computational basis states, and measurements in the computational basis (with later gates allowed to depend on the results) can be simulated by a classical computer in time polynomial in the number of qubits and gates.

Two lessons follow. First, entanglement does not imply speed-up. A circuit without entanglement is a product of one-qubit circuits and easy to simulate, so entanglement is necessary, but Clifford circuits show it is not sufficient: maximally entangled states on thousands of qubits are tracked by stabilisers with little effort. "The algorithm uses entanglement" is no evidence of an advantage. Second, any quantum advantage must come from the non-Clifford quantum gates of a circuit, typically the $T$ gates, which are also the costly ones to protect. The stabiliser bookkeeping is a feature elsewhere: [error-correcting codes](/quantum-error-correction) are built from stabilisers precisely so that their checks can be tracked classically.

<Quiz id="q7" />

## BQP and what "speed-up" means {#bqp}

"Quantum computers are faster" needs a precise meaning before it can be true or false. Complexity theory gives one. Recall that P is the class of decision problems solved in polynomial time and that [BPP](/randomness-and-reversible-computing#bpp) allows fair coins and an error of at most $1/3$ on every input.

> [!DEFINITION] BQP
> **BQP** (bounded-error quantum polynomial time) contains a decision problem when some family of circuits $C_1, C_2, \dots$ solves it in the following sense. Circuit $C_n$ handles the inputs of length $n$ and has polynomially many quantum gates in $n$, all from one fixed finite universal set, and
> - a classical algorithm can write down $C_n$ in time polynomial in $n$, and
> - for each $x$ with $n$ bits, when $C_n$ runs on $\ket{x}\ket{0\cdots0}$, a measurement of its first qubit returns the right answer with probability $2/3$ or more.

The $2/3$ is arbitrary. Running the circuit $k$ times and taking the majority vote drives the error below $2^{-\Omega(k)}$, exactly as for BPP. The first condition, called uniformity, matters more than it looks. Without it, a family could hold the answers in its wiring: let $C_n$ output a fixed bit for every input of length $n$, chosen to answer an undecidable question about the number $n$. Requiring the circuits to be constructible by a classical algorithm rules out such tricks.

PSPACE is the class of problems solvable with polynomial memory and no limit on time. The proven relations are

$$
\begin{gathered}
\mathrm{P} \subseteq \mathrm{BPP} \subseteq \mathrm{BQP} \subseteq \mathrm{PSPACE},\\
\mathrm{P} \subseteq \mathrm{NP} \subseteq \mathrm{PSPACE}.
\end{gathered}
$$

BPP sits inside BQP because a Hadamard followed by a measurement is a fair coin, so a quantum circuit can run any randomized algorithm. BQP sits inside PSPACE because each output amplitude is a sum over all paths through the circuit, and a classical program can add up those paths one at a time, reusing the same memory; the time is exponential but the space is polynomial.

![Nested regions. The largest, PSPACE, contains BQP, which contains BPP, which contains P. A dashed region NP contains P, overlaps BPP and BQP, and extends outside BQP on its right. A dot labelled factoring lies inside both BQP and NP but outside BPP. A dot labelled SAT lies inside NP near its right edge, outside BQP. A note says solid boundaries are proven inclusions and the dashed boundary marks a relation that is unknown.](figures/classes.svg)

*Figure 5. The classes as most researchers believe them to be. Only the solid inclusions are proven.*

None of these inclusions is known to be strict. That NP is not inside BQP is a conjecture, and so is the claim that factoring is outside BPP. Factoring lies in NP and, by Shor's algorithm, in BQP, yet experts do not expect it to be NP-complete. SAT, the standard NP-complete problem, is expected to lie outside BQP.

As mathematics, "quantum computers are faster" becomes the conjecture $\mathrm{BPP} \ne \mathrm{BQP}$. The strongest support for it comes from factoring, for which no classical polynomial-time algorithm is known. Claims of speed-up in papers come in three kinds, and they deserve different levels of trust:

- **Query complexity.** A rigorous separation in the number of oracle calls, as for Grover's search and Simon's problem. It is a theorem, but only about oracle problems.
- **Conditional.** A polynomial quantum algorithm against the best known classical algorithm, which is super-polynomial, as for Shor's algorithm. The quantum side is proven; the classical side is a conjecture.
- **Heuristic.** Numerical evidence on small instances that a method seems to do better. Treat it with caution until something stronger is known.

Costs are reported as gate count, circuit depth, T-count and the number of logical qubits; for cryptanalysis, also as physical qubits and running time once error correction is included, which Part V of this series uses.

A popular argument goes: "a quantum computer tries all $2^n$ assignments of a SAT formula in superposition, so NP is in BQP." The superposition does hold every assignment with its value, as the oracle section showed, but measuring it returns one random assignment. There is no free access to all the results, and nobody knows an interference pattern that finds a satisfying assignment in polynomial time.

<Quiz id="q8" />

## A last exercise: a fault inside the Bell circuit {#last-exercise}

The Bell circuit applies $H$ to $q_0$ and then a CNOT from $q_0$ to $q_1$, producing $\ket{\Phi^+}$. Suppose a fault strikes $q_0$ between the two quantum gates. Use the propagation rules and the stabilisers of $\ket{\Phi^+}$ to find the output when the fault is (a) an $X$ and (b) a $Z$.

> [!SOLUTION] Show solution
> 1. Move the fault past the CNOT. For (a), $\mathrm{CNOT}\,(X \otimes I) = (X \otimes X)\,\mathrm{CNOT}$, so the output is $XX\ket{\Phi^+}$. For (b), a $Z$ on the control passes through unchanged, so the output is $ZI\ket{\Phi^+}$.
> 2. In (a), $XX$ stabilises $\ket{\Phi^+}$, so the output is $\ket{\Phi^+}$ and the fault has no effect. Directly: after $H$ the qubit is $(\ket{0} + \ket{1})/\sqrt{2}$, which $X$ leaves unchanged.
> 3. In (b), $ZI\ket{\Phi^+} = (\ket{00} - \ket{11})/\sqrt{2}$, the Bell state $\ket{\Phi^-}$. The fault changes the output, and it does so without changing which bit strings can be measured, so a measurement of both qubits in the computational basis cannot detect it.

The next chapter puts this machinery to work: the oracle, phase kickback and Hadamards on every wire give the first algorithms that provably beat classical ones, in [Deutsch, Jozsa, Bernstein-Vazirani and Simon](/deutsch-jozsa-and-simon).

## Sources {#sources}

- M. A. Nielsen and I. L. Chuang, *Quantum Computation and Quantum Information*, 10th anniversary edition, Cambridge University Press, 2010: the circuit conventions, the library of quantum gates, the Toffoli decomposition and deferred measurement.
- A. Barenco and others, "Elementary gates for quantum computation", Physical Review A 52, 1995: controlled quantum gates from two CNOTs and exact universality of CNOT with one-qubit gates.
- C. M. Dawson and M. A. Nielsen, "The Solovay-Kitaev algorithm", Quantum Information and Computation 6, 2006.
- N. J. Ross and P. Selinger, "Optimal ancilla-free Clifford+T approximation of z-rotations", Quantum Information and Computation 16, 2016.
- D. Gottesman, "The Heisenberg representation of quantum computers", Group22: Proceedings of the XXII International Colloquium on Group Theoretical Methods in Physics, 1999.
- S. Aaronson and D. Gottesman, "Improved simulation of stabilizer circuits", Physical Review A 70, 2004.
- E. Bernstein and U. Vazirani, "Quantum complexity theory", SIAM Journal on Computing 26, 1997: the definition of BQP and its place among the classical classes.
- IBM Quantum documentation, "Bit-ordering in the Qiskit SDK", for the right-to-left qubit numbering.
