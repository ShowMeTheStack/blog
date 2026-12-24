---
title: "Shor's Algorithm"
slug: "shors-algorithm"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a quantum computer factors integers and computes discrete logarithms in polynomial time: orders modulo N, the reduction from factoring to order finding, the order-finding circuit, continued fractions, worked runs for 15 and 21, the cost against the number field sieve, and what a machine for RSA-2048 would need."
tags: [quantum-computing, shor-algorithm, factoring, order-finding, continued-fractions, discrete-logarithm, resource-estimation, rsa]
series: "quantum-computing"
series_order: 26
teaches: [qc-shor-algorithm, qc-factoring-to-order-finding, qc-good-base-probability, qc-continued-fractions, qc-shor-measurement-analysis, qc-shor-cost, qc-shor-discrete-logarithm, qc-shor-resource-estimates]
mentions: [qc-order-finding, qc-phase-estimation, qc-quantum-fourier-transform, qc-modular-multiplication-unitary, qc-controlled-powers-by-repeated-squaring, qc-deferred-measurement, qc-logical-qubit, qc-surface-code, qc-toffoli-gate, qc-number-field-sieve, qc-regev-factoring]
prerequisites: [quantum-phase-estimation, the-quantum-fourier-transform, the-quantum-circuit-model, what-makes-a-problem-hard, quantum-error-correction]
merged_from: []
---

Peter Shor found in 1994 that a quantum computer could factor an integer, and also compute a discrete logarithm, with a step count bounded by a polynomial in the length of the input. No classical algorithm is known that does either. RSA depends on factoring being hard, and Diffie-Hellman, DSA and elliptic-curve cryptography depend on discrete logarithms being hard, so this one algorithm threatens nearly all the public-key cryptography in use.

The algorithm has three parts. Number theory turns factoring into finding the period of the powers of a number modulo $N$. A quantum circuit, phase estimation applied to modular multiplication, returns a measurement that lies close to a multiple of $Q/r$, where $r$ is that period. Continued fractions, a classical method, then read $r$ off the measurement. The chapter builds each part, runs the algorithm on $N = 15$ and $N = 21$ in a small simulator, counts its cost, extends it to discrete logarithms, and ends with what attacking a 2048-bit key would take.

