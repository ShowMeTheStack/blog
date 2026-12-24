---
title: "What Makes a Problem Hard"
slug: "what-makes-a-problem-hard"
date: "2026-12-24"
updated: "2026-12-24"
description: "How computer scientists measure difficulty: counting steps, Big-O notation, the gap between polynomial and exponential time, P, NP and NP-completeness, and why factoring and discrete logarithms, the problems public-key cryptography stands on, are believed hard for ordinary computers but not for quantum ones."
tags: [quantum-computing, complexity, big-o, p-vs-np, np-completeness, factoring, discrete-logarithm, one-way-functions]
series: "quantum-computing"
series_order: 3
teaches: [qc-step-counting, qc-big-o, qc-polynomial-vs-exponential, qc-p-and-np, qc-np-completeness, qc-factoring-hardness, qc-discrete-log-hardness, qc-one-way-functions]
mentions: [qc-extended-church-turing-thesis, karatsuba-multiplication, cook-levin-theorem, general-number-field-sieve, qc-bqp, qc-shor-algorithm, post-quantum-cryptography]
prerequisites: [from-transistors-to-turing-machines, information-is-physical]
merged_from: []
---

Much of the interest in quantum computers comes from a short list of problems that ordinary computers are believed to find hopelessly slow. Factoring a large number into primes is the most famous of them, because the security of RSA depends on it. A claim such as "a quantum computer factors quickly" means nothing until we can say what "quickly" and "hard" mean, and we have to say it in a way that does not depend on this year's processors.

This chapter builds that vocabulary from scratch. It counts the steps an algorithm takes, introduces Big-O notation, separates polynomial from exponential growth, defines the classes P and NP, and then looks closely at factoring and the discrete logarithm. It ends with one-way functions, the idea that public-key cryptography rests on, and with the reason a quantum computer threatens it.

**Prerequisites:** circuits made of logic gates from [Information is physical](/information-is-physical), and Turing machines and the extended Church-Turing thesis from [From transistors to Turing machines](/from-transistors-to-turing-machines).

## Counting steps {#counting-steps}

Timing a program with a stopwatch measures the program and the machine together. The same code runs ten times faster on a newer laptop, yet the algorithm has not improved. To compare algorithms themselves, we count the elementary operations they perform and ask how that count grows with the size of the input.

> [!DEFINITION] Input size and running time
> The **input size** $n$ is the number of symbols needed to write the input down: bits for a number, digits for a decimal number, entries for a list. The **worst-case running time** $T(n)$ is the largest number of steps the algorithm takes on any input of size $n$.

