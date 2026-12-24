---
title: "The Quantum Fourier Transform"
slug: "the-quantum-fourier-transform"
date: "2026-12-24"
updated: "2026-12-24"
description: "From the discrete Fourier transform and the FFT to its quantum version: the QFT as a unitary matrix, the product formula behind its short circuit, the approximate QFT, what it does to a periodic state, and the same transform as the NTT inside ML-KEM."
tags: [quantum-computing, fourier-transform, dft, fft, qft, quantum-circuits, periodicity, ntt, ml-kem]
series: "quantum-computing"
series_order: 24
teaches: [qc-discrete-fourier-transform, qc-root-orthogonality, qc-fast-fourier-transform, qc-quantum-fourier-transform, qc-qft-product-formula, qc-qft-circuit, qc-approximate-qft, qc-qft-of-periodic-state, qc-fourier-sampling, qc-number-theoretic-transform]
mentions: [qc-roots-of-unity, qc-hadamard-transform, qc-controlled-phase, qc-swap, qc-born-rule, qc-shor-algorithm, qc-ml-kem]
prerequisites: [complex-numbers-and-phase, tensor-products-and-many-qubits, the-bloch-sphere, the-quantum-circuit-model, deutsch-jozsa-and-simon, grovers-search]
merged_from: []
---

