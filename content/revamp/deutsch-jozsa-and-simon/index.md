---
title: "Deutsch, Jozsa, Bernstein-Vazirani and Simon"
slug: "deutsch-jozsa-and-simon"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four oracle algorithms in historical order: Deutsch's one-query test, the Deutsch-Jozsa promise problem, Bernstein-Vazirani's hidden string and Simon's hidden period, the first exponential quantum speedup that survives randomness, with the query model that makes these gains provable."
tags: [quantum-computing, deutsch-jozsa, bernstein-vazirani, simon, oracle, query-complexity, walsh-hadamard, hidden-period]
series: "quantum-computing"
series_order: 22
teaches: [qc-deutsch-algorithm, qc-deutsch-jozsa, qc-promise-problem, qc-walsh-hadamard-transform, qc-bernstein-vazirani, qc-simon-algorithm, qc-linear-algebra-over-f2, qc-query-complexity, qc-oracle-separation]
mentions: [qc-phase-kickback, qc-phase-oracle, qc-bit-oracle, qc-hadamard, qc-global-phase, qc-birthday-bound, qc-grover-search, qc-quantum-fourier-transform, qc-shor-algorithm, qc-random-oracle-model]
prerequisites: [superposition-and-interference, the-quantum-circuit-model, probability-and-the-born-rule, what-makes-a-problem-hard]
merged_from: []
---

The algorithms in this chapter solve problems that nobody needed solved. Each one receives a function sealed inside a box, called the **oracle**, and must report a property of that function. The only way to learn anything about the function is to call the box, and the cost of an algorithm is the number of calls it makes, its **queries**. On these problems a quantum computer needs provably fewer queries than a classical one. Taken in historical order, the four algorithms show the advantage growing from a single saved query into an exponential gap that holds even against classical algorithms that flip coins. The last of them, Simon's algorithm, is the direct ancestor of Shor's factoring algorithm.

