---
title: "Randomness, Reversibility and the Road to Quantum"
slug: "randomness-and-reversible-computing"
date: "2026-12-24"
updated: "2026-12-24"
description: "An unsure bit is a probability vector and a noisy logic gate is a stochastic matrix. Erasing a bit costs heat, reversible gates such as Toffoli compute everything without erasing, and Bennett's trick cleans up the garbage, which is the classical groundwork for quantum gates."
tags: [quantum-computing, probability-vectors, stochastic-matrices, landauer, reversible-computing, toffoli, bennett, uncomputation]
series: "quantum-computing"
series_order: 4
teaches: [qc-probability-vectors, qc-stochastic-matrices, qc-joint-distributions-and-correlation, qc-bpp, qc-landauer-principle, qc-reversible-gates, qc-toffoli-universality, qc-ancilla-and-garbage, qc-bennett-uncomputation, qc-oracle-form, qc-reversible-full-adder]
mentions: [nand-universality, extended-church-turing-thesis, entropy, primality-testing, unitary-matrix, entanglement, interference]
prerequisites: [information-is-physical, what-makes-a-problem-hard]
merged_from: []
---

A quantum computer holds a list of numbers and changes it by multiplying the list by matrices. That sounds exotic, but an ordinary computer that flips coins can be described in exactly the same way, and the quantum rules differ from the coin rules in only three places. This chapter builds the coin version first, so that the later chapters can point at those three places precisely.

The second half takes up a rule that every quantum gate obeys: it must be reversible, which means the inputs can always be recovered from the outputs. Reversibility turns out to be a question about heat as much as about logic, and making a classical computation reversible costs far less than you might expect. The programs here are small models written for learning; serious simulation work uses tested numerical libraries.

**Prerequisites:** [bits and logic circuits](/information-is-physical) for truth tables and the universality of NAND, and [what makes a problem hard](/what-makes-a-problem-hard) for polynomial time and the class P.

## A bit you are unsure about {#unsure-bit}

A friend flips a bent coin, writes the result as a bit on a slip of paper and turns the slip face down. The bit on the slip is 0 or 1, definitely one of them. What you have is knowledge about it: from experience with this coin you know that the bit is 0 with probability 0.7 and 1 with probability 0.3. Stack the two numbers in a column, the probability of 0 on top:

$$
\vec p = \begin{pmatrix} p_0 \\ p_1 \end{pmatrix} = \begin{pmatrix} 0.7 \\ 0.3 \end{pmatrix}.
$$

> [!DEFINITION] Probability vector
> A probability vector for one bit is a column $\vec p = (p_0, p_1)^T$ with $p_0 \ge 0$, $p_1 \ge 0$ and $p_0 + p_1 = 1$. A bit that is definitely 0 has the vector $(1, 0)^T$, a bit that is definitely 1 has $(0, 1)^T$, and a fair coin has $(1/2, 1/2)^T$.

The vector records what you know about the bit. It is not a property of the slip. Two people with different information can hold different vectors for the same slip, and when your friend turns the slip over, your vector jumps to $(1, 0)^T$ or $(0, 1)^T$ although the bit itself did nothing. Keep this reading in mind. The quantum chapters make a stronger claim about their own vectors, and the difference between the two readings is where most of the surprises of quantum mechanics come from.

### Logic gates become matrices {#gates-as-matrices}

Send the hidden bit through a NOT gate. If it was 0 it is now 1, and the other way round, so the two probabilities swap places and your new vector is $(0.3, 0.7)^T$. A matrix does exactly this:

$$
X\begin{pmatrix} p_0 \\ p_1 \end{pmatrix}
= \begin{pmatrix} 0 & 1 \\ 1 & 0 \end{pmatrix}\begin{pmatrix} p_0 \\ p_1 \end{pmatrix}
= \begin{pmatrix} p_1 \\ p_0 \end{pmatrix}.
$$

The rule for a matrix times a column vector is the one to remember for the rest of the series: entry $i$ of the result is row $i$ of the matrix, multiplied entry by entry with the vector and added up. The top row of $X$ is $(0, 1)$, so the top entry of the result is $0 \cdot p_0 + 1 \cdot p_1 = p_1$. The bottom row is $(1, 0)$ and gives $1 \cdot p_0 + 0 \cdot p_1 = p_0$.

A NOT gate is tidy because it always does the same thing. Real wires are not always so obliging. A **noisy wire** passes its bit through unchanged with probability $1 - \epsilon$ and flips it with probability $\epsilon$, where $\epsilon$ (epsilon) is a small number such as 0.1. The bit comes out as 0 in two ways: it went in as 0 and survived, or it went in as 1 and flipped. Adding the two cases,

$$
\begin{aligned}
p_0' &= (1-\epsilon)\,p_0 + \epsilon\, p_1,\\
p_1' &= \epsilon\, p_0 + (1-\epsilon)\,p_1,
\end{aligned}
$$

and the matrix of the noisy wire is

$$
N = \begin{pmatrix} 1-\epsilon & \epsilon \\ \epsilon & 1-\epsilon \end{pmatrix}.
$$

With $\epsilon = 0.1$ and the bent coin's bit, $p_0' = 0.9 \times 0.7 + 0.1 \times 0.3 = 0.66$ and $p_1' = 0.34$. The wire has made you a little less sure.

The columns of $N$ have a meaning of their own. Feed in a definite 0, the vector $(1, 0)^T$. The row rule picks out the first column, $(1-\epsilon, \epsilon)^T$: the output is 0 with probability $1-\epsilon$ and 1 with probability $\epsilon$. In general, **column $j$ is the output distribution for the definite input $j$**. Each column is therefore a probability vector, and that is why its entries add up to 1.