Which operations count as a single step is a matter of choice. The usual candidates are a word addition, a comparison and a memory read. The previous chapter showed that circuits, Turing machines and ordinary computers can simulate one another with at most a polynomial slowdown, so changing the convention multiplies $T(n)$ by a constant or raises it to a fixed power. That is why the notation of the [next section](#big-o) deliberately ignores such details.

The worst case is the standard because it is a guarantee: no input of size $n$ takes longer. An average depends on which inputs are likely, and an attacker or an unlucky user can pick the bad ones.

**Linear search.** Suppose we look for a number $x$ in an unsorted list of $n$ numbers by checking the entries one at a time. Count one step to set the index $i$ to 0, then three steps per entry (test $i < n$, compare entry $i$ with $x$, add 1 to $i$), and one final test that fails. If $x$ is absent,

$$
T(n) = 1 + 3n + 1 = 3n + 2 .
$$

If $x$ is absent or sits in the last place, the search compares $x$ with all $n$ entries, and no cleverness helps: an entry we skip might be the one we want.

**Binary search.** If the list is sorted, we can do far better. Compare $x$ with the middle entry. If $x$ is smaller, it can only be in the left half; if larger, only in the right half. One comparison throws away half of the list. After $k$ comparisons about $n/2^k$ entries remain, and the search ends when one entry is left:

$$
\frac{n}{2^k} = 1 \quad\Longrightarrow\quad k = \log_2 n .
$$

Rounding carefully, binary search needs at most $\lfloor \log_2 n \rfloor + 1$ comparisons, where each comparison tells us whether $x$ is smaller than, equal to or larger than the entry. Figure 1 shows a list of 16 entries: the part still in play shrinks from 16 to 8, 4, 2 and 1, and the fifth comparison settles the question, as $\lfloor \log_2 16 \rfloor + 1 = 5$ predicts.

![Five rows of the same sorted list of 16 numbers, 3, 7, 12 up to 85. In each row the part of the list still being searched is shaded and the middle entry compared with 3 is outlined: 41, then 21, 12, 7, and finally 3, which is found. The shaded part has 16, 8, 4, 2 and 1 entries.](figures/binary-search.svg)

*Figure 1. Binary search for 3 in 16 sorted entries. Each comparison keeps one half of what remains.*

The program below counts both. Binary search reads its list through a function, so the billion-entry list never has to exist in memory; searching for a number smaller than every entry forces the longest path.

```python title="search.py"
# Count the steps of linear search and the comparisons of binary search.
def linear(a, x):                    # returns (index or -1, steps)
    steps, i = 1, 0                  # setting i = 0 is one step
    while True:
        steps += 1                   # the loop test i < n
        if i >= len(a):
            return -1, steps
        steps += 1                   # compare a[i] with x
        if a[i] == x:
            return i, steps
        steps, i = steps + 1, i + 1  # add 1 to i

def binary(get, n, x):               # get(i) reads entry i of a sorted list
    lo, hi, probes = 0, n, 0
    while lo < hi:
        mid = (lo + hi) // 2
        probes += 1                  # one three-way comparison of x with get(mid)
        if get(mid) == x:
            return mid, probes
        lo, hi = (mid + 1, hi) if get(mid) < x else (lo, mid)
    return -1, probes
for n in (10, 100, 1000):
    print(f"linear, n = {n}, x absent: {linear(list(range(n)), -1)[1]} steps")
for n in (1000, 10**6, 10**9):       # entry i is 2*i; x = -1 is smaller than all
    print(f"binary, n = {n}: {binary(lambda i: 2 * i, n, -1)[1]} comparisons")
```

```text output-of="search"
linear, n = 10, x absent: 32 steps
linear, n = 100, x absent: 302 steps
linear, n = 1000, x absent: 3002 steps
binary, n = 1000: 10 comparisons
binary, n = 1000000: 20 comparisons
binary, n = 1000000000: 30 comparisons
```

For a billion entries, linear search may need $10^9$ comparisons and binary search needs 30. The gap is not a fixed factor. At a thousand entries linear search makes 100 times as many comparisons, and at a billion entries about $3 \times 10^7$ times as many, and the ratio keeps growing with $n$. That is the sense in which binary search is a better algorithm, as opposed to a faster machine. It has one requirement that is easy to forget: the list must be sorted.

**Multiplying numbers.** The method taught in school multiplies two $n$-digit numbers by multiplying every digit of one by every digit of the other, which is $n \times n = n^2$ single-digit products, and then adds up roughly as many partial results. So $T(n) \approx 2n^2$. For centuries this was assumed to be the best possible.

In 1960 Anatoly Karatsuba, then a student in Moscow, found a shortcut. Split each number into a high half and a low half of $m = n/2$ digits, $x = x_1 10^m + x_0$ and $y = y_1 10^m + y_0$. The product needs the middle term $x_1 y_0 + x_0 y_1$, and Karatsuba noticed that it can be had from one extra product instead of two:

$$
\begin{aligned}
xy &= x_1y_1\,10^{2m}\\
&\quad + (x_1y_0 + x_0y_1)\,10^m + x_0y_0,\\
x_1y_0 + x_0y_1 &= x_1y_1 + x_0y_0\\
&\quad + (x_0 - x_1)(y_1 - y_0).
\end{aligned}
$$

Three half-size products replace four, and applying the trick again inside each of them gives about $n^{\log_2 3} \approx n^{1.585}$ digit products. The program counts them and checks both methods against Python's built-in multiplication.

```python title="multiply.py"
# Count single-digit multiplications: schoolbook versus Karatsuba.
def school(x, y, n):                 # n-digit numbers, every digit times every digit
    a, b = str(x).zfill(n)[::-1], str(y).zfill(n)[::-1]
    col = [0] * (2 * n)
    for i in range(n):
        for j in range(n):
            col[i + j] += int(a[i]) * int(b[j])
    return sum(c * 10**k for k, c in enumerate(col)), n * n

def kara(x, y, n):                   # n is a power of two
    if n == 1:
        return x * y, 1
    m = n // 2
    (x1, x0), (y1, y0) = divmod(x, 10**m), divmod(y, 10**m)
    hi, c1 = kara(x1, y1, m)
    lo, c2 = kara(x0, y0, m)
    mid, c3 = kara(abs(x0 - x1), abs(y1 - y0), m)
    sign = 1 if (x0 >= x1) == (y1 >= y0) else -1     # sign of (x0-x1)(y1-y0)
    return hi * 10**(2*m) + (hi + lo + sign * mid) * 10**m + lo, c1 + c2 + c3

for n in (2, 16, 128, 1024):
    x, y = 7**(3*n) % 10**n, 3**(5*n) % 10**n    # two n-digit test numbers
    (p, s), (q, k) = school(x, y, n), kara(x, y, n)
    assert p == q == x * y           # both agree with Python's own product
    print(f"{n:5} digits: schoolbook {s:8} products, Karatsuba {k:6}")
```

```text output-of="multiply"
    2 digits: schoolbook        4 products, Karatsuba      3
   16 digits: schoolbook      256 products, Karatsuba     81
  128 digits: schoolbook    16384 products, Karatsuba   2187
 1024 digits: schoolbook  1048576 products, Karatsuba  59049
```

At 1024 digits Karatsuba needs about one eighteenth of the products. Later work pushed further, and in 2021 David Harvey and Joris van der Hoeven published an algorithm that multiplies in time proportional to $n \log n$. The lesson for this chapter is that multiplication had hidden structure that nobody saw for a very long time. How hard a problem is depends on the best algorithm for it, and the best algorithm may not have been found yet.

<Quiz id="q1" />

## Big-O notation {#big-o}

In $T(n) = 3n + 2$ the 3 depends on how we chose to count steps, and the 2 stops mattering once $n$ is in the thousands. What survives every change of convention is the shape: double the list and the work doubles. Big-O notation keeps the shape and throws the rest away.

> [!DEFINITION] Big-O
> $T(n) = O(g(n))$ means that there are constants $c > 0$ and $n_0$ such that $T(n) \le c\,g(n)$ for every $n \ge n_0$. Any such pair $c, n_0$ proves the bound.

**Two examples.** For $3n + 2$, note that $2 \le n$ once $n \ge 2$, so $3n + 2 \le 3n + n = 4n$. The pair $c = 4$, $n_0 = 2$ shows $3n + 2 = O(n)$.

For $T(n) = 2n^2 + 100n + 7$, take $n \ge 100$. Then $100n \le n \cdot n = n^2$ and $7 \le n^2$, so

$$
2n^2 + 100n + 7 \le 2n^2 + n^2 + n^2 = 4n^2 ,
$$

and $T(n) = O(n^2)$ with $c = 4$ and $n_0 = 100$. The constants are not unique; any larger $c$ or $n_0$ also works, and sometimes a smaller one does too.

The general rule follows from the same reasoning: keep the fastest-growing term and drop its coefficient. So $O(n^3 + n^2 \log n) = O(n^3)$, because $\log n \le n$. Likewise $O(5 \cdot 2^n + n^{10}) = O(2^n)$, because $n^{10} \le 2^n$ once $n$ is large enough. At $n = 60$, for instance, $60^{10} \approx 6 \times 10^{17}$ while $2^{60} \approx 1.15 \times 10^{18}$. A short program checks all three inequalities over a long range and reports the smallest $n_0$ that works for each. The quadratic bound in fact holds from $n = 51$, earlier than the easy argument needed, and $n^{10}$ falls below $2^n$ for good at $n = 59$.

<details><summary>Full program: checking the bounds</summary>

```python title="bigo.py"
# Check Big-O bounds numerically and find where each bound starts to hold.
def holds_from(ok, top=10**4):       # smallest n0 with ok(n) for every n0 <= n <= top
    n0 = top
    while n0 > 1 and ok(n0 - 1):
        n0 -= 1
    return n0

print("3n + 2 <= 4n from n =", holds_from(lambda n: 3*n + 2 <= 4*n))
print("2n^2 + 100n + 7 <= 4n^2 from n =", holds_from(lambda n: 2*n*n + 100*n + 7 <= 4*n*n))
print("n^10 <= 2^n from n =", holds_from(lambda n: n**10 <= 2**n))
print(f"at n = 60: n^10 = {60**10:.2e}, 2^n = {2**60:.2e}")

for name, T in (("n", lambda n: n), ("n^2", lambda n: n * n), ("2^n", lambda n: 2**n)):
    print(f"T = {name:3}: T(40)/T(20) = {T(40) // T(20)}, T(20) = {T(20)}")
```

```text output-of="bigo"
3n + 2 <= 4n from n = 2
2n^2 + 100n + 7 <= 4n^2 from n = 51
n^10 <= 2^n from n = 59
at n = 60: n^10 = 6.05e+17, 2^n = 1.15e+18
T = n  : T(40)/T(20) = 2, T(20) = 20
T = n^2: T(40)/T(20) = 4, T(20) = 400
T = 2^n: T(40)/T(20) = 1048576, T(20) = 1048576
```

</details>

The algorithms so far fall into a few families. Binary search is $O(\log n)$, linear search is $O(n)$, schoolbook multiplication is $O(n^2)$, and any method that tries every subset of $n$ items is $O(2^n)$, since there are $2^n$ subsets. The same program shows how the families respond when $n$ doubles from 20 to 40: linear time doubles, quadratic time quadruples, and exponential time is squared, because $2^{2n} = (2^n)^2$.

Big-O gives an upper bound. Two companions complete the set: $T(n) = \Omega(g(n))$ says $T(n) \ge c\,g(n)$ for large $n$, a lower bound, and $T(n) = \Theta(g(n))$ says both. Linear search is $\Theta(n)$ in the worst case. This series mostly needs only $O$.

One misconception is worth heading off. Big-O describes how the cost scales, and it says nothing about which program is faster on a particular input. An algorithm taking $2n^2$ steps beats one taking $1000n$ steps for every $n$ below 500. At $n = 10$ the quadratic one needs 200 steps and the linear one 10000. Big-O tells you who wins eventually.

<Quiz id="q2" />

## Polynomial versus exponential time {#poly-vs-exp}

Among all the families, one dividing line matters more than the rest.

> [!DEFINITION] Polynomial and exponential time
> An algorithm runs in **polynomial time** if $T(n) = O(n^k)$ for some fixed $k$. It runs in **exponential time** if $T(n) \ge 2^{n^\varepsilon}$ for some fixed $\varepsilon > 0$ and all large $n$.

The table converts step counts into time for a machine that does $10^9$ steps per second. A year is about $3.16 \times 10^7$ seconds, and the universe is about $4 \times 10^{17}$ seconds old.

| $T(n)$ | $n = 10$ | $n = 50$ | $n = 100$ | $n = 300$ | $n = 1000$ |
|---|---|---|---|---|---|
| $\log_2 n$ | 3 ns | 6 ns | 7 ns | 8 ns | 10 ns |
| $n$ | 10 ns | 50 ns | 100 ns | 300 ns | 1 µs |
| $n^2$ | 100 ns | 2.5 µs | 10 µs | 90 µs | 1 ms |
| $n^3$ | 1 µs | 125 µs | 1 ms | 27 ms | 1 s |
| $2^n$ | 1 µs | 13 days | $4 \times 10^{13}$ yr | $6 \times 10^{73}$ yr | $3 \times 10^{284}$ yr |
| $n!$ | 4 ms | $1 \times 10^{48}$ yr | $3 \times 10^{141}$ yr | $10^{598}$ yr | $10^{2551}$ yr |

The first four rows stay comfortable across the whole table. The $2^n$ row starts at a microsecond and turns absurd almost at once. An input of 50 needs roughly two weeks of computing. An input of 100 needs some three thousand lifetimes of the universe so far, and 100 bits is shorter than one line of this text.

Plotting the counts on a logarithmic vertical axis, where each gridline is $10^{10}$ times higher than the one below, makes the difference visible. On such an axis $2^n$ is a straight line, because $\log 2^n = n \log 2$ grows in proportion to $n$. A polynomial $n^k$ becomes $k \log n$, which bends over and flattens.

![A chart with n from 0 to 100 across and steps from 10^0 to 10^30 up, with a gridline at every factor of 10^10. The curves for log n, n, n squared and n cubed rise briefly and flatten out below 10^7. The curve for 2 to the n is a straight line that reaches the top of the chart and crosses a dashed horizontal line labelled Big Bang, 4 times 10^26 steps, near n = 88. A legend under the chart names the five curves.](figures/growth.svg)

*Figure 2. Step counts on a logarithmic axis. The exponential is a straight line and crosses the Big Bang line before $n$ reaches 90.*

The dashed line is the number of steps a $10^9$-per-second machine could have taken since the Big Bang, $4 \times 10^{17} \times 10^9 = 4 \times 10^{26}$. Since $2^{88} \approx 3.1 \times 10^{26}$ and $2^{89} \approx 6.2 \times 10^{26}$, the $2^n$ line crosses it between $n = 88$ and $n = 89$.

**Faster hardware barely helps.** Each extra bit of input doubles the work of a $2^n$ algorithm, so a machine 1000 times faster handles only $\log_2 1000 \approx 10$ more bits. A machine $10^9$ times faster buys about 30. The table asks the question the other way round: what is the largest input each algorithm finishes within a given budget, at $10^9$ steps per second?

| Budget | $n^2$ | $n^3$ | $2^n$ |
|---|---|---|---|
| one second | 31,622 | 1000 | 29 |
| one year | $1.8 \times 10^8$ | 316,010 | 54 |
| age of the universe | $2 \times 10^{13}$ | $7.4 \times 10^8$ | 88 |
| the same, 1000 times faster | $6.3 \times 10^{14}$ | $7.4 \times 10^9$ | 98 |

<details><summary>Full program: the largest input within a budget</summary>

```python title="budget.py"
# The largest input each algorithm finishes within a time budget at 10^9 steps per second.
YEAR = 365.25 * 24 * 3600            # seconds
UNIVERSE = 4e17                      # seconds since the Big Bang, roughly

def largest(T, steps):               # biggest n with T(n) <= steps
    n = 1
    while T(2 * n) <= steps:         # double, then step back by bisection
        n *= 2
    lo, hi = n, 2 * n
    while hi - lo > 1:
        mid = (lo + hi) // 2
        lo, hi = (mid, hi) if T(mid) <= steps else (lo, mid)
    return lo

growth = {"n^2": lambda n: n**2, "n^3": lambda n: n**3, "2^n": lambda n: 2**n}
print(f"{'budget':19}" + "".join(f"{g:>16}" for g in growth))
for label, seconds in (("one second", 1), ("one year", YEAR), ("age of universe", UNIVERSE),
                       ("same, 1000x faster", 1000 * UNIVERSE)):
    print(f"{label:19}" + "".join(f"{largest(T, seconds * 1e9):>16}" for T in growth.values()))
```

```text output-of="budget"
budget                          n^2             n^3             2^n
one second                    31622            1000              29
one year                  177644588          316010              54
age of universe      20000000000000       736806299              88
same, 1000x faster  632455532033675      7368062997              98
```

</details>

The polynomial columns grow by large factors with every bigger budget. The exponential column creeps from 29 to 88 between one second and the age of the universe, and a thousandfold faster machine adds 10. Against exponential growth only two things help: a better algorithm, or a computer built on different physics.

**Efficient means polynomial.** Complexity theory calls a problem efficiently solvable when some algorithm solves it in polynomial time. The definition is crude, since an $n^{100}$ algorithm counts as efficient and is useless in practice. It earns its place for two reasons. Every reasonable model of computation gives the same answer, because the models simulate each other with polynomial overhead, and a polynomial of a polynomial is still a polynomial. For the same reason, building programs out of polynomial-time pieces keeps you inside the class: a program that makes polynomially many calls to a polynomial-time subroutine still finishes in polynomial time. The extended Church-Turing thesis from the [previous chapter](/from-transistors-to-turing-machines) uses this very definition of efficient: any reasonable physical computer can be simulated by a Turing machine whose slowdown is at most polynomial. Quantum computers are the strongest known challenge to that thesis.

<Quiz id="q3" />

## P and NP {#p-and-np}

Complexity theory classifies problems by the best algorithm that could exist for them. To keep the bookkeeping simple it works with **decision problems**, whose answer is yes or no. Nothing is lost: a problem with a longer answer can be turned into a series of yes/no questions that ask for the answer one bit at a time, which costs only a polynomial number of extra questions.

> [!DEFINITION] The class P
> **P** is the class of decision problems that some algorithm solves in polynomial time.

P contains searching a list, multiplication, sorting, finding a shortest path in a road network and, since 2002, deciding whether a number is prime. That year Agrawal, Kayal and Saxena gave the first deterministic polynomial-time primality test that needs no unproven assumption.

**SAT.** A Boolean formula combines variables that are 0 or 1 with AND ($\land$), OR ($\lor$) and NOT ($\lnot$). The **satisfiability problem**, SAT, asks whether some assignment of 0s and 1s makes the formula true. For example,

$$
(a \lor \lnot b) \land (\lnot a \lor c) \land (b \lor \lnot c).
$$

A formula with $n$ variables has $2^n$ assignments, and no known method does fundamentally better than trying them; no polynomial-time algorithm for SAT is known. Checking a proposed assignment, though, takes a single pass over the formula. The program does both for the example.

```python title="sat.py"
# Brute-force SAT: try every 0/1 assignment; checking one is a single evaluation.
from itertools import product

# (a or not b) and (not a or c) and (b or not c); a literal is (variable, wanted value)
FORMULA = [[("a", 1), ("b", 0)], [("a", 0), ("c", 1)], [("b", 1), ("c", 0)]]

def satisfied(formula, value):       # the verifier: one pass over the clauses
    return all(any(value[v] == want for v, want in clause) for clause in formula)

def brute_force(formula):
    names = sorted({v for clause in formula for v, _ in clause})
    tried, found = 0, []
    for bits in product((0, 1), repeat=len(names)):
        tried += 1
        value = dict(zip(names, bits))
        if satisfied(formula, value):
            found.append(bits)
    return tried, found

tried, found = brute_force(FORMULA)
print(f"tried {tried} assignments, satisfying (a, b, c): {found}")
print("witness a=1, b=1, c=1 checks:", satisfied(FORMULA, {"a": 1, "b": 1, "c": 1}))
print("witness a=1, b=0, c=1 checks:", satisfied(FORMULA, {"a": 1, "b": 0, "c": 1}))
```

```text output-of="sat"
tried 8 assignments, satisfying (a, b, c): [(0, 0, 0), (1, 1, 1)]
witness a=1, b=1, c=1 checks: True
witness a=1, b=0, c=1 checks: False
```

With three variables the search is instant. With 300 variables it would outlast the universe many times over, while checking a proposed answer would still take a moment. Problems with this lopsided shape, hard to solve and easy to check, have a class of their own.

> [!DEFINITION] The class NP
> A decision problem belongs to **NP** when every yes-instance has a short **witness**: a string of polynomial length that a polynomial-time verifier accepts, while no string makes the verifier accept a no-instance.

Each NP problem comes with its natural witness. For SAT it is a satisfying assignment. For "does $N$ have a factor smaller than $k$?" it is the factor, checked by one division. For "is there a tour through these cities shorter than $L$?" it is the tour, checked by adding up its legs.

Every problem in P is in NP, because the verifier can ignore the witness and solve the problem itself. So $\mathrm{P} \subseteq \mathrm{NP}$. Whether the inclusion is strict, whether there are problems whose answers are easy to check but hard to find, is the **P versus NP** question, the best-known open problem in computer science. Most researchers believe $\mathrm{P} \ne \mathrm{NP}$, and nobody has proved it.

> [!WARNING]
> NP stands for "nondeterministic polynomial time". It does not mean "not polynomial". Every problem in P is also in NP.

<Quiz id="q4" />

### Reductions and NP-completeness {#np-complete}

A **reduction** from problem $A$ to problem $B$ is a polynomial-time translation that turns each instance of $A$ into an instance of $B$ with the same answer. If $A$ reduces to $B$ and $B$ has a fast algorithm, then so does $A$: translate, solve, and read the answer back. A reduction is therefore a statement about relative difficulty: $A$ is no harder than $B$.

Here is a concrete one. **Graph 3-colouring** asks whether the vertices of a graph can be given three colours so that the two ends of every edge differ. To turn a graph into a formula, make a variable for each pair "vertex $v$ gets colour $c$". For each vertex, one clause says it gets at least one colour; for each edge and each colour, one clause says the two ends do not both get that colour. A graph with 4 vertices and 5 edges becomes a formula with $4 \times 3 = 12$ variables and $4 + 3 \times 5 = 19$ clauses. The formula is satisfiable exactly when the graph is 3-colourable, and a satisfying assignment can be read back as a colouring. The program in the box below builds the formula for two graphs on 4 vertices, solves it by brute force and checks the colouring it reads back.

<details><summary>Full program: 3-colouring through SAT</summary>

```python title="colour.py"
# Reduce 3-colouring to SAT: translate the graph, solve the formula, translate back.
from itertools import product

def to_sat(n, edges, k=3):           # variable (v, c) means "vertex v gets colour c"
    some = [[((v, c), 1) for c in range(k)] for v in range(n)]
    differ = [[((u, c), 0), ((v, c), 0)] for u, v in edges for c in range(k)]
    return some + differ

def solve(formula):                  # brute force over every assignment
    names = sorted({x for clause in formula for x, _ in clause})
    for bits in product((0, 1), repeat=len(names)):
        value = dict(zip(names, bits))
        if all(any(value[x] == want for x, want in clause) for clause in formula):
            return value
    return None

KITE = [(0, 1), (1, 2), (2, 3), (3, 0), (0, 2)]      # a square with one diagonal
K4 = KITE + [(1, 3)]                                 # every pair of the 4 vertices
for edges in (KITE, K4):
    f = to_sat(4, edges)
    value = solve(f)
    colours = value and [min(c for c in range(3) if value[(v, c)]) for v in range(4)]
    if colours:                      # check the translated-back answer on the graph
        assert all(colours[u] != colours[v] for u, v in edges)
    print(f"{len(edges)} edges -> {len(f)} clauses, 12 variables -> colours {colours}")
```

```text output-of="colour"
5 edges -> 19 clauses, 12 variables -> colours [2, 1, 0, 1]
6 edges -> 22 clauses, 12 variables -> colours None
```

</details>

The square with a diagonal can be coloured; with the second diagonal added, every vertex touches the other three, four colours would be needed, and the formula has no satisfying assignment.

In 1971 Stephen Cook proved that this works for every problem in NP, and Leonid Levin found the same result independently in the Soviet Union.

> [!THEOREM] Cook-Levin
> Every problem in NP reduces to SAT in polynomial time.

The idea of the proof uses the circuits of the first chapter. An NP problem has a polynomial-time verifier, and a polynomial-time computation can be unrolled into a circuit of polynomial size. Write that circuit as a Boolean formula, fix the input wires to the instance and leave the witness wires as unknown variables. The formula is satisfiable exactly when some witness makes the verifier accept, that is, exactly when the answer is yes. So every NP problem is no harder than SAT.

> [!DEFINITION] NP-complete
> A problem is **NP-complete** if it is in NP and every problem in NP reduces to it.

SAT is NP-complete, and by chaining reductions thousands of other problems have been shown NP-complete too: the travelling salesman problem, graph colouring, many scheduling problems and simplified models of protein folding. They stand or fall together. Should anyone find a polynomial-time algorithm for a single one, every problem in NP would inherit it through the reductions, and P would equal NP. Decades of failed attempts on thousands of practical problems, by people with strong reasons to succeed, are the main evidence that $\mathrm{P} \ne \mathrm{NP}$.

Reductions return in the post-quantum part of this series. A security proof is a reduction: it shows that anyone who breaks the scheme could use the attack to solve a problem believed hard. It is the same kind of argument used with the opposite aim, since there we hope the target problem is hard. The cryptography series treats this in [reduction proofs](/reduction-proofs).

<Quiz id="q5" />

## Factoring and the discrete logarithm {#factoring-and-dlog}

Two problems carry most of today's public-key cryptography. No proof places either among the NP-complete problems, and there are good reasons to think neither belongs there. Both have withstood classical attack for centuries, and a quantum computer would defeat both.

**Factoring** asks: given an $n$-bit number $N$, find a divisor other than 1 and $N$. The obvious method, **trial division**, tries $2, 3, 4, \dots$ up to $\sqrt N$. That is enough, because if $N = ab$ with $a \le b$, then $a \cdot a \le ab = N$, so $a \le \sqrt N$.

Trial division sounds cheap, since $\sqrt N$ is far smaller than $N$. The catch is that the input size is the number of bits, $n = \log_2 N$, and in those terms $\sqrt N = 2^{n/2}$. The work doubles with every two extra bits.

```python title="factor.py"
# Trial division: the work doubles for every 2 extra bits of N.
def smallest_factor(N):              # returns (divisor, number of trial divisions)
    d, tries = 2, 0
    while d * d <= N:
        tries += 1
        if N % d == 0:
            return d, tries
        d += 1
    return N, tries                  # no divisor up to sqrt(N): N is prime

def prime_below(m):
    while smallest_factor(m)[0] != m:
        m -= 1
    return m

for half in range(10, 21, 2):        # N = p * q with p, q just below 2^half
    p = prime_below(2**half)
    q = prime_below(p - 1)
    N = p * q
    d, tries = smallest_factor(N)
    assert d == q and N % d == 0
    print(f"{N.bit_length()}-bit N = {N}: {tries} divisions, 2^(bits/2) = {2**half}")
```

```text output-of="factor"
20-bit N = 1040399: 1018 divisions, 2^(bits/2) = 1024
24-bit N = 16744463: 4090 divisions, 2^(bits/2) = 4096
28-bit N = 268140589: 16368 divisions, 2^(bits/2) = 16384
32-bit N = 4292870399: 65518 divisions, 2^(bits/2) = 65536
36-bit N = 68715282487: 262132 divisions, 2^(bits/2) = 262144
40-bit N = 1099503239183: 1048570 divisions, 2^(bits/2) = 1048576
```

For a 2048-bit RSA modulus, trial division needs about $2^{1024}$ divisions. A computer doing one step per nanosecond since the Big Bang has managed fewer than $2^{89}$.

**The number field sieve.** The best known classical factoring algorithm is the general number field sieve (GNFS). Its running time is written in L-notation:

$$
\begin{aligned}
L_N\!\left[\tfrac13, c\right] &= e^{E},\\
E &= (c + o(1))\,(\ln N)^{1/3}(\ln\ln N)^{2/3},\\
c &= \sqrt[3]{64/9} \approx 1.923 .
\end{aligned}
$$

The $o(1)$ is a correction that shrinks to zero as $N$ grows. Since $\ln N = n \ln 2 \approx 0.69\,n$, the exponent grows roughly like the cube root of the bit length. That is enormously better than the $n/2$ in the exponent of trial division, and still far from polynomial. By the definition above GNFS still takes exponential time (take $\varepsilon = 1/3$); cryptographers call it **sub-exponential** because it beats every $2^{cn}$.

> [!EXAMPLE] GNFS for a 2048-bit modulus
> Take $N \approx 2^{2048}$. Then $\ln N \approx 1420$ and $\ln\ln N \approx 7.26$, so $(\ln N)^{1/3} \approx 11.24$ and $(\ln\ln N)^{2/3} \approx 3.75$. The exponent is $1.923 \times 11.24 \times 3.75 \approx 81$, and $e^{81} \approx 2^{117}$ operations. At $10^{18}$ operations per second that is about $5 \times 10^9$ years. The estimate ignores the $o(1)$ term and all constant factors, so it is only a rough guide.

The records show where the frontier stands. RSA-250, a challenge number of 829 bits, was factored in February 2020 using about 2700 core-years of computing. RSA-260, of 862 bits, was factored in September 2026 with a sieve running on graphics processors, taking about 13.5 GPU-years. Records keep moving, but extrapolating the GNFS formula puts a 2048-bit number at roughly $2 \times 10^{11}$ times the work of RSA-250, and nobody expects a classical machine to manage it. The cryptography chapter on [factoring](/primality-testing-and-factoring) explains how the sieve works, and [RSA](/rsa) shows how the key sizes follow from these estimates.

**Hard, but probably not hardest.** Ask factoring as a decision problem: does $N$ have a factor smaller than $k$? A yes has a short witness, the factor itself, so the problem is in NP. A no also has a short witness: the complete list of prime factors of $N$, each at least $k$. Multiplying them back checks the list, and primality can be checked in polynomial time. Problems whose no-answers have short witnesses form the class **coNP**, so decision factoring lies in both NP and coNP. No NP-complete problem is known to lie in coNP, and finding one would turn the standard picture of complexity theory upside down. Factoring is therefore believed to be intermediate: hard, but easier than the NP-complete problems. That intermediate position is part of why a quantum speed-up for it is plausible, and a later chapter on Shor's algorithm delivers one.

> [!DEEPER] Going deeper: why NP-complete and coNP do not mix
> Suppose an NP-complete problem $A$ were in coNP. Every NP problem reduces to $A$, and the witnesses for the no-answers of $A$ pass through the reduction, so every NP problem would be in coNP, and by symmetry $\mathrm{NP} = \mathrm{coNP}$. That equality makes the **polynomial hierarchy**, a tower of classes built by alternating "there exists" and "for all" over witnesses, collapse to its first level. Almost no one believes it does, so a problem in $\mathrm{NP} \cap \mathrm{coNP}$, such as decision factoring, is believed not to be NP-complete.

**The discrete logarithm.** Choose a prime $p$ and a base $g$ in the range 1 to $p - 1$. Given $y = g^x \bmod p$, the **discrete logarithm problem** (DLP) asks for $x$. The cryptography series covers the arithmetic in [modular arithmetic](/modular-arithmetic) and its use in [Diffie-Hellman](/diffie-hellman-and-ecdh). With $p = 11$ and $g = 2$, the powers $2^1, 2^2, \dots, 2^{10}$ reduced mod 11 are

$$
2,\ 4,\ 8,\ 5,\ 10,\ 9,\ 7,\ 3,\ 6,\ 1 ,
$$

where, for example, $2^4 = 16 \equiv 5$. Every nonzero residue appears, so 2 is a **generator** mod 11: its powers reach every number from 1 to 10. Reading the list backwards gives logarithms: $2^7 \equiv 7$, so $\log_2 7 = 7$, and $2^8 \equiv 3$, so $\log_2 3 = 8$.

The forward direction is fast even for huge numbers. Square-and-multiply computes $g^x \bmod p$ with one squaring per bit of $x$ and at most one more multiplication per bit, which is $O(\log x)$ multiplications of $O(n^2)$ bit operations each. For a 127-bit exponent the program in the box below needs 194 multiplications, where trying every exponent would need up to $2^{127}$ of them. The backward direction has no comparable shortcut. Like every program in this chapter, these are small models for learning; real cryptographic software relies on vetted libraries.

<details><summary>Full program: discrete logarithms mod 11 and square-and-multiply</summary>

```python title="dlog.py"
# Discrete logarithms mod 11 by brute force, and square-and-multiply for the easy direction.
p, g = 11, 2
powers = [pow(g, x, p) for x in range(1, p)]
print("2^x mod 11 for x = 1..10:", powers)
print("2 is a generator:", sorted(powers) == list(range(1, p)))
for y in (7, 3):
    x = next(x for x in range(1, p) if pow(g, x, p) == y)    # try every exponent
    print(f"log_2 {y} = {x}, since 2^{x} = {2**x} = {y} mod 11")

def power(g, x, p):                  # square-and-multiply, counting multiplications
    result, mults = 1, 0
    for bit in bin(x)[2:]:           # exponent bits from the top
        result, mults = result * result % p, mults + 1
        if bit == "1":
            result, mults = result * g % p, mults + 1
    return result, mults

P = 2**127 - 1                       # a prime with 127 bits
x = 3**80                            # a 127-bit exponent
y, mults = power(5, x, P)
assert y == pow(5, x, P)             # agrees with Python's built-in pow
print(f"{x.bit_length()}-bit exponent: {mults} multiplications mod a {P.bit_length()}-bit prime")
```

```text output-of="dlog"
2^x mod 11 for x = 1..10: [2, 4, 8, 5, 10, 9, 7, 3, 6, 1]
2 is a generator: True
log_2 7 = 7, since 2^7 = 128 = 7 mod 11
log_2 3 = 8, since 2^8 = 256 = 3 mod 11
127-bit exponent: 194 multiplications mod a 127-bit prime
```

</details>

For a 2048-bit prime, a table of all powers would need about $2^{2048}$ entries, and the powers jump around with no visible pattern, as they already do mod 11. The best classical algorithms for discrete logarithms mod a prime use sieving ideas related to GNFS and have the same $L[\tfrac13]$ running time as factoring. On elliptic curves, the other common setting, the best known attacks take about $\sqrt p$ steps, which is fully exponential in the bit length. That is why elliptic-curve keys can be much shorter: NIST rates a 256-bit curve as about as strong as 3072-bit RSA. The details are in [the elliptic-curve discrete logarithm](/ecdlp-and-scalar-multiplication).

<Quiz id="q6" />

<Quiz id="q7" />

## One-way functions and cryptography {#one-way}

Factoring and the discrete logarithm share a shape. Multiplying two primes is easy and recovering them from the product is hard; raising $g$ to a power is easy and recovering the exponent is hard.

> [!DEFINITION] One-way function
> A **one-way function** $f$ can be evaluated efficiently, yet inverting it is infeasible: given $f(x)$ for a random $x$, no efficient algorithm finds any $x'$ with $f(x') = f(x)$, except with negligible probability.

