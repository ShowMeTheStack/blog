---
title: "Quantum Error Correction and the Surface Code"
slug: "quantum-error-correction"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a qubit can be protected without copying it or looking at it: the bit-flip and Shor codes, the stabiliser language, the surface code and its cost in physical qubits, fault tolerance and the threshold theorem, and where experiments stood in December 2026."
tags: [quantum-computing, quantum-error-correction, bit-flip-code, shor-code, stabiliser-codes, surface-code, threshold-theorem, fault-tolerance, magic-states, logical-qubits]
series: "quantum-computing"
series_order: 19
teaches: [qc-bit-flip-code, qc-syndrome-measurement, qc-error-discretisation, qc-logical-error-rate, qc-phase-flip-code, qc-shor-code, qc-stabiliser-codes, qc-code-parameters, qc-logical-qubit, qc-surface-code, qc-matching-decoder, qc-surface-code-overhead, qc-fault-tolerance, qc-threshold-theorem, qc-magic-states, qc-eastin-knill, qc-nisq-and-ftqc]
mentions: [qc-decoherence, qc-no-cloning, qc-cnot-gate, qc-hadamard-gate, qc-pauli-matrices, qc-eigenvectors, qc-rotation-gates, qc-binomial-distribution, qc-shors-algorithm, qc-toffoli-gate, qc-t-gate, qc-post-quantum-cryptography]
prerequisites: [decoherence-and-noise, entanglement-and-bells-theorem, tensor-products-and-many-qubits, matrices-as-transformations, the-bloch-sphere]
merged_from: []
---