**Prerequisites:** [order finding as phase estimation](/quantum-phase-estimation#order-finding), [periodic states and their peaks](/the-quantum-fourier-transform#periodic), [deferred measurement](/the-quantum-circuit-model#deferred), the [number field sieve](/what-makes-a-problem-hard#factoring-and-dlog) and [what a logical qubit costs](/quantum-error-correction#overhead).

## Orders and periods modulo N {#orders}

All the arithmetic in this chapter happens in $\mathbb{Z}_N = \{0, 1, \ldots, N-1\}$, the integers modulo $N$, where every sum and product is replaced by its remainder after division by $N$.

**Greatest common divisors.** Euclid's algorithm computes $\gcd(a, b)$ by replacing the pair $(a, b)$ with $(b, a \bmod b)$ until the second number is zero, using $\gcd(a, b) = \gcd(b, a \bmod b)$. Two examples will come back at the end of the chapter:

$$
\begin{aligned}
48 &= 3 \cdot 15 + 3, & 15 &= 5 \cdot 3 + 0,\\
50 &= 3 \cdot 15 + 5, & 15 &= 3 \cdot 5 + 0,
\end{aligned}
$$

so $\gcd(48, 15) = 3$ and $\gcd(50, 15) = 5$. The larger number at least halves every two rounds, so Euclid needs $O(n)$ divisions for $n$-bit inputs. Keeping track of the quotients (the extended algorithm) also produces integers $u$ and $v$ with Bezout's identity $ua + vb = \gcd(a, b)$. When $\gcd(a, N) = 1$ this says $ua \equiv 1 \pmod N$, so $u$ is the inverse $a^{-1}$ modulo $N$. For example $(-2) \cdot 7 + 1 \cdot 15 = 1$, so $7^{-1} \equiv -2 \equiv 13 \pmod{15}$, and indeed $7 \cdot 13 = 91 = 6 \cdot 15 + 1$. An inverse lets us divide by any number coprime to $N$ (see [Euclid's algorithm](/gcd-and-modular-inverses#euclid) and [modular inverses](/gcd-and-modular-inverses#inverse) in the cryptography series).

The residues that have inverses, the ones coprime to $N$, form the set $\mathbb{Z}_N^*$. Its size is Euler's totient $\varphi(N)$. For $N = 15$ the units are 1, 2, 4, 7, 8, 11, 13 and 14, so $\varphi(15) = 8$.

> [!DEFINITION] Order of a unit
> Suppose $\gcd(x, N) = 1$. The smallest $r > 0$ for which $x^r \equiv 1 \pmod N$ is called the order of $x$ modulo $N$, and we write $r = \mathrm{ord}_N(x)$.

Three facts about the order are needed.

- **It exists.** The powers $x^0, x^1, x^2, \ldots$ take at most $N$ values, so by the pigeonhole principle two of them agree, $x^i \equiv x^j$ with $i < j$. Multiplying both sides by $(x^{-1})^i$ gives $x^{j-i} \equiv 1$.
- **It is a period.** For every $a \ge 0$, $x^{a+r} = x^a x^r \equiv x^a$, so the sequence of powers repeats with period exactly $r$.
- **It is smaller than $N$.** [Euler's theorem](/euler-fermat-and-the-crt#euler) says $x^{\varphi(N)} \equiv 1$, so $r$ divides $\varphi(N)$, and in particular $r < N$. This is the only bound on $r$ that Shor's algorithm uses.

The powers of 7 modulo 15 and of 2 modulo 21 show the repetition:

| $a$ | $7^a \bmod 15$ | $2^a \bmod 21$ |
|---|---|---|
| 0 | 1 | 1 |
| 1 | 7 | 2 |
| 2 | 4 | 4 |
| 3 | 13 | 8 |
| 4 | 1 | 16 |
| 5 | 7 | 11 |
| 6 | 4 | 1 |
| 7 | 13 | 2 |

The order of 7 modulo 15 is 4, and the order of 2 modulo 21 is 6. The condition $\gcd(x, N) = 1$ matters: the powers of 5 modulo 15 run 1, 5, 10, 5, 10, and so on, and never return to 1. Detecting the period of a sequence is what Fourier transforms do well, and that is the job a quantum computer takes on.

<Quiz id="q1" />

## From an order to a factor {#reduction}

Factoring reduces to finding orders through square roots of 1. If $y^2 \equiv 1 \pmod N$, then $N$ divides $(y - 1)(y + 1)$. When $y$ is neither $1$ nor $-1$ modulo $N$, the factors of $N$ have to be shared out between $y - 1$ and $y + 1$, and a gcd finds them.

> [!THEOREM] Factors from an order
> Let $N$ be an odd composite number, $\gcd(x, N) = 1$ and $r = \mathrm{ord}_N(x)$. If $r$ is even and $x^{r/2} \not\equiv -1 \pmod N$, then $\gcd(x^{r/2} - 1, N)$ and $\gcd(x^{r/2} + 1, N)$ are both factors of $N$ strictly between 1 and $N$.

> [!PROOF]
> Put $y = x^{r/2}$, so $y^2 = x^r \equiv 1$ and $N$ divides $(y-1)(y+1)$. $N$ does not divide $y - 1$, because then $x^{r/2} \equiv 1$ with $r/2 < r$, against the minimality of $r$. $N$ does not divide $y + 1$, because $y \not\equiv -1$ by assumption. Suppose $\gcd(y - 1, N) = 1$. Bezout gives $u(y - 1) + vN = 1$, and multiplying by $y + 1$ gives $u(y-1)(y+1) + vN(y+1) = y + 1$. $N$ divides both terms on the left, so $N$ divides $y + 1$, a contradiction. Hence $\gcd(y - 1, N) > 1$, and it is less than $N$ because $N$ does not divide $y - 1$. The same argument with $y + 1$ in place of $y - 1$ handles $\gcd(y + 1, N)$.

Call $x$ **good** when its order is even and $x^{r/2} \not\equiv -1$. Two good examples and one bad one:

- $N = 15$, $x = 7$, $r = 4$: $y = 7^2 = 49 \equiv 4$, which is not $-1 \equiv 14$. Then $\gcd(48, 15) = 3$ and $\gcd(50, 15) = 5$, the two gcds computed above.
- $N = 21$, $x = 2$, $r = 6$: $y = 2^3 = 8$, which is not $20$. Then $\gcd(7, 21) = 7$ and $\gcd(9, 21) = 3$.
- $N = 15$, $x = 14$: $14 \equiv -1$, so $r = 2$ and $y = 14 \equiv -1$. The gcds are $\gcd(13, 15) = 1$ and $\gcd(15, 15) = 15$, and nothing is learned.

In general $x = 1$ has the odd order 1 and $x = -1$ has order 2 with $y = -1$, so these two never help.

> [!THEOREM] Most bases are good
> Suppose $N$ is odd and has $k \ge 2$ distinct prime factors, and $x$ is drawn uniformly from $\mathbb{Z}_N^*$. Then the probability that $r$ is odd or $x^{r/2} \equiv -1$ is at most $1/2^{k-1}$. For $N = pq$, a random $x$ is good with probability at least $1/2$.

> [!DEEPER] Going deeper
> **Why the theorem holds.** Factor $N$ as $p_1^{e_1} \cdots p_k^{e_k}$. The [Chinese remainder theorem](/euler-fermat-and-the-crt#crt) says that a uniform $x$ in $\mathbb{Z}_N^*$ corresponds to a tuple of independent uniform residues $x_i$, one modulo each $p_i^{e_i}$. Let $r_i$ be the order of $x_i$; then $r = \mathrm{lcm}(r_1, \ldots, r_k)$. Let $2^{d_i}$ be the largest power of 2 dividing $r_i$. If $r$ is odd, every $d_i$ is 0. If $r$ is even and $x^{r/2} \equiv -1$, then $x_i^{r/2} \equiv -1$ modulo every $p_i^{e_i}$, so no $r_i$ divides $r/2$, which forces every $d_i$ to equal the power of 2 in $r$. Either way all the $d_i$ are equal. For odd $p$ the group $\mathbb{Z}_{p^e}^*$ is cyclic, and in a cyclic group of even order at most half of the elements have any one value of $d_i$. Given $d_1$, each of the other $k - 1$ residues matches it with probability at most $1/2$, independently, which gives the bound $(1/2)^{k-1}$.

Counting the good bases for four small $N = pq$ shows how the bound behaves. The table leaves out $x = 1$ in the middle columns and includes it in the last one, and the fractions change with that convention.

| $N$ | units other than 1 | good | fraction | over all of $\mathbb{Z}_N^*$ |
|---|---|---|---|---|
| 15 | 7 | 6 | 0.857 | 6/8 |
| 21 | 11 | 6 | 0.545 | 6/12 |
| 35 | 23 | 18 | 0.783 | 18/24 |
| 91 | 71 | 54 | 0.761 | 54/72 |

Over all of $\mathbb{Z}_{21}^*$ exactly half of the units are good, so $N = 21$ attains the bound; for 15, 35 and 91 the bound is loose. The program in the box computes the tables of this section and the previous one. Like every program in this chapter, it is a small model written for learning, and real cryptographic software uses vetted libraries.

<details><summary>Full program</summary>

```python title="number_theory.py"
from math import gcd

def egcd(a, b):                          # (g, u, v) with u*a + v*b = g = gcd(a, b)
    if b == 0:
        return a, 1, 0
    g, u, v = egcd(b, a % b)
    return g, v, u - (a // b) * v

def order(x, N):                         # least r > 0 with x^r = 1 (mod N); needs gcd(x, N) = 1
    r, y = 1, x % N
    while y != 1:
        r, y = r + 1, y * x % N
    return r

def good(x, N):                          # r even and x^(r/2) is not -1 (mod N)
    r = order(x, N)
    return r % 2 == 0 and pow(x, r // 2, N) != N - 1

print("7^a mod 15, a = 0..7:", [pow(7, a, 15) for a in range(8)], "order", order(7, 15))
print("2^a mod 21, a = 0..7:", [pow(2, a, 21) for a in range(8)], "order", order(2, 21))
g, u, v = egcd(7, 15)
assert u * 7 + v * 15 == g == 1 and u % 15 == pow(7, -1, 15)
print(f"({u})*7 + ({v})*15 = {g}, so the inverse of 7 mod 15 is {u % 15}")
for N, x in ((15, 7), (21, 2), (15, 14)):
    r = order(x, N)
    y = pow(x, r // 2, N)
    print(f"N = {N}, x = {x}: r = {r}, y = x^(r/2) = {y}, gcd(y-1, N) = {gcd(y - 1, N)}, gcd(y+1, N) = {gcd(y + 1, N)}")
for N in (15, 21, 35, 91):
    units = [x for x in range(2, N) if gcd(x, N) == 1]
    ok = sum(good(x, N) for x in units)
    print(f"N = {N}: {ok} good of {len(units)} (x = 1 left out) = {ok / len(units):.3f}; of all {len(units) + 1}: {ok / (len(units) + 1):.3f}")
```

```text id="number-theory-out"
7^a mod 15, a = 0..7: [1, 7, 4, 13, 1, 7, 4, 13] order 4
2^a mod 21, a = 0..7: [1, 2, 4, 8, 16, 11, 1, 2] order 6
(-2)*7 + (1)*15 = 1, so the inverse of 7 mod 15 is 13
N = 15, x = 7: r = 4, y = x^(r/2) = 4, gcd(y-1, N) = 3, gcd(y+1, N) = 5
N = 21, x = 2: r = 6, y = x^(r/2) = 8, gcd(y-1, N) = 7, gcd(y+1, N) = 3
N = 15, x = 14: r = 2, y = x^(r/2) = 14, gcd(y-1, N) = 1, gcd(y+1, N) = 15
N = 15: 6 good of 7 (x = 1 left out) = 0.857; of all 8: 0.750
N = 21: 6 good of 11 (x = 1 left out) = 0.545; of all 12: 0.500
N = 35: 18 good of 23 (x = 1 left out) = 0.783; of all 24: 0.750
N = 91: 54 good of 71 (x = 1 left out) = 0.761; of all 72: 0.750
```

</details>

Order finding is the only hard part of factoring. Shor's algorithm is these five steps:

1. Pick $x$ uniformly from $\{2, \ldots, N - 1\}$.
2. Compute $g = \gcd(x, N)$. If $g > 1$, return $g$.
3. Find $r = \mathrm{ord}_N(x)$ with the quantum circuit.
4. If $r$ is odd or $x^{r/2} \equiv -1 \pmod N$, go back to step 1.
5. Return $\gcd(x^{r/2} - 1, N)$, a factor strictly between 1 and $N$.

Only step 3 needs a quantum computer. Nobody knows a fast classical way to compute orders, and the quantum computer manages it because the powers of $x$ form a periodic sequence, which is what a Fourier transform detects. A few classical checks come first, since the theorem needs an odd composite $N$ that is not a prime power. An even $N$ has the factor 2 by inspection, primality testing takes [polynomial time](/primality-testing-and-factoring), and a prime power $p^e$ shows up when an integer $e$-th root of $N$ is computed for each $e \le \log_2 N$. For an RSA modulus $N = pq$ with 1024-bit primes, step 2 almost never succeeds: the fraction of numbers below $N$ that share a factor with $N$ is $1/p + 1/q - 1/N$, below $2^{-1022}$. Each pass through steps 1 to 4 succeeds with probability at least $1/2$, so on average at most 2 passes are needed.

<Quiz id="q2" />

## The order-finding circuit {#circuit}

Let $N$ have $n = \lceil \log_2 N \rceil$ bits and let $x$ be coprime to $N$. The circuit uses two registers: $t = 2n$ control qubits and an $n$-qubit work register prepared in $\ket{1}$. Write $Q = 2^t$. With $t = 2n$, $Q = 4^n \ge N^2$, and the section on continued fractions shows why it must be that large.

The work register is acted on by the multiplication unitary from [phase estimation](/quantum-phase-estimation#order-finding),

$$
U_x\ket{y} =
\begin{cases}
\ket{xy \bmod N}, & 0 \le y < N,\\
\ket{y}, & N \le y < 2^n.
\end{cases}
$$

Because $x$ is invertible modulo $N$, $U_x$ permutes the basis states, so it is unitary, and applying it $a$ times to $\ket{1}$ gives $U_x^a\ket{1} = \ket{x^a \bmod N}$.

**Powers as products.** Write the exponent in binary, $a = \sum_j a_j 2^j$. Then

$$
x^a = \prod_{j=0}^{t-1} \big(x^{2^j}\big)^{a_j},
$$

so multiplying by $x^a$ means multiplying by the constant $c_j = x^{2^j} \bmod N$ for every bit $a_j$ that is 1. A classical computer finds the constants by repeated squaring, $c_{j+1} = c_j^2 \bmod N$. For $x = 7$ and $N = 15$ they are $c_0 = 7$, $c_1 = 4$, and then $c_2 = 16 \bmod 15 = 1$ and 1 for every later $j$. The quantum computer then needs one controlled multiplication per control qubit.

**The circuit.** Figure 1 shows the whole circuit. A Hadamard on each control makes the uniform superposition of all $a$ from 0 to $Q - 1$. Control qubit $j$ then applies a controlled multiplication by $c_j$ to the work register. The top control holds the most significant bit $a_{t-1}$ and drives the largest power, $c_{t-1} = x^{2^{t-1}} \bmod N$. This is the ladder of controlled-$U^{2^j}$ operations from phase estimation, with $U = U_x$, and after it the state is

$$
\frac{1}{\sqrt Q} \sum_{a=0}^{Q-1} \ket{a}\ket{x^a \bmod N}.
$$

An inverse QFT on the controls and a measurement then give a $t$-bit number $y$.

![A circuit with t control wires at the top, each starting in state 0 and passing through a Hadamard H, and a work register of n qubits at the bottom, starting in state 1. The top control wire has a dot connected to a box on the work register labelled times c sub t minus 1, the second wire to a box times c sub t minus 2, and after a gap marked with dots the bottom control wire to a box times c sub 0. A tall box labelled inverse QFT covers the control wires, which then end in measurement meters giving output bits y sub t minus 1 down to y sub 0.](figures/circuit.svg)

*Figure 1. Order finding. Control $j$ multiplies the work register by $c_j = x^{2^j} \bmod N$; the inverse QFT and the measurement read out $y$.*

**What the entangled state holds.** Only $r$ different values, $x^0, x^1, \ldots, x^{r-1}$, ever appear in the work register, and each of them is paired with the control values $a_0, a_0 + r, a_0 + 2r, \ldots$, spaced $r$ apart. Measuring both registers at this point would give one random pair $(a, x^a \bmod N)$, which a classical computer could produce just as easily. The state becomes useful only when the inverse QFT makes the $r$-periodic pattern interfere.

> [!WARNING]
> A popular description says that Shor's algorithm tries all possible factors in parallel. It does something quite different. It evaluates one function, $a \mapsto x^a \bmod N$, on a superposition of inputs, and interference then extracts the period $r$. The amplitudes of outcomes unrelated to the period cancel, exactly when $r$ divides $Q$ and nearly otherwise, so the measured value is a multiple of $Q/r$ or sits beside one. Euclid's algorithm produces the factors afterwards. Evaluating a function on all inputs at once gives nothing by itself, because a measurement returns one value; the speed-up comes from the periodic structure.

<Quiz id="q3" />

## What the measurement returns {#measurement}

Two short derivations describe the outcome, and papers use both.

**The periodic comb.** By the principle of [deferred measurement](/the-quantum-circuit-model#deferred), measuring the work register before the inverse QFT would not change the statistics of the controls, so we may pretend to do it as a device for the analysis. Suppose the work register shows $x^{a_0}$ with $0 \le a_0 < r$. The controls collapse to the comb

$$
\ket{\Psi_{a_0}} = \frac{1}{\sqrt A} \sum_{k=0}^{A-1} \ket{a_0 + kr}, \qquad A \approx Q/r .
$$

Assume first that $r$ divides $Q$, so that $A = Q/r$ exactly. The inverse QFT sends $\ket{a}$ to $\frac{1}{\sqrt Q}\sum_y \omega^{-ay}\ket{y}$ with $\omega = e^{2\pi i/Q}$; the sign in the exponent does not change any probability. Since $\omega^{ry} = e^{2\pi i y/A}$, the amplitude of $\ket{y}$ is

$$
\frac{\omega^{-a_0 y}}{\sqrt{AQ}} \sum_{k=0}^{A-1} e^{-2\pi i k y/A}.
$$

The sum of [roots of unity](/complex-numbers-and-phase#roots-of-unity) is $A$ when $A$ divides $y$ and 0 otherwise. Only $y = jA = jQ/r$ for $j = 0, 1, \ldots, r - 1$ survive, each with probability $A^2/(AQ) = 1/r$. The observed $a_0$ appears only in the phase $\omega^{-a_0 y}$, so the probabilities are the same whichever work value was seen. Dividing by $Q$ gives $y/Q = j/r$, and when $\gcd(j, r) = 1$, reducing $y/Q$ shows $r$ as its denominator.

If $r$ fails to divide $Q$, the cancellation is no longer exact. As the [QFT chapter](/the-quantum-fourier-transform#periodic) showed, the probability then stays small away from the points $jQ/r$ and gathers near them, so the peaks are smeared instead of sharp. The probability that $y$ is the integer closest to one of the points $jQ/r$ is $4/\pi^2 \approx 0.41$ or more even in the worst case, and typically much higher.

**The eigenvectors of $U_x$.** The second view is phase estimation itself. The states

$$
\ket{u_s} = \frac{1}{\sqrt r} \sum_{k=0}^{r-1} e^{-2\pi i sk/r} \ket{x^k},
$$

for $s = 0, \ldots, r - 1$, writing $\ket{x^k}$ for $\ket{x^k \bmod N}$, are eigenvectors, $U_x\ket{u_s} = e^{2\pi i s/r}\ket{u_s}$, and the input is their uniform superposition, $\ket{1} = \frac{1}{\sqrt r}\sum_s \ket{u_s}$. By linearity the circuit runs phase estimation on every $\ket{u_s}$ at once, and the measurement returns an approximation of $s/r$ for a uniformly random $s$. With $t = 2n$ controls, the probability that $y/Q$ is within $1/(2Q)$ of $s/r$ is $4/\pi^2$ or more, and a few control qubits beyond $2n$ bring it close to 1. The two views describe the same distribution: the $j$ of the comb is the $s$ of the eigenvectors.

> [!DEEPER] Going deeper
> **How papers say it.** A paper will usually write "run phase estimation on $U_x$ with input $\ket{1}$, obtain an estimate of $s/r$, and recover $r$ by continued fractions". Costs are given either as a number of controlled modular multiplications, $2n$ of them, or as a Toffoli count. Many designs use the semiclassical QFT of Griffiths and Niu, which measures the controls one at a time and chooses the later phase rotations from the earlier results, so a single physical control qubit can be measured, reset and reused for every bit of $y$.

## Reading the order with continued fractions {#continued-fractions}

The circuit returns a $y$ with $y/Q$ close to $s/r$, and neither $s$ nor $r$ is known. "Round to a nearby fraction" is not a method, because every number has many nearby fractions. Continued fractions pick out the right one.

**The expansion.** Euclid's algorithm on $(y, Q)$ produces quotients $a_0, a_1, a_2, \ldots$, and

$$
\frac{y}{Q} = a_0 + \cfrac{1}{a_1 + \cfrac{1}{a_2 + \cdots}} = [a_0; a_1, a_2, \ldots].
$$

A rational number has a finite expansion, because Euclid's algorithm stops. Cutting the expansion off after $a_i$ gives the **convergent** $h_i/k_i$, computed by

$$
\begin{aligned}
h_i &= a_i h_{i-1} + h_{i-2}, \\
k_i &= a_i k_{i-1} + k_{i-2},
\end{aligned}
$$

starting from $(h_{-1}, k_{-1}) = (1, 0)$ and $(h_{-2}, k_{-2}) = (0, 1)$.

> [!EXAMPLE] Expanding 853/1024
> Euclid's algorithm gives $853 = 0 \cdot 1024 + 853$, $1024 = 1 \cdot 853 + 171$, $853 = 4 \cdot 171 + 169$, $171 = 1 \cdot 169 + 2$, $169 = 84 \cdot 2 + 1$ and $2 = 2 \cdot 1 + 0$. So $853/1024 = [0; 1, 4, 1, 84, 2]$, and the convergents are $0/1$, $1/1$, $4/5$, $5/6$, $424/509$ and $853/1024$.

> [!THEOREM] Close fractions are convergents
> If $|y/Q - s/r| < 1/(2r^2)$, then the reduced form of $s/r$ appears among the convergents of $y/Q$.

The proof is in number theory texts (Hardy and Wright give it). Now check the hypothesis. The nearest-integer outcome, which has probability at least $4/\pi^2$, satisfies $|y/Q - s/r| \le 1/(2Q)$. That is below $1/(2r^2)$ when $Q > r^2$. We do not know $r$, only that $r < N$, so $Q \ge N^2$ is enough, and that is why the circuit has $t = 2n$ control qubits. The answer is also unique. Distinct fractions $h/k$ and $h'/k'$ with $k, k' < N$ are at least $1/(kk') > 1/N^2$ apart, so at most one of them lies within $1/(2N^2)$ of $y/Q$.

**The rule.** Among the convergents with a denominator smaller than $N$, choose the last one, call its denominator $r'$, and test whether $x^{r'} \equiv 1 \pmod N$, which costs one modular exponentiation. For $853/1024$ with $N = 21$ and $x = 2$ the candidate is $5/6$, and $2^6 = 64 = 3 \cdot 21 + 1 \equiv 1$, so $r = 6$. The program's first line is this example; the other lines decode the four outcomes for $N = 15$ in the next section.

```python title="contfrac.py"
from fractions import Fraction

def cf(y, Q):                            # the quotients of Euclid's algorithm on (y, Q)
    a = []
    while Q:
        a.append(y // Q)
        y, Q = Q, y % Q
    return a

def convergents(a):                      # h_i = a_i h_(i-1) + h_(i-2), the same for k
    h, h_prev, k, k_prev = 1, 0, 0, 1    # start from (h_-1, k_-1) = (1, 0), (h_-2, k_-2) = (0, 1)
    out = []
    for ai in a:
        h, h_prev, k, k_prev = ai * h + h_prev, h, ai * k + k_prev, k
        out.append((h, k))
    return out

def candidate(y, Q, N):                  # the last convergent whose denominator is below N
    return [hk for hk in convergents(cf(y, Q)) if hk[1] < N][-1]

if __name__ == "__main__":
    for y, Q, N, x in ((853, 1024, 21, 2), (192, 256, 15, 7), (64, 256, 15, 7), (128, 256, 15, 7), (0, 256, 15, 7)):
        conv = convergents(cf(y, Q))
        assert Fraction(*conv[-1]) == Fraction(y, Q)           # the last convergent is y/Q itself
        s, r = candidate(y, Q, N)
        print(f"{y}/{Q} = {cf(y, Q)}: {' '.join(f'{h}/{k}' for h, k in conv)} -> r' = {r}, {x}^{r} mod {N} = {pow(x, r, N)}")
```

```text id="contfrac-out"
853/1024 = [0, 1, 4, 1, 84, 2]: 0/1 1/1 4/5 5/6 424/509 853/1024 -> r' = 6, 2^6 mod 21 = 1
192/256 = [0, 1, 3]: 0/1 1/1 3/4 -> r' = 4, 7^4 mod 15 = 1
64/256 = [0, 4]: 0/1 1/4 -> r' = 4, 7^4 mod 15 = 1
128/256 = [0, 2]: 0/1 1/2 -> r' = 2, 7^2 mod 15 = 4
0/256 = [0]: 0/1 -> r' = 1, 7^1 mod 15 = 7
```

**When it fails.** A run can go wrong in two ways.

- $s = 0$, so $y = 0$: the fraction $0/1$ says nothing about $r$, and the run is repeated.
- $\gcd(s, r) = d > 1$: then $s/r$ reduces to $(s/d)/(r/d)$, the candidate's denominator is $r/d$, a proper divisor of $r$, and the test $x^{r'} \equiv 1$ fails.

A uniformly random $s$ is coprime to $r$ with probability $\varphi(r)/r$, which is at least a constant times $1/\log\log r$, so a few runs are enough. Two cheaper repairs work well in practice. One is to try small multiples $2r'$, $3r'$, and so on, of a candidate that fails. The other is to run twice and take the least common multiple of the two denominators: it equals $r$ with probability $\prod_{p \mid r}(1 - p^{-2})$ over the primes $p$ dividing $r$, which is never below $6/\pi^2 \approx 0.61$.

<Quiz id="q4" />

## Factoring 15 {#factoring-15}

Take $N = 15$ and $x = 7$, whose order is 4. Here $n = 4$, so a proper run uses $t = 8$ and $Q = 256$. Start with a miniature that has only three control qubits, $Q = 8$. That breaks the rule $Q \ge N^2 = 225$, but because 4 divides 8 the analysis stays exact.

After the ladder the state is

$$
\frac{1}{\sqrt 8} \sum_{a=0}^{7} \ket{a}\ket{7^a \bmod 15},
$$

with work values 1, 7, 4, 13, 1, 7, 4, 13 as $a$ runs from 0 to 7. Suppose the work register shows 4. That value sits at $a = 2$ and $a = 6$, so $a_0 = 2$, $A = 2$, and the controls collapse to $(\ket{2} + \ket{6})/\sqrt2$. With $\omega = e^{2\pi i/8}$, so that $\omega^4 = -1$ and $\omega^{-4y} = (-1)^y$, the inverse QFT gives $\ket{y}$ the amplitude

$$
\frac{\omega^{-2y} + \omega^{-6y}}{\sqrt2\,\sqrt8} = \frac14\,\omega^{-2y}\big(1 + (-1)^y\big).
$$

Every odd $y$ cancels:

| $y$ | amplitude | probability | $y/Q$ |
|---|---|---|---|
| 0 | 1/2 | 1/4 | 0 |
| 2 | −1/2 | 1/4 | 1/4 |
| 4 | 1/2 | 1/4 | 1/2 |
| 6 | −1/2 | 1/4 | 3/4 |
| 1, 3, 5, 7 | 0 | 0 | |

Had the work register shown 1, 7 or 13, the amplitudes would carry other phases (the program below prints $\pm i$ for 7 and 13), and the probabilities would be the same.

The program simulates the circuit of Figure 1. It stores one amplitude per pair (control value, work value), applies the controlled multiplications with constants from repeated squaring, then the inverse QFT on the controls. It prints the miniature's amplitudes for each work value and the outcome probabilities of the proper run with $Q = 256$.

```python title="shor_sim.py"
import cmath

def shor_circuit(N, x, t):               # {work value w: amplitudes of |y>|w>, y = 0 .. 2^t - 1}
    Q, c = 2 ** t, x % N
    state = {(a, 1): Q ** -0.5 for a in range(Q)}       # Hadamards on t controls, work register |1>
    for j in range(t):                   # control bit j multiplies the work register by c = x^(2^j)
        state = {(a, w * c % N if a >> j & 1 else w): v for (a, w), v in state.items()}
        c = c * c % N                    # the next constant, by classical repeated squaring
    omega = [cmath.exp(-2j * cmath.pi * k / Q) for k in range(Q)]
    columns = {}
    for (a, w), v in state.items():
        columns.setdefault(w, []).append((a, v))
    return {w: [sum(v * omega[a * y % Q] for a, v in col) / Q ** 0.5 for y in range(Q)]
            for w, col in sorted(columns.items())}       # the inverse QFT on the controls

def outcome_probs(N, x, t):              # Pr(y), summed over the work register
    columns = shor_circuit(N, x, t).values()
    return [sum(abs(col[y]) ** 2 for col in columns) for y in range(2 ** t)]

def show(z):                             # a complex number rounded to 3 places, without "-0"
    re, im = round(z.real, 3) + 0.0, round(z.imag, 3) + 0.0
    return f"{im:g}i" if re == 0 and im else f"{re:g}" + (f"{im:+g}i" if im else "")

if __name__ == "__main__":
    for w, col in shor_circuit(15, 7, 3).items():       # the miniature, Q = 8, given each work value
        norm = sum(abs(z) ** 2 for z in col) ** 0.5
        print(f"Q = 8, work = {w:2d}: [{', '.join(show(z / norm) for z in col)}]")
    p = outcome_probs(15, 7, 8)
    print("N = 15, Q = 256:", {y: round(q, 4) for y, q in enumerate(p) if q > 1e-9})
```

```text id="shor-sim-out"
Q = 8, work =  1: [0.5, 0, 0.5, 0, 0.5, 0, 0.5, 0]
Q = 8, work =  4: [0.5, 0, -0.5, 0, 0.5, 0, -0.5, 0]
Q = 8, work =  7: [0.5, 0, -0.5i, 0, -0.5, 0, 0.5i, 0]
Q = 8, work = 13: [0.5, 0, 0.5i, 0, -0.5, 0, -0.5i, 0]
N = 15, Q = 256: {0: 0.25, 64: 0.25, 128: 0.25, 192: 0.25}
```

With $Q = 256 \ge 225$, the outcomes are $y = 0$, 64, 128 and 192, each with probability $1/4$ (Figure 2, top). The continued fractions printed in the previous section decode them:

- $y = 192$: $192/256 = [0; 1, 3]$ with convergents $0/1$, $1/1$, $3/4$. The last denominator below 15 is 4, and $7^4 = 2401 = 160 \cdot 15 + 1 \equiv 1$, so the order is found.
- $y = 64$: $[0; 4]$ with convergents $0/1$ and $1/4$, so again $r' = 4$, a success.
- $y = 128$: $[0; 2]$ gives $1/2$ and $r' = 2$, but $7^2 = 49 \equiv 4$, which is not 1. Here $s = 2$ shares the factor 2 with $r = 4$. Doubling the candidate gives 4, which works.
- $y = 0$: no information, so run again.

A single run therefore gives the order outright with probability $1/2$ (from $y = 64$ or 192), and with probability $3/4$ once small multiples are tried. With $r = 4$ in hand, $\gcd(7^2 - 1, 15) = \gcd(48, 15) = 3$ and $\gcd(7^2 + 1, 15) = \gcd(50, 15) = 5$, the two gcds from the start of the chapter.

![Two bar charts of probability against the measured value y. The top chart, for N = 15, x = 7 and Q = 256, has four equal spikes of height 0.25 at y = 0, 64, 128 and 192 and nothing else. The bottom chart, for N = 21, x = 2 and Q = 1024, has spikes of 0.167 at y = 0 and 512, and peaks of 0.114 at 171, 341, 683 and 853, each with a few small side bars next to it.](figures/peaks.svg)

*Figure 2. Outcome probabilities. When $r$ divides $Q$ (top) the peaks are exact; when it does not (bottom) four of the six peaks spread over their neighbours.*

<Quiz id="q5" />

## Factoring 21 {#factoring-21}

$N = 21$ shows the general case. Now $n = 5$, $t = 10$, $Q = 1024$, $x = 2$ and $r = 6$. Six does not divide 1024, so most of the ideal peak positions

$$
\frac{jQ}{r} = 0, 170.67, 341.33, 512, 682.67, 853.33
$$

are not integers. The combs are not all the same length either: $1024 = 6 \cdot 170 + 4$, so the comb $a_0, a_0 + 6, \ldots$ below 1024 has $A = 171$ terms for $a_0 \le 3$ and $A = 170$ for $a_0 = 4$ or 5. Averaged over the six work values, the distribution (Figure 2, bottom) has

- spikes of 0.167 at $y = 0$ and $y = 512$, where $jQ/r$ is an integer;
- peaks of 0.114 at $y = 171$, 341, 683 and 853, with neighbours of 0.028 and 0.007 one step to either side and about 0.005 and 0.002 two steps out.

The heights depend on the distance $\delta$ from $y$ to the ideal peak. For large $A$, the probability at $y$ is close to $\frac1r\big(\sin(\pi\delta)/(\pi\delta)\big)^2$. At an integer peak $\delta = 0$ and the value is $1/6 \approx 0.167$. At $y = 171$ the ideal peak 170.67 is a third of a step away, and $\delta = 1/3$ gives 0.114; the neighbours at $\delta = 2/3$ and $4/3$ give the 0.028 and 0.007. The nearest integers together hold 0.79 of the probability, and with their immediate neighbours 0.93, both well above the worst case $4/\pi^2$.

Every likely outcome decodes:

| $y$ | expansion | candidate | $2^{r'} \bmod 21$ | $s$ | repair |
|---|---|---|---|---|---|
| 853 | $[0; 1, 4, 1, 84, 2]$ | 5/6 | 1 | 5 | none |
| 171 | $[0; 5, 1, 84, 2]$ | 1/6 | 1 | 1 | none |
| 683 | $[0; 1, 2, 341]$ | 2/3 | 8 | 4 | $2r' = 6$ |
| 341 | $[0; 3, 341]$ | 1/3 | 8 | 2 | $2r' = 6$ |
| 512 | $[0; 2]$ | 1/2 | 4 | 3 | $3r' = 6$ |

The outcomes 683, 341 and 512 come from values of $s$ that share a factor with 6, so their candidates are 3 or 2, proper divisors of the order, and a small multiple repairs them. Finally $2^3 = 8$, and $\gcd(7, 21) = 7$ and $\gcd(9, 21) = 3$ give $21 = 3 \cdot 7$. The program runs the simulator for $N = 21$ and decodes every peak.

```python title="shor21.py"
from math import gcd
from shor_sim import outcome_probs
from contfrac import candidate

N, x, t, r = 21, 2, 10, 6                # r = 6 is used only to locate the peaks
Q = 2 ** t
p = outcome_probs(N, x, t)
assert abs(sum(p) - 1) < 1e-9
print("terms A for a0 = 0..5:", [len(range(a0, Q, r)) for a0 in range(r)])
near = [round(j * Q / r) for j in range(r)]              # nearest integers to jQ/r
for y in near:
    side = " ".join(f"{p[(y + d) % Q]:.3f}" for d in (-2, -1, 1, 2))
    print(f"y = {y:3d}: Pr = {p[y]:.3f}, two steps either side: {side}")
one = sum(p[(y + d) % Q] for y in near for d in (-1, 0, 1))
print(f"total at the nearest integers {sum(p[y] for y in near):.2f}, within one step {one:.2f}")
for y in near[1:]:
    s, rc = candidate(y, Q, N)
    m = next(m for m in range(1, N) if pow(x, m * rc, N) == 1)    # smallest multiple that works
    print(f"y = {y}: candidate {s}/{rc}, {x}^{rc} mod {N} = {pow(x, rc, N)}, order {m * rc}")
h = pow(x, r // 2, N)
print(f"{x}^{r // 2} mod {N} = {h}: gcd({h - 1}, {N}) = {gcd(h - 1, N)}, gcd({h + 1}, {N}) = {gcd(h + 1, N)}")
```

```text id="shor21-out"
terms A for a0 = 0..5: [171, 171, 171, 171, 170, 170]
y =   0: Pr = 0.167, two steps either side: 0.000 0.000 0.000 0.000
y = 171: Pr = 0.114, two steps either side: 0.005 0.028 0.007 0.002
y = 341: Pr = 0.114, two steps either side: 0.002 0.007 0.028 0.005
y = 512: Pr = 0.167, two steps either side: 0.000 0.000 0.000 0.000
y = 683: Pr = 0.114, two steps either side: 0.005 0.028 0.007 0.002
y = 853: Pr = 0.114, two steps either side: 0.002 0.007 0.028 0.005
total at the nearest integers 0.79, within one step 0.93
y = 171: candidate 1/6, 2^6 mod 21 = 1, order 6
y = 341: candidate 1/3, 2^3 mod 21 = 8, order 6
y = 512: candidate 1/2, 2^2 mod 21 = 4, order 6
y = 683: candidate 2/3, 2^3 mod 21 = 8, order 6
y = 853: candidate 5/6, 2^6 mod 21 = 1, order 6
2^3 mod 21 = 8: gcd(7, 21) = 7, gcd(9, 21) = 3
```

<Quiz id="q6" />

## What Shor's algorithm costs {#cost}

Count the elementary quantum gates for an $n$-bit $N$, part by part.

- **Modular exponentiation:** $2n$ controlled multiplications by constants, each $O(n^2)$ quantum gates with schoolbook arithmetic, so $O(n^3)$ in total. This part dominates.
- **Inverse QFT:** $O(n^2)$ quantum gates, or $O(n \log n)$ when the tiniest rotations are dropped ([the approximate QFT](/the-quantum-fourier-transform#approximate)), which barely lowers the success probability.
- **Classical post-processing:** continued fractions and gcds take $O(n^2)$ bit operations.
- **Repetitions:** a constant number on average.

The total is $O(n^3)$ elementary operations, or $O(n^2 \log n \log\log n)$ with fast multiplication. The best classical method, the general number field sieve, takes about

$$
\exp\!\Big(1.923\,(\ln N)^{1/3}(\ln\ln N)^{2/3}\Big)
$$

operations. That is sub-exponential, far better than trying divisors, and still far from polynomial. Figure 3 compares the two. At 2048 bits the sieve needs about $10^{35}$ operations, while Gidney and Ekerå's construction of Shor's circuit uses about $0.3n^3$ Toffoli operations, $2.6 \times 10^9$ at $n = 2048$. The gap is about 26 orders of magnitude. The plot leaves out the constant factors of the sieve and the error-correction overhead of the quantum computer, which the last section of the chapter takes up.

![A plot of operations, on a logarithmic scale, against the size of the modulus in bits. The red number field sieve curve rises steeply, and the blue Shor curve stays almost flat far below it. A dashed vertical line marks RSA-2048, where the two curves are about 26 orders of magnitude apart.](figures/cost.svg)

*Figure 3. The number field sieve against $0.3n^3$ Toffolis for Shor's algorithm. Constants and error correction are not shown.*

> [!DEEPER] Going deeper
> **Regev's algorithm.** In 2023 Oded Regev, who also introduced the learning-with-errors problem behind today's lattice cryptography, published a multidimensional version of period finding. Each run of the circuit uses about $O(n^{3/2})$ quantum gates, against about $O(n^2)$ for Shor with fast multiplication (both up to logarithmic factors), but about $\sqrt n$ runs are needed, and their outputs are combined classically by lattice reduction. The proof rests on a number-theoretic assumption, and the original version needed more qubits. Ragavan and Vaikuntanathan (2024) cut the qubit count to $O(n \log n)$. Ekerå and Gärtner (2025) compared the two at the key sizes used in practice and concluded that Regev's approach does not beat the best variants of Shor's overall.

## Discrete logarithms and elliptic curves {#discrete-log}

Diffie-Hellman, DSA, ECDH and ECDSA all rest on the [discrete logarithm problem](/diffie-hellman-and-ecdh#assumptions), and Shor's paper solved that too, with a period in two dimensions.

> [!DEFINITION] Discrete logarithm problem
> Let $g$ generate a group whose order $r$ is known. Given $h = g^m$, the problem is to recover $m$.

**A function with a vector period.** For $a, b$ in $\mathbb{Z}_r$ define

$$
f(a, b) = g^a h^{-b} = g^{a - mb}.
$$

Then $f(a + m, b + 1) = g^{a + m - mb - m} = f(a, b)$, so $f$ repeats along the vector $(m, 1)$, and the secret $m$ is the first coordinate of that period.

**The circuit.** With two control registers, prepare

$$
\frac{1}{r} \sum_{a, b = 0}^{r-1} \ket{a}\ket{b}\ket{g^a h^{-b}}.
$$

A measurement of the third register returns some value $g^c$ and leaves only the pairs with $a - mb \equiv c$, a line through the grid of $(a, b)$:

$$
\frac{1}{\sqrt r} \sum_{b=0}^{r-1} \ket{c + mb}\ket{b}.
$$

Apply $\mathrm{QFT}_r$ to each control register, with $\omega_r = e^{2\pi i/r}$. The amplitude of $\ket{y_1}\ket{y_2}$ is

$$
\frac{\omega_r^{c y_1}}{r^{3/2}} \sum_{b=0}^{r-1} \omega_r^{\,b(m y_1 + y_2)},
$$

and the sum is $r$ if $m y_1 + y_2 \equiv 0 \pmod r$ and 0 otherwise. The measured pair therefore satisfies $y_2 \equiv -m y_1 \pmod r$. When $\gcd(y_1, r) = 1$, which happens with probability $\varphi(r)/r$, the secret is $m \equiv -y_2\, y_1^{-1} \pmod r$; otherwise the run is repeated. The derivation assumes a QFT over $\mathbb{Z}_r$; a circuit that uses registers of $2^t$ states instead has smeared peaks, and the approximate analysis from factoring applies.

A small example: modulo 23, the element $g = 2$ has order 11, since $2^{11} = 2048 = 89 \cdot 23 + 1$. Take the secret $m = 7$, so $h = 2^7 \bmod 23 = 13$. The program builds the state, sums over the 11 lines, and applies both transforms.

```python title="dlog.py"
import cmath

p, g, r, m = 23, 2, 11, 7                # 2 has order 11 mod 23; m is the secret exponent
h = pow(g, m, p)                         # the public value h = g^m
f = lambda a, b: pow(g, a, p) * pow(h, -b, p) % p        # f(a, b) = g^a h^(-b)
assert all(f((a + m) % r, (b + 1) % r) == f(a, b) for a in range(r) for b in range(r))
lines = {}                               # third-register value -> the (a, b) giving it
for a in range(r):
    for b in range(r):
        lines.setdefault(f(a, b), []).append((a, b))
omega = [cmath.exp(2j * cmath.pi * k / r) for k in range(r)]
prob = {}
for pairs in lines.values():             # QFT_r on both control registers, one line at a time
    for y1 in range(r):
        for y2 in range(r):
            amp = sum(omega[(a * y1 + b * y2) % r] for a, b in pairs) / r / r   # 1/r from the state, 1/r from the QFTs
            prob[y1, y2] = prob.get((y1, y2), 0) + abs(amp) ** 2
seen = [y for y, q in prob.items() if q > 1e-9]
print(f"h = {h}; {len(lines)} lines of {len(lines[1])} points; outcomes:", seen)
print("each with probability", sorted({round(prob[y], 4) for y in seen}))
print(f"every outcome has y2 = -{m}*y1 mod {r}:", all((y2 + m * y1) % r == 0 for y1, y2 in seen))
y1, y2 = seen[3]
found = -y2 * pow(y1, -1, r) % r
print(f"from (y1, y2) = ({y1}, {y2}): m = -y2 / y1 mod {r} = {found}; check {g}^{found} mod {p} = {pow(g, found, p)}")
```

```text id="dlog-out"
h = 13; 11 lines of 11 points; outcomes: [(0, 0), (1, 4), (2, 8), (3, 1), (4, 5), (5, 9), (6, 2), (7, 6), (8, 10), (9, 3), (10, 7)]
each with probability [0.0909]
every outcome has y2 = -7*y1 mod 11: True
from (y1, y2) = (3, 1): m = -y2 / y1 mod 11 = 7; check 2^7 mod 23 = 13
```

All 11 outcomes lie on the line $y_2 \equiv 4 y_1 \pmod{11}$, because $-7 \equiv 4$. From the outcome $(3, 1)$, the inverse of 3 modulo 11 is 4, so $m \equiv -1 \cdot 4 \equiv 7$.

**Elliptic curves.** On a curve with base point $P$ and public point $H = [m]P$, the function becomes $f(a, b) = [a]P - [b]H$, written additively. A reversible point addition needs a modular inversion, so each group operation costs more arithmetic than one modular multiplication. The group order of the curves in use is about $2^{256}$, against 2048 bits for an RSA modulus in common use, so the registers are far smaller. The quantum attack on a curve needs fewer Toffolis and a shorter run than the attack on RSA-2048. A curve's resistance to classical attacks gives it no extra protection against Shor's algorithm.

The three problems of this chapter, factoring and the two kinds of discrete logarithm, share one feature: each hides a period inside an abelian group, and Shor's method finds such a hidden period in polynomial time. The post-quantum schemes later in this series are built on problems that lack this structure.

<Quiz id="q7" />

## What it takes to run it {#resources}

Every count so far assumes perfect qubits and quantum gates. Physical qubits fail at rates around $10^{-3}$ per operation, so the algorithm has to run on [logical qubits](/quantum-error-correction#overhead), each built by an error-correcting code from hundreds to thousands of physical qubits. The Toffoli and T operations that make up the arithmetic are the expensive operations: they are supplied by magic-state protocols, which cost extra qubits and time. **Resource estimation** is the work of mapping an algorithm onto physical qubits and running time under stated assumptions about the hardware. The published estimates, by year of first appearance:

| Year | Target | Estimate | Assumptions |
|---|---|---|---|
| 2012 | RSA-2000 | roughly $10^9$ physical qubits; one day | surface code; physical error $10^{-3}$; 200 ns cycle (Fowler et al.) |
| 2017 | ECDLP P-256 | 2330 logical qubits, $1.26 \times 10^{11}$ Toffolis | logical count only (Roetteler et al.) |
| 2019 | RSA-2048 | 20 million noisy qubits, about 8 hours, about $2.7 \times 10^9$ Toffolis | surface code, $10^{-3}$, 1 µs cycle, planar nearest-neighbour (Gidney and Ekerå) |
| 2021 | RSA-2048 | 13436 processing qubits and a memory of 28 million modes, 177 days | multimode quantum memory (Gouzien and Sangouard) |
| 2023 | ECDLP P-256 | about $5 \times 10^7$ Toffolis; about $7 \times 10^6$ physical qubits, one key per 10 minutes | active-volume architecture with non-local links, 10 µs cycle; 38 hours with strictly local 2D links (Litinski) |
| 2025 | RSA-2048 | under $10^6$ noisy qubits; less than a week | magic-state cultivation, yoked surface codes, approximate residue arithmetic; $10^{-3}$; 1 µs cycle (Gidney) |
| 2026 | RSA-2048 | fewer than $10^5$ physical qubits; roughly one month | $10^{-3}$; quantum LDPC codes; 1 µs cycle; 10 µs reaction time (Webster et al.) |
| 2026 | 256-bit ECDLP | under 1200 logical qubits and $9 \times 10^7$ Toffolis, or under 1450 and $7 \times 10^7$; under $5 \times 10^5$ physical qubits, minutes | superconducting, $10^{-3}$, planar (Babbush et al.) |

The table is a snapshot as of December 2026. Three lessons stand out.

![A scatter plot of physical qubits, on a logarithmic scale, against the year of the estimate. Filled points fall from about a billion qubits in 2012 through 20 million in 2019 and a million in 2025 to a hundred thousand in 2026. An open point for 2021 sits at 13436 qubits, the design with a quantum memory. A dashed line joins the first and last filled points.](figures/estimates.svg)

*Figure 4. Estimated physical qubits to factor RSA-2048 (2012: a 2000-bit modulus). The open point adds a large quantum memory; the dashed line only guides the eye.*

**The requirements keep falling.** Between 2012 and 2026 the RSA-2048 estimate dropped from $10^9$ to $10^5$ physical qubits, a factor of about ten thousand, and the physical error rate assumed stayed at $10^{-3}$ throughout. Better arithmetic, codes and architectures did all of it. Hardware improves at the same time, so the gap closes from both sides, which is why migration to post-quantum cryptography is under way before any such machine exists.

**Elliptic curves fall first.** The 2026 elliptic-curve estimate needs 1200 to 1450 logical qubits, against about 1400 for RSA-2048, but more than ten times fewer Toffolis, so the run is much shorter. Elliptic-curve signatures, and key exchanges that are not paired with a post-quantum scheme, are the first targets.

**Every estimate is conditional.** At a physical error rate ten times lower far fewer qubits are needed, and at a rate five times higher far more. Two estimates can only be compared when their error rate, code, connectivity and cycle time match. The 2017 count, and the Toffoli count of 2023, are logical and leave the physical overhead out. No machine able to run any of these estimates exists yet.

> [!DEEPER] Going deeper
> **Reading an estimate.** Papers separate logical costs (logical qubits, Toffoli or T count, depth) from physical costs (physical qubits and wall-clock time). They also spell out their assumptions: the noise model (often uniform depolarising noise of strength $p$ on every operation), which code is used and at what distance (for example a surface code with $d = 27$), the decoding algorithm, how long one cycle takes, and how magic states are made. Words to expect: Toffoli count, reaction time (the time to decode a measurement and act on it), code distance, space-time volume, and magic-state factory.

<Quiz id="q8" />

## A last exercise: factoring 35 {#exercise}

Take $N = 35$ and $x = 2$. How many control qubits does the circuit use, and what is $Q$? Suppose a run returns $y = 3413$. Find the candidate order from the continued fraction of $y/Q$, repair it if needed, and finish the factorisation. Which value of $s$ produced this outcome?

> [!SOLUTION] Show solution
> 1. $35 < 64 = 2^6$, so $n = 6$, $t = 12$ and $Q = 4096 \ge 35^2 = 1225$.
> 2. Euclid on $(3413, 4096)$ gives $3413/4096 = [0; 1, 4, 1, 340, 2]$, with convergents $0/1$, $1/1$, $4/5$, $5/6$, $1704/2045$, $3413/4096$. The last denominator below 35 is 6, so $r' = 6$.
> 3. $2^6 = 64 \equiv 29 \pmod{35}$, which is not 1, so 6 is a proper divisor of the order. Doubling: $2^{12} = 29^2 = 841 = 24 \cdot 35 + 1 \equiv 1$, so $r = 12$.
> 4. $r$ is even and $2^{r/2} = 2^6 \equiv 29$, which is not $-1 \equiv 34$. Then $\gcd(28, 35) = 7$ and $\gcd(30, 35) = 5$, and $35 = 5 \cdot 7$.
> 5. $3413$ is the nearest integer to $10 \cdot 4096/12 = 3413.33$, so $s = 10$. Since $\gcd(10, 12) = 2$, the fraction reduced to $5/6$ and the run gave half the order.

Shor's algorithm works because factoring and discrete logarithms hide a period that the Fourier transform can find. The next chapter, [what quantum computers cannot do](/what-quantum-computers-cannot-do), looks at problems with no such structure and at the limits that remain.

## Sources {#sources}

- Shor, "Polynomial-Time Algorithms for Prime Factorization and Discrete Logarithms on a Quantum Computer", *SIAM Journal on Computing* 26(5), 1997 (conference version at FOCS 1994).
- Griffiths and Niu, "Semiclassical Fourier Transform for Quantum Computation", *Physical Review Letters* 76, 1996.
- Hardy and Wright, *An Introduction to the Theory of Numbers*, Oxford University Press, sixth edition 2008, chapter 10 (continued fractions).
- Nielsen and Chuang, *Quantum Computation and Quantum Information*, Cambridge University Press, 2000 (chapter 5).
- Buhler, Lenstra and Pomerance, "Factoring Integers with the Number Field Sieve", in *The Development of the Number Field Sieve*, Lecture Notes in Mathematics 1554, Springer, 1993.
- Fowler, Mariantoni, Martinis and Cleland, "Surface Codes: Towards Practical Large-Scale Quantum Computation", *Physical Review A* 86, 2012.
- Roetteler, Naehrig, Svore and Lauter, "Quantum Resource Estimates for Computing Elliptic Curve Discrete Logarithms", ASIACRYPT 2017.
- Gidney and Ekerå, "How to Factor 2048 Bit RSA Integers in 8 Hours Using 20 Million Noisy Qubits", *Quantum* 5, 2021 (preprint 2019).
- Gouzien and Sangouard, "Factoring 2048-bit RSA Integers in 177 Days with 13436 Qubits and a Multimode Memory", *Physical Review Letters* 127, 2021.
- Litinski, preprint arXiv:2306.08585, 2023, on computing a 256-bit elliptic-curve private key with 50 million Toffolis.
- Regev, "An Efficient Quantum Factoring Algorithm", *Journal of the ACM*, 2025 (preprint 2023).
- Ragavan and Vaikuntanathan, "Space-Efficient and Noise-Robust Quantum Factoring", CRYPTO 2024.
- Ekerå and Gärtner, a high-level comparison of state-of-the-art quantum algorithms for breaking asymmetric cryptography, *IACR Communications in Cryptology*, 2025.
- Gidney, "How to Factor 2048 Bit RSA Integers with Less than a Million Noisy Qubits", preprint, 2025.
- Webster et al., "The Pinnacle Architecture", preprint, 2026.
- Babbush et al., "Securing Elliptic Curve Cryptocurrencies against Quantum Vulnerabilities", *PRX Quantum*, 2026.