Public-key cryptography is built on this asymmetry. To make a public key, one runs the easy direction on a secret value, for example by multiplying two secret primes or raising $g$ to a secret exponent. Breaking the scheme means going the hard way. A scheme is then exactly as secure as its underlying problem is hard, and two consequences follow.

**The foundation is a conjecture.** Nobody has proved that one-way functions exist. A proof would settle P versus NP, since inverting $f$ is a search whose answers are easy to check, and if $\mathrm{P} = \mathrm{NP}$ every such search would be easy. Cryptography therefore rests on well-tested conjectures. Fermat was already looking for factoring methods, and Gauss studied discrete logarithms; the problems have been attacked ever since, and the conjectures have survived.

**Hardness depends on the machine.** "Hard" in this chapter means hard for a classical computer. The extended Church-Turing thesis claimed that no physical machine beats a classical one by more than a polynomial factor. Peter Shor's 1994 algorithm factors an $n$-bit number on a quantum computer using $O(n^3)$ quantum operations, and the same idea finds discrete logarithms, including those on elliptic curves, for a comparable price. For $n = 2048$ that is $2048^3 \approx 8.6 \times 10^9$, about $10^{10}$ operations. At classical speeds that would be seconds. Real quantum operations are slower and need error correction, and published resource estimates at the end of 2026 suggest an error-corrected quantum computer would need somewhere between a few days and a few weeks.

