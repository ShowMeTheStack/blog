---
title: "What Quantum Computers Cannot Do"
slug: "what-quantum-computers-cannot-do"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why measuring a superposition of every input returns only n bits, which problems gain exponentially, polynomially or not at all on a quantum computer, why Grover's square root loses to fast classical hardware, how to read quantum-advantage claims, and how far today's machines are from breaking RSA."
tags: [quantum-computing, holevo-bound, quantum-speed-up, grover, hhl, dequantisation, quantum-advantage, crqc, mosca-inequality]
series: "quantum-computing"
series_order: 27
teaches: [qc-readout-bottleneck, qc-holevo-bound, qc-speed-up-tiers, qc-grover-crossover, qc-hhl-fine-print, qc-dequantisation, qc-advantage-experiments, qc-xeb, qc-crqc, qc-mosca-inequality]
mentions: [qc-shor-algorithm, qc-grover-search, qc-bbbv-theorem, qc-bqp, qc-gottesman-knill, qc-magic-states, qc-quantum-phase-estimation, qc-surface-code, qc-quantum-simulation, harvest-now-decrypt-later]
prerequisites: [shors-algorithm, grovers-search, quantum-phase-estimation, the-quantum-circuit-model, quantum-error-correction]
merged_from: []
---

The last few chapters built algorithms that beat every known classical method: Grover's search, phase estimation and Shor's factoring algorithm. It is easy to conclude from them that a quantum computer is faster at everything, a machine that tries every answer at once. This chapter draws the boundary of that idea.

It explains why a superposition of $2^n$ inputs does not give back $2^n$ answers, sorts problems into three tiers by how much a quantum computer helps, prices Grover's square root, and examines the applications and experiments offered as evidence of quantum advantage. It ends with the question cryptographers care about most: when a machine able to break RSA might exist.