[Grover's search](/grovers-search) speeds up an unstructured hunt by a square root. The large quantum speedups come from somewhere else: from problems with hidden periodic structure, such as factoring, where a quantum computer can find a period that no known classical method finds quickly. The tool that turns a period into something a measurement can read is the quantum Fourier transform, or QFT.

This chapter builds it in three stages. It starts with the ordinary discrete Fourier transform, which every signal-processing course teaches, and the fast algorithm for it. It then defines the quantum version, rewrites it as a product of single-qubit states, and turns that product into a short circuit. Finally it shows what the QFT does to a periodic state, and it meets the same transform again, over the integers modulo 3329, inside the post-quantum standard ML-KEM.

**Prerequisites:** the exponential $e^{i\theta}$ and the unit circle from [complex numbers and phase](/complex-numbers-and-phase), the ordering of qubits from [tensor products](/tensor-products-and-many-qubits), equator states from [the Bloch sphere](/the-bloch-sphere), and controlled operations and swaps from [the quantum circuit model](/the-quantum-circuit-model).

## Frequencies in a list of numbers {#dft}

A microphone samples air pressure many thousand times a second and stores a list of numbers. Whether those numbers hold a pure tone, a chord or noise is hard to see from the list itself. The discrete Fourier transform (DFT) rewrites the list as a sum of regular oscillations and reports how much of each frequency it contains. Take $N$ samples $x_0, x_1, \dots, x_{N-1}$, which may be complex numbers.

The reference oscillations are built from one complex number,

$$
\omega_N = e^{2\pi i/N}.
$$

It sits on the unit circle at angle $2\pi/N$, and each power $\omega_N^j$ turns a further $2\pi/N$. After $N$ steps the arrow is back where it started, so $\omega_N^N = 1$, which is why the $N$ powers are called the $N$-th roots of unity. The sequence $\omega_N^{jk}$ for $j = 0, 1, \dots, N-1$ is the oscillation of **frequency** $k$: as $j$ runs through the samples, the arrow makes $k$ full turns.

![A unit circle with eight dots equally spaced around it, labelled omega to the power 0 at the right (equal to 1), omega squared at the top (equal to i), omega to the fourth at the left (equal to minus 1) and omega to the sixth at the bottom (equal to minus i). The odd powers sit halfway between them. An arc between omega to the 0 and omega to the 1 is marked 45 degrees.](figures/roots-of-unity.svg)

*Figure 1. The eighth roots of unity. Each power of $\omega_8$ turns one eighth of a circle further.*

> [!DEFINITION] Discrete Fourier transform
> The DFT of $x_0, \dots, x_{N-1}$ is the list $X_0, \dots, X_{N-1}$ with
> $$X_k = \sum_{j=0}^{N-1} x_j\, \omega_N^{jk}.$$

Each $X_k$ compares the signal with the oscillation of frequency $k$. When the signal rises and falls in step with it, the terms point the same way and $X_k$ is large; when it does not, the terms point in many directions and cancel.

**A sign to check.** Engineering books usually write the forward transform with $\omega_N^{-jk}$, and NumPy's `np.fft.fft` follows them. Quantum computing texts, and this chapter, put the plus sign in the forward transform because it makes the circuit later in the chapter tidier. The two versions differ only by relabelling $k$ as $N - k$, so nothing physical changes, but a formula copied from one convention into the other comes out mirrored. Check the sign in the first transform equation of any paper you read.

**A first example.** Take $N = 4$, so $\omega_4 = e^{2\pi i/4} = i$, and the signal $x = (1, 0, 1, 0)$, which repeats every 2 samples. Only $x_0$ and $x_2$ are nonzero, so

$$
X_k = 1 + i^{2k} = 1 + (-1)^k,
$$

which gives $X = (2, 0, 2, 0)$. Frequency 0 is nonzero because the signal has a nonzero average, and frequency 2 is nonzero because the signal goes up and down twice in four samples. The odd frequencies cancel exactly.

Now take $N = 8$ and a signal that is 1 at $j = 0$ and $j = 4$ and 0 elsewhere, so it repeats every 4 samples. Here $X_k = 1 + \omega_8^{4k} = 1 + (-1)^k$ again, so $|X_k| = 2$ at $k = 0, 2, 4, 6$ and 0 at the odd $k$.

![Two bar charts, one above the other. The top chart, labelled input x_j, has eight positions j = 0 to 7 and bars of height 1 at j = 0 and j = 4 only. The bottom chart, labelled magnitude of X_k, has eight positions k = 0 to 7 and bars of height 2 at k = 0, 2, 4 and 6, with nothing at the odd positions.](figures/dft-spectrum.svg)

*Figure 2. A signal with period 4 in 8 samples, and its transform: peaks every $8/4 = 2$ positions.*

Both examples show the same pattern. A signal with period $r$, where $r$ divides $N$, has a transform that is zero except at multiples of $N/r$: the period goes in, and a spacing of $N/r$ comes out. The reason is a short calculation. Shifting the sum by $r$ samples leaves the signal unchanged and multiplies the transform by $\omega_N^{-rk}$, so $X_k = \omega_N^{-rk} X_k$. Either $X_k = 0$ or $\omega_N^{rk} = 1$, and the second happens only when $N$ divides $rk$, that is, when $k$ is a multiple of $N/r$.

<Quiz id="q1" />

## Orthogonality and the inverse {#inverse}

The transform would be of little use if information were lost on the way. It is not, and the reason is one identity about roots of unity.

> [!THEOREM] Orthogonality of the roots of unity
> For any integer $m$,
> $$\sum_{k=0}^{N-1} \omega_N^{mk} = \begin{cases} N & \text{if } N \text{ divides } m,\\ 0 & \text{otherwise.}\end{cases}$$

> [!PROOF]
> If $N$ divides $m$, then $\omega_N^m = 1$ and every term is 1, so the sum is $N$. When $N$ does not divide $m$, the root $\omega_N^m$ differs from 1, and the formula for a geometric series with common ratio $\omega_N^m$ applies:
> $$\sum_{k=0}^{N-1} \omega_N^{mk} = \frac{1 - (\omega_N^{N})^{m}}{1 - \omega_N^{m}} = \frac{1 - 1}{1 - \omega_N^m} = 0.$$

In pictures, the arrows $\omega_N^{mk}$ are spread evenly around the circle and their sum is zero, like the forces of evenly spaced springs pulling on a ring.

> [!THEOREM] Inverse DFT
> $$x_l = \frac{1}{N}\sum_{k=0}^{N-1} X_k\, \omega_N^{-kl}.$$

> [!PROOF]
> Substitute the definition of $X_k$ and swap the two sums:
> $$\frac1N\sum_{k} X_k\, \omega_N^{-kl} = \frac1N\sum_{j} x_j \sum_{k} \omega_N^{(j-l)k}.$$
> The inner sum is $N$ when $N$ divides $j - l$ and 0 otherwise. Both $j$ and $l$ lie between 0 and $N-1$, so $|j - l| < N$ and $N$ divides $j - l$ only when $j = l$. The whole expression is $\frac1N \cdot N x_l = x_l$.

The inverse is the same formula with $\omega_N$ replaced by $\omega_N^{-1}$, which on the unit circle is the complex conjugate $\omega_N^*$, and with an extra factor $1/N$. Forgetting either the conjugate or the $1/N$ is the most common slip when coding an inverse DFT by hand. Because the inverse exists, the DFT loses no information: the list of frequencies describes the signal exactly as well as the list of samples.

## The fast Fourier transform {#fft}

Computed straight from the definition, each $X_k$ needs $N$ multiplications, and there are $N$ outputs, so the direct DFT costs $O(N^2)$ operations. The **fast Fourier transform** (FFT) gets the same numbers with far fewer. Split the samples into those with even index and those with odd index. Each half is a signal of length $N/2$ with its own DFT, $E_k$ and $O_k$, using the root $\omega_{N/2} = \omega_N^2$. Collecting the terms of the definition gives, for $k < N/2$,

$$
\begin{aligned}
X_k &= E_k + \omega_N^{k}\, O_k,\\
X_{k + N/2} &= E_k - \omega_N^{k}\, O_k .
\end{aligned}
$$

One transform of size $N$ has become two of size $N/2$ plus $N$ extra operations. Repeating the split until the pieces have length 1 takes $\log_2 N$ levels of $N$ operations each, so the FFT costs $O(N \log N)$. James Cooley and John Tukey published the method in 1965, and Gauss had used the same idea in unpublished notes around 1805.

The saving is large. For $N = 2^{20}$, about a million samples, the ratio $N^2 / (N \log_2 N) = N/\log_2 N$ is about $5 \times 10^4$. The FFT is why phones, audio codecs and image compression can afford Fourier analysis at all. The quantum circuit later in this chapter needs only $O((\log N)^2)$ operations, which looks better still, but that comparison flatters it for reasons the chapter will make precise.

The program below computes the DFT from the definition, its inverse with the conjugate root and the $1/N$, and the FFT by the even and odd split. It checks all three against one another and against NumPy, whose `np.fft.ifft` uses the plus sign of this chapter and divides by $N$. Like every simulator in this series, it is a small model for learning; real software uses tested libraries.

```python title="dft.py"
import numpy as np

def dft(x):                                    # X_k = sum_j x_j w^(jk), w = e^(+2 pi i/N)
    N = len(x)
    w = np.exp(2j * np.pi / N)
    return np.array([sum(x[j] * w ** (j * k) for j in range(N)) for k in range(N)])

def idft(X):                                   # conjugate root and the factor 1/N
    N = len(X)
    w = np.exp(-2j * np.pi / N)
    return np.array([sum(X[k] * w ** (k * l) for k in range(N)) for l in range(N)]) / N

def fft(x):                                    # even and odd halves, then combine
    N = len(x)
    if N == 1:
        return np.array(x, dtype=complex)
    E, O = fft(x[0::2]), fft(x[1::2])
    t = np.exp(2j * np.pi * np.arange(N // 2) / N) * O
    return np.concatenate([E + t, E - t])

for x in ([1, 0, 1, 0], [1, 0, 0, 0, 1, 0, 0, 0]):
    X = dft(x)
    assert np.allclose(idft(X), x) and np.allclose(fft(x), X)
    assert np.allclose(X, len(x) * np.fft.ifft(x))     # NumPy's ifft uses the + sign
    assert np.allclose(X.imag, 0)
    print("x =", x, "  X =", (np.round(X.real, 6) + 0).tolist())
x = np.random.default_rng(2026).normal(size=64)        # seeded test signal
print("N = 64 random: inverse and FFT agree:", np.allclose(idft(dft(x)), x) and np.allclose(fft(x), dft(x)))
```

```text id="dft-out"
x = [1, 0, 1, 0]   X = [2.0, 0.0, 2.0, 0.0]
x = [1, 0, 0, 0, 1, 0, 0, 0]   X = [2.0, 0.0, 2.0, 0.0, 2.0, 0.0, 2.0, 0.0]
N = 64 random: inverse and FFT agree: True
```

<Quiz id="q2" />

## The quantum Fourier transform {#qft}

A register of $n$ qubits has $N = 2^n$ basis states $\ket{0}, \ket{1}, \dots, \ket{N-1}$, and a general state is a list of $N$ amplitudes. That list is exactly the kind of object the DFT acts on, which suggests a quantum operation that applies the DFT to the amplitudes.

> [!DEFINITION] Quantum Fourier transform
> On the basis states of $n$ qubits, with $N = 2^n$,
> $$\mathrm{QFT}_N \ket{j} = \frac{1}{\sqrt N} \sum_{k=0}^{N-1} \omega_N^{jk} \ket{k}.$$
> On a general state it acts by linearity:
> $$\sum_{j} x_j \ket{j} \;\longmapsto\; \sum_{k} \frac{X_k}{\sqrt N} \ket{k}.$$

In words, the QFT replaces the list of amplitudes by its classical DFT, scaled down by $\sqrt N$. As a matrix, the QFT has entry $\omega_N^{jk}/\sqrt N$ in row $k$ and column $j$, which is why papers also call it the Fourier matrix $F_N$.

**Why $1/\sqrt N$.** The classical transform and its inverse together carry a factor $1/N$. Splitting it evenly, $1/\sqrt N$ each way, makes both directions unitary, which a quantum operation must be. To check, take the inner product of columns $j$ and $j'$:

$$
\frac1N \sum_{k=0}^{N-1} \omega_N^{-jk}\,\omega_N^{j'k} = \frac1N \sum_{k=0}^{N-1} \omega_N^{(j'-j)k} = \delta_{jj'},
$$

by root orthogonality, because $|j' - j| < N$. The columns are orthonormal, so the matrix is unitary, and its inverse $\mathrm{QFT}^\dagger$ has entries $\omega_N^{-jk}/\sqrt N$.

**Small cases.** For two qubits, $\omega_4 = i$ and

$$
\mathrm{QFT}_4 = \frac12 \begin{pmatrix} 1 & 1 & 1 & 1\\ 1 & i & -1 & -i\\ 1 & -1 & 1 & -1\\ 1 & -i & -1 & i \end{pmatrix}.
$$

The first row and the first column are all $1/\sqrt N$, for every $N$, because $\omega_N^0 = 1$. So $\mathrm{QFT}_N\ket{0}$ is the uniform superposition: for two qubits, $\frac12(\ket0 + \ket1 + \ket2 + \ket3)$. For one qubit, $\omega_2 = -1$ and $\mathrm{QFT}_2$ is the Hadamard $H$, so the QFT is a generalisation of the operation you already know best.

For a state with structure, take $\frac{1}{\sqrt2}(\ket0 + \ket2)$, two basis states 2 apart. Adding columns 0 and 2 of the matrix gives

$$
\begin{aligned}
&\tfrac{1}{\sqrt2}\cdot\tfrac12\big[(1+1)\ket0 + (1-1)\ket1\\
&\qquad + (1+1)\ket2 + (1-1)\ket3\big]\\
&= \tfrac{1}{\sqrt2}(\ket0 + \ket2).
\end{aligned}
$$

The input has period 2 and the output sits on multiples of $N/2 = 2$, the classical pattern again. The program below builds $\mathrm{QFT}_N$ from its definition, checks that it is unitary and sends $\ket0$ to the uniform state for up to seven qubits, confirms that $\mathrm{QFT}_2 = H$, and prints $2\,\mathrm{QFT}_4$ and the example.

<details><summary>Full program: the QFT matrix, its unitarity and the small cases</summary>

```python title="qft_matrix.py"
import numpy as np

def qft(N):                                     # entries w^(jk) / sqrt(N), w = e^(2 pi i/N)
    j, k = np.meshgrid(np.arange(N), np.arange(N))
    return np.exp(2j * np.pi * j * k / N) / np.sqrt(N)

for n in range(1, 8):                           # N = 2, 4, ..., 128
    F = qft(2 ** n)
    assert np.allclose(F.conj().T @ F, np.eye(2 ** n))         # unitary
    assert np.allclose(F[:, 0], 1 / np.sqrt(2 ** n))           # QFT|0> is uniform
print("QFT_N is unitary and maps |0> to the uniform state for N = 2 ... 128")

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
print("QFT_2 equals H:", np.allclose(qft(2), H))

F4 = qft(4)
name = {1: " 1", 1j: " i", -1: "-1", -1j: "-i"}
for row in np.round(2 * F4, 6) + 0:             # print 2 * QFT_4
    print("  ".join(name[complex(z)] for z in row))

psi = np.array([1, 0, 1, 0]) / np.sqrt(2)       # (|0> + |2>)/sqrt 2
print("QFT_4 (|0>+|2>)/sqrt2 =", (np.round(F4 @ psi * np.sqrt(2), 6) + 0).real.tolist(), "/ sqrt2")
```

```text id="qft-matrix-out"
QFT_N is unitary and maps |0> to the uniform state for N = 2 ... 128
QFT_2 equals H: True
 1   1   1   1
 1   i  -1  -i
 1  -1   1  -1
 1  -i  -1   i
QFT_4 (|0>+|2>)/sqrt2 = [1.0, 0.0, 1.0, 0.0] / sqrt2
```

</details>

### What the QFT does not give you {#not-fft}

The circuit later in this chapter uses $O(n^2)$ quantum gates, while the classical FFT of $2^n$ numbers costs $O(n\, 2^n)$ operations. It is tempting to read this as an exponentially fast FFT. That reading is wrong, for two reasons.

1. **Loading the data.** To transform a list of $2^n$ arbitrary numbers, they must first become the amplitudes of a quantum state. Preparing a general state of $n$ qubits takes $O(2^n)$ quantum gates, which already costs as much as the classical FFT.
2. **Reading the answer.** The output sits in amplitudes. A measurement returns one random $k$, with probability $|X_k|^2/N$ by the Born rule, and the state is gone. Repeating the whole procedure gives samples, and the list $X_0, \dots, X_{N-1}$ itself stays out of reach.

The QFT is useful only when the input state can be made cheaply by a quantum computation and when its output piles up on a small number of outcomes $k$, so that a few measurement results carry real information. Periodic states, the subject of a later section, are exactly that case.

<Quiz id="q3" />

## The product formula {#product}

The matrix $\mathrm{QFT}_N$ has $N^2 = 4^n$ entries, none of them zero. A circuit of $O(n^2)$ quantum gates can implement it only because the matrix has a hidden structure, and the product formula exposes it.

Write the label $j$ in binary as $j_1 j_2 \cdots j_n$, with $j_1$ the most significant bit on the top wire, so $j = \sum_l j_l\, 2^{n-l}$. Write $k = \sum_l k_l\, 2^{n-l}$ in the same way. Binary fractions use the same digits after a point:

$$
0.j_l j_{l+1} \cdots j_m = \frac{j_l}{2} + \frac{j_{l+1}}{4} + \cdots + \frac{j_m}{2^{m-l+1}}.
$$

For example $0.101 = \frac12 + \frac18 = \frac58$, and in general $j/2^n = 0.j_1 j_2 \cdots j_n$.

**Derivation.** In the exponent of the definition,

$$
\frac{jk}{2^n} = \sum_{l=1}^{n} \frac{j\, k_l}{2^{l}} .
$$

Because $e^{a+b} = e^a e^b$, the phase factor breaks into one piece per bit of $k$, and letting $k$ run from 0 to $N-1$ means letting each bit $k_l$ take the values 0 and 1 independently. The sum therefore splits into a product of $n$ two-term sums, one per qubit:

$$
\mathrm{QFT}\ket{j} = \frac{1}{\sqrt{2^n}} \bigotimes_{l=1}^{n} \Big(\ket0 + e^{2\pi i\, j/2^l}\ket1\Big).
$$

Only the fractional part of $j/2^l$ matters, because the integer part contributes a whole number of turns. Dividing $j$ by $2^l$ moves the binary point $l$ places to the left, so the fractional part is $0.j_{n-l+1}\cdots j_n$, the last $l$ bits of $j$.

> [!THEOREM] Product formula
> $$\begin{aligned}\mathrm{QFT}\ket{j_1 \cdots j_n} = \tfrac{1}{\sqrt{2^n}}\,&\big(\ket0 + e^{2\pi i\,0.j_n}\ket1\big)\\ \otimes\,&\big(\ket0 + e^{2\pi i\,0.j_{n-1}j_n}\ket1\big)\\ \otimes\,&\cdots\\ \otimes\,&\big(\ket0 + e^{2\pi i\,0.j_1 j_2\cdots j_n}\ket1\big)\end{aligned}$$

Three things follow. The output of the QFT on a basis state is a product state, so it is not entangled. Each factor is an equal superposition of $\ket0$ and $\ket1$, a point on the equator of [the Bloch sphere](/the-bloch-sphere), so the information sits in relative phases and no basis state is singled out. And the dependence is triangular: the phase on the top output qubit is set by $j_n$ alone, the phase on the next qubit by $j_{n-1}$ and $j_n$, and so on down to the bottom qubit, whose phase uses every bit of $j$. The QFT turns $\ket{j}$ into $n$ unentangled qubits whose phases spell out the binary digits of $j$, and building it means giving each qubit the right phase, controlled by the input bits.

**A check on $\ket5$.** With $n = 3$ and $j = 5 = 101$, the bits are $j_1 = 1$, $j_2 = 0$ and $j_3 = 1$. The three fractions are $0.j_3 = 0.1 = \frac12$, $0.j_2 j_3 = 0.01 = \frac14$ and $0.j_1 j_2 j_3 = 0.101 = \frac58$. Using $e^{i\pi} = -1$ and $e^{2\pi i/4} = i$,

$$
\begin{aligned}
\mathrm{QFT}\ket5 = \tfrac{1}{\sqrt8}\big(\ket0 - \ket1\big)&\\
\otimes\big(\ket0 + i\ket1\big)&\\
\otimes\big(\ket0 + e^{2\pi i\cdot 5/8}\ket1\big)&.
\end{aligned}
$$

The coefficient of $\ket{011} = \ket3$ takes $\ket0$ from the first factor, $\ket1$ from the second and $\ket1$ from the third, so it is $\frac{1}{\sqrt8}\cdot 1 \cdot i \cdot e^{2\pi i\cdot 5/8} = \frac{1}{\sqrt8}e^{2\pi i\cdot 7/8}$. The definition gives $\frac{1}{\sqrt8}e^{2\pi i \cdot 15/8}$, and since $15/8 = 1 + 7/8$, the two agree.

The program checks the product formula against every column of the matrix for up to six qubits, then prints the three fractions for $\ket5$ and the phase of the coefficient of $\ket3$.

```python title="product.py"
import numpy as np
from functools import reduce

def qft(N):
    j, k = np.meshgrid(np.arange(N), np.arange(N))
    return np.exp(2j * np.pi * j * k / N) / np.sqrt(N)

def product_state(j, n):                        # factor l is |0> + e^(2 pi i j / 2^l)|1>
    factors = [np.array([1, np.exp(2j * np.pi * j / 2 ** l)]) / np.sqrt(2)
               for l in range(1, n + 1)]
    return reduce(np.kron, factors)             # top wire first (most significant)

for n in range(1, 7):
    F = qft(2 ** n)
    assert all(np.allclose(product_state(j, n), F[:, j]) for j in range(2 ** n))
print("product formula = column j of QFT_N for every j, n = 1 ... 6")

j, n = 5, 3                                     # |101>
for l in range(1, n + 1):
    frac = (j / 2 ** l) % 1                     # only the fractional part matters
    print(f"factor {l}: phase of |1> = 2 pi x {frac}")
amp = product_state(j, n)[3]                    # coefficient of |011> = |3>
print("coefficient of |3>: phase / (2 pi/8) =", round(np.angle(amp) / (2 * np.pi / 8) % 8, 6),
      " definition: 5*3 mod 8 =", 5 * 3 % 8)
```

```text id="product-out"
product formula = column j of QFT_N for every j, n = 1 ... 6
factor 1: phase of |1> = 2 pi x 0.5
factor 2: phase of |1> = 2 pi x 0.25
factor 3: phase of |1> = 2 pi x 0.625
coefficient of |3>: phase / (2 pi/8) = 7.0  definition: 5*3 mod 8 = 7
```

Watch the order: the top output qubit carries the shortest fraction, built from the last input bit. This reversal is the source of the swaps in the next section.

<Quiz id="q4" />

## Building the circuit {#circuit}

Two kinds of quantum gate are enough. The first is the Hadamard. The second is a family of phase rotations

$$
R_k = \begin{pmatrix} 1 & 0\\ 0 & e^{2\pi i/2^k} \end{pmatrix},
$$

which turn the $\ket1$ part by $1/2^k$ of a full turn. The first three are familiar: $R_1 = Z$, $R_2 = S$ and $R_3 = T$.

**H writes the first digit.** On a basis state, $H\ket{j_l} = \frac{1}{\sqrt2}(\ket0 + (-1)^{j_l}\ket1)$. Since $(-1)^{j_l} = e^{i\pi j_l} = e^{2\pi i\, 0.j_l}$, the Hadamard produces a factor of the product formula with a one-digit fraction $0.j_l$.

**A controlled rotation appends a digit.** A controlled-$R_k$ whose control is the bit $j_m$ multiplies the $\ket1$ part of its target by $e^{2\pi i\, j_m/2^k}$, and does nothing when $j_m = 0$. In binary, adding $j_m/2^k$ writes the digit $j_m$ in position $k$ after the point. So a Hadamard followed by controlled-$R_2$, controlled-$R_3$, and so on, builds a binary fraction one digit at a time.

**Three qubits.** Start with $\ket{j_1 j_2 j_3}$ and follow the top wire first.

1. $H$ on qubit 1 gives the fraction $0.j_1$.
2. Controlled-$R_2$, with qubit 2 as control, adds $j_2/4$, giving $0.j_1 j_2$.
3. Controlled-$R_3$, with qubit 3 as control, adds $j_3/8$, giving $0.j_1 j_2 j_3$. Qubit 1 now holds the last factor of the product formula. Qubits 2 and 3 are unchanged, because a control in a basis state is left as it was.
4. $H$ on qubit 2, then controlled-$R_2$ from qubit 3, gives $0.j_2 j_3$.
5. $H$ on qubit 3 gives $0.j_3$.
6. A swap of qubits 1 and 3 puts the factors in the order of the formula.

![A circuit with three horizontal wires labelled j1, j2 and j3 at the left. On the top wire: a box H, a box R2 joined by a vertical line to a control dot on the middle wire, and a box R3 joined to a control dot on the bottom wire. On the middle wire: a box H, then a box R2 joined to a control dot on the bottom wire. On the bottom wire: a box H. At the right, a swap joins the top and bottom wires with two crosses. The outputs are labelled 0.j3 on the top wire, 0.j2j3 on the middle wire and 0.j1j2j3 on the bottom wire.](figures/qft3-circuit.svg)

*Figure 3. The three-qubit QFT. Each output wire carries $\ket0 + e^{2\pi i f}\ket1$ for the binary fraction $f$ written at its end.*

The order matters. Applying $H$ to every qubit at the start would fail, because each controlled rotation needs its control qubit still in its basis state, and that holds only while the control has not yet had its own Hadamard. This is why the circuit works from the top wire down.

**The run on $\ket{101}$.** On qubit 1, $H$ turns $\ket1$ into $(\ket0 - \ket1)/\sqrt2$. The controlled-$R_2$ does nothing, since $j_2 = 0$. The controlled-$R_3$ fires, since $j_3 = 1$, and multiplies $\ket1$ by $e^{2\pi i/8}$, giving the phase $-e^{2\pi i/8} = e^{2\pi i(1/2 + 1/8)} = e^{2\pi i \cdot 5/8}$. On qubit 2, $H$ turns $\ket0$ into $(\ket0 + \ket1)/\sqrt2$, and the controlled-$R_2$ from qubit 3 multiplies $\ket1$ by $i$, giving $(\ket0 + i\ket1)/\sqrt2$, the fraction $\frac14$. On qubit 3, $H$ turns $\ket1$ into $(\ket0 - \ket1)/\sqrt2$, the fraction $\frac12$. After the swap the three qubits hold exactly the product state for $\ket5$ found in the previous section.

**About the swaps.** Before the swap, the top wire holds the longest fraction, the reverse of the product formula. Many authors leave the swaps out and read the output bits in reverse order. This chapter keeps them, so that the circuit equals the matrix $\mathrm{QFT}_8$. When the QFT is followed directly by a measurement, the swaps can be removed at no cost: measure, then read the classical bits in reverse.

**Any number of qubits.** The pattern continues. Qubit $l$ receives one Hadamard and then $n - l$ controlled rotations, $R_2$ up to $R_{n-l+1}$, one from each qubit below it. The rotations form a triangle.

![A four-qubit circuit. The top wire has H, then R2, R3 and R4, controlled by the second, third and fourth wires. The second wire has H, then R2 and R3, controlled by the third and fourth wires. The third wire has H, then R2 controlled by the fourth wire. The fourth wire has H. Two swaps at the right exchange wires 1 and 4 and wires 2 and 3. Brackets under the circuit mark the operations on each wire: 4, 3, 2 and 1.](figures/qft4-cascade.svg)

*Figure 4. The four-qubit QFT: 4 Hadamards, 6 controlled rotations in a triangle, and 2 swaps.*

The gate count is

$$
n + \frac{n(n-1)}{2} = \frac{n(n+1)}{2} = O(n^2),
$$

plus $\lfloor n/2 \rfloor$ swaps. Three qubits need 6 (3 Hadamards and 3 rotations), the count found above. For $n = 2048$ qubits the count is about two million, which is within reach of a future fault-tolerant machine. No classical computer could run an FFT on $2^{2048}$ numbers. As the section on [what the QFT does not give you](#not-fft) explained, though, that comparison flatters the QFT.

The program below simulates the circuit operation by operation: each qubit is one axis of a NumPy array, a Hadamard is applied along one axis, and a controlled rotation multiplies the entries where both bits are 1. It compares the result with the QFT matrix on every basis state, counts the quantum gates, and prints the phases of $\mathrm{QFT}\ket{101}$.

```python title="circuit.py"
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)

def qft_circuit(psi, n):                        # psi has one axis per qubit, top wire = axis 0
    hs = rs = 0
    for t in range(n):                          # target wire t, from the top
        psi = np.moveaxis(np.tensordot(H, psi, axes=(1, t)), 0, t)
        hs += 1
        for c in range(t + 1, n):               # controlled-R_k from each wire below, k = c - t + 1
            idx = [slice(None)] * n
            idx[t], idx[c] = 1, 1               # both bits 1: multiply by e^(2 pi i / 2^k)
            psi[tuple(idx)] *= np.exp(2j * np.pi / 2 ** (c - t + 1))
            rs += 1
    return np.transpose(psi, list(range(n))[::-1]), hs, rs    # the swaps reverse the wires

for n in range(1, 7):
    N = 2 ** n
    F = np.exp(2j * np.pi * np.outer(np.arange(N), np.arange(N)) / N) / np.sqrt(N)
    runs = [qft_circuit(np.eye(N)[j].reshape((2,) * n).astype(complex), n) for j in range(N)]
    same = all(np.allclose(out.reshape(N), F[:, j]) for j, (out, _, _) in enumerate(runs))
    _, hs, rs = runs[0]
    print(f"n = {n}: {hs} H + {rs:2d} controlled-R_k = {hs + rs:2d}, {n // 2} swaps, equals QFT: {same}")

out = qft_circuit(np.eye(8)[5].reshape(2, 2, 2).astype(complex), 3)[0]     # input |101>
print("QFT|101> phases in units of 2 pi/8:", [round(np.angle(a) / (np.pi / 4)) % 8 for a in out.reshape(8)])
```

```text id="circuit-out"
n = 1: 1 H +  0 controlled-R_k =  1, 0 swaps, equals QFT: True
n = 2: 2 H +  1 controlled-R_k =  3, 1 swaps, equals QFT: True
n = 3: 3 H +  3 controlled-R_k =  6, 1 swaps, equals QFT: True
n = 4: 4 H +  6 controlled-R_k = 10, 2 swaps, equals QFT: True
n = 5: 5 H + 10 controlled-R_k = 15, 2 swaps, equals QFT: True
n = 6: 6 H + 15 controlled-R_k = 21, 3 swaps, equals QFT: True
QFT|101> phases in units of 2 pi/8: [0, 5, 2, 7, 4, 1, 6, 3]
```

The last line is the definition read off directly: the phase of $\ket{k}$ in $\mathrm{QFT}\ket5$ is $5k \bmod 8$ eighths of a turn.

<Quiz id="q5" />

<Quiz id="q6" />

## The approximate QFT {#approximate}

The rotation $R_k$ turns by $2\pi/2^k$ radians, which shrinks fast. $R_{40}$ turns by about $6 \times 10^{-12}$ radians, far below the precision of any physical device, and applying it accurately would cost more than it is worth. Don Coppersmith observed in 1994 that such rotations can simply be left out.

The **approximate QFT** keeps only the controlled rotations $R_k$ with $k \le m$ for a cutoff $m$. Each output qubit then carries its binary fraction truncated after $m$ digits, and each entry of the matrix changes its phase by at most $2\pi n/2^m$ radians. Choosing

$$
m = \log_2 n + c
$$

makes the bound $2\pi/2^c$, independent of $n$. With $c = 10$ it is about 0.006 radians. Each qubit now receives at most $m - 1$ rotations, so the gate count falls from $O(n^2)$ to $O(n \log n)$.

> [!DEEPER] Going deeper
> **Where the bound comes from.** The phase of the entry in row $k$ and column $j$ is $2\pi \sum_l k_l f_l$, where $k_l$ is output bit $l$ and $f_l$ is the binary fraction on output wire $l$. Truncating $f_l$ after $m$ digits removes less than $2^{-m}$, and at most $n$ wires are affected, so the total phase error is below $2\pi n/2^m$. Only wires whose fraction has more than $m$ digits lose anything, so $2\pi(n-m)/2^m$ is a slightly better bound, and in practice the worst entry is well below either.
>
> **One qubit at a time.** Robert Griffiths and Chi-Sheng Niu showed in 1996 that when the QFT is followed by measurement, the controlled rotations can be replaced by measurements and classically chosen rotations: measure one qubit, and use the bit you got to decide which single-qubit phase to apply to the qubits still waiting. Published resource estimates for Shor's algorithm use this one-qubit-at-a-time form, in which the QFT costs almost nothing next to the modular arithmetic.

The program builds the phases of every entry of the ten-qubit QFT with and without the cutoff, reports the worst phase error next to the bound, and counts the quantum gates for $n = 2048$ with the cutoff $m = 11 + 10 = 21$.

<details><summary>Full program: phase errors of the approximate QFT</summary>

```python title="aqft.py"
import numpy as np

n = 10
N = 2 ** n
j = np.arange(N)
kbits = (np.arange(N)[:, None] >> np.arange(n - 1, -1, -1)) & 1     # k_1 ... k_n, top wire first

def phases(m):                                  # phase / 2 pi of every entry (k, j), keeping R_2 ... R_m
    total = np.zeros((N, N))
    for l in range(1, n + 1):                   # output wire l holds the fraction (j mod 2^l) / 2^l
        f = (j % 2 ** l) / 2 ** l
        f = np.floor(f * 2 ** m) / 2 ** m       # dropping R_k for k > m keeps m binary digits
        total += kbits[:, l - 1:l] * f[None, :]
    return total

exact = phases(n)
assert np.allclose(np.exp(2j * np.pi * exact), np.exp(2j * np.pi * np.outer(j, j) / N))
for m in (4, 6, 8):
    err = 2 * np.pi * (exact - phases(m)).max()
    rot = sum(min(n - 1 - t, m - 1) for t in range(n))
    print(f"m = {m}: {n} H + {rot:2d} controlled-R_k, worst phase error {err:.4f} rad,"
          f" bound 2 pi n/2^m = {2 * np.pi * n / 2 ** m:.4f}")
big, m = 2048, 11 + 10                          # n = 2048, cutoff m = log2(n) + 10
print("n = 2048:", big * (big + 1) // 2, "quantum gates in full,", big + sum(min(d, m - 1) for d in range(big)),
      "with the cutoff m = 21")
print(f"R_40 turns by {2 * np.pi / 2 ** 40:.1e} rad; c = 10 gives a bound of {2 * np.pi / 2 ** 10:.4f} rad")
```

```text id="aqft-out"
m = 4: 10 H + 24 controlled-R_k, worst phase error 1.9696 rad, bound 2 pi n/2^m = 3.9270
m = 6: 10 H + 35 controlled-R_k, worst phase error 0.3007 rad, bound 2 pi n/2^m = 0.9817
m = 8: 10 H + 42 controlled-R_k, worst phase error 0.0307 rad, bound 2 pi n/2^m = 0.2454
n = 2048: 2098176 quantum gates in full, 42798 with the cutoff m = 21
R_40 turns by 5.7e-12 rad; c = 10 gives a bound of 0.0061 rad
```

</details>

For 2048 qubits the cutoff removes about 98 percent of the quantum gates while changing no phase by more than 0.0061 radians.

## Periodic states and their peaks {#periodic}

Shor's algorithm needs the QFT for one particular kind of input. To factor a number, Shor's algorithm evaluates $f(x) = a^x$ modulo that number for every $x$ at once, in superposition, and then measures the output register. The measurement leaves the input register holding every $x$ that gave the measured value, and because $a^x$ repeats with some period $r$, those $x$ are evenly spaced:

$$
\ket{\psi_r} = \frac{1}{\sqrt M} \sum_{m=0}^{M-1} \ket{x_0 + m r}, \qquad 0 \le x_0 < r .
$$

Here $M$ is the number of terms. The offset $x_0$ is random and unknown, and it changes from run to run.

**When $r$ divides $N$.** Then $M = N/r$. The amplitude of $\ket{k}$ after the QFT is

$$
\frac{1}{\sqrt{MN}} \sum_{m=0}^{M-1} \omega_N^{(x_0 + mr)k} = \frac{\omega_N^{x_0 k}}{\sqrt{MN}} \sum_{m=0}^{M-1} \omega_M^{mk},
$$

using $\omega_N^r = \omega_M$. By root orthogonality, the last sum is $M$ when $M$ divides $k$ and 0 otherwise. So only $k = sM = sN/r$ for $s = 0, 1, \dots, r-1$ survive, each with modulus $\sqrt{M/N} = 1/\sqrt r$:

$$
\mathrm{QFT}\ket{\psi_r} = \frac{1}{\sqrt r} \sum_{s=0}^{r-1} e^{2\pi i\, x_0 s/r} \ket{sN/r}.
$$

Measuring now returns $sN/r$ for a uniformly random $s$, so each of the $r$ outcomes has probability $1/r$ exactly. Because $x_0$ enters only through a phase, the probabilities do not depend on it. That is essential, because the offset is different and unseen every time. The ratio of the outcome to $N$ is $s/r$, a fraction whose denominator is the period, and classical arithmetic recovers $r$ from a few such fractions. This is the same rule as for the classical DFT: period in, spacing out.

**When $r$ does not divide $N$.** In Shor's algorithm $N = 2^n$ and $r$ is whatever the number to factor makes it, so usually $r$ does not divide $N$. The sum no longer cancels exactly. With $\theta = 2\pi r k/N$, the identity $|1 - e^{i\alpha}|^2 = 4\sin^2(\alpha/2)$ applied to the geometric series gives

$$
\Big|\sum_{m=0}^{M-1} e^{i m\theta}\Big|^2 = \frac{\sin^2(M\theta/2)}{\sin^2(\theta/2)},
$$

and the probability of $k$ is this divided by $MN$. It is large when $\theta$ is close to a multiple of $2\pi$, which means $k$ lies near one of the points $sN/r$, and small elsewhere. The peaks are broadened. Each nearest integer to $sN/r$ is measured with probability at least $\frac{4}{\pi^2 r}\big(1 - \frac rN\big)$ when $r^2 \le N$, so the peaks together hold at least $\frac{4}{\pi^2}\big(1 - \frac rN\big)$, which approaches $4/\pi^2 \approx 0.405$ for large $N$. In practice they hold much more, and the exact fraction $s/r$ can still be recovered from a near miss by continued fractions.

> [!DEEPER] Going deeper
> **Where $4/\pi^2$ comes from.** Let $k$ be the integer nearest to $sN/r$. Then $rk$ is within $r/2$ of $sN$, so $\theta/2$ is within $\pi r/(2N)$ of a multiple of $\pi$, and $\sin^2(\theta/2) \le (\theta'/2)^2$ for that small distance $\theta'/2$. The $M$ terms of the sum then spread over at most about half a turn, so they add up to at least $2/\pi$ of their total length $M$, using $\sin x \ge 2x/\pi$ for $0 \le x \le \pi/2$. The probability is therefore at least $\frac{1}{MN}\cdot\frac{4}{\pi^2}M^2 = \frac{4M}{\pi^2 N}$, and $M \ge (N - r)/r$ gives the bound. When the shift by $x_0$ leaves $M$ unchanged, it multiplies every amplitude by the phase $\omega_N^{x_0 k}$ and the probabilities stay the same; two offsets with different $M$ differ by one term, which moves the peaks only slightly.

![Two bar charts of measurement probability against k from 0 to 15, for N = 16. The upper chart, period 4, has four equal spikes of height 0.25 at k = 0, 4, 8 and 12 and nothing elsewhere. The lower chart, period 3, has a tallest bar of 0.375 at k = 0, two bars of about 0.234 at k = 5 and k = 11, and small bars at every other k except 8, which is zero.](figures/periodic-peaks.svg)

*Figure 5. Outcome probabilities after the QFT on 16 basis states. Period 4 divides 16 and gives four exact spikes; period 3 does not, and the peaks near $0$, $5.33$ and $10.67$ spread out.*

The program computes both cases of Figure 5, the share of probability in the three peaks for period 3, the independence from the offset, the lower bound for a few larger examples, and a small instance of Shor's setting: $7^x \bmod 15$ on six qubits, $N = 64$, keeping the $x$ for which the result is 4.

```python title="periodic.py"
import numpy as np

def qft(N):
    j, k = np.meshgrid(np.arange(N), np.arange(N))
    return np.exp(2j * np.pi * j * k / N) / np.sqrt(N)

def outcome_probs(N, r, x0=0, M=None):          # |x0> + |x0 + r> + ... (M terms), then the QFT
    M = M or len(range(x0, N, r))
    psi = np.zeros(N)
    psi[x0 + r * np.arange(M)] = 1 / np.sqrt(M)
    return abs(qft(N) @ psi) ** 2

p4, p3 = outcome_probs(16, 4), outcome_probs(16, 3)
print("N = 16, r = 4:", {k: round(float(v), 4) for k, v in enumerate(p4) if v > 1e-12})
print("N = 16, r = 3:", np.round(p3, 4).tolist())
print("r = 3, k = 0, 5, 11 together:", round(float(p3[[0, 5, 11]].sum()), 4))
same = all(np.allclose(outcome_probs(16, 3, x0, M=5), outcome_probs(16, 3, 0, M=5)) for x0 in (1, 2))
print("offset changes no probability (r = 3, M = 5):", same)

for N, r in ((64, 3), (256, 5), (1024, 7), (1024, 31)):           # r^2 <= N
    p = outcome_probs(N, r)
    near = sum(p[round(s * N / r)] for s in range(r))
    print(f"N = {N:4d}, r = {r:2d}: nearest integers {near:.3f} >= {4 / np.pi**2 * (1 - r / N):.3f}")

x = np.arange(64)                               # Shor's setting: 7^x mod 15 on 6 qubits
psi = (np.array([pow(7, int(v), 15) for v in x]) == 4) * 1.0    # keep the x with 7^x mod 15 = 4
p = abs(qft(64) @ (psi / np.linalg.norm(psi))) ** 2
print("7^x mod 15 = 4, then QFT_64:", {k: round(float(v), 4) for k, v in enumerate(p) if v > 1e-12})
```

```text id="periodic-out"
N = 16, r = 4: {0: 0.25, 4: 0.25, 8: 0.25, 12: 0.25}
N = 16, r = 3: [0.375, 0.0049, 0.0061, 0.0092, 0.0208, 0.2336, 0.0356, 0.0022, 0.0, 0.0022, 0.0356, 0.2336, 0.0208, 0.0092, 0.0061, 0.0049]
r = 3, k = 0, 5, 11 together: 0.8422
offset changes no probability (r = 3, M = 5): True
N =   64, r =  3: nearest integers 0.803 >= 0.386
N =  256, r =  5: nearest integers 0.786 >= 0.397
N = 1024, r =  7: nearest integers 0.778 >= 0.403
N = 1024, r = 31: nearest integers 0.786 >= 0.393
7^x mod 15 = 4, then QFT_64: {0: 0.25, 16: 0.25, 32: 0.25, 48: 0.25}
```

For period 3 in 16 states, the peaks at $k = 0$, 5 and 11 hold about 84 percent of the probability. In the last line the powers of 7 modulo 15 repeat with period 4, which divides 64, so the outcomes are exactly 0, 16, 32 and 48, each with probability 0.25. The chapter on Shor's algorithm turns such outcomes into factors.

<Quiz id="q7" />

## Fourier sampling, notation and the NTT {#ntt}

Papers write the same transform in several ways, and it helps to recognise them. $\mathrm{QFT}_N$, $F_N$ and "the Fourier matrix" are the same object. "The QFT over $\mathbb{Z}_N$" is the transform of this chapter, where labels are added modulo $N$. "The QFT over $\mathbb{Z}_2^n$" is a different group, bit strings added by XOR, and its Fourier transform is $H^{\otimes n}$, the layer of Hadamards inside [Simon's algorithm](/deutsch-jozsa-and-simon). Applying a QFT and then measuring is called **Fourier sampling**: it turns a periodic superposition into a random sample from its peaks, as in the previous section.

The same mathematics also runs on ordinary computers in a setting with no complex numbers at all. Replace $\mathbb{C}$ by the integers modulo a prime $q$ (see [modular arithmetic](/modular-arithmetic) and [finite fields](/finite-fields)), and replace $\omega_N$ by an element of $\mathbb{Z}_q$ whose powers first return to 1 after exactly $N$ steps. The DFT built from it is the **number-theoretic transform** (NTT). Root orthogonality holds word for word, because its proof used only $\omega^N = 1$ and $\omega^m \ne 1$; the inverse uses $\omega^{-1}$ and the factor $N^{-1} \bmod q$; and the even and odd split gives an FFT with $O(N \log N)$ operations modulo $q$.

ML-KEM, the lattice key encapsulation standardised by NIST as FIPS 203, uses the NTT to multiply polynomials of degree below 256 modulo $x^{256} + 1$. Its modulus is $q = 3329$ and its root is $\omega = 17$: $17^{256} \equiv 1 \pmod{3329}$ and no smaller positive power is 1, so 17 is a primitive 256th root of unity. To evaluate a polynomial at the 256 roots of $x^{256} + 1$, the transform would need an element whose 256th power is $-1$, a primitive 512th root. None exists, because $q - 1 = 3328 = 2^8 \cdot 13$ and 512 does not divide it. ML-KEM's NTT therefore stops one level early. It reduces modulo 128 quadratics $x^2 - \gamma$, where each $\gamma$ is an odd power of 17, so a product of two polynomials becomes 128 separate small products, each of two linear polynomials. The chapter on ML-KEM later in this series builds that multiplication in full; the program below checks the arithmetic it rests on, including the first values of the two tables of powers of 17 printed in FIPS 203. Real ML-KEM code comes from a vetted library.

<details><summary>Full program: the arithmetic behind the NTT of ML-KEM</summary>

```python title="ntt.py"
q, zeta = 3329, 17                              # ML-KEM's modulus and root (FIPS 203)

order = next(e for e in range(1, q) if pow(zeta, e, q) == 1)
print("order of 17 mod 3329:", order, "  3328 =", (q - 1) // 2 ** 8, "x 2^8")
print("elements of order 512:", sum(1 for a in range(1, q) if pow(a, 256, q) == q - 1))

N, w = 256, zeta                                # a 256-point cyclic NTT with w = 17
orth = all(sum(pow(w, m * k, q) for k in range(N)) % q == (N % q if m % N == 0 else 0)
           for m in range(-N + 1, N))
print("root orthogonality holds mod 3329:", orth)

def ntt(a, w):
    return [sum(a[j] * pow(w, j * k, q) for j in range(N)) % q for k in range(N)]

a = [(7 * j * j + 3) % q for j in range(N)]     # any test polynomial
back = [x * pow(N, -1, q) % q for x in ntt(ntt(a, w), pow(w, -1, q))]
print("inverse with 17^-1 and 256^-1 mod q gives a back:", back == a)

bitrev7 = lambda i: int(f"{i:07b}"[::-1], 2)
zetas = [pow(zeta, bitrev7(i), q) for i in range(8)]
assert zetas == [1, 1729, 2580, 3289, 2642, 630, 1897, 848]    # FIPS 203, Appendix A
gammas = [pow(zeta, 2 * bitrev7(i) + 1, q) for i in range(4)]
assert gammas == [17, q - 17, 2761, q - 2761]                  # the 128 quadratics x^2 - gamma
print("first zetas", zetas, " first gammas", gammas)
```

```text id="ntt-out"
order of 17 mod 3329: 256   3328 = 13 x 2^8
elements of order 512: 0
root orthogonality holds mod 3329: True
inverse with 17^-1 and 256^-1 mod q gives a back: True
first zetas [1, 1729, 2580, 3289, 2642, 630, 1897, 848]  first gammas [17, 3312, 2761, 568]
```

</details>

One last remark on cost. Resource estimates for running Shor's algorithm against real key sizes seldom list the QFT separately, because the modular exponentiation that prepares the periodic state needs far more quantum gates than the QFT that reads it.

<Quiz id="q8" />

## A last exercise: the inverse circuit {#exercise}

Phase estimation, the subject of [the next chapter](/quantum-phase-estimation), runs the QFT backwards. Describe a circuit for $\mathrm{QFT}^\dagger$ on three qubits using the same kinds of quantum gate, and check it on the output for $\ket5$.

> [!SOLUTION] Show solution
> 1. The inverse of a product of unitaries is the product of their inverses in reverse order: $(U_1 U_2 \cdots U_t)^\dagger = U_t^\dagger \cdots U_2^\dagger U_1^\dagger$.
> 2. $H$ and the swap are their own inverses. The inverse of $R_k$ is $R_k^\dagger = \mathrm{diag}(1, e^{-2\pi i/2^k})$, the same rotation turned the other way, and a controlled-$R_k$ inverts to a controlled-$R_k^\dagger$ with the same control.
> 3. So $\mathrm{QFT}^\dagger$ is Figure 3 read from right to left with every angle negated: swap qubits 1 and 3; $H$ on qubit 3; controlled-$R_2^\dagger$ from qubit 3 onto qubit 2, then $H$ on qubit 2; controlled-$R_3^\dagger$ from qubit 3 and controlled-$R_2^\dagger$ from qubit 2 onto qubit 1, then $H$ on qubit 1.
> 4. Check on the output for $\ket5$. After the swap, qubit 3 holds $(\ket0 - \ket1)/\sqrt2$ and $H$ returns it to $\ket1$. Qubit 2 holds $(\ket0 + i\ket1)/\sqrt2$; the controlled-$R_2^\dagger$ fires because qubit 3 is 1 and removes the factor $i$, and $H$ returns $\ket0$. Qubit 1 holds the phase $e^{2\pi i\cdot 5/8}$; the controlled-$R_3^\dagger$ removes $\frac18$ of a turn and the controlled-$R_2^\dagger$ does nothing because qubit 2 is 0, which leaves $e^{2\pi i \cdot 4/8} = -1$, and $H$ returns $\ket1$. The register ends in $\ket{101} = \ket5$.