Put the three costs side by side. Multiplying two 1024-bit primes takes about $1024^2 \approx 10^6$ bit operations. Factoring the product classically takes about $2^{117} \approx 1.7 \times 10^{35}$ operations. Shor's algorithm takes about $10^{10}$. A large quantum computer would erase the asymmetry for every scheme built on factoring or discrete logarithms, which covers RSA, Diffie-Hellman and elliptic-curve cryptography.

Not every one-way function falls. Some problems still look hard with a quantum computer in hand: finding short vectors in lattices, decoding random linear codes and inverting hash functions. The post-quantum standards are built on these. The class of problems a quantum computer solves efficiently is called **BQP**, and a later chapter defines it with circuits. BQP contains P, factoring and the discrete logarithm. Researchers expect the NP-complete problems to lie outside BQP, so a quantum computer is not expected to speed up everything.

![Two overlapping boxes, NP and coNP. P is a small box inside the overlap. Factoring and the discrete logarithm sit in the overlap above P. The NP-complete problems, SAT, colouring and the travelling salesman, form a box inside NP outside coNP. A dashed box labelled BQP covers P, factoring and the discrete logarithm and reaches outside NP, but contains no NP-complete problem.](figures/classes.svg)

*Figure 3. The map most researchers believe in. Only some of it is proved: P lies inside NP, coNP and BQP, and decision factoring lies in NP and coNP.*