**Prerequisites:** measurement and the Born rule from [Probability and the Born rule](/probability-and-the-born-rule), [Grover's search](/grovers-search), [phase estimation](/quantum-phase-estimation), [Shor's algorithm](/shors-algorithm), the [Gottesman-Knill theorem](/the-quantum-circuit-model#gottesman-knill) and the surface code from [Quantum error correction](/quantum-error-correction).

## Measuring a superposition gives back n bits {#readout}

Put three qubits in $|000\rangle$ and apply the Hadamard operation $H$ to each. The result is an equal superposition of all eight 3-bit strings,

$$
|s\rangle = \frac{1}{\sqrt 8}\sum_{x=0}^{7} |x\rangle ,
$$

with every amplitude equal to $1/\sqrt 8 \approx 0.354$. If a reversible circuit for a function $f$ now writes $f(x)$ into a second register, the state becomes $\frac{1}{\sqrt 8}\sum_x |x\rangle|f(x)\rangle$. One pass through the circuit has involved all eight inputs. With $n$ qubits the same two steps involve $2^n$ inputs, and for $n = 50$ that is about $1.1 \times 10^{15}$ of them.

This is the picture behind the popular claim that a quantum computer "computes every answer in parallel". The state does hold $f(x)$ for every $x$; the difficulty lies in getting anything out.

![Eight equal blue bars labelled 000 to 111, each an amplitude of 0.354, then an arrow labelled measure pointing to a box that holds the single string 101, found with probability 1/8. A note says the other seven amplitudes are gone.](figures/readout.svg)

*Figure 1. A measurement turns eight amplitudes into one 3-bit string.*

Measuring both registers returns one basis state, a single pair $(x, f(x))$, each pair with probability $(1/\sqrt 8)^2 = 1/8$, and the state collapses onto that pair. The other seven pairs are gone. The program below builds the state as a NumPy vector of $8 \times 8 = 64$ entries for $f(x) = (5x + 3) \bmod 8$ and measures it four times, preparing it afresh before each measurement. It is a small model for learning; serious simulation work uses a vetted library.

```python title="superpose.py"
# Three qubits in superposition hold 8 amplitudes; one measurement returns one pair.
# A small state-vector model for learning; real work uses a vetted simulator.
import random
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
N = 8                                   # 2^3 inputs


def f(x):                               # any function of a 3-bit input
    return (5 * x + 3) % 8


inputs = np.kron(np.kron(H, H), H) @ np.eye(N)[0]   # H on each of three qubits
psi = np.zeros(N * N)                   # input register (x) and output register (y)
for x in range(N):
    psi[x * N + f(x)] = inputs[x]       # |x>|0> becomes |x>|f(x)>
print("nonzero amplitudes:", np.count_nonzero(psi), "each", round(psi.max(), 4))
print("total probability:", round(float(np.sum(psi ** 2)), 12))

rng = random.Random(2026)
for shot in range(1, 5):                # prepare afresh, measure both registers
    k = rng.choices(range(N * N), weights=(psi ** 2).tolist())[0]
    print(f"shot {shot}: x = {k // N}, f(x) = {k % N}")
```

```text output-of="superpose"
nonzero amplitudes: 8 each 0.3536
total probability: 1.0
shot 1: x = 0, f(x) = 3
shot 2: x = 4, f(x) = 7
shot 3: x = 4, f(x) = 7
shot 4: x = 6, f(x) = 1
```

Each run hands back one input and its value. A classical computer gets exactly the same by choosing $x$ at random and computing $f(x)$. The unmeasured values cannot be recovered.

> [!DEFINITION] Holevo bound
>
> Whatever measurement is performed on $n$ qubits, it yields at most $n$ classical bits of information about how the qubits were prepared. Alexander Holevo proved this in 1973.

The bound is a theorem of quantum mechanics, so a better detector cannot get around it: it covers every measurement the theory allows, in any basis and with any number of helper qubits. The $2^n$ amplitudes describe the state completely and fix every probability, but they cannot be read out as data.

The only way to learn an amplitude is statistical. Prepare the state many times, measure each copy, and count. If an outcome has probability $p$ and appears in a fraction $\hat p$ of $M$ runs, the estimate $\hat p$ scatters around $p$ with standard deviation

$$
\sigma = \sqrt{\frac{p(1-p)}{M}} .
$$

To know $p$ to $k$ bits we need $\sigma \lesssim 2^{-k}$, so $M \gtrsim p(1-p)\,2^{2k}$: of order $2^{2k}$ repetitions. Each extra bit of precision multiplies the number of runs by four. The program estimates a probability of $0.36$, which belongs to an amplitude of $0.6$.

```python title="estimate.py"
# Learning one amplitude by repeating preparation and measurement.
import math
import random

amp = 0.6                               # amplitude of |1>, hidden from the experimenter
p = amp ** 2                            # Born rule: outcome 1 has probability 0.36
rng = random.Random(1)
for shots in (100, 10_000, 1_000_000):
    ones = sum(rng.random() < p for _ in range(shots))
    est = ones / shots
    spread = math.sqrt(p * (1 - p) / shots)       # standard error of the estimate
    print(f"{shots:>9} shots: p ~ {est:.4f}, amplitude ~ {math.sqrt(est):.4f},"
          f" spread {spread:.4f} = 2^-{-math.log2(spread):.1f}")
```

```text output-of="estimate"
      100 shots: p ~ 0.2900, amplitude ~ 0.5385, spread 0.0480 = 2^-4.4
    10000 shots: p ~ 0.3623, amplitude ~ 0.6019, spread 0.0048 = 2^-7.7
  1000000 shots: p ~ 0.3596, amplitude ~ 0.5997, spread 0.0005 = 2^-11.0
```

A hundred times more runs buys one more decimal digit, about 3.3 more bits. Ten bits of one amplitude need on the order of $2^{20} \approx 1.05 \times 10^6$ preparations, and a state with $2^{50}$ amplitudes cannot be read this way in any useful time.

A useful quantum algorithm therefore has a different shape from "evaluate everywhere". It does evaluate everywhere, and then it arranges interference so that at the moment of measurement nearly all the probability sits on outcomes that answer the question. Shor's algorithm uses the quantum Fourier transform to pile the amplitude onto multiples of $Q/r$, so that a few measurements reveal the period $r$. Grover's algorithm rotates the state, one iteration at a time, until the marked item's amplitude is close to 1. Making the superposition takes one layer of Hadamards. Arranging the interference is the real work of the algorithm, and for most problems nobody knows how to arrange it so that the answer comes out faster than a classical computer would find it.

The slogan "try everything and pick the best" fails at exactly this point. If it worked, every problem in NP would be easy for a quantum computer: prepare a superposition over every one of the $2^n$ truth assignments of a SAT instance, evaluate the formula on each, and read off a satisfying one. Measurement returns a uniformly random assignment, which is almost never a solution. There is good reason, given in the next section, to believe that no quantum algorithm solves NP-complete problems in polynomial time.

<Quiz id="q1" />

<Quiz id="q2" />

## Three tiers of speed-up {#tiers}

Problems fall into three tiers by what a quantum computer does for them (Figure 2).

![Three stacked boxes. Top, green: exponential speed-up, for factoring and discrete logarithms by Shor, simulating molecules and materials, abelian hidden subgroups and Pell's equation. Middle, amber: polynomial speed-up, usually a square root, for unstructured search by Grover, collisions, NP-complete problems and brute-force symmetric-key search. Bottom, red: no useful speed-up, for parity (a factor of 2), sorting, databases, web servers, graphics and anything bound by input and output.](figures/tiers.svg)

*Figure 2. The three tiers. The top one is short; the bottom one holds most everyday computing.*

- **Exponential (super-polynomial) speed-up.** Factoring and discrete logarithms by Shor's algorithm; simulating quantum systems such as molecules and materials; hidden-subgroup problems over abelian groups, which include the period finding inside Shor's algorithm and Simon's problem; and a few other algebraic problems, such as solving Pell's equation and some linear-algebra tasks under strong assumptions discussed [below](#credible).
- **Polynomial speed-up, usually a square root.** Unstructured search by Grover's algorithm; collision finding, where the Brassard-Høyer-Tapp algorithm needs about $N^{1/3}$ queries against the classical $N^{1/2}$; many NP-complete problems, through amplitude amplification; some graph and optimisation problems; and brute-force search for a symmetric key.
- **No useful speed-up, or a slowdown once overheads are counted.** Parity, sorting and most everyday computing: databases, web servers, graphics, most machine learning, and anything limited by reading input or writing output.

The top tier is short, yet the problems behind public-key cryptography sit in it. The middle tier is long, and its practical value is much smaller than its theoretical value, for reasons the [next section](#square-root) makes quantitative.

Parity shows how little the bottom tier gains. Given $N$ hidden bits that can be read only through queries, the task is to say whether the number of ones is even or odd. A classical algorithm must read all $N$ bits, since flipping any unread bit flips the answer. A quantum algorithm can manage with $N/2$ queries. Deutsch's algorithm, from the chapter on [Deutsch, Jozsa and Simon](/deutsch-jozsa-and-simon), finds $b_0 \oplus b_1$ for a pair of bits with a single query, so pairing up the bits halves the count. Beals, Buhrman, Cleve, Mosca and de Wolf proved in 2001 that $N/2$ is also the minimum. The whole gain is a factor of 2.

```python title="parity.py"
# Parity of N hidden bits with N/2 quantum queries: Deutsch's algorithm on each pair.
import numpy as np

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
bits = [1, 0, 1, 1, 0, 1, 1, 0]          # the hidden string, N = 8
queries = 0


def pair_parity(b0, b1):
    """One phase query to the pair (b0, b1); the measurement gives b0 XOR b1."""
    global queries
    queries += 1
    oracle = np.diag([(-1) ** b0, (-1) ** b1])   # |j> -> (-1)^(b_j) |j>
    psi = H @ oracle @ H @ np.array([1.0, 0.0])
    return int(round(abs(psi[1]) ** 2))          # probability of 1 is exactly 0 or 1


parity = 0
for i in range(0, len(bits), 2):
    parity ^= pair_parity(bits[i], bits[i + 1])
print("hidden bits:     ", bits)
print("quantum parity:  ", parity, "using", queries, "queries")
print("classical parity:", sum(bits) % 2, "after reading all", len(bits), "bits")
```

```text output-of="parity"
hidden bits:      [1, 0, 1, 1, 0, 1, 1, 0]
quantum parity:   1 using 4 queries
classical parity: 1 after reading all 8 bits
```

Sorting does no better. Høyer, Neerbek and Shi showed in 2001 that a comparison-based sort needs $\Omega(N \log N)$ comparisons on a quantum computer too, the same order as merge sort. Input and output set a floor of a different kind. Loading $N$ numbers into the amplitudes of a quantum register takes $\Omega(N)$ steps, because each number has to enter the machine somehow, so a task dominated by reading data or writing results cannot be sped up. A claimed quantum speed-up "for big data" has to say how the data gets in.

The middle tier has a matching limit. Suppose a candidate can be examined only by asking an oracle whether it is a solution, which is called the black-box setting. Bennett, Bernstein, Brassard and Vazirani proved in 1997 that any quantum algorithm needs on the order of $\sqrt N$ queries to find a marked item among $N$. This BBBV theorem says Grover's algorithm is optimal. A SAT formula on $n$ variables, treated as a black box, has $N = 2^n$ candidate assignments, so quantum search needs about $2^{n/2}$ steps. The exponent is halved. For $n = 100$ variables, about $1.3 \times 10^{30}$ checks become about $1.1 \times 10^{15}$, and the cost is still exponential in $n$.

The theorem is about black boxes, and that limits what it proves. A real SAT formula is written down, and an algorithm may look inside it. What BBBV establishes is an oracle relative to which $\mathrm{NP} \not\subseteq \mathrm{BQP}$, where [BQP](/the-quantum-circuit-model#bqp) is the class of problems a quantum computer solves efficiently. Nobody has proved that quantum computers cannot solve NP-complete problems in polynomial time, and such a proof would also settle $\mathrm{P} \ne \mathrm{NP}$, which is open. The evidence is still strong, since decades of work have produced no fast quantum algorithm for any NP-complete problem.

What separates the top tier from the rest is structure. Every known exponential quantum speed-up exploits an algebraic pattern: a hidden period in factoring and discrete logarithms, a hidden subgroup in Simon's problem, the local form of a physical Hamiltonian in simulation. Such a pattern is a global property of the whole function, and interference can detect it in one shot, the way a Fourier transform exposes a period. When a problem has no such pattern, a quantum computer falls back on Grover's square root.

<Quiz id="q3" />

<Quiz id="q4" />

## What a square root buys in practice {#square-root}

A square root sounds dramatic: $\sqrt{10^{12}} = 10^6$, a million times fewer steps. That comparison counts steps, and a step of an error-corrected quantum computer is far slower than a step of a classical one.

Let $R_c$ be the number of candidate checks per second a classical machine makes, and $R_q$ the number of Grover iterations per second a fault-tolerant quantum computer makes. One Grover iteration includes a reversible version of the check, the diffusion step and all the error correction around both. Searching $N$ candidates takes

$$
T_c = \frac{N}{R_c}, \qquad T_q = \frac{\pi}{4}\,\frac{\sqrt N}{R_q}.
$$

The quantum computer wins when $T_q < T_c$, that is when $\sqrt N > \frac{\pi}{4}\frac{R_c}{R_q}$. Squaring gives the crossover size

$$
N_{\text{cross}} = \left(\frac{\pi}{4}\right)^2 \left(\frac{R_c}{R_q}\right)^2 .
$$

Now put in rates. A modest classical cluster of $10^4$ cores, each making $10^9$ checks per second, gives $R_c = 10^{13}$ per second. On the quantum side, error-corrected logical operations are paced by error-correction cycles of about a microsecond, and one Grover iteration for a realistic check needs thousands of logical operations, so take $R_q = 10^3$ iterations per second. Then $(\pi/4)^2 \approx 0.617$ and

$$
\begin{aligned}
N_{\text{cross}} &= 0.617 \times (10^{13}/10^{3})^2\\
&= 0.617 \times 10^{20} \approx 6.2 \times 10^{19}.
\end{aligned}
$$

At that size both machines take $T_c = 6.2 \times 10^{19}/10^{13} \approx 6.2 \times 10^6$ seconds, about ten weeks. The table shows the two times on either side.

| $N$ | Cluster | Quantum computer |
|---|---|---|
| $10^{12}$ | 0.1 s | 13 minutes |
| $10^{16}$ | 17 minutes | 22 hours |
| $10^{20}$ | 116 days | 91 days |
| $10^{24}$ | 3,200 years | 25 years |

![A log-log plot of time against search size N from 10¹⁰ to 10²⁶. The red classical line, at 10¹³ checks per second, rises with slope 1. The blue Grover line, at 10³ iterations per second, starts higher and rises with slope one half. They cross at N about 6.2×10¹⁹, just below the dashed one-year line.](figures/crossover.svg)

*Figure 3. Below the crossover the cluster finishes first; beyond it, each machine needs more than ten weeks.*

Below the crossover the cluster wins. Above it the quantum computer wins, but both machines already need more than ten weeks. The rates are rough, perhaps an order of magnitude or two off in either direction, and other values move the crossover. Because $N_{\text{cross}}$ grows with the square of the rate ratio, it scales as $R_q^{-2}$: a quantum computer ten times faster lowers it a hundredfold, to $6.2 \times 10^{17}$, where the two machines tie after about 17 hours. Across any plausible rates, the conclusion holds that a quadratic speed-up pays off only for very large, very long searches.

Babbush and colleagues made this argument in detail in 2021 and concluded that the first useful fault-tolerant applications are likely to come from the exponential tier. The same arithmetic explains why Grover's attack on AES is treated as a modest threat while Shor's attack on RSA is treated as fatal, a contrast that the chapter on symmetric cryptography later in this series works out.

<Quiz id="q5" />

## Where exponential advantage is credible {#credible}

The oldest argument for quantum computers is also the strongest. Richard Feynman pointed out in 1982 that $n$ interacting quantum spins need $2^n$ amplitudes. A classical simulation of 50 spins already stores about $1.1 \times 10^{15}$ complex numbers, 18 petabytes at 16 bytes each, while nature runs the same system with 50 particles. In 1996 Seth Lloyd proved that the time evolution $e^{-iHt/\hbar}$ of any Hamiltonian built from local pieces, $H = \sum_j H_j$, can be reproduced on a quantum computer at a cost polynomial in $n$ and $t$. It applies the short evolutions $e^{-iH_j \Delta t/\hbar}$ of the pieces one after another, over many small time steps, and the error from splitting $H$ shrinks as the steps get shorter.

The leading application is quantum chemistry: finding the energy of a molecule's lowest state, to the precision chemists call chemical accuracy, by running [phase estimation](/quantum-phase-estimation) on the molecule's Hamiltonian. That energy governs reaction rates and binding. Of all applications, this one makes the best case for a genuine exponential gain, and it is expensive. The standard benchmark is FeMoco, the iron-molybdenum cofactor at the heart of nitrogenase, the enzyme bacteria use to fix nitrogen. A 2021 estimate by Lee and colleagues put FeMoco at about four million physical qubits. Industrially interesting molecules need millions of physical qubits, more than recent estimates for breaking RSA-2048 given [later in this chapter](#crqc).

In 2009 Harrow, Hassidim and Lloyd published an algorithm, now called HHL, that "solves" a system of $N$ linear equations $A\mathbf x = \mathbf b$ in a number of steps that grows only polynomially with $\log N$. Read literally, that is an exponential speed-up for one of the commonest tasks in science and engineering. Scott Aaronson's 2015 essay "Read the fine print" lists the conditions under which it holds:

1. Fast loading: there must be a quick way to put $\mathbf b$ into amplitudes. Arbitrary data has none, because loading $N$ numbers takes $\Omega(N)$ steps.
2. The matrix $A$ must be sparse and well conditioned, so that phase estimation on it is cheap and accurate.
3. The output is the quantum state $|\mathbf x\rangle$, whose amplitudes are proportional to the solution. One can sample from it or estimate a single quantity such as an expectation value, but reading all $N$ entries runs into the readout bottleneck.
4. The cost grows polynomially in $1/\varepsilon$ for precision $\varepsilon$, where good classical solvers grow like $\log(1/\varepsilon)$.

Each condition follows from the readout bottleneck or from what phase estimation needs, and the speed-up is gone if any one of them fails.

The classical side can also catch up. In 2018 Ewin Tang, then an undergraduate, found a classical algorithm for the recommendation problem that had been a flagship exponential quantum speed-up in machine learning. Given the same kind of fast sampling access to the data that the quantum algorithm assumed, her algorithm also runs in time polynomial in $\log N$. Matching a claimed quantum speed-up with a classical algorithm under similar data-access assumptions is called **dequantisation**, and the same idea has since erased several other claimed exponential gains.

Optimisation fares no better. Neither quantum annealing nor the quantum approximate optimisation algorithm (QAOA) has a proven speed-up, and each claimed optimisation advantage so far has been matched by a classical method. As of December 2026, whether any quantum runtime advantage exists for learning or optimisation tasks on classical data remains unsettled, with no proven case. Products marketed on such a speed-up deserve scepticism.

A reminder from the circuit model explains where the power has to come from. By the [Gottesman-Knill theorem](/the-quantum-circuit-model#gottesman-knill), circuits built only from the Clifford operations H, S and CNOT can be simulated classically in polynomial time, even when they create highly entangled states. Superposition and entanglement alone therefore give no speed-up. The missing ingredient is non-Clifford content such as the $T$ operation, which a fault-tolerant machine obtains from magic states, and preparing magic states is what makes error correction expensive. Quantum advantage lives where classical simulation is hard and error correction is also hard.

<Quiz id="q6" />

## Quantum advantage experiments {#advantage}

Experiments that claim quantum advantage, once called quantum supremacy, choose a task built to be hard for classical computers. The main one is **random circuit sampling (RCS)**: apply a circuit of randomly chosen quantum gates to $n$ qubits and record the bit strings that come out. The ideal output distribution is lumpy, with some strings far more likely than others, and simulating it classically takes, as far as anyone knows, time exponential in $n$ once the circuit is deep enough.

Sample quality is scored by **cross-entropy benchmarking (XEB)**. A classical computer works out the ideal probability $P(x)$ of each sampled string, and

$$
F_{\text{XEB}} = 2^n\,\overline{P(x_i)} - 1 ,
$$

where the bar is the average over the samples. Strings drawn from the ideal distribution tend to land on likely strings and score high, uniformly random strings score 0, and a device that produces the ideal distribution a fraction $F$ of the time and noise otherwise scores $F$ times the ideal value. For large random circuits the ideal value is close to 1, so the score estimates the fidelity directly. The program builds a random 5-qubit circuit and scores three sets of samples.

```python title="xeb.py"
# Random circuit sampling on 5 qubits, scored with cross-entropy benchmarking (XEB).
import math
import random
import numpy as np

n, depth, shots = 5, 12, 20_000
N, rng = 2 ** n, random.Random(53)
psi = np.eye(N, dtype=complex)[0]
for layer in range(depth):
    for q in range(n):                    # a random rotation on every qubit
        a, b = rng.uniform(0, 2 * math.pi), rng.uniform(0, math.pi)
        c, s = math.cos(b / 2), math.sin(b / 2)
        u = np.array([[c, -np.exp(1j * a) * s], [np.exp(-1j * a) * s, c]])
        t = np.moveaxis(psi.reshape([2] * n), q, 0)
        psi = np.moveaxis(np.tensordot(u, t, 1), 0, q).reshape(N)
    pairs = range(layer % 2, n - 1, 2)    # CZ on neighbours (q, q + 1)
    psi = psi * [(-1) ** sum((x >> q) & (x >> q + 1) & 1 for q in pairs) for x in range(N)]
P = np.abs(psi) ** 2                      # the ideal output distribution
print(f"ideal score 2^n * sum(P^2) - 1 = {N * np.sum(P ** 2) - 1:.3f}")


def xeb(samples):                         # 2^n times the mean ideal probability, minus 1
    return N * np.mean(P[samples]) - 1


ideal = rng.choices(range(N), weights=P.tolist(), k=shots)
noise = [rng.randrange(N) for _ in range(shots)]
device = [i if rng.random() < 0.3 else u for i, u in zip(ideal, noise)]   # right 30% of the time
for name, s in (("ideal", ideal), ("uniform", noise), ("30% device", device)):
    print(f"{name:>10} samples: XEB = {xeb(s):.3f}")
```

```text output-of="xeb"
ideal score 2^n * sum(P^2) - 1 = 1.198
     ideal samples: XEB = 1.210
   uniform samples: XEB = 0.003
30% device samples: XEB = 0.367
```

The ideal samples score about 1.2, which is what this small circuit's distribution predicts; with 5 qubits the distribution is lumpier than the large-circuit limit. Uniform samples score close to zero, and the device that is right 30% of the time scores $0.367 \approx 0.3 \times 1.21$. Computing the score requires the ideal probabilities, which is itself a classical simulation, so the largest experiments check their XEB on smaller or simplified versions of their circuits and extrapolate.

The record of such experiments follows a pattern.

- **Google, 2019.** Arute and colleagues ran random circuits on the 53-qubit Sycamore processor. Sampling took 200 seconds, against an estimate of 10,000 years on a classical supercomputer. IBM (Pednault and colleagues) soon argued that the Summit supercomputer, using its disk storage, could do it in about 2.5 days, and by 2021-2022 tensor-network simulations by Pan, Chen and Zhang produced comparable samples in hours on a GPU cluster. The claimed ratio of about $1.6 \times 10^{9}$ between classical and quantum time fell to about 1,100 with IBM's estimate, and then much further.
- **USTC, 2020-2021.** A team at the University of Science and Technology of China ran Gaussian boson sampling, a photonic sampling task, on its Jiuzhang machine, and random circuit sampling at a larger size than Sycamore on its superconducting Zuchongzhi processor. The same cycle of claim and classical response followed.
- **Google Willow, December 2024.** The 105-qubit Willow chip ran an RCS task in under five minutes that Google estimated would take a classical supercomputer $10^{25}$ years. The more important result from the same chip was a surface-code memory whose logical error rate fell as the code distance grew from 3 to 5 to 7. The hardware was below threshold: adding qubits made the logical qubit better, as [quantum error correction](/quantum-error-correction) requires.
- **2025.** King and colleagues at D-Wave reported spin-glass dynamics on a quantum annealer that they judged beyond classical simulation; Tindall and colleagues later reached comparable accuracy with tensor-network methods on modest resources, and the dispute continues. In October 2025 Google reported a 65-qubit measurement of out-of-time-order correlators, which track how a disturbance spreads through a many-body system, and estimated that simulating it on the Frontier supercomputer would take about 13,000 times as long as the processor took. No classical method has yet been shown to reproduce it.

These experiments show real progress: control of 50 to 100 qubits with entangling operations at error rates near $10^{-3}$, at a scale where classical simulation struggles. What is still missing is a computation that is both useful and out of classical reach. RCS was chosen because it is hard to simulate, and nobody needs its samples. The classical target also moves, and several claims have been countered by better classical algorithms, sometimes within weeks.

When you meet an advantage claim, ask four questions.

1. **Task.** Is it a sampling task, or a decision problem whose answer can be checked?
2. **Sample quality.** What XEB or other fidelity did the device reach?
3. **Classical baseline.** Which classical algorithm, on what hardware, as of what date?
4. **Afterwards.** Has a classical method since matched it?

A figure such as $10^{25}$ years is an estimate for one classical method at one moment, and it is the number in the claim most likely to change.

<Quiz id="q7" />

## How far away is a code-breaking quantum computer? {#crqc}

> [!DEFINITION] CRQC and Q-Day
>
> A **cryptographically relevant quantum computer (CRQC)** is one that runs Shor's algorithm on a key size in real use, such as a 2048-bit RSA modulus or a 256-bit elliptic-curve key, in days to weeks. **Q-Day** is the moment the first one exists.

Estimates of what a CRQC needs have fallen quickly. In 2019 Gidney and Ekerå estimated that factoring a 2048-bit RSA modulus would take about 20 million noisy physical qubits running for about eight hours. In 2025 Gidney brought this under one million physical qubits at an error rate of $10^{-3}$, with a run of under a week. In 2026 the Pinnacle architecture of Webster and colleagues, which replaces the surface code with quantum low-density parity-check (LDPC) codes, brought it below $10^5$. For 256-bit elliptic curves, Babbush and colleagues estimated in 2026 that fewer than half a million physical qubits would do.

Machines at the end of 2026 range from roughly one hundred physical qubits up to several thousand. The largest superconducting processors have about a thousand, and the largest neutral-atom arrays hold about eleven thousand atoms. Two-qubit operations have error rates of about $10^{-3}$ to $10^{-2}$, with the best trapped-ion systems slightly below $10^{-3}$. The best logical-qubit demonstrations reach up to about a hundred logical qubits, with logical error rates far above what a week-long run of Shor's algorithm needs.

![Horizontal bars on a logarithmic axis from 10² to 10⁸ physical qubits. Blue bars give published requirements: RSA-2048 needed 2×10⁷ in Gidney and Ekerå 2019, under 10⁶ in Gidney 2025 and under 10⁵ in Webster et al. 2026; a 256-bit elliptic curve needs under 5×10⁵ in Babbush et al. 2026. Green bars give machines built: the largest atom array, about 11,000 atoms in 2026, and the largest superconducting chip, about 1,000 qubits.](figures/gap.svg)

*Figure 4. Requirements have fallen while machines have grown; the axis is logarithmic.*

Counted in physical qubits, the gap is one to three orders of magnitude (Figure 4). Counted in what matters, sustained logical operations (logical qubits times logical operations, at the error rate the algorithm needs), it is far larger. Comparing an atom array's atom count directly with a requirement stated for error-corrected machines mixes two different measures.

Experts disagree about the date. The most systematic record of their views is the Quantum Threat Timeline Report that Mosca and Piani have produced for the Global Risk Institute every year since 2019, from a survey of a few dozen experts. In the 2025 edition, 26 respondents put the probability of a CRQC within ten years between 28% and 49%, the range depending on how the answers are combined, and within fifteen years between 51% and 70%. The figures have risen from edition to edition; the optimistic ten-year average was 34% in 2024. They are informed opinions rather than measurements, and their direction tells more than their values.

Three features of the problem shape any sensible forecast.

1. **Both sides move.** The requirement for RSA-2048 fell by roughly $10^4$ in 14 years, from about a billion physical qubits in the surface-code estimate of Fowler and colleagues in 2012 to under $10^5$ in 2026, through better algorithms and better codes. Extrapolating hardware growth towards a fixed target gets the date wrong.
2. **The last step may be fast.** Once one reliable logical qubit exists, scaling up is largely engineering. The transistor of 1947 became the integrated circuit of 1958 in about a decade.
3. **A machine could exist privately.** Whoever builds the first one may not announce it, and silence from the laboratories therefore proves little.

Michele Mosca turned this uncertainty into an inequality for deciding when to act. Let $x$ be the number of years your data must stay secret, $y$ the number of years it takes to move your systems to post-quantum cryptography, and $z$ the number of years until a CRQC exists. If

$$
x + y > z ,
$$

then data encrypted with today's public-key methods, up to the day the migration ends, will still be sensitive when a CRQC arrives. The danger is present now because of **harvest now, decrypt later**: an adversary records encrypted traffic today and decrypts it once a CRQC exists, so the secrecy clock starts when the data is sent.

For data that must stay secret for 10 years and a migration that takes 5, $x + y = 15$, and the question is whether a CRQC arrives within 15 years. The 2025 survey puts that at 51% to 70%, more likely than not. Uncertainty about $z$ argues for starting now: migrating early costs money, and migrating late exposes data that can never be made secret again.

So at the end of 2026 a quantum computer is a special-purpose device: its big wins come only on problems with algebraic structure. No CRQC exists, the gap is several orders of magnitude, and it is closing from both directions.

<Quiz id="q8" />

## A last exercise: your own crossover and your own deadline {#last-exercise}

A large data centre checks candidates at $R_c = 10^{15}$ per second, and an optimistic quantum computer runs $R_q = 10^4$ Grover iterations per second. Find the crossover size and the time both machines take there. Then apply Mosca's inequality to health records that must stay secret for 20 years in an organisation whose migration will take 8 years.

> [!SOLUTION] Show solution
>
> 1. The rate ratio is $R_c/R_q = 10^{15}/10^{4} = 10^{11}$, and its square is $10^{22}$.
> 2. The crossover size is
>
>    $$
>    \begin{aligned}
>    N_{\text{cross}} &= 0.617 \times 10^{22}\\
>    &\approx 6.2 \times 10^{21}.
>    \end{aligned}
>    $$
>
> 3. The time there is $T_c = 6.2 \times 10^{21}/10^{15} \approx 6.2 \times 10^{6}$ seconds, again about ten weeks. Both rates grew, and $T_c = (\pi/4)^2 R_c/R_q^2$ did not change, because $R_c$ grew by $10^2$ and $R_q^2$ grew by $10^2$ too.
> 4. For the records, $x + y = 20 + 8 = 28$. The records are exposed unless a CRQC is more than 28 years away. The 2025 survey already gives better-than-even odds of one within fifteen years, so this organisation should be migrating now.

The next chapter, [What Shor's algorithm breaks](/what-shor-breaks), takes the top tier at its word and goes through today's public-key systems one by one.

## Sources {#sources}

- Holevo, "Bounds for the quantity of information transmitted by a quantum communication channel", *Problems of Information Transmission* 9(3), 1973.
- Bennett, Bernstein, Brassard and Vazirani, "Strengths and Weaknesses of Quantum Computing", *SIAM Journal on Computing* 26(5), 1997.
- Beals, Buhrman, Cleve, Mosca and de Wolf, "Quantum Lower Bounds by Polynomials", *Journal of the ACM* 48(4), 2001.
- Høyer, Neerbek and Shi, "Quantum Complexities of Ordered Searching, Sorting, and Element Distinctness", ICALP 2001.
- Brassard, Høyer and Tapp, "Quantum Cryptanalysis of Hash and Claw-Free Functions", LATIN 1998.
- Hallgren, "Polynomial-Time Quantum Algorithms for Pell's Equation and the Principal Ideal Problem", STOC 2002.
- Babbush, McClean, Newman, Gidney, Boixo and Neven, "Focus beyond Quadratic Speedups for Error-Corrected Quantum Advantage", *PRX Quantum* 2, 2021.
- Feynman, "Simulating Physics with Computers", *International Journal of Theoretical Physics* 21, 1982.
- Lloyd, "Universal Quantum Simulators", *Science* 273, 1996.
- Lee et al., "Even More Efficient Quantum Computations of Chemistry Through Tensor Hypercontraction", *PRX Quantum* 2, 2021.
- Harrow, Hassidim and Lloyd, "Quantum Algorithm for Linear Systems of Equations", *Physical Review Letters* 103, 2009.
- Aaronson, "Read the Fine Print", *Nature Physics* 11, 2015.
- Tang, "A Quantum-Inspired Classical Algorithm for Recommendation Systems", STOC 2019.
- Arute et al., "Quantum Supremacy Using a Programmable Superconducting Processor", *Nature* 574, 2019.
- Pednault, Gunnels, Nannicini, Horesh and Wisnieff, a simulation of deep 54-qubit Sycamore circuits using secondary storage, arXiv:1910.09534, 2019.
- Pan, Chen and Zhang, "Solving the Sampling Problem of the Sycamore Quantum Circuits", *Physical Review Letters* 129, 2022.
- Zhong et al., "Quantum Computational Advantage Using Photons", *Science* 370, 2020; Wu et al., "Strong Quantum Computational Advantage Using a Superconducting Quantum Processor", *Physical Review Letters* 127, 2021.
- Neven, "Meet Willow, our state-of-the-art quantum chip", Google, December 2024; Google Quantum AI, "Quantum Error Correction below the Surface Code Threshold", *Nature*, 2025.
- King et al., "Beyond-Classical Computation in Quantum Simulation", *Science*, 2025; Tindall et al., *Science*, 2026.
- Google Quantum AI, "Observation of Constructive Interference at the Edge of Quantum Ergodicity", *Nature*, 2025.
- Gidney and Ekerå, "How to Factor 2048 Bit RSA Integers in 8 Hours Using 20 Million Noisy Qubits", *Quantum* 5, 2021 (preprint 2019).
- Gidney, "How to Factor 2048 Bit RSA Integers with Less than a Million Noisy Qubits", arXiv:2505.15917, 2025.
- Webster et al., "The Pinnacle Architecture", 2026.
- Babbush et al., "Securing Elliptic Curve Cryptocurrencies against Quantum Vulnerabilities", *PRX Quantum*, 2026.
- Fowler, Mariantoni, Martinis and Cleland, "Surface Codes: Towards Practical Large-Scale Quantum Computation", *Physical Review A* 86, 2012.
- Mosca and Piani, "Quantum Threat Timeline Report 2024" and "Quantum Threat Timeline Report 2025", Global Risk Institute.
- Mosca, "Cybersecurity in an Era with Quantum Computers: Will We Be Ready?", *IEEE Security & Privacy* 16(5), 2018.
