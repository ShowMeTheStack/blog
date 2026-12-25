---
title: "FHE Parameters, Libraries, Applications and Limits"
slug: "fhe-parameters-libraries-and-limits"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to choose secure parameters for lattice-based FHE with the LWE estimator and the HomomorphicEncryption.org tables, which libraries people build on, where FHE is used today (private inference, private information retrieval, secure aggregation), and what it still costs in time, keys and bandwidth."
tags: [cryptography, fhe, ckks, bfv, lwe-estimator, rns, seal, openfhe, pir, secure-aggregation]
series: "cryptography"
series_order: 70
teaches: [crypto-fhe-parameter-selection, crypto-rns-representation, crypto-lwe-estimator, crypto-he-standard-tables, crypto-fhe-cost-security-tradeoff, crypto-fhe-libraries, crypto-private-inference, crypto-encrypted-databases, crypto-fhe-pir, crypto-secure-aggregation, crypto-fhe-performance, crypto-fhe-ciphertext-expansion, crypto-fhe-key-sizes, crypto-threshold-multikey-fhe, crypto-fhe-theory-practice-gap]
mentions: [crypto-ring-lwe, crypto-ckks, crypto-bfv, crypto-bgv, crypto-tfhe, crypto-programmable-bootstrapping, crypto-ntt, crypto-crt, crypto-paillier, crypto-order-preserving-encryption, crypto-oram, crypto-shamir-secret-sharing, crypto-core-svp, ml-kem]
prerequisites: [bgv-bfv-ckks-and-tfhe, learning-with-errors, euler-fermat-and-the-crt]
merged_from: []
---

The last two chapters built fully homomorphic encryption from the inside: noise that grows with every operation, chains of moduli, bootstrapping, and four schemes that manage the noise in different ways. A team that wants to use FHE in a product faces a different set of questions. Which ring dimension and modulus are safe? Which library should they build on? Is their problem one that FHE handles well, and what will it cost in time, memory and network traffic?

This chapter takes them in order: parameters first, because that is where security is decided, then the main libraries, four kinds of application, and the costs that remain.