All four follow the plan of [spread, mark, interfere and measure](/superposition-and-interference#design), and they use two tools from that chapter: the bit oracle $U_f\ket{x}\ket{y} = \ket{x}\ket{y \oplus f(x)}$ and [phase kickback](/superposition-and-interference#kickback). The circuits are drawn in the notation of [the quantum circuit model](/the-quantum-circuit-model).

## Deutsch's problem {#deutsch}

A function from one bit to one bit has two inputs, and each can be sent to 0 or to 1, so there are exactly four such functions.

| Function | $f(0)$ | $f(1)$ | Kind |
|---|---|---|---|
| $f(x) = 0$ | 0 | 0 | constant |
| $f(x) = 1$ | 1 | 1 | constant |
| $f(x) = x$ | 0 | 1 | balanced |
| $f(x) = 1 - x$ | 1 | 0 | balanced |

A function is **constant** when $f(0) = f(1)$ and **balanced** when $f(0) \ne f(1)$. Someone hands you one of the four inside a box and asks which kind it is. The answer is one bit, and the XOR of the two values computes it: $f(0) \oplus f(1)$ is 0 for a constant function and 1 for a balanced one.

**The classical cost.** A classical query sends in one bit and gets one bit back. After asking for $f(0)$ you know one of the two values, and the XOR still depends on the other. If $f(0) = 0$, for instance, the box could be $f(x) = 0$, which is constant, or $f(x) = x$, which is balanced. Every classical method therefore needs both queries.

**The quantum circuit.** The box is now a reversible quantum gate $U_f$ acting on two qubits. Prepare the top qubit in $\ket{0}$ and the bottom one in $\ket{1}$, apply $H$ to both, call $U_f$ once, apply $H$ to the top qubit again and measure it.

![A two-wire circuit. The top wire starts in |0⟩, passes a Hadamard box H, enters a tall box U_f that spans both wires, passes a second H and ends in a measurement whose result is labelled f(0) ⊕ f(1). The bottom wire starts in |1⟩, passes H, goes through U_f and ends in |−⟩. Between the first Hadamards and U_f, the top wire is labelled |+⟩ and the bottom wire |−⟩.](figures/deutsch-circuit.svg)

*Figure 1. Deutsch's algorithm. One call to the box, and the measured bit is the XOR of the two function values.*

Follow the state through the circuit.

1. The start is $\ket{0}\ket{1}$.
2. The two Hadamards give $\ket{+}\ket{-}$, where $\ket{\pm} = (\ket{0} \pm \ket{1})/\sqrt{2}$.
3. The bottom qubit in $\ket{-}$ turns $U_f$ into a phase oracle. Adding $f(x)$ to it either does nothing or swaps $\ket{0}$ and $\ket{1}$, which multiplies $\ket{-}$ by $-1$, so $U_f\ket{x}\ket{-} = (-1)^{f(x)}\ket{x}\ket{-}$. Applied to both halves of $\ket{+}$, the query gives

   $$
   \tfrac{1}{\sqrt{2}}\big((-1)^{f(0)}\ket{0} + (-1)^{f(1)}\ket{1}\big)\ket{-}.
   $$

4. Take out the factor $(-1)^{f(0)}$. The coefficient of $\ket{1}$ becomes $(-1)^{f(1)}(-1)^{f(0)} = (-1)^{f(0) \oplus f(1)}$, because the sum of two bits and their XOR are both even or both odd. The top qubit is therefore $\ket{+}$ when the XOR is 0 and $\ket{-}$ when it is 1.
5. The last Hadamard sends $\ket{+}$ to $\ket{0}$ and $\ket{-}$ to $\ket{1}$, so the final state is

   $$
   (-1)^{f(0)}\,\ket{f(0) \oplus f(1)}\,\ket{-}.
   $$

Measuring the top qubit gives $f(0) \oplus f(1)$ with certainty after one query. The sign $(-1)^{f(0)}$ multiplies the whole state. It is a global phase, and no measurement can detect it.

**Where the wrong answer goes.** Just before the last Hadamard the top qubit has two branches, $\ket{0}$ and $\ket{1}$, and the Hadamard sends each branch to both outcomes. The route from $\ket{1}$ to the outcome 1 picks up the minus sign in $H$, and the other three routes do not. For a constant function the two branches carry the same sign, so the two routes into outcome 1 cancel and the two into outcome 0 add. For a balanced function the branch signs differ, and the routes into outcome 0 cancel instead. The oracle wrote a relative phase, and the final Hadamard converted that phase into a bit.

> [!WARNING]
> The algorithm does not reveal $f(0)$ or $f(1)$. The value $f(0)$ survives only as the global sign, which is invisible. The single query buys one global property, the XOR, at the price of both individual values. Quantum speedups in this setting come from trades of this kind, which is why they exist only for problems with special structure.

**A little history.** In 1985 David Deutsch asked whether a quantum computer with access to such a box could learn a property of the function in fewer calls than a classical computer. His original procedure was probabilistic: it produced a conclusive answer with probability 1/2 and gave no answer otherwise. The one-query version that always succeeds, with the bottom qubit in $\ket{-}$, is the 1998 refinement by Richard Cleve, Artur Ekert, Chiara Macchiavello and Michele Mosca, and it is the version now called Deutsch's algorithm. Small as it is, it was the earliest concrete sign that quantum physics alters what a computation costs.

The program writes $U_f$ for each function as a 4 × 4 permutation matrix and runs the circuit. The basis order is 00, 01, 10, 11 with the top qubit first.

```python title="deutsch.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
FUNCS = {"f(x) = 0": (0, 0), "f(x) = 1": (1, 1),
         "f(x) = x": (0, 1), "f(x) = 1 - x": (1, 0)}


def oracle(f):                        # U_f |x>|y> = |x>|y xor f(x)>
    U = np.zeros((4, 4))
    for x in (0, 1):
        for y in (0, 1):
            U[2 * x + (y ^ f[x]), 2 * x + y] = 1
    return U


start = np.kron([1, 0], [0, 1])       # |0>|1>, basis order 00, 01, 10, 11
for name, f in FUNCS.items():
    psi = np.kron(H, np.eye(2)) @ oracle(f) @ np.kron(H, H) @ start
    p1 = psi[2] ** 2 + psi[3] ** 2    # probability that the top qubit reads 1
    verdict = "balanced" if p1 > 0.5 else "constant"
    amps = " ".join(f"{a:+.3f}" for a in np.round(psi, 12) + 0.0)
    print(f"{name:12}  amplitudes {amps}  P(1) = {p1:.2f}  {verdict}")
    assert verdict == ("constant" if f[0] == f[1] else "balanced")
```

```text id="deutsch-out"
f(x) = 0      amplitudes +0.707 -0.707 +0.000 +0.000  P(1) = 0.00  constant
f(x) = 1      amplitudes -0.707 +0.707 +0.000 +0.000  P(1) = 0.00  constant
f(x) = x      amplitudes +0.000 +0.000 +0.707 -0.707  P(1) = 1.00  balanced
f(x) = 1 - x  amplitudes +0.000 +0.000 -0.707 +0.707  P(1) = 1.00  balanced
```

Each row is $\pm\ket{b}\ket{-}$ with $b = f(0) \oplus f(1)$, since $\ket{-}$ has amplitudes $+0.707$ and $-0.707$. The rows for $f(x) = 1$ and $f(x) = 1 - x$ carry the global sign $-1$ of $(-1)^{f(0)}$, and their probabilities equal those of the other two rows.

<Quiz id="q1" />

<Quiz id="q2" />

## The Deutsch-Jozsa problem {#deutsch-jozsa}

In 1992 Deutsch and Richard Jozsa extended the problem to functions of $n$ bits. Their original version needed more than one query; the exact one-query form again comes from Cleve and his coauthors in 1998.

**The promise.** The box computes $f:\{0,1\}^n \to \{0,1\}$, and we write $N = 2^n$ for the number of inputs. We are told that $f$ is one of two kinds. A constant $f$ takes one value on all $N$ inputs. A balanced $f$ takes the value 0 on exactly half of the inputs and 1 on the other half. A problem whose input is guaranteed to satisfy a condition of this kind is a **promise problem**. Most functions are neither constant nor balanced, and the algorithm is only required to answer correctly for the functions that keep the promise.

**The classical cost.** Take $n = 3$, so there are 8 inputs. A deterministic algorithm that has queried 4 inputs and seen 0 each time still cannot decide: the function might be constant, or it might be balanced with the 4 unseen inputs all giving 1. A fifth query settles the matter, because a balanced function has only 4 zeros. In general, an adversary who answers 0 to the first $2^{n-1}$ queries keeps both possibilities open, so a deterministic algorithm needs $2^{n-1} + 1$ queries in the worst case.

**The circuit.** Deutsch's circuit with an $n$-qubit input register: Hadamards on every qubit, one query, Hadamards on the input register and a measurement of all $n$ input qubits, which returns a string $z$.

![A circuit with a bundle of n wires on top and one wire below. The bundle starts in |0ⁿ⟩, passes a box H⊗n, enters a tall box U_f that spans the bundle and the extra wire, passes a second H⊗n and ends in a measurement whose result is z. The extra wire starts in |1⟩, passes H, goes through U_f and ends in |−⟩. Two lines of text below the circuit read: Deutsch-Jozsa: constant ⇒ z = 0ⁿ, balanced ⇒ z ≠ 0ⁿ; and Bernstein-Vazirani, f(x) = s·x: z = s.](figures/dj-circuit.svg)

*Figure 2. The Deutsch-Jozsa circuit. The slash with n marks a bundle of n qubits. The Bernstein-Vazirani algorithm uses the same circuit.*

**Hadamards on many qubits.** For one qubit, $H\ket{0} = (\ket{0} + \ket{1})/\sqrt{2}$ and $H\ket{1} = (\ket{0} - \ket{1})/\sqrt{2}$. Both fit the single formula $H\ket{x} = \frac{1}{\sqrt{2}}\sum_{z}(-1)^{xz}\ket{z}$, since the minus sign appears only when $x$ and $z$ are both 1. On $n$ qubits the tensor product multiplies the $n$ signs together, which gives the [formula from the interference chapter](/superposition-and-interference#every-input):

$$
H^{\otimes n}\ket{x} = \frac{1}{\sqrt{N}}\sum_{z \in \{0,1\}^n}(-1)^{x \cdot z}\ket{z},
$$

where $x \cdot z = x_1z_1 \oplus \dots \oplus x_nz_n$ is the dot product of the bit strings modulo 2. Every $z$ receives the same magnitude, and $x$ decides the pattern of signs. For $x = 0^n$ every sign is $+$ and the result is the uniform superposition.

**The state.** The first layer turns $\ket{0^n}\ket{1}$ into the uniform superposition of all inputs with the extra qubit in $\ket{-}$, and the query writes a sign on each input:

$$
\frac{1}{\sqrt{N}}\sum_{x}(-1)^{f(x)}\ket{x}\ket{-}.
$$

The final Hadamards expand every $\ket{x}$ with the formula above. Collecting the terms that end in $\ket{z}$ gives its amplitude

$$
a_z = \frac{1}{N}\sum_{x}(-1)^{f(x) + x \cdot z}.
$$

The algorithm looks only at $z = 0^n$. There $x \cdot z = 0$ for every $x$, so

$$
a_{0^n} = \frac{1}{N}\sum_{x}(-1)^{f(x)}.
$$

- If $f$ is constant, all $N$ terms are equal and $a_{0^n} = \pm 1$: $+1$ when $f$ is always 0 and $-1$ when it is always 1. Probabilities add to 1, so every other amplitude is 0, and the outcome is $0^n$ every time.
- If $f$ is balanced, the sum holds as many terms $+1$ as terms $-1$. They cancel, so $a_{0^n} = 0$ and the outcome $0^n$ has probability 0.

The decision rule follows: answer "constant" if the measured string is $0^n$ and "balanced" otherwise. One query suffices, and the answer is never wrong while the promise holds. The full list of amplitudes $a_z$ has a name, the **Walsh-Hadamard transform** of the signs $(-1)^{f(x)}$. The circuit computes all of them at once, and Deutsch-Jozsa reads only one of them.

**A worked example with two bits.** Let $f(x_1x_2) = x_1 \oplus x_2$, which is 0 on 00 and 11 and 1 on 01 and 10, so it is balanced. After the query the input register holds $\tfrac{1}{2}\big(\ket{00} - \ket{01} - \ket{10} + \ket{11}\big)$. The table lists the sign $(-1)^{f(x) + x\cdot z}$ for each pair, and each amplitude is a quarter of its row's sum.

| $z$ | $x = 00$ | $x = 01$ | $x = 10$ | $x = 11$ | $a_z$ |
|---|---|---|---|---|---|
| 00 | $+$ | $-$ | $-$ | $+$ | 0 |
| 01 | $+$ | $+$ | $-$ | $-$ | 0 |
| 10 | $+$ | $-$ | $+$ | $-$ | 0 |
| 11 | $+$ | $+$ | $+$ | $+$ | 1 |

The measurement returns 11 with certainty, which differs from 00, so the function is balanced. The string 11 is no accident: $f(x) = 1\cdot x_1 \oplus 1\cdot x_2$, the dot product of $x$ with 11, and the next section shows that the circuit returns that string for every function of this form.

The program builds $U_f$ with its extra qubit, exactly as in Figure 2, for this example and for five functions of 4 bits. The first bit and the parity of all bits are balanced; the last function breaks the promise, and we return to it below.

```python title="dj.py"
import numpy as np
from functools import reduce

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
hn = lambda k: reduce(np.kron, [H] * k)       # H on each of k qubits


def dj(f, n):                                 # probability of each n-bit outcome z
    N = 2 ** n
    U = np.zeros((2 * N, 2 * N))              # U_f |x>|y> = |x>|y xor f(x)>
    for x in range(N):
        for y in (0, 1):
            U[2 * x + (y ^ f(x)), 2 * x + y] = 1
    psi = np.zeros(2 * N)
    psi[1] = 1                                # |0...0>|1>
    psi = np.kron(hn(n), np.eye(2)) @ U @ hn(n + 1) @ psi
    return (psi.reshape(N, 2) ** 2).sum(axis=1)


P = dj(lambda x: (x >> 1) ^ (x & 1), 2)       # n = 2, f = x1 xor x2
print("n = 2, x1 xor x2: ", "  ".join(f"P({z:02b}) = {p:.4f}" for z, p in enumerate(P)))
for name, f in [("always 0", lambda x: 0), ("always 1", lambda x: 1),
                ("first bit", lambda x: x >> 3),
                ("parity", lambda x: bin(x).count("1") % 2),
                ("1 only at 0101", lambda x: int(x == 0b0101))]:
    print(f"n = 4, {name:15} P(0000) = {dj(f, 4)[0]:.4f}")
```

```text id="dj-out"
n = 2, x1 xor x2:  P(00) = 0.0000  P(01) = 0.0000  P(10) = 0.0000  P(11) = 1.0000
n = 4, always 0        P(0000) = 1.0000
n = 4, always 1        P(0000) = 1.0000
n = 4, first bit       P(0000) = 0.0000
n = 4, parity          P(0000) = 0.0000
n = 4, 1 only at 0101  P(0000) = 0.7656
```

**Classical algorithms that flip coins.** The exponential gap is measured against deterministic algorithms, and a randomised classical algorithm closes it. Query $k$ inputs chosen independently at random and answer "constant" if all the answers agree. A constant function always passes. For a balanced function each answer is 0 or 1 with probability 1/2, independently, so all $k$ answers agree with probability $2 \cdot (1/2)^k$. With $k = 10$ the error probability is $2^{-9}$, about 0.195%, whatever the value of $n$. What the Deutsch-Jozsa problem really shows is a gap between quantum and classical algorithms that must be right every time. It says nothing about quantum against randomised classical computation, and it is best read as a proof of concept. Simon's problem, later in this chapter, gives the first exponential separation that survives randomness.

**Breaking the promise.** Suppose $f$ is 1 on exactly one input and 0 on all the others, which is neither constant nor balanced. In the sum for $a_{0^n}$, $N - 1$ terms are $+1$ and one is $-1$, so $a_{0^n} = (N - 2)/N$ and the algorithm says "constant" with probability $\big((N-2)/N\big)^2$. For $n = 4$ that is $(14/16)^2 \approx 0.7656$, the program's last line, and for $n = 10$ it is about 0.9961. As $n$ grows the algorithm almost always calls such a function constant. Finding a single marked input is a different problem that needs a different idea, Grover's search in the next chapter.

<Quiz id="q3" />

<Quiz id="q4" />

## Bernstein-Vazirani {#bernstein-vazirani}

Ethan Bernstein and Umesh Vazirani changed the promise. Now $f(x) = s \cdot x$ for a hidden string $s \in \{0,1\}^n$, and the task is to find $s$. With $n = 4$ and $s = 1011$, for example, $f(0110) = 1\cdot 0 \oplus 0\cdot 1 \oplus 1\cdot 1 \oplus 1\cdot 0 = 1$.

**The classical cost.** Each query returns one bit and $s$ has $n$ bits, so a classical algorithm needs at least $n$ queries. It also manages with $n$: querying $e_k$, the string with a single 1 in position $k$, returns $s \cdot e_k = s_k$, one bit of $s$ at a time.

**One quantum query.** Run the Deutsch-Jozsa circuit of Figure 2 unchanged. After the query the input register holds

$$
\frac{1}{\sqrt{N}}\sum_{x}(-1)^{s \cdot x}\ket{x} = H^{\otimes n}\ket{s},
$$

which is the Hadamard formula read from right to left. Applying $H$ twice to a qubit gives back the qubit, so $H^{\otimes n}$ is its own inverse, and the final layer of Hadamards turns the register into $\ket{s}$. The measurement returns $s$ with certainty.

> [!PROOF]
> The same conclusion follows by direct cancellation. The amplitude of $z$ is
>
> $$
> \begin{aligned}
> a_z &= \frac{1}{N}\sum_{x}(-1)^{s\cdot x \oplus z\cdot x}\\
> &= \frac{1}{N}\sum_{x}(-1)^{(s \oplus z)\cdot x}.
> \end{aligned}
> $$
>
> If $z = s$ every exponent is 0 and $a_s = 1$. If $z \ne s$, choose a position $k$ where $s \oplus z$ has a 1, and match every $x$ with its partner $x \oplus e_k$, which has bit $k$ flipped and every other bit unchanged. The two exponents differ by exactly 1, so the two terms of each pair cancel and $a_z = 0$.

Deutsch-Jozsa reads one coefficient of the Walsh-Hadamard transform, the one at $0^n$. Bernstein-Vazirani reads the position of the only coefficient that is not zero. The Walsh-Hadamard transform is the Fourier transform for the group of $n$-bit strings under XOR. Replace that group by the integers modulo $N$ under addition and it becomes the quantum Fourier transform, which finds the periods behind Shor's algorithm.

> [!NOTE]
> One query yields $n$ bits, and this does not contradict any limit on information. Measuring $n$ qubits can never return more than $n$ bits, and here it returns exactly $n$. The query wrote a sign on every one of the $N$ branches, and the final Hadamards gathered those signs into the $n$ bits of $s$.

The program uses 6 bits and $s = 101101$. Since the extra qubit only carries $\ket{-}$ along, it applies the query directly as the sign $(-1)^{f(x)}$, which the Deutsch-Jozsa program has already checked against the full $U_f$.

<details><summary>Full program: Bernstein-Vazirani with 6 bits</summary>

```python title="bv.py"
import numpy as np
from functools import reduce

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
n, s = 6, 0b101101                             # the hidden string
N = 2 ** n
f = lambda x: bin(s & x).count("1") % 2        # the box: f(x) = s . x mod 2

Hn = reduce(np.kron, [H] * n)
after = np.array([(-1) ** f(x) for x in range(N)]) / np.sqrt(N)   # after the query
psi = Hn @ after                                     # the final Hadamards
z = int(np.argmax(abs(psi)))
print(f"quantum, 1 query: measured {z:06b} with probability {psi[z] ** 2:.4f}")
print("state after the query equals H^n |s>:", np.allclose(after, Hn[:, s]))

bits = "".join(str(f(1 << (n - 1 - k))) for k in range(n))       # query e_1, ..., e_n
print(f"classical, {n} queries: {bits}")
assert z == s and int(bits, 2) == s
```

```text id="bv-out"
quantum, 1 query: measured 101101 with probability 1.0000
state after the query equals H^n |s>: True
classical, 6 queries: 101101
```

</details>

<Quiz id="q5" />

## Simon's problem {#simon}

In 1994 Daniel Simon posed a problem with a hidden period, the ingredient that Shor's algorithm would use.

> [!DEFINITION] Simon's problem
> The box computes $f:\{0,1\}^n \to \{0,1\}^n$, and there is a hidden string $s \ne 0^n$ such that
>
> $$
> f(x) = f(y) \iff y = x \ \text{or}\ y = x \oplus s .
> $$
>
> The task is to find $s$.

Every output of $f$ therefore comes from exactly two inputs, and their XOR is always the mask $s$. Figure 3 shows an example on three bits with $s = 110$: $f(000) = f(110) = 101$, $f(001) = f(111) = 010$, $f(010) = f(100) = 000$ and $f(011) = f(101) = 110$. In every pair, the XOR of the two inputs is 110.

![Eight input boxes on the left, listed in pairs: 000 and 110, 001 and 111, 010 and 100, 011 and 101. Each pair is joined by two lines of one colour to a single output box on the right: 000 and 110 go to 101, 001 and 111 go to 010, 010 and 100 go to 000, and 011 and 101 go to 110. A line at the bottom reads: the two inputs of each pair differ by s = 110.](figures/simon-pairs.svg)

*Figure 3. A Simon function on three bits with hidden string 110. Each output is hit by exactly two inputs.*

**The classical cost.** Two different inputs with the same output form a **collision**, and a collision gives the answer at once: if $x \ne y$ and $f(x) = f(y)$, then $s = x \oplus y$. Short of a collision, queries reveal little. Two queried inputs $x$ and $y$ with different outputs only show that $s \ne x \oplus y$. After $k$ queries without a collision, at most $\binom{k}{2} \approx k^2/2$ of the $2^n - 1$ candidates for $s$ have been ruled out. To have a fair chance, an algorithm must rule out about half of them, so $k^2/2$ must reach about $2^{n-1}$ and $k$ must be about $2^{n/2}$. This is the [birthday bound](/probability-and-the-born-rule#birthday), and it holds for randomised algorithms too.

> [!DEEPER] Going deeper: why coins do not help
> Let the box choose $s$ uniformly at random. While no collision has occurred, every candidate not yet ruled out is equally likely, whatever the algorithm did, and random choices by the algorithm do not change that. A new query $x$ collides with one of the $k$ earlier inputs only if $s$ is one of the $k$ values $x \oplus x_i$, which happens with probability at most $k$ divided by the number of remaining candidates. Adding these chances over the first $k$ queries gives a total of about $k^2/2^{n+1}$, so a success probability of one half needs about $2^{n/2}$ queries. With $n = 40$ that is about $2^{20}$, a million queries.

**One round of the quantum algorithm.** The circuit has two registers of $n$ qubits (Figure 4). The input register gets Hadamards, the output register starts in $\ket{0^n}$, and the bit oracle writes $f(x)$ into it. Unlike in the previous algorithms, there is no $\ket{-}$ and no kickback: the output register holds a whole $n$-bit value.

![A circuit with two bundles of n wires, both starting in |0ⁿ⟩. The top bundle passes H⊗n, enters a tall box U_f that spans both bundles, passes a second H⊗n and is measured, giving y. The bottom bundle goes straight into U_f and is then measured, giving v. A line below reads: repeat until n − 1 independent y are found.](figures/simon-circuit.svg)

*Figure 4. One round of Simon's algorithm. Each round costs one query and returns one string y.*

After the query the state is

$$
\frac{1}{\sqrt{N}}\sum_{x}\ket{x}\ket{f(x)}.
$$

Now measure the output register. (Measuring a register that is never used again does not change the statistics of the others, so we may imagine this measurement even if the circuit omits it.) Call the outcome $v$. Two inputs, and only two, are sent to $v$ by $f$; write them as $x_0$ and $x_0 \oplus s$. The input register then collapses to

$$
\frac{1}{\sqrt{2}}\big(\ket{x_0} + \ket{x_0 \oplus s}\big).
$$

The string $x_0$ is random and unknown, and the algorithm does not need it. The second layer of Hadamards and the formula $(x_0 \oplus s)\cdot y = x_0 \cdot y \oplus s \cdot y$ give the amplitude of each outcome $y$:

$$
\begin{aligned}
a_y &= \frac{1}{\sqrt{2N}}\Big((-1)^{x_0\cdot y} + (-1)^{(x_0\oplus s)\cdot y}\Big)\\
&= \frac{(-1)^{x_0\cdot y}}{\sqrt{2N}}\big(1 + (-1)^{s\cdot y}\big).
\end{aligned}
$$

If $s \cdot y = 1$ the bracket is 0, and if $s \cdot y = 0$ it is 2. Because $s \ne 0^n$, exactly half of the $N$ strings satisfy $s \cdot y = 0$, and each of these $N/2$ strings has probability $4/(2N) = 2/N$. One round therefore returns a uniformly random $y$ with $y \cdot s = 0$. The unknown $x_0$ affects only the signs.

For $s = 110$ the condition is $y_1 \oplus y_2 = 0$, so the round returns 000, 001, 110 or 111, each with probability 1/4. The program builds the full six-qubit state for the function of Figure 3 and checks this. It then samples three rounds and keeps the nonzero strings that are orthogonal to all of them.

```python title="simon_round.py"
import numpy as np
from functools import reduce

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
F = [0b101, 0b010, 0b000, 0b110, 0b000, 0b110, 0b101, 0b010]   # f(000), ..., f(111)
n, N = 3, 8
U = np.zeros((N * N, N * N))                  # U_f |x>|v> = |x>|v xor f(x)>
for x in range(N):
    for v in range(N):
        U[N * x + (v ^ F[x]), N * x + v] = 1
Hin = np.kron(reduce(np.kron, [H] * n), np.eye(N))   # H on the input register only
psi = Hin @ U @ Hin @ np.eye(N * N)[0]                # one round from |000>|000>
P = (psi.reshape(N, N) ** 2).sum(axis=1)              # probability of each y
for row in (range(0, 4), range(4, 8)):
    print("  ".join(f"P({y:03b}) = {P[y]:.4f}" for y in row))

rng = np.random.default_rng(12)                       # seeded: the same rounds every run
ys = rng.choice(N, size=3, p=P)                       # three rounds
print("three rounds gave", " ".join(f"{y:03b}" for y in ys))
dot = lambda a, b: bin(a & b).count("1") % 2
cands = [c for c in range(1, N) if all(dot(c, y) == 0 for y in ys)]
print("nonzero s with y . s = 0 for every y:", " ".join(f"{c:03b}" for c in cands))
print("check f(000) == f(s):", F[0] == F[cands[0]])
```

```text id="simon-round-out"
P(000) = 0.2500  P(001) = 0.2500  P(010) = 0.0000  P(011) = 0.0000
P(100) = 0.0000  P(101) = 0.0000  P(110) = 0.2500  P(111) = 0.2500
three rounds gave 001 111 000
nonzero s with y . s = 0 for every y: 110
check f(000) == f(s): True
```

**Solving for s.** Each round gives one linear equation $y \cdot s = 0$ over $\mathbb{F}_2 = \{0, 1\}$, the field in which addition is XOR and multiplication is AND. The rounds above gave 001 and 111, plus a useless 000. Written out,

$$
\begin{aligned}
y = 001:&\quad s_3 = 0,\\
y = 111:&\quad s_1 \oplus s_2 \oplus s_3 = 0,
\end{aligned}
$$

so $s_3 = 0$ and $s_1 = s_2$. The solutions are 000 and 110, and since $s$ is not zero, $s = 110$. Two classical queries confirm it: $f(000) = 101 = f(110)$.

The outcome $0^n$ gives the equation $0 = 0$ and adds nothing, and neither does a $y$ that is a XOR of earlier ones. In general, once the rounds have produced $n - 1$ linearly independent strings $y$, the equations have exactly two solutions, $0^n$ and $s$. Gaussian elimination modulo 2 finds them in $O(n^3)$ bit operations, and two classical queries check that $f(0^n) = f(s)$.

**How many rounds.** Suppose $k$ independent strings have been found. Their XOR combinations (including the all-zero string) are $2^k$ distinct strings, all among the $2^{n-1}$ strings a round can return, and each of those $2^{n-1}$ strings is equally likely. The next round therefore fails to add a new independent string with probability $2^k/2^{n-1}$, and succeeds with probability $1 - 2^{k - (n-1)}$. The chance that the first $n - 1$ rounds are all independent is

$$
\begin{aligned}
\prod_{k=0}^{n-2}\big(1 - 2^{k-(n-1)}\big) &= \prod_{j=1}^{n-1}\big(1 - 2^{-j}\big)\\
&\ge \prod_{j=1}^{\infty}\big(1 - 2^{-j}\big) \approx 0.2888,
\end{aligned}
$$

the product $(1 - 1/2)(1 - 1/4)(1 - 1/8)\cdots$. So $n - 1$ rounds succeed with probability above 0.28 for every $n$, and a few extra rounds make failure very unlikely: $n - 1 + k$ rounds fail with probability below $2^{-k}$, so $n + 10$ rounds succeed with probability above 0.999. The expected number of queries is $O(n)$, against roughly $2^{n/2}$ for any classical method.

> [!DEEPER] Going deeper: the bound for extra rounds
> The strings a round can return form a space of dimension $d = n - 1$. If $m$ rounds fail to span it, all $m$ samples lie in some subspace of dimension $d - 1$. There are $2^d - 1$ such subspaces, and a uniform sample lands in a given one with probability 1/2, so the probability of failure is at most $(2^d - 1)\,2^{-m} < 2^{d - m}$. With $m = d + k$ rounds this is below $2^{-k}$, and $n + 10$ rounds means $k = 11$.

The second program shows the gap at $n = 16$. It simulates the classical search for a collision, then the classical side of the quantum algorithm. A state of 32 qubits would need $2^{32}$ amplitudes, so instead of simulating it, the program draws each round's $y$ from the distribution derived above and runs Gaussian elimination on the results.

```python title="simon_scale.py"
import numpy as np

rng = np.random.default_rng(1)                 # seeded: the same run every time
n, N = 16, 2 ** 16
s = int(rng.integers(1, N))                    # the hidden period
label = rng.permutation(N)                     # a label for each pair {x, x xor s}
f = [int(label[min(x, x ^ s)]) for x in range(N)]   # two-to-one: f(x) = f(x xor s)
parity = lambda a: bin(a).count("1") % 2

seen = {}                                      # classical: fresh random x until a collision
for queries, x in enumerate(rng.permutation(N), start=1):
    if seen.setdefault(f[x], x) != x:          # f(x) seen before at another input
        break
print(f"classical: collision after {queries} queries, s = {seen[f[x]] ^ x:016b}")

basis, rounds = {}, 0                          # quantum: each round gives y with y . s = 0
while len(basis) < n - 1:
    y = int(rng.integers(N))
    if parity(y & s):                          # the distribution derived in the text
        continue
    rounds += 1
    while y and y.bit_length() in basis:       # Gaussian elimination over F_2
        y ^= basis[y.bit_length()]
    if y:
        basis[y.bit_length()] = y
c = [t for t in range(1, N) if not any(parity(t & b) for b in basis.values())]
print(f"quantum: {rounds} rounds, {len(basis)} independent y, s = {c[0]:016b}")
assert seen[f[x]] ^ x == s and c == [s]
```

```text id="simon-scale-out"
classical: collision after 305 queries, s = 0111100100100011
quantum: 18 rounds, 15 independent y, s = 0111100100100011
```

The classical search needed 305 queries, close to $2^{8} = 256$, and the quantum algorithm needed 18 rounds to collect 15 independent equations. Doubling $n$ to 32 would square the classical cost and only double the quantum one.

**Simon's theorem.** Simon proved that his algorithm solves the problem with $O(n)$ queries and $O(n^3)$ classical post-processing, with a small probability of error, and that every classical algorithm, randomised or not, needs $\Omega(2^{n/2})$ queries. This is an exponential separation between bounded-error quantum and bounded-error classical computation in the query model, an **oracle separation** of the classes BQP and BPP. It does not prove that BQP and BPP differ for ordinary problems. When $f$ is given as a circuit, a classical algorithm can read the circuit instead of calling it as a box, and no one has shown that reading it never helps.

**From Simon to Shor.** Peter Shor read Simon's paper and replaced the group of $n$-bit strings under XOR by the integers modulo $N$ under addition, and the Hadamard transform by the Fourier transform. The same plan then finds the period of $x \mapsto a^x \bmod N$, which is enough to factor $N$. In a 2022 recollection Shor describes how Simon's paper was at first rejected by a conference whose programme committee included Shor himself; within months he had generalised the idea, and both papers appeared at FOCS in 1994. The template that Shor kept is the one used here: prepare a uniform superposition, query once, set the output register aside, apply a Fourier transform, measure, and finish with classical algebra.

<Quiz id="q6" />

<Quiz id="q7" />

## Query complexity {#query-complexity}

Every result in this chapter counts only calls to the box. The **query complexity** of a problem is the number of oracle calls an algorithm needs, and nothing else is counted: neither the quantum gates between calls nor the classical work afterwards. We write $Q(f)$ for the quantum query complexity and $R(f)$ for the randomised classical one, and results are usually stated as, for example, $Q(f) = \Theta(\sqrt{N})$ and $R(f) = \Theta(N)$ for search.

There are two reasons to measure cost this way. The first is that lower bounds can be proved. We can count how many answers an algorithm has seen and show that fewer answers leave the question open. No such argument works for algorithms that see their whole input: no one can prove that factoring has no fast classical algorithm, because some unknown cleverness might exist. The second reason is that the query model isolates the quantum ingredient, which is calling $f$ on a superposition and letting the branches interfere. The speedup lies in how the answers are combined, and the query count measures exactly that. The same habit appears in cryptography, where the random oracle model treats a hash function as a box and measures an attack by the number of hash queries it makes.

| Problem | Deterministic | Randomised | Quantum |
|---|---|---|---|
| Deutsch | 2 | 2 | 1 |
| Deutsch-Jozsa | $2^{n-1} + 1$ | $O(1)$ | 1 |
| Bernstein-Vazirani | $n$ | $n$ | 1 |
| Simon | $\Theta(2^{n/2})$ | $\Theta(2^{n/2})$ | $O(n)$ |
| Search among $N$ items | $N$ | $\Theta(N)$ | $\Theta(\sqrt{N})$ |
| Period finding | $\Omega(\sqrt{N/\log N})$ | $\Omega(N^{1/3}/\sqrt{\log N})$ | $O(1)$ |

The randomised column allows a small probability of error. Reading down the table:

- Every separation except Deutsch-Jozsa survives randomness. Simon's problem and period finding give exponential gaps, search gains a square root, and Bernstein-Vazirani saves a factor of $n$.
- [Grover's search](/grovers-search), the subject of the next chapter, needs about $\sqrt{N}$ queries, and that chapter proves that no quantum algorithm can do better.
- Period finding needs only a constant number of queries, but its quantum gates and classical post-processing cost a polynomial in $\log N$. The query model hides these costs, and a fair comparison of running times has to add them back.
- The classical bounds for period finding concern finding the order of an unknown permutation of $N$ points by querying it (Cleve, 2004). For the modular case that Shor's algorithm uses, $x \mapsto a^x \bmod N$, no classical lower bound of this kind is known, since a classical algorithm can use the arithmetic structure instead of treating the function as a box.

**Promise problems and total functions.** All known exponential separations are for promise problems such as those of Deutsch-Jozsa and Simon, where the function is guaranteed to have special structure. A **total function** is one defined on every possible input, such as the OR of $N$ bits that search computes. For total functions the quantum speedup in queries is at most polynomial: Scott Aaronson, Shalev Ben-David, Robin Kothari, Shravas Rao and Avishay Tal proved in 2021 that it is at most quartic, meaning the classical query count is at most a constant times the fourth power of the quantum one. Exponential speedups need structure, and the promise is what supplies it.

<Quiz id="q8" />

## A last exercise {#last-exercise}

You run Simon's algorithm on an unknown function of three bits. Four rounds return 101, 000, 011 and 110. Find $s$, and list the strings that a round can never return for this function.

> [!SOLUTION] Show solution
> 1. The string 000 gives no information. The other three give the equations
>
>    $$
>    \begin{aligned}
>    y = 101:&\quad s_1 \oplus s_3 = 0,\\
>    y = 011:&\quad s_2 \oplus s_3 = 0,\\
>    y = 110:&\quad s_1 \oplus s_2 = 0.
>    \end{aligned}
>    $$
>
> 2. The third equation is the XOR of the first two, since $101 \oplus 011 = 110$, so only two of the strings are independent. That is $n - 1 = 2$, which is enough.
> 3. The first two equations give $s_1 = s_3$ and $s_2 = s_3$, so $s$ is 000 or 111. Since $s$ is not zero, $s = 111$.
> 4. A round returns only strings with $y \cdot 111 = y_1 \oplus y_2 \oplus y_3 = 0$, those with an even number of 1s. It can never return the four strings with an odd number of 1s: 001, 010, 100 and 111.
> 5. Two classical queries finish the job: $s = 111$ is right exactly when $f(000) = f(111)$.

## Sources {#sources}

- Deutsch, "Quantum Theory, the Church-Turing Principle and the Universal Quantum Computer", *Proceedings of the Royal Society of London A*, 1985.
- Deutsch and Jozsa, "Rapid Solution of Problems by Quantum Computation", *Proceedings of the Royal Society of London A*, 1992.
- Cleve, Ekert, Macchiavello and Mosca, "Quantum Algorithms Revisited", *Proceedings of the Royal Society of London A*, 1998.
- Bernstein and Vazirani, "Quantum Complexity Theory", STOC 1993; *SIAM Journal on Computing*, 1997.
- Simon, "On the Power of Quantum Computation", FOCS 1994; *SIAM Journal on Computing*, 1997.
- Shor, "Polynomial-Time Algorithms for Prime Factorization and Discrete Logarithms on a Quantum Computer", FOCS 1994; *SIAM Journal on Computing*, 1997.
- Shor, "The Early Days of Quantum Computation", arXiv:2208.09964, 2022.
- Cleve, "The Query Complexity of Order-Finding", *Information and Computation*, 2004.
- Aaronson, Ben-David, Kothari, Rao and Tal, "Degree vs. Approximate Degree and Quantum Implications of Huang's Sensitivity Theorem", STOC 2021.