> [!DEFINITION] Stochastic matrix
> A square matrix is stochastic when all its entries are nonnegative and every column sums to 1.

Any classical operation on an unsure bit, whether it is fixed or involves chance, is described by a stochastic matrix. To find the matrix, ask for each definite input what the distribution of outputs is, and write those distributions down as the columns. A deterministic logic gate has a single 1 in every column. The rows carry no such rule. The operation that resets a bit to 0, whatever the bit was, has the matrix

$$
R = \begin{pmatrix} 1 & 1 \\ 0 & 0 \end{pmatrix},
$$

whose rows add up to 2 and 0. This reset operation will come back in the [next section](#landauer), where it turns out to cost energy.

<Quiz id="q1" />

### Circuits multiply matrices {#composition}

Send the bit through a logic gate $A$ and then through a second one, $B$. The vector after $A$ is $A\vec p$, and after $B$ it is $B(A\vec p)$. Matrix multiplication is built so that this equals $(BA)\vec p$, and so the matrix of the two-step circuit is the product $BA$. The first logic gate stands on the right, which is the reverse of the order in which you draw a circuit from left to right. The product has a direct reading too: column $j$ of $BA$ is $B$ applied to column $j$ of $A$, which says "take definite input $j$, pass it through $A$, then through $B$".

Two noisy wires in series give

$$
N^2 = \begin{pmatrix} (1-\epsilon)^2 + \epsilon^2 & 2\epsilon(1-\epsilon) \\ 2\epsilon(1-\epsilon) & (1-\epsilon)^2 + \epsilon^2 \end{pmatrix}.
$$

Each entry tells a story. The top-left entry is the chance that a 0 leaves as a 0: either neither wire flips it, $(1-\epsilon)^2$, or both do, $\epsilon^2$. The top-right entry is the chance that a 1 leaves as a 0, which needs exactly one flip, and that flip can happen on the first wire or the second, $2\epsilon(1-\epsilon)$. The column still sums to 1 because

$$
\begin{aligned}
&(1-\epsilon)^2 + \epsilon^2 + 2\epsilon(1-\epsilon)\\
&\quad = \big((1-\epsilon) + \epsilon\big)^2 = 1.
\end{aligned}
$$

With $\epsilon = 0.1$ the diagonal entries are $0.81 + 0.01 = 0.82$ and the others are 0.18, so two wires flip a bit with probability 0.18, a little less than twice the single-wire 0.1, because two flips undo each other.

<Quiz id="q2" />

### Two bits and correlations {#two-bits}

Two unsure bits have four possible patterns, 00, 01, 10 and 11, and your knowledge is a vector of four probabilities in that order. If the bits come from separate coins that do not influence each other, each probability is a product: the chance of 01 is the chance that the first bit is 0 times the chance that the second is 1.

> [!DEFINITION] Tensor product of two probability vectors
> For independent bits with vectors $\vec p$ and $\vec q$, the joint vector is
> $$\vec p \otimes \vec q = (p_0 q_0,\; p_0 q_1,\; p_1 q_0,\; p_1 q_1)^T.$$

Take the bent coin's bit $\vec p = (0.7, 0.3)^T$ as the first bit and a fair coin as the second. The joint vector is $(0.35, 0.35, 0.15, 0.15)^T$. Three bits need eight entries, and in general $n$ unsure bits need $2^n$ entries, one for every pattern. Ten bits already need 1024 numbers. Quantum computers have the same exponential bookkeeping, and later chapters return to it.

Not every four-entry vector is a product. Suppose your friend flips one fair coin and copies the result onto two slips. The slips agree, and you do not know which way: the vector is $(1/2, 0, 0, 1/2)^T$. If it were $\vec p \otimes \vec q$, the zero in position 01 would need $p_0 q_1 = 0$, so $p_0 = 0$ or $q_1 = 0$. But the first entry $p_0 q_0 = 1/2$ is not zero, so $p_0 \ne 0$, and the last entry $p_1 q_1 = 1/2$ is not zero, so $q_1 \ne 0$. Both cannot hold. Bits like these are **correlated**: learning one tells you the other. The quantum version of this situation is called entanglement, and it gets a chapter of its own later in the series.

There is a quick test for two bits. In a product, the outer entries multiply to $p_0 q_0 \cdot p_1 q_1$ and the inner entries to $p_0 q_1 \cdot p_1 q_0$, which is the same number. The copied coin gives $1/4$ for the outer pair and 0 for the inner pair. The program below checks everything in this section with exact fractions.

```python title="prob_bits.py"
# Unsure bits as probability vectors, gates as stochastic matrices.
from fractions import Fraction as F


def apply(M, p):                        # matrix times column vector, row by row
    return [sum(M[i][j] * p[j] for j in range(len(p))) for i in range(len(M))]


def then(B, A):                         # the matrix of "A, then B": column j is B(column j of A)
    cols = [apply(B, [row[j] for row in A]) for j in range(len(A[0]))]
    return [list(r) for r in zip(*cols)]


def show(v):
    return "(" + ", ".join(f"{float(x):g}" for x in v) + ")"


NOT = [[0, 1], [1, 0]]
eps = F(1, 10)
N = [[1 - eps, eps], [eps, 1 - eps]]
p, q = [F(7, 10), F(3, 10)], [F(1, 2), F(1, 2)]
NN = then(N, N)
print("NOT p          :", show(apply(NOT, p)))
print("N p            :", show(apply(N, p)))
print("N N            :", show(NN[0]), show(NN[1]))
print("column sums    :", [int(sum(c)) for c in zip(*NN)])
print("N(N p) = (NN)p :", apply(N, apply(N, p)) == apply(NN, p))
pq = [a * b for a in p for b in q]      # entries for 00, 01, 10, 11
print("p (x) q        :", show(pq))
r = [F(1, 2), 0, 0, F(1, 2)]            # one fair coin written on two papers
for name, v in (("p (x) q", pq), ("r      ", r)):    # a product has v00*v11 == v01*v10
    print(name + " test   :", show([v[0] * v[3], v[1] * v[2]]))
```

```text id="prob_bits-out"
NOT p          : (0.3, 0.7)
N p            : (0.66, 0.34)
N N            : (0.82, 0.18) (0.18, 0.82)
column sums    : [1, 1]
N(N p) = (NN)p : True
p (x) q        : (0.35, 0.35, 0.15, 0.15)
p (x) q test   : (0.0525, 0.0525)
r       test   : (0.25, 0)
```

### Coins as a computing resource {#bpp}

Coins are useful inside algorithms as well as in thought experiments. The classic example is primality. In 1977 Solovay and Strassen published a test that picks random numbers and checks an identity that every prime satisfies; a composite number is caught in each round with probability at least one half, so a few dozen rounds leave almost no doubt. A deterministic polynomial-time test was found only in 2002 by Agrawal, Kayal and Saxena (published in 2004), and in practice the randomised tests are still used because they are much faster. The cryptography series covers these tests in [primality testing and factoring](/primality-testing-and-factoring).

> [!DEFINITION] BPP
> BPP (bounded-error probabilistic polynomial time) is the class of decision problems that some polynomial-time algorithm with access to fair coins answers correctly with probability at least $2/3$ on every input, so its error is at most $1/3$ on every input.

The $1/3$ is arbitrary, because repetition drives the error down. Run the algorithm $k$ times with fresh coins and report the majority answer. With three runs the majority is wrong only if at least two runs are wrong:

$$
3\left(\tfrac13\right)^2\tfrac23 + \left(\tfrac13\right)^3 = \tfrac{7}{27} \approx 0.26 .
$$

With 51 runs the error is below 1%, and it keeps falling exponentially as $k$ grows. BPP is the class that the extended Church-Turing thesis from the [previous chapter](/what-makes-a-problem-hard) calls "efficient": a probabilistic Turing machine can imitate any reasonable machine while paying only a polynomial factor in time. Most researchers believe that BPP equals P, so that coins never make an exponential difference, but nobody has proved it. Nobody expects the quantum analogue to hold, and that expectation is what makes quantum computing interesting.

<Quiz id="q3" />

## Where the information goes {#landauer}

Look at the truth table of AND. Four inputs, 00, 01, 10 and 11, go to two outputs, and three of the inputs land on the same output 0. If someone shows you that output, you cannot say which of the three inputs produced it. The AND gate has thrown information away.

![Two mapping diagrams side by side. On the left, AND: four input boxes 00, 01, 10 and 11 in a column, with arrows to two output boxes; the arrows from 00, 01 and 10 all meet at output 0 and the arrow from 11 goes to output 1. On the right, NOT: input 0 goes to output 1 and input 1 goes to output 0, two crossing arrows, one per output.](figures/and-vs-not.svg)

*Figure 1. AND sends three inputs to one output, so the input cannot be recovered. NOT pairs inputs and outputs one to one.*

OR, NAND, NOR and XOR fail in the same way: each sends four inputs to two outputs, so at least two inputs must share an output. Among the logic gates of the [first chapter](/information-is-physical), only NOT can be undone.

The laws of physics, on the other hand, run backwards perfectly well. Both classical mechanics and quantum mechanics are reversible: from the exact present state of every particle you could in principle compute the past, and no two distinct microscopic states ever end up identical. So when an AND gate merges 00 and 01 into the same output, the difference between them cannot vanish. It moves into the gate's surroundings, which end up in slightly different states depending on the input. That uncontrolled spread of information into the environment is what we call heat.

### Landauer's bound {#landauer-bound}

Physics measures missing information with entropy.

> [!DEFINITION] Entropy
> A system that is equally likely to be in any of $W$ microscopic states has entropy $S = k_B \ln W$, where Boltzmann's constant is $k_B = 1.380649 \times 10^{-23}$ J/K exactly.

**Erasing** a bit means resetting it to 0 without knowing its value, the operation $R$ from the [first section](#gates-as-matrices). Take a bit that is equally likely to be 0 or 1. Before the reset it has two equally likely states, afterwards one, so its entropy falls by

$$
\Delta S = k_B \ln 2 - k_B \ln 1 = k_B \ln 2 .
$$

The second law of thermodynamics says that the total entropy of a closed system cannot decrease, so the environment must gain at least $k_B \ln 2$. An environment at temperature $T$ gains entropy $\Delta S$ only by receiving heat $Q = T\,\Delta S$. Hence every erasure of a fair bit releases at least

$$
Q \ge k_B T \ln 2 .
$$

This is **Landauer's principle**, published by Rolf Landauer in 1961: a logically irreversible operation must dissipate heat. At room temperature, $T = 300$ K,

$$
\begin{aligned}
Q &\ge 1.38 \times 10^{-23} \times 300 \times 0.693\ \text{J}\\
&\approx 2.9 \times 10^{-21}\ \text{J},
\end{aligned}
$$

about 3 zeptojoules per bit. This is a floor for any logic gate that erases.

Real chips are nowhere near the floor. Switching a CMOS logic gate costs roughly 50 attojoules to a few femtojoules, according to a 2017 survey by David Miller. Even 50 aJ is about 17,000 times the Landauer bound, and 3 fJ is about a million times it. Almost all of that energy goes into charging and discharging the capacitance of wires and transistors through their resistance, which has nothing to do with Landauer. Switching energies fell steadily as transistors shrank, and they remain far above the bound.

The bound itself has been measured. In 2012 Bérut and colleagues trapped a single microscopic bead in a laser trap with two wells, one standing for 0 and one for 1, and reset it by tilting and lowering the barrier between the wells. Over many repetitions, the average heat released approached $k_B T \ln 2$ as the erasure was performed more and more slowly.

The bound charges for erasure only. A logic gate that keeps its inputs recoverable erases nothing, so physics puts no lower limit on its energy: run slowly enough, it can in principle use as little as you like. That is the first reason to study reversible computing. The second matters even more for this series. A qubit is carried by a tiny, isolated physical system whose dynamics are reversible, and there is no reservoir attached that could quietly absorb discarded entropy without disturbing the computation. A quantum computer therefore has to compute with reversible operations whatever its energy budget.

> [!DEEPER] Going deeper
> The bound $k_B T \ln 2$ is for a bit that is equally likely to be 0 or 1. For a bit that is 0 with probability $p$, the minimum heat is $k_B T \ln 2 \cdot H(p)$, where $H(p) = -p\log_2 p - (1-p)\log_2(1-p)$ is the Shannon entropy in bits. A bit known to be 0 has $H = 0$ and costs nothing to reset, since resetting it changes nothing. A bit that is 0 with probability 0.9 has $H(0.9) \approx 0.47$ and needs at least about $0.47$ times the fair-bit bound.

<Quiz id="q4" />

## Reversible logic gates {#reversible-gates}

A logic gate is **reversible** when its input can always be recovered from its output. For bits this means the gate is a one-to-one map from the $2^n$ input patterns onto the $2^n$ output patterns, so it simply reorders the rows of the truth table: it is a permutation of the patterns. So the number of output bits of a reversible logic gate equals its number of input bits: with fewer outputs, some outputs would have to be shared. Two inputs and one output means four patterns squeezed into two.

NOT is the one-bit example: it swaps the patterns 0 and 1. The three logic gates below are the standard multi-bit ones, and the later chapters on quantum circuits use all three.

**CNOT** (controlled NOT) takes two bits, a control $a$ and a target $b$, and flips the target when the control is 1:

$$
\mathrm{CNOT}(a, b) = (a,\; a \oplus b).
$$

| $a$ | $b$ | $a$ out | $a \oplus b$ out |
|---|---|---|---|
| 0 | 0 | 0 | 0 |
| 0 | 1 | 0 | 1 |
| 1 | 0 | 1 | 1 |
| 1 | 1 | 1 | 0 |

Applying CNOT twice gives $(a,\, a \oplus a \oplus b) = (a, b)$, because $a \oplus a = 0$, so CNOT is its own inverse. You can think of it as an XOR gate made reversible by keeping a copy of one input.

**Toffoli** (controlled-controlled NOT) takes two controls and a target and flips the target only when both controls are 1:

$$
T(a, b, c) = (a,\; b,\; c \oplus ab).
$$

Only two of the eight rows change, $110 \mapsto 111$ and $111 \mapsto 110$; every row with $a = 0$ or $b = 0$ passes through unchanged. As a permutation of the eight patterns, Toffoli is a single swap of two patterns, and doing it twice puts them back, so Toffoli is also its own inverse.

**Fredkin** (controlled swap) takes a control $a$ and swaps the other two bits when $a = 1$:

$$
\begin{aligned}
F(a, b, c) &= (a,\ b',\ c'),\\
b' &= (1-a)b + ac,\\
c' &= (1-a)c + ab.
\end{aligned}
$$

With $a = 0$ the output is $(0, b, c)$ and with $a = 1$ it is $(1, c, b)$. Swapping twice changes nothing, so Fredkin is its own inverse too. A swap moves bits around without creating or destroying any, so Fredkin keeps the number of 1s the same on every row. That property made it attractive for the billiard-ball model of computing, in which bits are balls that collide in a frictionless box, and balls can neither appear nor disappear.

![Three circuit diagrams, time running left to right, each horizontal line a bit. CNOT: a filled dot on line a joined by a vertical line to a circle with a plus on line b; outputs a and a xor b. Toffoli: filled dots on lines a and b joined to a circle with a plus on line c; outputs a, b and c xor ab. Fredkin: a filled dot on line a joined to two crosses on lines b and c; outputs a, b prime and c prime, with a note that b and c are swapped when a is 1.](figures/reversible-gates.svg)

*Figure 2. CNOT, Toffoli and Fredkin as circuit symbols. A dot marks a control, a circled plus a target that is flipped, and a pair of crosses two bits that are swapped.*

The next program checks each of the three on every input pattern: that it is one to one, that it is its own inverse, whether it keeps the number of 1s, and which patterns it moves.

```python title="rev_gates.py"
# CNOT, Toffoli and Fredkin as functions on bits, checked on every input pattern.
from itertools import product


def cnot(a, b):
    return a, a ^ b


def toffoli(a, b, c):
    return a, b, c ^ (a & b)


def fredkin(a, b, c):                       # controlled swap
    return (a, c, b) if a else (a, b, c)


def bits(t):
    return "".join(map(str, t))


for name, g, n in (("CNOT", cnot, 2), ("Toffoli", toffoli, 3), ("Fredkin", fredkin, 3)):
    rows = list(product((0, 1), repeat=n))
    outs = [g(*x) for x in rows]
    moved = [bits(x) + "->" + bits(y) for x, y in zip(rows, outs) if x != y]
    print(f"{name}: bijection {len(set(outs)) == len(rows)},",
          f"self-inverse {all(g(*g(*x)) == x for x in rows)},",
          f"keeps the number of 1s {all(sum(x) == sum(y) for x, y in zip(rows, outs))}")
    print("   moves only", ", ".join(moved))
print("Fredkin formula:", all(fredkin(a, b, c) == (a, (1 - a) * b + a * c, (1 - a) * c + a * b)
                              for a, b, c in product((0, 1), repeat=3)))
```

```text id="rev_gates-out"
CNOT: bijection True, self-inverse True, keeps the number of 1s False
   moves only 10->11, 11->10
Toffoli: bijection True, self-inverse True, keeps the number of 1s False
   moves only 110->111, 111->110
Fredkin: bijection True, self-inverse True, keeps the number of 1s True
   moves only 101->110, 110->101
Fredkin formula: True
```

<Quiz id="q5" />

## Toffoli is universal {#toffoli-universal}

Toffoli on its own, given a supply of extra bits set to known values, can carry out any classical computation. The extra bits have a name.

> [!DEFINITION] Ancilla
> An ancilla is an extra input bit fixed to a known constant, 0 or 1, that a reversible circuit uses as scratch space.

Fixing inputs of $T(a, b, c) = (a, b, c \oplus ab)$ produces the basic logic gates one after another. Recall that $1 \oplus x = \lnot x$, so a target that starts at 1 ends as $1 \oplus ab = \lnot(ab)$, and a target $c$ flipped by two controls set to 1 ends as $c \oplus 1 = \lnot c$.

$$
\begin{aligned}
\text{AND:}\quad & T(a, b, 0) = (a,\, b,\, ab)\\
\text{NAND:}\quad & T(a, b, 1) = (a,\, b,\, \lnot(ab))\\
\text{NOT:}\quad & T(1, 1, c) = (1,\, 1,\, \lnot c)\\
\text{fan-out:}\quad & T(1, a, 0) = (1,\, a,\, a)
\end{aligned}
$$

The last line deserves a comment. In an ordinary circuit a wire can simply branch, so one value feeds two logic gates. A reversible circuit cannot do that. Read backwards, a branch would merge two wires into one, and if the two wires carried different values there would be no single value to send back, so the reverse would not be a function. Copying a bit in a reversible circuit therefore takes a gate, and the Toffoli gate with $a$ on its middle line, a 1 on top and a 0 at the bottom does it.

NAND is universal, as the [first chapter](/information-is-physical) showed, and fan-out is the only other thing a circuit needs. Replace every NAND by a Toffoli with an ancilla 1, and every branching wire by a Toffoli with ancillas 1 and 0, and any circuit becomes reversible. The Toffoli gate count is at most a constant times the gate count of the original circuit. The price is paid at the edges: constants go in, and unwanted outputs come out (the two inputs of every NAND survive as outputs, for example). Those unwanted outputs are the subject of the [next section](#garbage).

The constants are essential. On three free inputs Toffoli is a permutation of the eight patterns, so every output pattern occurs exactly once, and AND, which sends three inputs to one output, cannot be one of its outputs. Fixing $c = 0$ uses only the slice of the permutation where $c = 0$, and on that slice the third output is $ab$.

A cheaper gate set does not suffice, even with constants. Every output of a circuit built from CNOT and NOT gates is the XOR of a subset of the inputs, perhaps with a 1 XORed in as well, because each gate only XORs one bit into another or adds a 1. Such a function of two bits $a$ and $b$ is either a constant, which is 1 on none or all four of the inputs, or it depends on $a$ or $b$ and is 1 on exactly two of the four. AND is 1 on exactly one input, so no circuit of CNOTs and NOTs computes it. The Toffoli gate adds the one thing these gates lack, a product $ab$.

> [!DEEPER] Going deeper
> On three bits there are $8! = 40320$ reversible functions, one for each permutation of the eight patterns. A brute-force search shows that circuits of CNOT and NOT gates reach only 1344 of them, and none of those computes AND on two of its wires with the third wire fixed. Once the Toffoli gate is added, circuits reach all 40320. The program is in the box below.

<details><summary>Full program: what NOT, CNOT and Toffoli reach on three bits</summary>

```python title="toffoli_build.py"
# Toffoli with constant inputs builds AND, NAND, NOT and fan-out. Then: which of the
# permutations of the 8 patterns of three bits do NOT and CNOT reach, and which do
# they reach once Toffoli is added? Patterns are numbers 0..7, wire i is bit i.
from itertools import product


def T(a, b, c):
    return a, b, c ^ (a & b)


two = list(product((0, 1), repeat=2))
print("AND     T(a,b,0):", all(T(a, b, 0) == (a, b, a & b) for a, b in two))
print("NAND    T(a,b,1):", all(T(a, b, 1) == (a, b, 1 - (a & b)) for a, b in two))
print("NOT     T(1,1,c):", all(T(1, 1, c) == (1, 1, 1 - c) for c in (0, 1)))
print("fan-out T(1,a,0):", all(T(1, a, 0) == (1, a, a) for a in (0, 1)))

WIRES = range(3)
nots = [tuple(x ^ (1 << i) for x in range(8)) for i in WIRES]
cnots = [tuple(x ^ (((x >> i) & 1) << j) for x in range(8))
         for i in WIRES for j in WIRES if i != j]
toffs = [tuple(x ^ (((x >> i) & (x >> j) & 1) << k) for x in range(8))
         for i in WIRES for j in WIRES for k in WIRES if i < j and k not in (i, j)]


def reach(gens):                       # every permutation that a circuit of these gates makes
    seen = {tuple(range(8))}
    todo = list(seen)
    while todo:
        p = todo.pop()
        for g in gens:
            q = tuple(g[p[x]] for x in range(8))          # p, then g
            if q not in seen:
                seen.add(q)
                todo.append(q)
    return seen


affine = reach(nots + cnots)
print("NOT and CNOT reach      :", len(affine), "permutations")
print("with Toffoli added      :", len(reach(nots + cnots + toffs)), "permutations")


def computes_and(p):                   # inputs a, b on wires 0, 1 and a constant on wire 2
    return any(all((p[a | b << 1 | c << 2] >> w) & 1 == a & b for a, b in two)
               for c in (0, 1) for w in WIRES)


print("NOT and CNOT make AND   :", any(computes_and(p) for p in affine))
```

```text id="toffoli_build-out"
AND     T(a,b,0): True
NAND    T(a,b,1): True
NOT     T(1,1,c): True
fan-out T(1,a,0): True
NOT and CNOT reach      : 1344 permutations
with Toffoli added      : 40320 permutations
NOT and CNOT make AND   : False
```

</details>

<Quiz id="q6" />

## Garbage and how to take it out {#garbage}

Since a reversible circuit may erase nothing, every intermediate value it computes stays on some wire to the end. These leftovers are called **garbage**. A circuit $C$ that computes $f(x)$ with the help of ancillas has the shape

$$
C:\ (x, 0, 0) \mapsto \big(x,\ g(x),\ f(x)\big),
$$

where $g(x)$ collects the garbage, and a circuit with a gate count of $m$ can leave up to $m$ garbage bits behind. Garbage costs space, which is bad enough. For quantum algorithms it is worse. Quantum algorithms get their power from computational paths that cancel each other, and two paths can cancel only if they end with every wire in the same state. Garbage that depends on the input records which path was taken and stops the cancellation. Later chapters show this effect in detail. The point to carry forward is that a quantum subroutine must hand back its ancillas clean.

In 1973 Charles Bennett showed how to remove the garbage with three steps, now called compute, copy, uncompute. Add one more register $y$ and run

$$
\begin{aligned}
(x, 0, 0, y) &\xrightarrow{\ C\ } (x,\ g(x),\ f(x),\ y)\\
&\xrightarrow{\ \text{CNOT}\ } (x,\ g(x),\ f(x),\ y \oplus f(x))\\
&\xrightarrow{\ C^{-1}\ } (x,\ 0,\ 0,\ y \oplus f(x)).
\end{aligned}
$$

The middle step copies the answer onto $y$ with one CNOT per output bit. The last step runs $C$ backwards: the steps of $C$ in reverse order, each replaced by its inverse. Toffoli and CNOT are their own inverses, so here that just means the same steps in reverse order. Running backwards undoes everything $C$ did, including the garbage, and since the CNOT changed only $y$, the ancillas return to 0.

![A circuit with four groups of wires, labelled on the left x, 0, 0 and y. A box C spans the first three groups, then a CNOT has its control on the third group and its target on y, then a box C inverse spans the first three groups. Between C and the CNOT the wires carry x, g(x) and f(x). On the right the wires carry x, 0, 0 and y xor f(x). Brackets above name the three phases compute, copy and uncompute.](figures/bennett.svg)

*Figure 3. Bennett's compute, copy, uncompute. The ancillas end as they began, and only y has changed.*

The result is the map

$$
(x, y) \mapsto \big(x,\ y \oplus f(x)\big),
$$

which is called the **oracle form** of $f$. With $y = 0$ the last register holds $f(x)$. The register $y$ has to be known for this to work, since $f(x)$ is XORed into it rather than written over it. The whole procedure is reversible and is its own inverse: applied to $(x, 0, 0, f(x))$ it returns $(x, 0, 0, 0)$. Its gate count is about twice that of $C$, plus the CNOTs. So every function with an efficient classical circuit also has an efficient reversible circuit in oracle form whose ancillas come back clean, and that is the form in which quantum algorithms receive the functions they work on.

The program runs the trick on $f(x) = x_0 x_1 x_2$, the AND of three bits. The circuit $C$ is two Toffolis: one puts $g = x_0 x_1$ on an ancilla, and one puts $f = g\,x_2$ on another.

```python title="bennett.py"
# Compute, copy, uncompute (Bennett's trick) for f(x) = x0 AND x1 AND x2.
# Wires: 0-2 hold x, 3 is the garbage g, 4 is f, 5 is y.
from itertools import product

C = [(0, 1, 3), (3, 2, 4)]              # Toffoli(i, j, k): s[k] ^= s[i] & s[j]


def toffoli(s, i, j, k):
    s[k] ^= s[i] & s[j]


def bennett(s):
    for g in C:                         # compute: g = x0 x1, f = g x2
        toffoli(s, *g)
    mid = s.copy()
    s[5] ^= s[4]                        # copy: CNOT from f onto y
    for g in reversed(C):               # uncompute: the gates of C in reverse order
        toffoli(s, *g)
    return mid


clean = twice = True
for *x, y in product((0, 1), repeat=4):
    s = [*x, 0, 0, y]
    mid = bennett(s)
    if y == 0 and x[0] & x[1]:
        print("x =", *x, " after compute g, f =", mid[3], mid[4], "  at the end g, f, y =", *s[3:])
    clean &= s == [*x, 0, 0, y ^ (x[0] & x[1] & x[2])]
    bennett(s)
    twice &= s == [*x, 0, 0, y]
print("every input ends as (x, 0, 0, y xor f(x)):", clean)
print("gates:", 2 * len(C) + 1, "  running the circuit twice changes nothing:", twice)
```

```text id="bennett-out"
x = 1 1 0  after compute g, f = 1 0   at the end g, f, y = 0 0 0
x = 1 1 1  after compute g, f = 1 1   at the end g, f, y = 0 0 1
every input ends as (x, 0, 0, y xor f(x)): True
gates: 5   running the circuit twice changes nothing: True
```

For $x = 110$ the garbage bit is 1 after the compute step, although the answer is 0. Uncomputing clears it.

<Quiz id="q7" />

### A reversible full adder {#full-adder}

Sometimes a careful design needs no garbage at all. A full adder adds three bits $a$, $b$ and a carry-in $c$, and returns the sum bit and the carry-out:

$$
s = a \oplus b \oplus c, \qquad c_{\text{out}} = ab \lor (a \oplus b)\,c .
$$

The carry is 1 when $a$ and $b$ are both 1, or when exactly one of them is 1 and the carry-in is too. In a reversible circuit the convenient operation is XOR, and here the OR can be replaced by XOR, because the two terms are never 1 at the same time: if $ab = 1$ then $a = b = 1$, so $a \oplus b = 0$. Hence

$$
ab \oplus (a \oplus b)\,c = ab \lor (a \oplus b)\,c .
$$

With one ancilla $d$ that starts at 0, four steps do the job:

1. Toffoli with controls $a, b$ and target $d$: now $d = ab$.
2. CNOT from $a$ onto $b$: now $b$ holds $a \oplus b$.
3. Toffoli with controls $b, c$ and target $d$: now $d = ab \oplus (a \oplus b)c = c_{\text{out}}$.
4. CNOT from $b$ onto $c$: now $c$ holds $a \oplus b \oplus c = s$.

The output is $(a,\ a \oplus b,\ s,\ c_{\text{out}})$. The sum has overwritten the carry-in and the carry-out sits in the ancilla. Nothing here is garbage: from $a$ and $a \oplus b$ you get $b$ back, and then $c$ from $s$, so the inputs are recoverable from the outputs and the circuit needs nothing cleaned up. Try $a = b = 1$, $c = 0$: step 1 sets $d = 1$, step 2 sets $b = 0$, step 3 leaves $d = 1$ and step 4 leaves $c = 0$. The sum bit is 0 and the carry is 1, and $1 + 1 + 0$ is indeed binary 10. Adders built from these blocks are a large part of the circuit for Shor's factoring algorithm, which comes much later in the series.

![A circuit with four horizontal lines labelled a, b, c and d equals 0 on the left. From left to right: a Toffoli with dots on a and b and a target on d; a CNOT with a dot on a and a target on b; a Toffoli with dots on b and c and a target on d; a CNOT with a dot on b and a target on c. On the right the lines are labelled a, a xor b, s and c out.](figures/full-adder.svg)

*Figure 4. A reversible full adder from two Toffolis and two CNOTs. The sum replaces the carry-in and the carry-out lands in the ancilla.*

<details><summary>Full program: the reversible full adder on every input</summary>

```python title="full_adder.py"
# A reversible full adder: 2 Toffolis, 2 CNOTs and one ancilla d that starts at 0.
from itertools import product


def adder(a, b, c, d):
    d ^= a & b                          # Toffoli(a, b, d): d = ab
    b ^= a                              # CNOT(a, b):       b = a xor b
    d ^= b & c                          # Toffoli(b, c, d): d = ab xor (a xor b)c
    c ^= b                              # CNOT(b, c):       c = a xor b xor c = s
    return a, b, c, d


print("a b c -> a  a^b  s  cout")
for a, b, c in product((0, 1), repeat=3):
    out = adder(a, b, c, 0)
    assert out == (a, a ^ b, (a + b + c) % 2, (a + b + c) // 2)
    print(a, b, c, "->", out[0], "", out[1], "  ", out[2], "", out[3])
outs = {adder(*v) for v in product((0, 1), repeat=4)}
print("distinct outputs over all 16 inputs:", len(outs))
```

```text id="full_adder-out"
a b c -> a  a^b  s  cout
0 0 0 -> 0  0    0  0
0 0 1 -> 0  0    1  0
0 1 0 -> 0  1    1  0
0 1 1 -> 0  1    0  1
1 0 0 -> 1  1    1  0
1 0 1 -> 1  1    0  1
1 1 0 -> 1  0    0  1
1 1 1 -> 1  0    1  1
distinct outputs over all 16 inputs: 16
```

</details>

The last line of the output says that the adder, run on all sixteen settings of its four wires (including an ancilla that starts at 1), never produces the same output twice, so it is a reversible operation on four bits.

## The road to quantum {#road-to-quantum}

The classical picture is now complete. An unsure bit is a vector of nonnegative numbers that add up to 1, a logic gate is a stochastic matrix, a circuit is a product of matrices with the first gate on the right, and $n$ bits need a vector of $2^n$ entries. A quantum bit has the same shape: its state is a vector of two numbers, quantum gates are matrices, circuits multiply them, and $n$ qubits need $2^n$ entries. The differences come in exactly three places.

| | Unsure classical bits | Qubits |
|---|---|---|
| Entries of the vector | nonnegative real numbers | complex numbers, called amplitudes |
| What adds up to 1 | the entries | the squared magnitudes of the entries |
| Logic gates and quantum gates | stochastic matrices | unitary matrices |

> [!DEFINITION] Unitary matrix
> A unitary matrix is a square matrix that keeps the sum of squared magnitudes of every vector it acts on unchanged. Every unitary matrix has an inverse, which is again unitary.

The third difference is the one this chapter has prepared. Because every unitary matrix can be inverted, every quantum gate is reversible. The final measurement, which reads the qubits out, is the only irreversible step that quantum mechanics allows. Everything built here therefore carries over directly. The Toffoli gate, written as an $8 \times 8$ matrix that permutes the eight patterns, is unitary, so it is a legitimate quantum gate, and any classical circuit can be run on a quantum computer. Ancillas and uncomputation work the same way, and Bennett's trick is exactly how quantum algorithms build the oracles they query.

The first two differences are where the new power comes from. A stochastic matrix only averages: every entry is nonnegative, so contributions to an output probability can only add up. Take the noisy wire with $\epsilon = 1/2$, whose four entries are all $1/2$. Whatever goes in, a fair coin comes out, and a second pass leaves it a fair coin. Its determinant, $ad - bc = \tfrac14 - \tfrac14$, is 0, and a $2 \times 2$ matrix with determinant 0 has no inverse, so no operation can undo it. Now take a matrix with a minus sign in it,

$$
H = \frac{1}{\sqrt 2}\begin{pmatrix} 1 & 1 \\ 1 & -1 \end{pmatrix}.
$$

Applied to $(1, 0)^T$ it gives $(1/\sqrt2, 1/\sqrt2)^T$. The squares are $1/2$ and $1/2$, the same odds as a fair coin. Applied a second time it gives back $(1, 0)^T$: the second entry receives $\tfrac12$ from one path and $-\tfrac12$ from the other, and the two cancel. With nonnegative probabilities this cannot happen, because every contribution adds to the total. A later chapter names this matrix the Hadamard quantum gate, and cancellation of this kind, called interference, is the engine of every quantum algorithm in the series.

<details><summary>Full program: averaging probabilities against cancelling amplitudes</summary>

```python title="amplitudes.py"
# Probabilities can only add up; amplitudes with signs can cancel.
from fractions import Fraction as F
from math import sqrt


def apply(M, v):
    return [M[i][0] * v[0] + M[i][1] * v[1] for i in range(2)]


def show(v):
    return "(" + ", ".join(f"{float(x):.4g}" for x in v) + ")"


HALF = [[F(1, 2), F(1, 2)], [F(1, 2), F(1, 2)]]     # the noisy wire with eps = 1/2
once = apply(HALF, [1, 0])
print("noisy wire, once :", show(once), "  twice:", show(apply(HALF, once)))
print("its determinant  :", HALF[0][0] * HALF[1][1] - HALF[0][1] * HALF[1][0])

r = 1 / sqrt(2)
H = [[r, r], [r, -r]]                                # a matrix with a minus sign
a1 = apply(H, [1, 0])
a2 = apply(H, a1)
print("amplitudes, once :", show(a1), "  squares:", show([x * x for x in a1]))
print("amplitudes, twice:", show(a2), "  squares:", show([x * x for x in a2]))
print("second entry, twice, is the sum", f"{r * r:.4g} + ({-r * r:.4g})")
```

```text id="amplitudes-out"
noisy wire, once : (0.5, 0.5)   twice: (0.5, 0.5)
its determinant  : 0
amplitudes, once : (0.7071, 0.7071)   squares: (0.5, 0.5)
amplitudes, twice: (1, 0)   squares: (1, 0)
second entry, twice, is the sum 0.5 + (-0.5)
```

</details>

A common misconception is that reversible computing is weaker or slower than ordinary computing. The constructions in this chapter show what it really costs. Replacing logic gates by Toffolis multiplies the gate count by a constant, and Bennett's trick roughly doubles the running time and adds one bit of workspace per output bit. Reversibility changes how a computation is organised, while the set of functions it can compute stays the same.

<Quiz id="q8" />

### A last exercise {#exercise}

Build a reversible circuit in oracle form for OR, the map $(a, b, y) \mapsto (a, b, y \oplus (a \lor b))$, using no ancillas and leaving no garbage.

> [!SOLUTION] Show solution
> 1. Write OR with XOR and AND. The OR of two bits is 1 unless both are 0, and checking the four inputs gives
>    $$a \lor b = a \oplus b \oplus ab .$$
> 2. A Toffoli with controls $a, b$ and target $y$ gives $y \oplus ab$.
> 3. A CNOT from $a$ onto $y$ gives $y \oplus ab \oplus a$, and a CNOT from $b$ onto $y$ gives
>    $$y \oplus ab \oplus a \oplus b = y \oplus (a \lor b).$$
> 4. The lines $a$ and $b$ are never changed, so the circuit maps $(a, b, y)$ to $(a, b, y \oplus (a \lor b))$ with nothing left over. Each of them is its own inverse, so the same three steps in reverse order undo the circuit.

The next chapter replaces the nonnegative numbers of this one with [complex numbers](/complex-numbers-and-phase) and the geometry of their phases, which is what makes a minus sign, and every other kind of cancellation, possible.