**Proving hardness is hard.** To show that a problem is easy, one algorithm suffices. To show that it is hard, one must rule out every possible algorithm, including those nobody has imagined. Progress has been slow: for explicit problems in NP, the best proven lower bounds on circuit size are linear in $n$, a little above $3n$ logic gates, while the conjectured truth is exponential. The security of a scheme is therefore a well-supported belief, and it stays well supported only as long as cryptanalysts keep testing it. A new attack can never be ruled out, as Shor's algorithm showed in 1994 for problems that had seemed safe since Fermat.

<Quiz id="q8" />

## A last exercise {#last-exercise}

A system designer proposes moving from 2048-bit to 3072-bit RSA keys. Using the rough GNFS estimate of this chapter, how much more work does factoring a 3072-bit modulus take classically? How much more does Shor's $O(n^3)$ algorithm need?

> [!SOLUTION] Show solution
> 1. For $N \approx 2^{3072}$: $\ln N = 3072 \ln 2 \approx 2129$ and $\ln\ln N \approx 7.66$, so $(\ln N)^{1/3} \approx 12.87$ and $(\ln\ln N)^{2/3} \approx 3.89$.
> 2. The exponent is $1.923 \times 12.87 \times 3.89 \approx 96.2$, and
>
>    $$
>    e^{96.2} \approx 2^{139}.
>    $$
>
> 3. Compared with $2^{117}$ for 2048 bits, that is about $2^{22}$, roughly four million times more work.
> 4. Shor's cost grows by $(3072/2048)^3 = 1.5^3 \approx 3.4$.
> 5. The longer key costs a classical attacker millions of times more, and costs a quantum attacker a factor of a few. Standard tables, which include the constants this estimate ignores, rate 3072-bit RSA at about 128 bits of security and 2048-bit RSA at about 112, a smaller gap than the crude estimate suggests, but the conclusion stands.