The [previous chapter](/decoherence-and-noise) showed how quickly a real qubit loses its state to its surroundings. Classical computers solve the same problem by keeping copies and taking a majority vote, but a qubit [cannot be copied](/postulates-of-quantum-mechanics#no-cloning), and reading it to check for damage destroys the superposition we want to keep. Errors on a qubit are also continuous: a state can drift by a small angle, so there is no obvious list of mistakes to undo.

Quantum error correction gets around all three difficulties. We start with a three-qubit code for one kind of error, reach Shor's nine-qubit code for any error on one qubit, rewrite both in the stabiliser language, and then study the surface code, its cost, and what happens when the correcting machinery is itself noisy.

**Prerequisites:** the [CNOT and two-qubit operators](/tensor-products-and-many-qubits#operators), the [Pauli matrices](/matrices-as-transformations#pauli) and [eigenvectors](/matrices-as-transformations#eigen), [rotations of the Bloch sphere](/the-bloch-sphere#rotations), the [binomial distribution](/probability-and-the-born-rule#binomial), and error rates from the [decoherence chapter](/decoherence-and-noise).

## The three-qubit bit-flip code {#bit-flip-code}

Start with the simplest error, a bit flip: the Pauli $X$ hits one qubit and swaps $\ket0$ with $\ket1$. Our goal is to protect one qubit $\alpha\ket0+\beta\ket1$ against an $X$ on any one of three qubits.

We cannot copy the state, but we can copy the basis labels. Bring in two helper qubits, called **ancillas**, each prepared in $\ket0$, and apply two CNOTs with the data qubit as control, one onto each ancilla. The basis state $\ket{000}$ is left alone, and $\ket{100}$ becomes $\ket{110}$ after the first CNOT and $\ket{111}$ after the second. By linearity,

$$
\alpha\ket0+\beta\ket1\;\longmapsto\;\alpha\ket{000}+\beta\ket{111}.
$$

This entangled state differs from three copies of the state. We write $\ket{\bar0}=\ket{000}$ and $\ket{\bar1}=\ket{111}$ for the **logical basis**; the two-dimensional space they span is the **code space**, and a state in it is a logical qubit.

![Five horizontal wires. Qubit 1 carries the state psi and controls two CNOTs onto qubits 2 and 3, which start in zero; a box labelled E marks where noise strikes the three data qubits; then CNOTs from qubits 1 and 2 target ancilla a1, CNOTs from qubits 2 and 3 target ancilla a2, and both ancillas are measured to give the bits s1 and s2.](figures/bitflip-circuit.svg)

*Figure 1. Encoding with two CNOTs, then noise, then two parity checks copied onto fresh ancillas and measured.*

Suppose noise flips at most one qubit. Each of the four possibilities moves the state into its own region of the eight-dimensional space of three qubits:

| Error | State afterwards |
|---|---|
| none | $\alpha\ket{000}+\beta\ket{111}$ |
| $X_1$ | $\alpha\ket{100}+\beta\ket{011}$ |
| $X_2$ | $\alpha\ket{010}+\beta\ket{101}$ |
| $X_3$ | $\alpha\ket{001}+\beta\ket{110}$ |

Each row lives in a two-dimensional subspace spanned by two basis states, and no basis state appears in two rows, so the four subspaces are mutually orthogonal. A measurement that asks "which subspace?" can therefore tell the four cases apart perfectly without touching $\alpha$ and $\beta$.

The question is put with two parity checks. The operator $Z_1Z_2$ applies $Z$ to qubits 1 and 2. It gives $+1$ on $\ket{00}$ and $\ket{11}$ in those positions and $-1$ on $\ket{01}$ and $\ket{10}$, so its value says whether qubits 1 and 2 agree. The second check, $Z_2Z_3$, compares qubits 2 and 3. To measure a parity without measuring the data, copy it onto a fresh ancilla: CNOTs from qubit 1 and from qubit 2 onto an ancilla in $\ket0$ flip it an even number of times when the two qubits agree and once when they differ. The ancilla ends in $\ket0$ when the pair agrees and in $\ket1$ when it disagrees, and only the ancillas are measured. Their bits are the **syndrome** $(s_1,s_2)$.

Follow the $X_1$ row through the circuit. In the branch $\alpha\ket{100}$, qubits 1 and 2 disagree and qubits 2 and 3 agree, so the ancillas become $\ket{10}$. In the branch $\beta\ket{011}$ the same is true, and the ancillas again become $\ket{10}$. The five-qubit state is

$$
\big(\alpha\ket{100}+\beta\ket{011}\big)\otimes\ket{10},
$$

a product of a data state and an ancilla state. Measuring the ancillas gives $(1,0)$ with certainty, whatever $\alpha$ and $\beta$ are, and the data state is not collapsed at all. The same happens for the other rows, which gives the decoding table:

| Syndrome $(s_1,s_2)$ | Most likely error | Recovery |
|---|---|---|
| $(0,0)$ | none | nothing |
| $(1,0)$ | $X_1$ | apply $X_1$ |
| $(1,1)$ | $X_2$ | apply $X_2$ |
| $(0,1)$ | $X_3$ | apply $X_3$ |

Each recovery undoes its error because $X^2=I$. The code is blind to phase flips: a $Z$ on any qubit leaves both parities unchanged.

<Quiz id="q1" />

## Small errors become whole errors {#discretisation}

Real noise is rarely a clean $X$. Suppose the second qubit is rotated by a small angle about the $x$ axis, $R_x(0.2)=\cos(0.1)\,I-i\sin(0.1)\,X$, with $\cos 0.1=0.995$ and $\sin 0.1=0.0998$. The encoded state becomes

$$
\begin{aligned}
&0.995\,\big(\alpha\ket{000}+\beta\ket{111}\big)\\
&-0.0998\,i\,\big(\alpha\ket{010}+\beta\ket{101}\big).
\end{aligned}
$$

The first term is the undamaged state and the second is the $X_2$ row of the table. The parity circuit sends the ancillas to $\ket{00}$ in the first term and to $\ket{11}$ in the second, so the syndrome measurement has two possible outcomes. With probability $0.995^2=0.990$ it reads $(0,0)$ and the data is already the perfect encoded state. With probability $0.0998^2=0.010$ it reads $(1,1)$, the data is $X_2$ applied to the encoded state times the phase $-i$, and applying $X_2$ repairs it.

Either way the final state is perfect. The measurement forced the continuous error to choose between "nothing happened" and "a whole $X_2$ happened", and both are on the table, so a finite list of corrections handles a continuum of errors. We never learn the angle, $\alpha$ or $\beta$.

The program below encodes, applies each error, runs the syndrome circuit, splits the state by ancilla outcome, applies the recovery and compares the result with the encoded state. Like every simulator in this series it is a small model for learning; real quantum software uses tested libraries.

```python title="bitflip.py"
import numpy as np

N = 5                                       # data qubits 1-3, ancillas 4 and 5; qubit 1 is the leftmost bit
X = np.array([[0, 1], [1, 0]])
def gate(psi, g, k):                        # a 2x2 gate g on qubit k
    t = np.tensordot(g, psi.reshape([2] * N), axes=([1], [k - 1]))
    return np.moveaxis(t, 0, k - 1).reshape(-1)
def cnot(psi, c, t):                        # flip qubit t wherever qubit c is 1
    i = np.arange(2 ** N)
    return psi[i ^ (((i >> (N - c)) & 1) << (N - t))]
def rx(th):                                 # rotation by th about the x axis
    return np.array([[np.cos(th / 2), -1j * np.sin(th / 2)], [-1j * np.sin(th / 2), np.cos(th / 2)]])

psi = np.zeros(2 ** N, complex); psi[0b00000], psi[0b10000] = 0.6, 0.8
code = cnot(cnot(psi, 1, 2), 1, 3)          # 0.6|000> + 0.8|111>, ancillas |00>
FIX = {0b00: 0, 0b10: 1, 0b11: 2, 0b01: 3}  # syndrome s1 s2 -> qubit to flip back
for name, g, k in [("none", np.eye(2), 1), ("X1", X, 1), ("X2", X, 2), ("X3", X, 3), ("Rx(0.2) on 2", rx(0.2), 2)]:
    s = cnot(cnot(gate(code, g, k), 1, 4), 2, 4)   # ancilla 4 gets the parity of qubits 1, 2
    s = cnot(cnot(s, 2, 5), 3, 5)                  # ancilla 5 gets the parity of qubits 2, 3
    for m in range(4):                             # each ancilla outcome m = s1 s2
        part = s.reshape(8, 4)[:, m]               # data amplitudes that go with outcome m
        p = np.vdot(part, part).real
        if p > 1e-12:
            fixed = gate(np.kron(part, np.eye(4)[0]), X, FIX[m]) if FIX[m] else np.kron(part, np.eye(4)[0])
            fid = abs(np.vdot(code, fixed)) ** 2 / p
            print(f"{name:13s} syndrome {m:02b}  probability {p:.4f}  flip {FIX[m] or '-'}  fidelity {fid:.4f}")
```

```text id="bitflip-out"
none          syndrome 00  probability 1.0000  flip -  fidelity 1.0000
X1            syndrome 10  probability 1.0000  flip 1  fidelity 1.0000
X2            syndrome 11  probability 1.0000  flip 2  fidelity 1.0000
X3            syndrome 01  probability 1.0000  flip 3  fidelity 1.0000
Rx(0.2) on 2  syndrome 00  probability 0.9900  flip -  fidelity 1.0000
Rx(0.2) on 2  syndrome 11  probability 0.0100  flip 2  fidelity 1.0000
```

Every Pauli error gives one syndrome with probability 1, the rotation gives two, and every branch ends with fidelity 1 after its recovery.

## When the code helps, and when it hurts {#break-even}

The code fixes one flip. Suppose each of the three qubits flips independently with probability $p$. Two flips produce the syndrome that a lone flip of the remaining qubit would produce: $X_1X_3$ gives $(1,1)$, the same as $X_2$. The decoder applies $X_2$, and the total effect is $X_1X_2X_3$, which swaps $\ket{000}$ and $\ket{111}$. That is a logical bit flip, and the correction itself completed the damage. With three flips the syndrome is $(0,0)$ and the logical flip goes unnoticed. The logical error probability counts these cases with the [binomial distribution](/probability-and-the-born-rule#binomial):

$$
\begin{aligned}
p_L&=3p^2(1-p)+p^3\\
&=3p^2-2p^3\approx3p^2.
\end{aligned}
$$

The code is worth having only when $p_L<p$. Dividing $3p^2-2p^3<p$ by $p$ and rearranging gives $2p^2-3p+1>0$, which factors as $(2p-1)(p-1)>0$. For $p$ between 0 and 1 the second factor is negative, so the first must be negative too: the code helps exactly when $p<1/2$. Above that point redundancy makes things worse, because the majority is more likely to be wrong than right.

At $p=10^{-3}$ the code gives $p_L\approx 3\times10^{-6}$, roughly three hundred times better. Five qubits with majority voting fail only when three or more flip, which gives $p_L=10p^3-15p^4+6p^5$, smaller again for small $p$. All three curves meet at $p=1/2$.

![A plot of logical error probability against physical error probability from 0 to 1. The dashed diagonal is no code; the three-qubit curve lies below it for p under one half and above it after; the five-qubit curve bends further; all three cross at p equal to one half.](figures/break-even.svg)

*Figure 2. Logical error rate of repetition codes. Below $p=1/2$ more qubits help; above it they hurt.*

<details><summary>Full program: checking both formulas by listing every flip pattern</summary>

```python title="breakeven.py"
from fractions import Fraction
from itertools import product

def p_logical(n, p):
    """Sum the probability of every flip pattern on n qubits that majority voting gets wrong."""
    total = 0
    for flips in product([0, 1], repeat=n):
        w = sum(flips)
        if w > n // 2:                       # more than half flipped: the vote picks the wrong value
            total += p ** w * (1 - p) ** (n - w)
    return total

def three(p): return 3 * p**2 - 2 * p**3
def five(p): return 10 * p**3 - 15 * p**4 + 6 * p**5

# The closed forms agree with the enumeration exactly, at many rational p.
grid = [Fraction(i, 20) for i in range(21)]
print("3-qubit formula exact on the grid:", all(p_logical(3, p) == three(p) for p in grid))
print("5-qubit formula exact on the grid:", all(p_logical(5, p) == five(p) for p in grid))
for p in [0.001, 0.01, 0.1, 0.3, 0.5, 0.6]:
    print(f"p = {p:<5}  three qubits {p_logical(3, p):.3e}  five qubits {p_logical(5, p):.3e}")
```

```text id="breakeven-out"
3-qubit formula exact on the grid: True
5-qubit formula exact on the grid: True
p = 0.001  three qubits 2.998e-06  five qubits 9.985e-09
p = 0.01   three qubits 2.980e-04  five qubits 9.851e-06
p = 0.1    three qubits 2.800e-02  five qubits 8.560e-03
p = 0.3    three qubits 2.160e-01  five qubits 1.631e-01
p = 0.5    three qubits 5.000e-01  five qubits 5.000e-01
p = 0.6    three qubits 6.480e-01  five qubits 6.826e-01
```

</details>

When the correcting circuit is itself noisy there is still a crossing point, the threshold, but at a far smaller error rate.

<Quiz id="q2" />

## Phase flips and the Shor code {#shor-code}

Apply $Z_1$ to the encoded state $\alpha\ket{000}+\beta\ket{111}$. The $\ket{000}$ term is unchanged and the $\ket{111}$ term picks up a minus sign, giving $\alpha\ket{000}-\beta\ket{111}$. Both parity checks still read 0, yet the logical state is now wrong. The bit-flip code cannot see phase errors.

The Hadamard satisfies $HZH=X$, so seen in the basis $\ket{+},\ket{-}$ a $Z$ error acts like an $X$ error: it swaps $\ket{+}$ and $\ket{-}$. Encode as before and then apply $H$ to each qubit:

$$
\alpha\ket0+\beta\ket1\;\longmapsto\;\alpha\ket{{+}{+}{+}}+\beta\ket{{-}{-}{-}}.
$$

This **phase-flip code** catches one $Z$ with the checks $X_1X_2$ and $X_2X_3$, which compare neighbouring qubits in the $\pm$ basis. Every statement about the bit-flip code carries over with $X$ and $Z$ swapped and $0,1$ replaced by $+,-$. It is, however, now blind to bit flips.

Peter Shor's answer, published in 1995, was to use both codes at once by **concatenation**. Encode the qubit with the phase-flip code, then encode each of the three resulting qubits with the bit-flip code. That takes $3\times3=9$ physical qubits, and the logical basis states are

$$
\begin{aligned}
\ket{\bar0}&=\tfrac{1}{2\sqrt2}\big(\ket{000}+\ket{111}\big)^{\otimes3},\\
\ket{\bar1}&=\tfrac{1}{2\sqrt2}\big(\ket{000}-\ket{111}\big)^{\otimes3}.
\end{aligned}
$$

The nine qubits form three blocks of three. A bit flip inside a block is caught by that block's own $ZZ$ checks, six in all. A phase flip on any qubit of a block changes that block's sign between $\ket{000}+\ket{111}$ and $\ket{000}-\ket{111}$, and two six-qubit checks, $X_1X_2X_3X_4X_5X_6$ and $X_4X_5X_6X_7X_8X_9$, compare the signs of neighbouring blocks. A $Y$ error is both at once, since $Y=iXZ$, and both kinds of check fire.

Correcting $X$, $Y$ and $Z$ is enough for every error on one qubit. Any $2\times2$ matrix $E$ can be written as $E=aI+bX+cY+dZ$, so a general error on one qubit puts the code into a superposition of "nothing", "$X$", "$Y$" and "$Z$" on that qubit. The syndrome measurement picks one of the four, exactly as the rotation picked one of two in the [previous section](#discretisation), and the matching recovery finishes the job.

The program keeps the nine-qubit state as 512 amplitudes, measures the eight checks by projecting onto each pattern of outcomes, and corrects. It then applies an arbitrary error to qubit 5: a rotation combined with a phase shift, which has all four Pauli parts.

```python id="shor-key"
def project(psi, bits):                      # keep the part of psi with these eight check outcomes
    for s, b in zip(CHECKS, bits):
        psi = (psi + (-1) ** int(b) * pauli(psi, s)) / 2
    return psi
def syndrome(psi): return "".join("1" if np.vdot(psi, pauli(psi, s)).real < 0 else "0" for s in CHECKS)
TABLE = {"00000000": "I" * N}
for ch in "XYZ":
    for q in range(1, N + 1):                # the first single-qubit error found for each syndrome
        TABLE.setdefault(syndrome(pauli(code, on(ch, [q]))), on(ch, [q]))

def correct(err):                            # measure the checks, look up the fix, return (prob, fix, fidelity)
    out = []
    for bits, fix in TABLE.items():
        part = project(err, bits)
        p = np.vdot(part, part).real
        if p > 1e-12:
            out.append((p, fix, abs(np.vdot(code, pauli(part, fix))) ** 2 / p))
    return out
```

```text id="shor-out"
syndromes in the table, counting 00000000: 22
Z1, Z2 and Z3 all give 00000010 and the table fixes it with ZIIIIIIII
27 single-qubit Pauli errors: one outcome each: True  worst fidelity 1.0000
arbitrary error on qubit 5: outcome with probability 0.8568, fix IIIIIIIII, fidelity 1.0000
arbitrary error on qubit 5: outcome with probability 0.0053, fix IIIIXIIII, fidelity 1.0000
arbitrary error on qubit 5: outcome with probability 0.0820, fix IIIIYIIII, fidelity 1.0000
arbitrary error on qubit 5: outcome with probability 0.0559, fix IIIZIIIII, fidelity 1.0000
```

<details><summary>Full program: the Shor code on nine simulated qubits</summary>

```python title="shor.py"
import numpy as np

N = 9                                        # nine qubits, three blocks of three; qubit 1 is the leftmost bit
P = {"X": np.array([[0, 1], [1, 0]]), "Y": np.array([[0, -1j], [1j, 0]]), "Z": np.diag([1, -1])}
def gate(psi, g, k):                         # a 2x2 matrix g on qubit k
    t = np.tensordot(g, psi.reshape([2] * N), axes=([1], [k - 1]))
    return np.moveaxis(t, 0, k - 1).reshape(-1)
def pauli(psi, word):                        # word like "ZZIIIIIII": one letter per qubit
    for k, ch in enumerate(word, 1):
        psi = gate(psi, P[ch], k) if ch != "I" else psi
    return psi
def on(ch, qubits): return "".join(ch if q in qubits else "I" for q in range(1, N + 1))

CHECKS = [on("Z", (b, b + 1)) for b in (1, 2, 4, 5, 7, 8)] + [on("X", range(1, 7)), on("X", range(4, 10))]
plus, minus = np.eye(8)[0] + np.eye(8)[7], np.eye(8)[0] - np.eye(8)[7]    # |000> + |111>, |000> - |111>
code = (0.6 * np.kron(np.kron(plus, plus), plus) + 0.8 * np.kron(np.kron(minus, minus), minus)) / np.sqrt(8)

def project(psi, bits):                      # keep the part of psi with these eight check outcomes
    for s, b in zip(CHECKS, bits):
        psi = (psi + (-1) ** int(b) * pauli(psi, s)) / 2
    return psi
def syndrome(psi): return "".join("1" if np.vdot(psi, pauli(psi, s)).real < 0 else "0" for s in CHECKS)
TABLE = {"00000000": "I" * N}
for ch in "XYZ":
    for q in range(1, N + 1):                # the first single-qubit error found for each syndrome
        TABLE.setdefault(syndrome(pauli(code, on(ch, [q]))), on(ch, [q]))

def correct(err):                            # measure the checks, look up the fix, return (prob, fix, fidelity)
    out = []
    for bits, fix in TABLE.items():
        part = project(err, bits)
        p = np.vdot(part, part).real
        if p > 1e-12:
            out.append((p, fix, abs(np.vdot(code, pauli(part, fix))) ** 2 / p))
    return out

paulis = [correct(pauli(code, on(ch, [q]))) for ch in "XYZ" for q in range(1, N + 1)]
print("syndromes in the table, counting 00000000:", len(TABLE))
print("Z1, Z2 and Z3 all give", syndrome(pauli(code, on("Z", [1]))), "and the table fixes it with", TABLE["00000010"])
print("27 single-qubit Pauli errors: one outcome each:", all(len(r) == 1 for r in paulis),
      " worst fidelity", f"{min(r[0][2] for r in paulis):.4f}")
U = np.array([[np.cos(0.3), -np.sin(0.3)], [np.sin(0.3), np.cos(0.3)]]) @ np.diag([1, np.exp(0.5j)])
for p, fix, fid in correct(gate(code, U, 5)):
    print(f"arbitrary error on qubit 5: outcome with probability {p:.4f}, fix {fix}, fidelity {fid:.4f}")
```

</details>

The 27 single-qubit Pauli errors produce only 21 different nonzero syndromes, because $Z_1$, $Z_2$ and $Z_3$ all flip the sign of the first block and look identical. That is harmless: the table fixes all three with $Z_1$, and $Z_1Z_2$ or $Z_1Z_3$ leaves every codeword unchanged. A code in which different errors can share a recovery is called degenerate. The arbitrary error splits into four outcomes, and each one is repaired.

Shor's code and Andrew Steane's seven-qubit code of 1996 arrived less than two years after Shor's factoring algorithm. Until then several well-known physicists, Rolf Landauer among them, had argued in print that decoherence would keep quantum computing a fantasy. The codes did not show that a real machine could work, since correction itself uses noisy operations, but they changed the question from "is protection possible?" to "how good must the parts be?". The nine-qubit code is not the most economical; a five-qubit code is the smallest that corrects an arbitrary error on one qubit.

<Quiz id="q3" />

## The stabiliser language {#stabilisers}

Writing codewords out stops working quickly: a modest surface code uses 49 qubits, and a superposition of $2^{49}$ basis states is no way to describe a code. Instead we describe a code by its checks.

For the bit-flip code, $Z_1Z_2\ket{000}=\ket{000}$, and $Z_1Z_2\ket{111}=(-1)(-1)\ket{111}=\ket{111}$. The same holds for $Z_2Z_3$, so both codewords are [eigenvectors](/matrices-as-transformations#eigen) of both checks with eigenvalue $+1$. Each of the other six basis states gets a $-1$ from at least one check, so the states fixed by both checks are exactly the span of $\ket{000}$ and $\ket{111}$.

> [!DEFINITION] Stabiliser code
> A set $\mathcal S$ of Pauli operators that all commute with each other, the **stabilisers**, defines the code space $\mathcal C=\{\ket\phi: S\ket\phi=\ket\phi\text{ for every }S\in\mathcal S\}$. It is enough to list a few independent generators; for the bit-flip code they are $Z_1Z_2$ and $Z_2Z_3$, written $ZZI$ and $IZZ$ in papers, one letter per qubit.

The stabilisers must commute, because the checks have to be measured together and in any order. Errors are detected through the opposite relation. The Pauli matrices satisfy $XZ=-ZX$, so

$$
Z_1Z_2\big(X_1\ket\phi\big)=-X_1Z_1Z_2\ket\phi=-X_1\ket\phi
$$

for any codeword $\ket\phi$. After the error the state is an eigenvector of $Z_1Z_2$ with eigenvalue $-1$, and the check returns syndrome bit 1. In general a Pauli error $E$ flips the check $S$ exactly when $E$ and $S$ anticommute, and two Pauli strings anticommute when they hold different non-identity letters in an odd number of positions. The syndrome is simply the list of stabilisers that anticommute with the error, so building a code comes down to picking commuting Pauli strings for which each error we care about clashes with its own subset of them.

On $n$ qubits each independent stabiliser splits the space into a $+1$ half and a $-1$ half, so $n-k$ independent stabilisers leave a code space of dimension $2^n/2^{n-k}=2^k$: the code holds $k$ logical qubits. The bit-flip code has $n=3$ and two stabilisers, so $k=1$.

The **distance** $d$ of a code is the smallest number of qubits touched by an error that every check misses and that changes one codeword into another. Such an error commutes with all stabilisers but is not itself a product of them; these are the **logical operators**, written $\bar X$ and $\bar Z$. In the bit-flip code $\bar X=X_1X_2X_3$ swaps $\ket{\bar0}$ and $\ket{\bar1}$, and $\bar Z=Z_1$ keeps $\ket{\bar0}$ and sends $\ket{\bar1}$ to $-\ket{\bar1}$. A code of distance $d$ corrects any error on up to $\lfloor(d-1)/2\rfloor$ qubits, and its parameters are written $[[n,k,d]]$, with double brackets to separate quantum codes from classical $[n,k,d]$ codes. Against bit flips alone the bit-flip code is $[[3,1,3]]$; for arbitrary errors, Shor's code is $[[9,1,3]]$, Steane's is $[[7,1,3]]$ and the smallest possible is $[[5,1,3]]$.

The program computes syndromes from commutation alone, with no state vectors. For the five-qubit code it confirms that the four checks commute and that its 15 single-qubit errors give 15 different nonzero syndromes, every pattern four bits allow.

```python title="stabilisers.py"
from itertools import product

def anticommute(a, b):
    """Two Pauli words anticommute when they hold different non-identity letters at an odd number of places."""
    return sum(x != "I" and y != "I" and x != y for x, y in zip(a, b)) % 2 == 1

def syndrome(error, checks):
    return "".join("1" if anticommute(error, s) else "0" for s in checks)

def single_errors(n):
    return ["".join(ch if i == q else "I" for i in range(n)) for ch in "XYZ" for q in range(n)]

bitflip = ["ZZI", "IZZ"]
print("bit-flip code:", {e: syndrome(e, bitflip) for e in ["XII", "IXI", "IIX", "XIX", "ZII"]})

five = ["XZZXI", "IXZZX", "XIXZZ", "ZXIXZ"]          # the four checks of the five-qubit code
print("five-qubit checks commute:", not any(anticommute(a, b) for a, b in product(five, five)))
seen = {syndrome(e, five) for e in single_errors(5)}
print("single-qubit errors:", len(single_errors(5)), " distinct syndromes:", len(seen),
      " all nonzero:", "0000" not in seen, " possible nonzero syndromes:", 2 ** len(five) - 1)
logical_X, logical_Z = "XXXXX", "ZZZZZ"
print("XXXXX and ZZZZZ commute with every check:", not any(anticommute(L, s) for L in (logical_X, logical_Z) for s in five),
      " and anticommute with each other:", anticommute(logical_X, logical_Z))
```

```text id="stabilisers-out"
bit-flip code: {'XII': '10', 'IXI': '11', 'IIX': '01', 'XIX': '11', 'ZII': '00'}
five-qubit checks commute: True
single-qubit errors: 15  distinct syndromes: 15  all nonzero: True  possible nonzero syndromes: 15
XXXXX and ZZZZZ commute with every check: True  and anticommute with each other: True
```

The first line reproduces the decoding table, with $X_1X_3$ imitating $X_2$ and $Z_1$ passing unseen. The last line shows that the five-qubit code's logical operators slip past every check and anticommute with each other, as a logical $X$ and $Z$ must.

<Quiz id="q4" />

<Quiz id="q5" />

## The surface code {#surface-code}

The codes so far correct one error. To make a logical qubit as reliable as we like we need codes of growing distance, and for hardware each check should involve a few neighbouring qubits on the chip. The surface code meets both needs. It grew from Alexei Kitaev's toric code, proposed in 1997, which lives on the surface of a doughnut; Sergey Bravyi and Kitaev showed in 1998 how to cut it into a flat patch with boundaries. Google's experiments use it, as do most published resource estimates; IBM instead built its fault-tolerant roadmap on quantum LDPC codes, short for low-density parity-check.

Lay $d\times d$ data qubits on a square grid, with $d$ odd, and colour the squares between them like a chessboard. On an **X-face** a measurement qubit measures $XXXX$ on the four corners; on a **Z-face** it measures $ZZZZ$. Along the edges, half-faces with two data qubits complete the pattern: $X$ half-faces on the top and bottom edges, $Z$ half-faces on the left and right.

![A three by three grid of data qubits numbered 1 to 9 from the bottom left, row by row. Four square faces alternate between blue X faces and amber Z faces; half-round faces on the top and bottom edges are blue X faces, on the left and right edges amber Z faces. A small measurement qubit sits in each of the eight faces. The bottom row 1, 2, 3 is marked as logical Z and the left column 1, 4, 7 as logical X.](figures/surface-d3.svg)

*Figure 3. The distance-3 surface code: 9 data qubits, 8 measurement qubits, 17 in all.*

Every X-face commutes with every Z-face. Two faces that share qubits share exactly two, either an edge between two squares or the two qubits of a half-face, and on each shared qubit $X$ and $Z$ anticommute; the two minus signs cancel. Faces that share no qubit commute trivially. Each check touches only qubits next to its measurement qubit, and this locality makes the code buildable.

A single $Z$ error anticommutes with each X-face that contains it, which is two faces for an interior qubit and sometimes only one for a qubit on the edge. Those faces turn $-1$ and light up. A chain of $Z$ errors lights only the faces at its two ends, because a face in the middle of the chain contains two of the errors and their signs cancel. The decoder sees only the lit faces and must guess which chains produced them. The usual choice is the most likely explanation, the set of shortest chains that pairs up the lit faces or joins them to an edge. Finding it is minimum-weight perfect matching, a classical graph problem that ordinary computers solve quickly.

A chain from the left edge to the right edge has no ends inside the patch, so it lights nothing. It commutes with every stabiliser but is not a product of them, so it is a logical operator: $\bar Z=Z_1Z_2Z_3$ along the bottom row of Figure 3, and likewise $\bar X=X_1X_4X_7$ from bottom to top. The shortest such chain has $d$ qubits, so the code's distance is $d$. A chain whose two ends lie on one edge is harmless: $Z_1Z_4$ on the left edge is exactly the half-face check there. Counting qubits, there are $d^2$ data qubits and $d^2-1$ faces, so a distance-$d$ patch uses $2d^2-1$ physical qubits.

The program builds the layout for any odd $d$, confirms that all checks commute, and then plays with $Z$ errors at $d=3$.

```python title="surface.py"
from itertools import combinations

def layout(d):
    """Rotated surface code of odd distance d: data qubit (c, r) is number r*d + c + 1, counted from the bottom left."""
    q = lambda c, r: r * d + c + 1
    X, Z = [], []
    for i in range(d - 1):
        for j in range(d - 1):                                   # bulk faces, chessboard coloured
            (X if (i + j) % 2 == 0 else Z).append({q(i, j), q(i + 1, j), q(i, j + 1), q(i + 1, j + 1)})
        if i % 2 == 1: X.append({q(i, 0), q(i + 1, 0)})          # bottom edge: X faces
        if i % 2 == 0: X.append({q(i, d - 1), q(i + 1, d - 1)})  # top edge: X faces
        if i % 2 == 0: Z.append({q(0, i), q(0, i + 1)})          # left edge: Z faces
        if i % 2 == 1: Z.append({q(d - 1, i), q(d - 1, i + 1)})  # right edge: Z faces
    return X, Z

for d in (3, 5, 7):
    X, Z = layout(d)
    ok = all(len(x & z) % 2 == 0 for x in X for z in Z)          # an X face and a Z face share 0 or 2 qubits
    print(f"d = {d}: {d * d} data + {len(X) + len(Z)} measurement = {d * d + len(X) + len(Z)} qubits,",
          "all checks commute:", ok)

X, Z = layout(3)
lit = lambda zs: [sorted(f) for f in X if len(f & zs) % 2 == 1]  # X faces that a set of Z errors flips to -1
for err in ({5}, {1}, {4, 5}, {1, 2, 3}):
    print("Z errors on", sorted(err), "light the X faces", lit(err))
lightest = min((set(c) for w in range(1, 10) for c in combinations(range(1, 10), w)
                if not lit(set(c)) and len(set(c) & {1, 4, 7}) % 2 == 1), key=len)
print("lightest Z chain that no X face sees but that flips the logical qubit:", sorted(lightest))
```

```text id="surface-out"
d = 3: 9 data + 8 measurement = 17 qubits, all checks commute: True
d = 5: 25 data + 24 measurement = 49 qubits, all checks commute: True
d = 7: 49 data + 48 measurement = 97 qubits, all checks commute: True
Z errors on [5] light the X faces [[1, 2, 4, 5], [5, 6, 8, 9]]
Z errors on [1] light the X faces [[1, 2, 4, 5]]
Z errors on [4, 5] light the X faces [[5, 6, 8, 9]]
Z errors on [1, 2, 3] light the X faces []
lightest Z chain that no X face sees but that flips the logical qubit: [1, 2, 3]
```

The pair $Z_4Z_5$ shows why distance 3 corrects only one error. It lights a single face, and the shortest explanation is one $Z$ on qubit 6, which joins that face to the right edge. The decoder applies $Z_6$, and the total $Z_4Z_5Z_6$ runs from edge to edge: a logical error.

## What a logical qubit costs {#overhead}

Why should a larger patch be better? To fool the decoder, roughly $d/2$ physical errors must line up along a path across the patch, because the decoder then prefers the shorter completion on the other side. The number of such paths grows like $c^d$ for some constant $c$, and each happens with probability about $p^{d/2}$, so

$$
p_L\sim c^d\,p^{d/2}=\big(c^2p\big)^{d/2}.
$$

This falls as $d$ grows exactly when $c^2p<1$, that is, when $p$ is below the threshold $p_{th}=1/c^2$. Above it, a larger patch only offers more ways to fail. Simulations with realistic circuit noise put the surface-code threshold near $p_{th}\approx 10^{-2}$, one percent, and a widely used rule of thumb is

$$
p_L\approx0.1\left(\frac{p}{p_{th}}\right)^{(d+1)/2}.
$$

Take $p=10^{-3}$, so $p/p_{th}=0.1$ and $p_L\approx0.1\times10^{-(d+1)/2}$. Each step from $d$ to $d+2$ gains a factor of 10. For a target of $p_L=10^{-12}$ we need $(d+1)/2\ge11$, so $d=21$, and the patch has $2\cdot21^2-1=881$ physical qubits. The table lists more distances.

| $d$ | data $d^2$ | all $2d^2-1$ | $p_L$ at $p=10^{-3}$ |
|---|---|---|---|
| 3 | 9 | 17 | $10^{-3}$ |
| 5 | 25 | 49 | $10^{-4}$ |
| 7 | 49 | 97 | $10^{-5}$ |
| 9 | 81 | 161 | $10^{-6}$ |
| 11 | 121 | 241 | $10^{-7}$ |
| 15 | 225 | 449 | $10^{-9}$ |
| 21 | 441 | 881 | $10^{-12}$ |
| 27 | 729 | 1457 | $10^{-15}$ |

The cost depends strongly on $p$. At $p=10^{-4}$ each step of 2 in $d$ gains a factor of 100, and $d=11$ already reaches $10^{-12}$ with 241 qubits. A tenfold better physical error rate cuts the patch from 881 qubits to 241, about 3.7 times fewer, which is why laboratories put fidelity ahead of qubit count.

How small must $p_L$ be? A factoring run of the kind studied later in the series performs between $10^9$ and $10^{12}$ logical operations, so each must fail with probability below about $10^{-9}$ to $10^{-12}$; the $10^{-12}$ row covers every case. This table is the origin of the often-quoted rule that one logical qubit costs roughly a thousand physical ones, and the reason estimates for breaking RSA need from several hundred thousand to several million physical qubits.

<details><summary>Full program: the smallest distance for each target</summary>

```python title="overhead.py"
from fractions import Fraction

P_TH = Fraction(1, 100)                       # threshold of about one percent

def p_logical(p, d):
    """Rule of thumb for the surface code: 0.1 * (p / p_th) ** ((d + 1) / 2), exact for odd d."""
    return Fraction(1, 10) * (p / P_TH) ** ((d + 1) // 2)

def qubits(d):
    return 2 * d * d - 1                      # d*d data qubits and d*d - 1 measurement qubits

def smallest_d(p, target):
    d = 3
    while p_logical(p, d) > target:
        d += 2
    return d

for p in (Fraction(1, 1000), Fraction(1, 10000)):
    print(f"p = {float(p):.0e}")
    for target in (Fraction(1, 10**6), Fraction(1, 10**9), Fraction(1, 10**12), Fraction(1, 10**15)):
        d = smallest_d(p, target)
        print(f"  target {float(target):.0e}: d = {d:2d}, {qubits(d):5d} physical qubits per logical qubit")
d3, d4 = smallest_d(Fraction(1, 1000), Fraction(1, 10**12)), smallest_d(Fraction(1, 10000), Fraction(1, 10**12))
print(f"tenfold better p at 1e-12: {qubits(d3)} -> {qubits(d4)} qubits, {qubits(d3) / qubits(d4):.1f} times fewer")
```

```text id="overhead-out"
p = 1e-03
  target 1e-06: d =  9,   161 physical qubits per logical qubit
  target 1e-09: d = 15,   449 physical qubits per logical qubit
  target 1e-12: d = 21,   881 physical qubits per logical qubit
  target 1e-15: d = 27,  1457 physical qubits per logical qubit
p = 1e-04
  target 1e-06: d =  5,    49 physical qubits per logical qubit
  target 1e-09: d =  7,    97 physical qubits per logical qubit
  target 1e-12: d = 11,   241 physical qubits per logical qubit
  target 1e-15: d = 13,   337 physical qubits per logical qubit
tenfold better p at 1e-12: 881 -> 241 qubits, 3.7 times fewer
```

</details>

<Quiz id="q6" />

## Fault tolerance when the checks are noisy {#fault-tolerance}

So far the encoders, CNOTs and ancilla measurements were assumed perfect, yet they are built from the same noisy quantum gates as everything else. A faulty CNOT in a syndrome circuit can copy one ancilla error onto two data qubits, and a faulty measurement can report a wrong syndrome. A design that survives this is called **fault-tolerant**, and it follows three rules.

**One fault, one error.** A single faulty component may cause at most one error in each code block. The surface code meets this because each measurement qubit touches only its four neighbours, and the order of its four CNOTs is chosen so that a fault halfway through leaves an error pattern the decoder still handles.

**Repeat the checks.** A single round of syndrome measurement cannot be trusted, so the checks are measured about $d$ times in a row. The decoder then pairs changes in the syndrome across space and across time. A false reading appears once and disappears in the next round; a real error keeps showing until it is corrected.

**Logical operations must not spread errors within a block.** They must never couple two qubits of the same block, where one error could become two. A **transversal** quantum gate, the same single-qubit gate on every physical qubit, meets this automatically. In the surface code $\bar X$ and $\bar Z$ are chains of single-qubit Paulis, which cannot spread errors, and a logical CNOT between two patches is made by **lattice surgery**, which merges the two patches along an edge and splits them again.

With these rules the crossing point from the [break-even section](#break-even) survives, at a much smaller error rate.

> [!THEOREM] The threshold theorem (informal)
> There is a constant $p_{th}>0$ with the following property. Suppose every quantum gate, state preparation and measurement fails independently with probability at most $p<p_{th}$, many quantum gates may act at once, and new qubits in $\ket0$ can be supplied at any time. Then for every target $\epsilon$, a circuit of $G$ gates has a fault-tolerant version that uses $O\big(G\,\mathrm{polylog}(G/\epsilon)\big)$ physical quantum gates and fails with probability at most $\epsilon$.

Here $\mathrm{polylog}(x)$ means $(\log x)^c$ for some fixed $c$, a slowly growing factor: making a computation a million times more reliable costs a modest multiple of extra hardware. Several groups proved versions of the theorem in the late 1990s, among them Dorit Aharonov and Michael Ben-Or, Kitaev, Emanuel Knill with Raymond Laflamme and Wojciech Zurek, and John Preskill. Below threshold, adding redundancy helps; above it the theorem promises nothing. For the surface code the practical threshold is about $10^{-2}$.

> [!DEEPER] Going deeper: where the polylog comes from
> The earliest proofs used concatenation. Encode each qubit in a distance-3 code and run every operation fault-tolerantly, so that a logical failure needs two faults: $p_1\approx Ap^2$ for some constant $A$ that counts the fault pairs. Encode each of those qubits again, and $p_2\approx A p_1^2$, so after $k$ levels $p_k\approx(Ap)^{2^k}/A$. If $Ap<1$ this falls doubly exponentially, so the number of levels needed to reach a target grows only like the logarithm of the logarithm of the target, and the size of the encoding, a constant to the power $k$, grows like a power of a logarithm. The threshold of this argument is $1/A$.

Bryan Eastin and Emanuel Knill proved in 2009 that no code can implement a universal set of quantum gates transversally. In the surface code the Clifford gates, $H$, $S$ and CNOT, are cheap, but the $T$ gate is expensive. It is applied by preparing a **magic state** $\ket T=\big(\ket0+e^{i\pi/4}\ket1\big)/\sqrt2$ and consuming it in a small circuit of Clifford gates and a measurement. Magic states made directly are too noisy, so **magic state distillation** takes many noisy copies, checks them with a small code, and keeps fewer, cleaner ones, repeating as needed. Each distilled state costs the equivalent of tens to hundreds of logical qubits held for one round of checks. Resource estimates therefore count $T$ gates first. Running Shor's algorithm against RSA-2048 takes of order $10^9$ Toffoli gates, and with about seven $T$ gates per Toffoli in the standard construction that is about $10^{10}$ $T$ gates. Magic state cultivation, introduced by Craig Gidney, Noah Shutty and Cody Jones in 2024, grows magic states more cheaply, and it is one reason estimates from 2025 are lower than those from 2019.

A resource estimate rests on a few assumptions. The physical error rate sets the distance $d$. The cycle time is how long the machine takes to measure every stabiliser once. The reaction time is the delay before the decoder's verdict is available, which matters because the correction after each $T$ operation depends on decoded syndromes. The qubit count is the number of logical qubits, magic-state factories included, times $2d^2-1$. A typical set of assumptions is $p=10^{-3}$, a cycle time of 1 µs and a reaction time of 10 µs. When a new estimate is ten times smaller than an old one, ask which of these changed.

<Quiz id="q7" />

## Where things stood in December 2026 {#december-2026}

John Preskill named the present era NISQ, for noisy intermediate-scale quantum. A NISQ device offers from a few dozen up to a few thousand physical qubits and corrects none of its errors. Its two-qubit gate errors sit around $10^{-3}$, so noise wins once a circuit is more than a few hundred to a few thousand quantum gates long. Such machines cannot run Shor's algorithm beyond toy numbers. As of December 2026 no NISQ device had solved a useful problem out of classical reach; the claims of quantum advantage concern contrived sampling tasks, and some of them are contested. Fault-tolerant quantum computing (FTQC), with error correction good enough for circuits of any length, did not yet exist at scale. Between 2023 and 2026 came a series of milestones.

**Below threshold.** Google's Willow chip, announced in December 2024, ran surface codes of distance 3, 5 and 7, and the logical error rate fell by about a factor of 2 with each step of 2 in $d$. In the rule of thumb the factor per step is $p_{th}/p$, so a factor of 2 means the physical error rate was about half the threshold. At $p/p_{th}=0.1$ the factor would be 10; at Willow's factor, reaching $10^{-12}$ would need far larger distances than the table shows. A neutral-atom array of up to 448 atoms later ran the surface code about 2.1 times below threshold, and in an October 2026 preprint Quantinuum's Helios trapped-ion machine ran colour codes at distances 3, 5 and 7 with the logical error falling by about a factor of 12 per step.

**Logical better than physical.** Quantinuum and a Harvard and QuEra team showed logical qubits with lower error rates than their physical qubits, including entangling operations between logical qubits. A Harvard, QuEra, MIT and NIST experiment ran 48 logical qubits, with post-selection, which means discarding runs in which an error was detected.

**Real-time decoding.** Several groups decoded syndromes fast enough to keep up with the machine. This had long been a bottleneck, and it is required for fault-tolerant $T$ operations.

To judge an announcement, ask four questions. Are the qubits physical or logical? What is the code distance? What is the physical error rate? Does the logical error fall as the distance grows?

The same chain of reasoning matters for cryptography. [RSA](/rsa) is broken by Shor's algorithm, which is a theorem. Roughly a thousand high-quality logical qubits performing of order $10^9$ Toffoli operations would be enough for RSA-2048, which is a calculation. At present error rates each logical qubit needs on the order of a thousand physical ones, which is also a calculation. Physical error rates have dropped below threshold and keep falling, which became an experimental fact in 2024. What remains is time and money, and that is the case for moving to post-quantum cryptography now.

<Quiz id="q8" />

## A last exercise: reading a press release {#last-exercise}

A company announces "a 1000-qubit processor with logical error rate $10^{-6}$". The fine print says the 1000 qubits are physical, the code is a surface code, and the physical error rate is $10^{-3}$. Using the rule of thumb with $p_{th}=10^{-2}$, what distance gives $10^{-6}$, how many such logical qubits fit on the chip, and could the chip run a computation that needs $p_L=10^{-12}$ on even one logical qubit?

> [!SOLUTION] Show solution
> 1. With $p/p_{th}=0.1$, the rule gives $p_L\approx10^{-1-(d+1)/2}$. Setting this to $10^{-6}$ gives $(d+1)/2=5$, so $d=9$.
> 2. One distance-9 patch uses $2\cdot9^2-1=161$ physical qubits, so 1000 qubits hold 6 patches, with 34 qubits left over and nothing spare for magic-state factories.
> 3. A target of $10^{-12}$ needs $d=21$, which is 881 qubits for one logical qubit. That fits, but only one, and a computation needs many.
>
> The headline number is true and still far from what a useful fault-tolerant computation needs. The [next chapter](/building-a-quantum-computer) looks at the hardware that would have to supply those qubits.

## Sources {#sources}

- Shor, "Scheme for Reducing Decoherence in Quantum Computer Memory", *Physical Review A*, 1995.
- Steane, "Error Correcting Codes in Quantum Theory", *Physical Review Letters*, 1996.
- Laflamme, Miquel, Paz and Zurek, "Perfect Quantum Error Correcting Code", *Physical Review Letters*, 1996.
- Landauer, "Is Quantum Mechanics Useful?", *Philosophical Transactions of the Royal Society A*, 1995.
- Kitaev, "Fault-Tolerant Quantum Computation by Anyons", *Annals of Physics*, 2003 (preprint 1997).
- Bravyi and Kitaev, "Quantum Codes on a Lattice with Boundary", arXiv quant-ph/9811052, 1998.
- Fowler, Mariantoni, Martinis and Cleland, "Surface Codes: Towards Practical Large-Scale Quantum Computation", *Physical Review A*, 2012.
- Fowler and Gidney, "Low Overhead Quantum Computation Using Lattice Surgery", arXiv 1808.06709, 2018.
- Aharonov and Ben-Or, "Fault-Tolerant Quantum Computation with Constant Error", STOC 1997.
- Knill, Laflamme and Zurek, "Resilient Quantum Computation", *Science*, 1998.
- Preskill, "Reliable Quantum Computers", *Proceedings of the Royal Society A*, 1998.
- Eastin and Knill, "Restrictions on Transversal Encoded Quantum Gate Sets", *Physical Review Letters*, 2009.
- Gidney, Shutty and Jones, "Magic State Cultivation", arXiv 2409.17595, 2024.
- Gidney and Ekerå, "How to Factor 2048 Bit RSA Integers in 8 Hours Using 20 Million Noisy Qubits", *Quantum*, 2021.
- Preskill, "Quantum Computing in the NISQ Era and Beyond", *Quantum*, 2018.
- Google Quantum AI and collaborators, "Quantum Error Correction below the Surface Code Threshold", *Nature*, 2025.
- Bluvstein et al., "Logical Quantum Processor Based on Reconfigurable Atom Arrays", *Nature*, 2024.
- Bluvstein et al., "A Fault-Tolerant Neutral-Atom Architecture for Universal Quantum Computation", *Nature*, 2026.
- Lavasani et al., "Quantum Error Correction Well below the Color Code Threshold", arXiv 2610.24077, 2026.