**Prerequisites:** [the four FHE schemes](/bgv-bfv-ckks-and-tfhe) and their modulus chains, [Ring-LWE](/learning-with-errors#ring-lwe) and [how lattice attacks are costed](/learning-with-errors#attacks), and the [Chinese remainder theorem](/euler-fermat-and-the-crt#crt).

## Why FHE parameters are hard to choose {#knobs}

For ML-KEM, choosing parameters takes one decision. FIPS 203 offers three sizes: ML-KEM-512 for NIST security category 1, ML-KEM-768 for category 3 and ML-KEM-1024 for category 5. The user picks a category, and the standard fixes the ring, the modulus and the noise. FHE has no such menu, because the right parameters depend on the computation. A circuit with ten multiplications in sequence needs a much larger modulus than a circuit with two, and the size of the modulus decides how large the ring must be for the system to stay secure.

An FHE user sets six things:

- the **security level** $\lambda$, almost always 128 bits;
- the **plaintext modulus** $t$ (in BGV and BFV) or the **scale** $\Delta$ (in CKKS), which fix how much each slot can hold and, for CKKS, its precision;
- the **ring dimension** $N$, a power of two, so that plaintexts and ciphertexts live in $\mathbb{Z}_q[X]/(X^N+1)$;
- the **ciphertext modulus** $q$, usually a product $q_0 q_1 \cdots q_L$ of primes that each fit in a machine word, with one prime used up at each level;
- the **secret distribution**: uniform binary, ternary (coefficients in $\{-1, 0, 1\}$) or Gaussian;
- the **error distribution**, a discrete Gaussian of width $\sigma$.

These settings pull against each other. Each level of multiplicative depth spends one prime, so a deeper circuit needs a larger $q$. LWE becomes easier to attack as the modulus grows relative to the noise and the dimension, so a larger $q$ needs a larger $N$ to stay secure. A larger $N$ makes every operation slower. The usual procedure fixes $\lambda$, the two distributions and the precision first, adds up the bits of modulus the circuit needs, and then takes the smallest $N$ that keeps that modulus secure.

Here is a small example that the next sections finish. A CKKS user wants a scale of $\Delta = 2^{40}$ and two multiplications in sequence. A common layout of the chain has one 60-bit prime at the bottom, which holds the final result with room for its integer part; one 40-bit prime for each multiplication, because rescaling divides one of them away each time; and one 60-bit **special prime** that is used only inside key switching. The total is $60 + 40 + 40 + 60 = 200$ bits of modulus.

## Keeping a large modulus in small words {#rns}

A 200-bit modulus does not fit in a machine word, and big-integer arithmetic on every coefficient would be very slow. FHE libraries avoid big integers entirely.

> [!DEFINITION] Residue number system (RNS)
> Let $q = q_0 q_1 \cdots q_L$ for distinct primes $q_i$ that fit in a machine word. An integer $x$ modulo $q$ is stored as its list of residues $(x \bmod q_0, \dots, x \bmod q_L)$. By the Chinese remainder theorem this map is a ring isomorphism
> $$\mathbb{Z}_q \cong \mathbb{Z}_{q_0} \times \cdots \times \mathbb{Z}_{q_L},$$
> so additions and multiplications act on each residue separately.

A ciphertext polynomial with $N$ coefficients modulo $q$ becomes $L + 1$ polynomials whose coefficients are word-sized, one for each prime. Every homomorphic operation then splits into $L + 1$ independent jobs with no carries between them, which suits vector units and GPUs. Dropping a level removes one prime from the list; CKKS rescaling also divides by that prime, which RNS libraries carry out with a few word-sized operations per residue.

The primes are chosen with care. Each satisfies $q_i \equiv 1 \pmod{2N}$, so that $\mathbb{Z}_{q_i}$ contains a primitive $2N$-th root of unity. With that root, polynomial multiplication modulo $X^N + 1$ runs through the number-theoretic transform (NTT) in $O(N \log N)$ operations instead of the $O(N^2)$ of schoolbook multiplication.

The program below uses three toy primes, 97, 193 and 257. Each is one more than a multiple of 32, so each would support an NTT for $N = 16$. The program multiplies two numbers residue by residue and joins the result with the CRT. Like every program in this chapter it is a small model for learning; real systems use a vetted library.

```python title="rns.py"
# A big modulus q kept as residues modulo small primes (RNS), joined again with the CRT.
# A toy for learning: real FHE libraries use vetted RNS code with 50- to 60-bit primes.
from math import prod

PRIMES = [97, 193, 257]                   # each prime is 1 mod 32, as an NTT of size 16 needs
Q = prod(PRIMES)


def to_rns(x):
    return [x % p for p in PRIMES]


def from_rns(res):                        # Chinese remainder theorem
    return sum(r * (Q // p) * pow(Q // p, -1, p) for r, p in zip(res, PRIMES)) % Q


a, b = 1000000, 3000000
ra, rb = to_rns(a), to_rns(b)
rab = [x * y % p for x, y, p in zip(ra, rb, PRIMES)]       # three small multiplications
print("q =", Q, "with", Q.bit_length(), "bits; primes have", max(PRIMES).bit_length(), "bits at most")
print("a ->", ra, " b ->", rb, " a*b ->", rab)
print("CRT gives", from_rns(rab), "and a*b mod q =", a * b % Q)
assert from_rns(rab) == a * b % Q and all(p % 32 == 1 for p in PRIMES)
```

```text id="rns-out"
q = 4811297 with 23 bits; primes have 9 bits at most
a -> [27, 67, 13]  b -> [81, 8, 39]  a*b -> [53, 150, 250]
CRT gives 2358996 and a*b mod q = 2358996
```

Three multiplications of numbers below 257 gave the same product modulo the 23-bit $q$ as one big multiplication. A real library does the same with primes of up to about 60 bits, each in a 64-bit word.

<Quiz id="q1" />

## Estimating security with the LWE estimator {#estimator}

Every leading FHE scheme rests on Ring-LWE, so a parameter set is as secure as the cheapest known attack on its Ring-LWE instance. The standard tool for costing it is the **LWE estimator** of Albrecht, Player and Scott (2015), open-source software that takes the parameters of an LWE instance (dimension $n$, modulus $q$, error width $\sigma$ and the secret distribution) and costs each family of known attacks:

- the **primal attack**, which embeds the secret and the error as an unusually short vector in a lattice and finds it with BKZ lattice reduction, using sieving as the inner shortest-vector solver;
- the **dual attack**, which looks for a short vector that turns LWE samples into values that are visibly small;
- **hybrid attacks**, which combine reduction with guessing part of the secret and help most against sparse or small secrets;
- combinatorial and algebraic methods such as BKW and the Arora-Ge attack.

The estimator reports the cheapest attack, either in bits ($\log_2$ of the number of operations) or as a count of "rop", ring operations. That minimum is the security level of the parameters. Standard practice, which the tables in the next section follow, treats Ring-LWE of dimension $N$ as plain LWE of dimension $N$.

**Check every modulus in the chain.** A parameter set uses many moduli: the full product with the special prime inside key switching, then shorter products after each rescaling. Each pair $(N, q_i)$ is an LWE instance that an attacker might target, so each should be checked. In practice the largest modulus decides. At fixed $N$ and $\sigma$, a smaller modulus makes the noise relatively larger and the problem harder, so the levels lower in the chain are safer than the top one. The special prime belongs in that top modulus, because the key-switching keys are encryptions modulo the product that includes it, and an attacker can work with them.

The estimator's output can be read through one rule of thumb, the core-SVP model that the [LWE chapter](/learning-with-errors#attacks) used to cost ML-KEM.

> [!NOTE]
> **Core-SVP rule of thumb.** If the cheapest attack needs BKZ with block size $\beta$, the security level is about
> $$\lambda \approx 0.292\,\beta$$
> bits against classical computers and about $0.265\,\beta$ bits against quantum computers.

The constant 0.292 is the exponent of the fastest known classical sieve, which solves the shortest-vector problem in dimension $\beta$ in time $2^{0.292\beta + o(\beta)}$ (Becker, Ducas, Gama and Laarhoven, 2016). Quantum search speeds up sieving to about $2^{0.265\beta}$ (Laarhoven), and the HomomorphicEncryption.org standard uses that exponent for its quantum estimates. Since the block size is a property of the parameters, a set built for 128 classical bits gives about

$$
\lambda_{\text{quantum}} \approx 128 \cdot \frac{0.265}{0.292} \approx 116 \text{ bits}
$$

against a quantum attacker. FHE therefore counts as post-quantum for the same reason ML-KEM does: both rest on lattice problems for which quantum computers give only this modest speed-up. The standard also publishes separate tables for quantum security, which are a little stricter; at $N = 8192$ they allow 202 bits of modulus for 128-bit quantum security, against 218 bits for classical security.

> [!DEEPER] Going deeper
> The rule charges the whole of BKZ as one call to an SVP solver in dimension $\beta$, drops the $o(\beta)$ term, and ignores memory and the many SVP calls inside a BKZ run. The estimator models these effects more carefully and takes the best of several attacks, and its numbers move when cryptanalysis improves, so parameters at the edge of a table can lose a few bits when the estimator is updated. Use the rule to understand the estimator's output and run the estimator for the decision itself.

<Quiz id="q2" />

## The HomomorphicEncryption.org tables {#he-standard}

Running the estimator well takes expertise. In a series of workshops in 2017 and 2018 a consortium of researchers from government, industry and universities agreed on the Homomorphic Encryption Standard, whose version 1.1 appeared in November 2018 with precomputed security tables. For each ring dimension $N$ and secret distribution, a table gives the largest $\log_2 q$ that still meets a security level. The error width is fixed at

$$
\sigma = \frac{8}{\sqrt{2\pi}} \approx 3.2 .
$$

For 128-bit classical security and a ternary secret, the limits are these.

| Ring dimension $N$ | Largest $\log_2 q$ |
|---|---|
| 1024 | 27 |
| 2048 | 54 |
| 4096 | 109 |
| 8192 | 218 |
| 16384 | 438 |
| 32768 | 881 |

![A staircase chart with ring dimension N on the horizontal axis, 1024, 2048, 4096, 8192, 16384 and 32768, and the largest log2 q on a doubling vertical scale. The bars rise from 27 bits through 54, 109, 218 and 438 to 881 bits, each about twice the one before. The region above the staircase is shaded and labelled insecure at 128 bits. A dashed line at 200 bits, labelled a 200-bit chain, runs above the N = 4096 bar and below the top of the N = 8192 bar.](figures/he-table.svg)

*Figure 1. The 128-bit limits for a ternary secret. A modulus of 200 bits is secure at N = 8192 and insecure at N = 4096.*

The bound grows in proportion to $N$, at about 0.027 bits of modulus per dimension. The program below looks up the smallest $N$ for a chain and shows how much CKKS depth each row allows under the layout of the [first section](#knobs): two 60-bit end primes and one 40-bit prime per level.

```python title="he_table.py"
# Smallest ring dimension N for a total modulus of log2 q bits at 128-bit classical security,
# ternary secret and error width sigma = 3.2 (HomomorphicEncryption.org standard v1.1, Table 1).
from math import pi, sqrt

MAX_LOGQ = {1024: 27, 2048: 54, 4096: 109, 8192: 218, 16384: 438, 32768: 881}


def min_n(logq):
    for n, cap in MAX_LOGQ.items():
        if logq <= cap:
            return n
    raise ValueError("no row of the table covers this modulus")


def depth(n, scale=40, ends=120):         # 40-bit rescaling primes between two 60-bit primes
    d = (MAX_LOGQ[n] - ends) // scale
    return d if d >= 0 else "none"


print(f"sigma = 8 / sqrt(2 pi) = {8 / sqrt(2 * pi):.3f}")
print(f"quantum: 128 * 0.265 / 0.292 = {128 * 0.265 / 0.292:.1f} bits")
for n, cap in MAX_LOGQ.items():
    print(f"N = {n:5d}: log2 q <= {cap:3d} ({cap / n:.4f} per dimension), depth {depth(n)}")
chain = [60, 40, 40, 60]
print("chain", chain, "=", sum(chain), "bits -> N =", min_n(sum(chain)))
```

```text id="he-table-out"
sigma = 8 / sqrt(2 pi) = 3.192
quantum: 128 * 0.265 / 0.292 = 116.2 bits
N =  1024: log2 q <=  27 (0.0264 per dimension), depth none
N =  2048: log2 q <=  54 (0.0264 per dimension), depth none
N =  4096: log2 q <= 109 (0.0266 per dimension), depth none
N =  8192: log2 q <= 218 (0.0266 per dimension), depth 2
N = 16384: log2 q <= 438 (0.0267 per dimension), depth 7
N = 32768: log2 q <= 881 (0.0269 per dimension), depth 19
chain [60, 40, 40, 60] = 200 bits -> N = 8192
```

The example chain of 200 bits needs $N = 8192$. At $N = 4096$ it would exceed the 109-bit limit by far, and the system would be far below 128-bit security although nothing in the code would look wrong.

The tables come with rules that are easy to break:

1. **The table gives a minimum dimension.** Choose the row whose bound covers the whole modulus, special prime included. A smaller $N$ at the same $\log_2 q$ is insecure.
2. **It covers only the distributions it lists.** A sparse secret, with few nonzero coefficients (popular because it speeds up bootstrapping), or narrower noise needs its own estimator run.
3. **Staying with the published sets is strongly advised.** Every deviation is a new security analysis.
4. **A claim of "128-bit FHE" means little on its own.** Without $N$, $q$, the secret distribution and $\sigma$, nobody can check it.

<Quiz id="q3" />

## Trading cost against security {#tradeoffs}

The ring dimension is the largest single factor in performance. Doubling $N$ doubles the number of coefficients in every polynomial, and with the NTT a multiplication costs about $N \log N$, so each operation becomes a little more than twice as expensive. In exchange the table allows about twice the modulus, which buys more than twice the depth: 2, 7 and 19 levels at $N$ = 8192, 16384 and 32768 in the layout above. Encrypted machine-learning models usually need that depth and run at $N = 16384$ or $32768$, with ciphertexts of one or two megabytes and single operations taking tens to hundreds of milliseconds.

When the parameters come out too large, there are four levers:

- **Use less depth.** A shallower circuit or a lower-degree polynomial approximation lets a smaller $N$ suffice.
- **Change the distributions.** A sparser secret or narrower noise leaves more room for computation but less security margin, and the estimator must be run again.
- **Make each operation cheaper.** Every serious library already uses RNS and the NTT for this.
- **Bootstrap.** [Bootstrapping](/homomorphic-encryption-and-bootstrapping) refreshes a ciphertext so a fixed chain supports any depth, at a large cost per refresh.

## The main libraries {#libraries}

Very few teams implement FHE themselves; they choose a library and its recommended parameters. Four open-source projects cover most use.

**Microsoft SEAL** is a C++ library from Microsoft Research that implements BFV, BGV and CKKS. It has an official .NET wrapper, and Python users reach it through third-party bindings. SEAL builds the standard's tables into its API: a helper such as `CoeffModulus::BFVDefault` returns a modulus chain that meets the standard for a chosen ring dimension and security level. It is often described as the most widely used FHE library. Beyond Microsoft Research projects, SEAL runs inside Password Monitor in Microsoft Edge, which since Edge 88 in 2021 checks the browser's saved passwords against lists of leaked credentials without revealing them to the server, using a labelled private set intersection protocol built on homomorphic encryption. SEAL has no Boolean scheme of the FHEW or TFHE kind.

**OpenFHE** is a community C++ library and the successor of PALISADE, designed with input from the developers of HElib and HEAAN and described in a 2022 paper. It aims at breadth: BGV, BFV and CKKS, plus a module called BinFHE for Boolean schemes of the FHEW and TFHE kind, and scheme switching between CKKS and FHEW. That makes it the natural choice when a computation mixes arithmetic on numbers with comparisons or other bit-level logic, and it is generally regarded as the most complete feature set available.

**Lattigo** is a library in pure Go for BFV, BGV and CKKS, including multiparty versions of the schemes. It started at EPFL in 2019 and has been maintained by Tune Insight since 2021. With no native dependencies it builds anywhere Go does, which suits data analytics and portable research code.

**Concrete** is Zama's compiler for TFHE, built on Zama's Rust library TFHE-rs. A programmer writes a Python function on small integers, and Concrete turns it into a TFHE circuit in which every nonlinear operation is a programmable bootstrap. **Concrete-ML** goes one step further and compiles ordinary machine-learning models, quantised to small integers, choosing the parameters itself. For a Python user who does not want to think about moduli it is the easiest entry point.

![Four stacked cards, one per library. Microsoft SEAL: C++ with an official .NET wrapper; schemes BFV, BGV and CKKS; best for arithmetic on numbers and vectors. OpenFHE: C++, successor of PALISADE; schemes BGV, BFV, CKKS and BinFHE (FHEW, TFHE); best for arithmetic mixed with bit-level logic. Lattigo: pure Go with no native code; BFV, BGV and CKKS with multiparty versions; best for portable code and multiparty use. Concrete and Concrete-ML: a Python front end on TFHE-rs in Rust; TFHE with programmable bootstrapping; best for machine-learning users who want parameters chosen for them.](figures/libraries.svg)

*Figure 2. Four libraries, the languages they are written in, the schemes they implement and the work each suits best.*

The Python packages for these libraries are front ends: the polynomial arithmetic runs in the native C++ or Rust core. The NumPy models in this chapter only show how the schemes work.

Standards bodies are catching up with the libraries. ISO/IEC is preparing a multi-part standard for fully homomorphic encryption, ISO/IEC 28033. As of September 2026 its Part 4, on schemes of the FHEW and TFHE kind built on lookup tables, had reached the final draft stage, while Parts 1 and 2 were still draft international standards.

<Quiz id="q4" />

## Private machine-learning inference {#inference}

FHE fits best where the data is sensitive and the computation is heavy enough that the data owner wants someone else to run it. The leading example is **private inference**: the client encrypts its input, the server evaluates its model on the ciphertext, and the client decrypts the prediction. The server sees neither the input nor the answer, and the client learns only the prediction.

CKKS suits this well. Inputs and outputs are real numbers, a trained model has a fixed depth known in advance, and a small approximation error in the result is acceptable. The first published demonstration was CryptoNets (Gilad-Bachrach, Dowlin, Laine, Lauter, Naehrig and Wernsing, 2016), which ran a small convolutional network for handwritten digits (the MNIST data set) under a leveled homomorphic scheme. It reached about 99% accuracy, took about 250 seconds for one batch of predictions, and with batching reached about 59,000 predictions per hour. Since then CKKS systems have run logistic regression, support vector machines, ensembles of decision trees and small transformers.

The obstacle is that the functions networks rely on, such as ReLU, which returns $\max(0, x)$, and softmax, are not polynomials. CryptoNets replaced ReLU by squaring, $x \mapsto x^2$, and trained the network with that activation. The other option is to approximate ReLU by a polynomial on a fixed interval. The program below fits polynomials of rising degree to ReLU on $[-4, 4]$ and reports the worst error and the multiplicative depth, since a polynomial of degree $d$ needs at least $\lceil \log_2 d \rceil$ levels.

<details><summary>Full program</summary>

```python title="relu_fit.py"
# Polynomials standing in for ReLU on [-4, 4]: least-squares fits of rising degree, and what
# happens to an input outside the range. Each squaring costs one level of multiplicative depth.
import numpy as np
from numpy.polynomial import Chebyshev

x = np.linspace(-4, 4, 8001)
relu = np.maximum(x, 0)
for deg in (2, 4, 8, 16):
    p = Chebyshev.fit(x, relu, deg)
    err = np.abs(p(x) - relu).max()
    depth = int(np.ceil(np.log2(deg)))
    print(f"degree {deg:2d}: max error on [-4, 4] = {err:.3f}, depth {depth}, p(6) = {p(6.0):9.1f}")
```

</details>

```text id="relu-out"
degree  2: max error on [-4, 4] = 0.375, depth 1, p(6) =       7.6
degree  4: max error on [-4, 4] = 0.234, depth 2, p(6) =       2.3
degree  8: max error on [-4, 4] = 0.135, depth 3, p(6) =     -44.2
degree 16: max error on [-4, 4] = 0.073, depth 4, p(6) =  -29792.8
```

Each doubling of the degree costs one more level and only roughly halves the error. Outside the interval the fit is useless: at $x = 6$, where ReLU gives 6, the degree-16 polynomial gives a large negative number. The server cannot see the values, so inputs are normalised to stay inside the interval, and networks are usually trained with the approximation in place.

TFHE takes the other route. Programmable bootstrapping evaluates any function of a small integer exactly, as a lookup table, while it refreshes the noise. Concrete-ML quantises a network to small integers and evaluates every activation this way, trading CKKS's cheap batched arithmetic for exact nonlinear functions.

## Encrypted databases {#databases}

The dream of an encrypted database is simple: rows are stored under the owner's key, and the provider answers filters, aggregates and joins without ever seeing the data. An early and influential system was CryptDB (Popa, Redfield, Zeldovich and Balakrishnan, 2011). It wrapped each column in layers of encryption, like an onion, and peeled off only as much as a query required: Paillier encryption for sums, deterministic encryption for equality tests, and order-preserving encryption (OPE) for range queries.

CryptDB is not FHE. Deterministic and order-preserving encryption deliberately leak equality and order, and that leakage proved dangerous. Naveed, Kamara and Wright (2015) showed that an attacker with public background statistics could recover much of a deterministically or order-preservingly encrypted column, such as patients' ages or diagnoses, from realistic hospital records.

FHE removes that leakage for the parts of a query that are polynomials. A filter becomes an encrypted equality test and an aggregate becomes a sum. Joins and group-by queries do not fit, because the size of their output depends on the data. Even a pure FHE design leaks which records a query touches unless every query touches every record or the design adds ORAM-like techniques. Real systems therefore combine FHE with ORAM or with [secret-sharing MPC](/secret-sharing-based-mpc-and-spdz). The area is active research. Encrypted databases are unlikely to replace ordinary ones, but they are worth their cost in regulated niches such as medical and financial data.

<Quiz id="q5" />

## Private information retrieval {#pir}

> [!DEFINITION] Private information retrieval (PIR)
> A client retrieves item $i$ from a database held by a server, and the server learns nothing about $i$.

The trivial solution downloads the whole database. Homomorphic encryption does much better, an idea that goes back to the single-server PIR of Kushilevitz and Ostrovsky (1997). The client encrypts a one-hot selector $\mathbf{e}_i$, a vector with a 1 in position $i$ and 0 elsewhere, and the server computes

$$
\mathsf{Enc}(\langle \mathbf{e}_i, \mathbf{DB} \rangle) = \sum_j \mathrm{DB}_j \cdot \mathsf{Enc}(e_{i,j}),
$$

which encrypts exactly $\mathrm{DB}_i$. The server only multiplies ciphertexts by public numbers and adds them, so an additively homomorphic scheme is enough. Sent naively, the selector is as long as the database. Arranging the $n$ records as a $\sqrt{n} \times \sqrt{n}$ grid fixes that: the client sends an encrypted selector for the row, the server returns the selected row as $\sqrt{n}$ ciphertexts, one for each column, and the client decrypts the one it wants. Communication falls to about $2\sqrt{n}$ ciphertexts.

![A ten by ten grid of database records, rows and columns numbered 0 to 9, with row 4 highlighted and the cell in column 6 of that row dark. Left of the grid, a column headed Enc(selector) holds an encrypted 0 in every row except an encrypted 1 in row 4. An arrow leads down to a row of ten boxes labelled Enc(row 4), the encrypted records of row 4 sent back. Notes: the client keeps column 6; 10 ciphertexts up, 10 down, for 100 records.](figures/pir-grid.svg)

*Figure 3. PIR on a grid. Ten encrypted selector bits go up and ten encrypted records come back, for a table of 100 records.*

The program builds the scheme from secret-key LWE, as in [Regev's encryption](/learning-with-errors#regev-encryption), with a tiny and insecure dimension so that it runs instantly.

```python title="pir.py"
# Toy private information retrieval: the client gets one row of a 10 x 10 table and the
# server cannot tell which. Secret-key LWE with tiny, insecure parameters: for learning only.
import numpy as np

rng = np.random.default_rng(2026)                     # fixed seed, so every run is the same
n, q, t, SIDE = 32, 2**32, 256, 10                    # LWE dimension, moduli, grid side
U, DELTA = np.uint64, np.uint64(2**32 // 256)         # uint64 wraps mod 2^64, a multiple of q
DB = rng.integers(0, t, size=(SIDE, SIDE), dtype=U)   # 100 one-byte records, row by row
s = rng.integers(0, q, size=n, dtype=U)               # the client's secret key


def encrypt(bits):                                    # one LWE ciphertext (a, b) per bit
    A = rng.integers(0, q, size=(len(bits), n), dtype=U)
    e = (rng.integers(-4, 5, size=len(bits)) % q).astype(U)
    return A, (A @ s + e + DELTA * bits) % U(q)


want = 46                                             # record 46 sits in row 4, column 6
A, b = encrypt((np.arange(SIDE) == want // SIDE).astype(U))   # encrypted one-hot row selector
ansA, ansb = DB.T @ A % U(q), DB.T @ b % U(q)         # server: column c gets sum_r DB[r][c] Enc(sel_r)
row = ((ansb - ansA @ s) % U(q) + DELTA // U(2)) // DELTA % U(t)  # client decrypts and rounds
print("row 4 of the table:", DB[want // SIDE].tolist())
print("client decrypted:  ", row.tolist())
print("record 46 =", int(row[want % SIDE]), "| upload", SIDE, "ciphertexts, download", SIDE)
assert (row == DB[want // SIDE]).all()
```

```text id="pir-out"
row 4 of the table: [218, 134, 23, 110, 69, 169, 212, 3, 119, 114]
client decrypted:   [218, 134, 23, 110, 69, 169, 212, 3, 119, 114]
record 46 = 212 | upload 10 ciphertexts, download 10
```

Decryption works because the noise stays small. Each selector ciphertext carries an error between $-4$ and $4$, and the server multiplies by records of at most 255 and adds ten terms, so the error in each answer is at most $10 \cdot 255 \cdot 4 = 10200$. That is far below half the spacing between encoded values, $\Delta / 2 = 2^{23}$, so rounding recovers every record. For a million records the grid is $1000 \times 1000$ and the client exchanges 2000 ciphertexts instead of downloading everything. The server still reads every record for every query, because skipping one would tell it something about $i$; that linear work is the price of PIR. Deployed schemes also pack many selector bits into one ring ciphertext, since each ciphertext is far larger than a record.

PIR is FHE's clearest success in consumer products. Apple's Live Caller ID Lookup, introduced with iOS 18, lets a phone ask a server about an incoming number with BFV-based PIR and post-quantum 128-bit parameters. It uses Swift Homomorphic Encryption, the open-source package Apple announced in July 2024. Apple's Enhanced Visual Search, which recognises landmarks in photos, goes further: it uses a BFV-based private nearest-neighbour search (Apple's Wally protocol, 2024), with PIR only for fetching metadata. It is a similarity search, so the server compares an encrypted query against many entries rather than fetching one index.

<Quiz id="q6" />

## Secure aggregation for federated learning {#aggregation}

In federated learning, phones train a shared model on their own data and send only model updates to a server, which averages them. The updates are less private than they look, because gradients can leak details of the training data. **Secure aggregation** fixes this: the server learns only the sum of the updates. Homomorphic encryption gives one way to do it. Clients encrypt their updates under a key that no single party holds (a Paillier key, or a BFV key generated jointly), the server adds the ciphertexts, and only the total is decrypted.

Google's Gboard keyboard, which trains next-word prediction this way, runs secure aggregation at scale without homomorphic encryption. The protocol of Bonawitz and colleagues (2017) uses masks that cancel in the sum. Every pair of clients agrees on a shared seed. Of the two, one adds a pseudorandom mask derived from the seed to its update and the other subtracts the same mask. Each masked update looks random, and all masks vanish when the server adds them up. Shamir shares of the seeds, given to the other clients, let the server remove the masks of clients that drop out mid-round, which is the part that makes the real protocol hard. The program shows the cancelling, using SHA-256 in place of a seeded generator.

<details><summary>Full program, with its output</summary>

```python title="secagg.py"
# Secure aggregation with pairwise masks: the server learns the sum of the updates and nothing
# else. A toy for learning; deployed protocols add key agreement and recovery from dropouts.
import hashlib

M = 2**16                                        # updates and masks are numbers modulo 2^16
updates = {"ana": 120, "ben": 45, "chen": 300, "dev": 7}


def mask(u, v):                                  # stands in for a PRG keyed by a secret u and v share
    seed = hashlib.sha256(f"pair:{min(u, v)}:{max(u, v)}".encode()).digest()
    return int.from_bytes(seed[:2], "big")


masked = {}
for u, x in updates.items():                     # the smaller name adds the mask, the larger subtracts it
    total = x + sum(mask(u, v) for v in updates if u < v) - sum(mask(u, v) for v in updates if u > v)
    masked[u] = total % M
print("server sees:", masked)
print("sum of what it sees, mod 2^16:", sum(masked.values()) % M)
print("true sum of the updates:     ", sum(updates.values()))
assert sum(masked.values()) % M == sum(updates.values())
```

```text id="secagg-out"
server sees: {'ana': 18889, 'ben': 3590, 'chen': 53635, 'dev': 55430}
sum of what it sees, mod 2^16: 472
true sum of the updates:      472
```

</details>

Each masked value is unrelated to the update behind it, yet the four add up to the true total of 472. Masks cost almost nothing to compute, which is why the deployed system prefers them.

<Quiz id="q7" />

## How much slower is FHE? {#performance}

Speed is the first limit. Suppose, as round numbers, that one CKKS multiplication with relinearisation at $N = 16384$ takes 50 ms on one CPU core and that multiplying two doubles in the clear takes 0.5 ns. Published single-core measurements for that multiplication are in the tens of milliseconds and depend on the level, the library and the number of threads, so take the result as an order of magnitude:

$$
\frac{50\ \text{ms}}{0.5\ \text{ns}} = \frac{5 \times 10^{-2}}{5 \times 10^{-10}} = 10^{8} .
$$

Batching changes the picture. One ciphertext at $N = 16384$ packs $N/2 = 8192$ slots, so one ciphertext multiplication performs 8192 slot multiplications, and the slowdown per slot is

$$
\frac{10^8}{8192} \approx 12207 \approx 1.2 \times 10^4 .
$$

A quoted slowdown is meaningless until it says whether it counts per ciphertext or per slot. Work that cannot be batched, such as a long chain of dependent operations or bit-by-bit logic in TFHE, keeps most of the larger gap.

![A bar chart on a logarithmic time axis with marks at 1 ns, 1 µs, 1 ms and 1 s. Three horizontal bars: a plaintext double multiplication at 0.5 ns, a CKKS multiplication counted per slot at 6.1 µs, and a whole CKKS ciphertext multiplication at 50 ms. Notes under the axis: per ciphertext against plaintext is a factor of 10⁸, and per ciphertext against per slot is the 8192 slots.](figures/slowdown.svg)

*Figure 4. The same CKKS multiplication counted per ciphertext and per slot, against one plaintext multiplication.*

Hardware is the main hope for closing the gap. GPUs already help, and dedicated accelerators are being built. DARPA's DPRIVE programme, whose hardware teams began work in 2021, set the goal of bringing FHE computation to within a factor of 10 of computing on plaintext, and Intel's HERACLES chip is Intel's design for it. Results reported so far are large speedups over a CPU, yet still orders of magnitude slower than plaintext, and FHE should be expected to stay that way for the foreseeable future.

## Ciphertexts, keys and bandwidth {#sizes}

Size is the second limit. A CKKS or BFV ciphertext is two polynomials with $N$ coefficients modulo $q$. At $N = 16384$ with the full 438-bit modulus of the table,

$$
2 \cdot 16384 \cdot 438 = 14352384 \text{ bits},
$$

which is 1,794,048 bytes. That is 1.79 MB in decimal units or 1.71 MiB in binary ones; a size should always say which. A library stores each residue in its own 64-bit word, so the buffer in memory is a little larger, and a fresh ciphertext leaves out the special prime.

> [!DEFINITION] Expansion factor
> The expansion factor of an encryption scheme is the number of ciphertext bytes divided by the number of plaintext bytes they carry.

A fully packed CKKS ciphertext holds $N/2$ doubles of 8 bytes, so

$$
\text{expansion} = \frac{2N \log_2 q / 8}{(N/2) \cdot 8} = \frac{\log_2 q}{16},
$$

independent of $N$. For the 438-bit modulus that is about 27, roughly thirty times the size of the raw doubles. A ciphertext that carries a single double is more than 200,000 times its size. The program also models the evaluation keys.

<details><summary>Full program</summary>

```python title="sizes.py"
# Sizes and costs for CKKS at N = 16384 with a 438-bit modulus, worked out from first principles.
N, LOGQ = 16384, 438
SLOTS = N // 2
ct_bits = 2 * N * LOGQ                       # two polynomials of N coefficients, log2 q bits each
ct = ct_bits // 8
print(f"ciphertext: {ct_bits} bits = {ct} bytes = {ct / 1e6:.2f} MB = {ct / 2**20:.2f} MiB")
print(f"in 64-bit words, 8 residues per coefficient: {2 * N * 8 * 8 / 2**20:.0f} MiB")
print(f"fresh, with a seed instead of the uniform polynomial: {ct / 2e6:.2f} MB")
packed = SLOTS * 8                           # 8192 doubles of 8 bytes
print(f"expansion: {ct / packed:.1f}x when packed, {ct // 8}x for a single double")

mult, plain = 50e-3, 0.5e-9                  # assumed round numbers: one CKKS multiply, one double multiply
print(f"slowdown: {mult / plain:.0f} per ciphertext, {mult / plain / SLOTS:.0f} per slot")

DATA, ALL = 8, 9                             # residues of the data modulus, plus one special prime
ksk = DATA * 2 * N * ALL * 8                 # one key-switching key: 8 pairs of polynomials mod 9 primes
keys = 1 + 2 * 13                            # relinearisation plus rotations by +-1, +-2, ..., +-4096
print(f"one key-switching key: {ksk / 1e6:.1f} MB; {keys} keys: {keys * ksk / 1e6:.0f} MB per user")
print(f"1000 users: {1000 * keys * ksk / 1e9:.0f} GB of evaluation keys on the server")
```

</details>

```text id="sizes-out"
ciphertext: 14352384 bits = 1794048 bytes = 1.79 MB = 1.71 MiB
in 64-bit words, 8 residues per coefficient: 2 MiB
fresh, with a seed instead of the uniform polynomial: 0.90 MB
expansion: 27.4x when packed, 224256x for a single double
slowdown: 100000000 per ciphertext, 12207 per slot
one key-switching key: 18.9 MB; 27 keys: 510 MB per user
1000 users: 510 GB of evaluation keys on the server
```

**Shrinking what is sent.** Three tricks reduce the traffic. Switching a result down to the lowest level before sending it leaves fewer residues. Filling every slot spreads the cost over the most data. In a fresh ciphertext one of the two polynomials is uniformly random, so the sender can send a short seed from which the receiver regenerates it, halving the size to 0.90 MB. These tricks soften the cost without removing it: an encrypted statistic computed once a day is easy to afford, while encrypted live video is out of reach today.

**Keys.** An FHE key set has a public key and a secret key like any public-key scheme, plus **evaluation keys**: a relinearisation key for multiplication and one rotation key for each rotation amount the server needs. Each evaluation key is a key-switching key, in the model above one pair of polynomials for each of the 8 residues of the data modulus, each modulo all 9 primes including the special one, which comes to 18.9 MB. With rotations by every power of two in both directions, a single user's set is about half a gigabyte, and bootstrapping parameters can push key sets into gigabytes. Libraries shrink these keys by splitting the modulus into fewer, larger digits, at the price of a larger special modulus.

The server must hold every user's evaluation keys, because each client has its own secret key. Storage therefore grows with the number of tenants rather than the number of requests, and at a thousand users the model above needs about half a terabyte of keys before it stores any data. That is the hidden cost of multi-tenant FHE services.

**Threshold and multi-key FHE.** Sometimes no single party should be able to decrypt. In **threshold FHE** the secret key is shared among several parties, who must cooperate to decrypt a result. In **multi-key FHE** each user keeps her own key, the server computes on ciphertexts under different keys, and all the users involved take part in decryption (Asharov and coauthors, and López-Alt, Tromer and Vaikuntanathan, both 2012). Lattigo ships multiparty versions of its schemes. Both remain active research and add protocol rounds and computation to an already expensive system.

<Quiz id="q8" />

## What theory promises and practice delivers {#gap}

In principle, bootstrapped FHE evaluates any polynomial-time function on encrypted data. In practice only some circuits run efficiently: linear algebra, low-depth polynomials and structured computations whose data fits the slot layout. The security proofs reduce to Ring-LWE, but the concrete parameters come from estimator heuristics that go beyond what the proofs say. Applications still need hand tuning of slot layouts, rotations and modulus chains, which is why compilers such as Concrete matter as much as faster arithmetic.

Compilers that choose parameters and layouts, accelerators and standards are all narrowing the gap. Small machine-learning models already run encrypted on a laptop. Whether FHE becomes an everyday tool of cloud computing is still an open question.

## A last exercise: sizing an encrypted scoring service {#exercise}

A bank wants to score loan applications with a CKKS model. Each application has 30 features, which the bank pads to 32 slots so that rotations by powers of two can sum them. The scoring circuit has multiplicative depth 3, and the bank uses the chain layout of this chapter: $\Delta = 2^{40}$, two 60-bit end primes and one 40-bit prime per level. Find the smallest secure ring dimension at 128 bits with a ternary secret, the number of applications one ciphertext carries, and the upload per application, counting the whole modulus.

> [!SOLUTION] Show solution
> 1. The chain has $60 + 3 \cdot 40 + 60 = 240$ bits.
> 2. The table allows 218 bits at $N = 8192$ and 438 at $N = 16384$. Since $240 > 218$, the smallest secure dimension is $N = 16384$.
> 3. A ciphertext has $N / 2 = 8192$ slots, so it carries $8192 / 32 = 256$ applications.
> 4. Its size is
> $$\frac{2 \cdot 16384 \cdot 240}{8} = 983040 \text{ bytes},$$
> about 0.98 MB.
> 5. Per application that is $983040 / 256 = 3840$ bytes. The 30 features as raw doubles take $30 \cdot 8 = 240$ bytes, so the expansion is $3840 / 240 = 16$. Counting the two padding slots as data gives $3840 / 256 = 15$, which is the formula's $\log_2 q / 16 = 240 / 16$.

The next chapter turns from computing on hidden data to agreeing on public data: [hash chains, Merkle trees and proof of work](/hash-chains-merkle-trees-and-proof-of-work), the building blocks of blockchains.