The next chapter, [randomness and reversible computing](/randomness-and-reversible-computing), adds two ingredients a quantum computer needs: algorithms that flip coins, and computations that can be run backwards without losing information.

## Sources {#sources}

- Karatsuba and Ofman, "Multiplication of Many-Digital Numbers by Automatic Computers", *Doklady Akademii Nauk SSSR* 145, 1962.
- Harvey and van der Hoeven, "Integer Multiplication in Time O(n log n)", *Annals of Mathematics* 193, 2021.
- Agrawal, Kayal and Saxena, "PRIMES Is in P", *Annals of Mathematics* 160, 2004.
- Cook, "The Complexity of Theorem-Proving Procedures", STOC 1971.
- Levin, "Universal Sequential Search Problems", *Problems of Information Transmission* 9, 1973.
- Boudot, Gaudry, Guillevic, Heninger, Thomé and Zimmermann, "Factorization of RSA-250", announcement, 28 February 2020.
- Lu, "Factoring RSA-260", Cognition research blog, 2026.
- Buhler, Lenstra and Pomerance, "Factoring Integers with the Number Field Sieve", in *The Development of the Number Field Sieve*, Lecture Notes in Mathematics 1554, Springer, 1993.
- Shor, "Polynomial-Time Algorithms for Prime Factorization and Discrete Logarithms on a Quantum Computer", FOCS 1994; *SIAM Journal on Computing* 26, 1997.
- Li and Yang, "3.1n − o(n) Circuit Lower Bounds for Explicit Functions", STOC 2022.
- NIST SP 800-57 Part 1 Rev. 5, "Recommendation for Key Management: Part 1 – General", 2020.
