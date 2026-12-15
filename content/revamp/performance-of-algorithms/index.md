---
title: "Measuring Algorithms: Asymptotic Analysis of Time and Space"
slug: "performance-of-algorithms"
date: "2024-07-26T09:02:08.920Z"
updated: "2026-12-14"
description: "How to compare algorithms without a stopwatch: count steps in the RAM model, describe growth with O, Omega and Theta and their witness constants, keep the case (best, worst, average) apart from the bound, count loops, and measure space, including the recursion stack."
tags: [data-structures, algorithms, complexity, big-o, asymptotic-analysis, space-complexity, c]
series: "Data Structures and Algorithms"
series_order: 3
teaches: [ram-cost-model, time-complexity, space-complexity, auxiliary-vs-total-space, big-o, big-omega, big-theta, witness-constants-c-n0, best-worst-average-case, growth-rate-ordering, loop-counting, nested-loop-analysis, recursion-stack-space, logarithm-bases]
mentions: [linear-search, binary-search, insertion-sort, selection-sort, merge-sort, nested-loops, call-stack, recursion-tree-method, recurrence-relations, master-theorem, amortized-analysis, amortized-loop-counting, log-factorial-stirling, clock-gettime-monotonic, jmh-benchmarking, strux-workbench]
prerequisites: [why-and-what-of-dsa, strux-the-dsa-workbench, loops-in-c, recursion-in-c]
merged_from: [performance-of-algorithms]
---

Two programs that solve the same problem can differ enormously in speed, and the gap usually widens as the input grows. A stopwatch tells you how long one program took on one machine for one input, and the reading changes with the processor, the compiler and whatever else the machine was doing. To compare the algorithms themselves, we count the work they do as a function of the size of the input and describe how that count grows. This chapter builds the tools for doing so: a cost model, the notations $O$, $\Omega$ and $\Theta$, the difference between a bound and a case, rules for counting loops, and the same ideas applied to memory.

**Prerequisites:** [Why learn data structures and algorithms](/why-and-what-of-dsa#efficiency), [loops in C](/loops-in-c) and [recursion in C](/recursion-in-c). The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## Counting steps in the RAM model {#ram-model}

To count work we first have to agree on what one unit of work is. The standard agreement is the **RAM model**, short for random-access machine. It imagines a computer that executes one instruction at a time and charges one step for each simple operation:

- an arithmetic or logical operation on numbers that fit in a machine word, such as `+`, `*`, `%` or `&&`;
- a comparison such as `<` or `==`;
- an assignment, and reading or writing one array element `a[i]`, whatever the index;
- calling a function and returning from it.

A loop or a function call is not a single step: it costs the steps of everything it executes. The model treats every memory access as equally expensive, so it ignores caches, and it assumes that numbers fit in a word, so adding two thousand-digit numbers is not one step. Those simplifications are what make counting possible, and the counts still predict how the running time grows once the input is large, although caches can change the constant factor a great deal.

The **input size** $n$ measures how big the input is: the number of elements of an array, the number of characters of a string, or the number of vertices and edges of a graph. The **running time** $T(n)$ is the number of steps the algorithm executes on an input of size $n$, and the **time complexity** of the algorithm is the way $T(n)$ grows with $n$.

Here is a function that adds the elements of an array. A global counter `steps` is incremented at every place where the model charges a step, so the program counts its own work.

```c title="steps.c"
#include <stdio.h>

long steps;  // RAM-model steps executed

int sum(const int a[], int n) {
    int s = 0; steps++;       // 1
    int i;
    for (i = 0, steps++;      // start: 1
         steps++, i < n;      // test: n + 1
         i++, steps++) {      // i++: n
        s += a[i]; steps++;   // body: n
    }
    steps++;                  // return: 1
    return s;
}

int main(void) {
    int a[10] = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3};
    for (int n = 0; n <= 10; n += 5) {
        steps = 0;
        int s = sum(a, n);
        printf("n = %2d   sum = %2d   steps = %ld\n", n, s, steps);
    }
    return 0;
}
```

Count line by line. The assignment `s = 0` costs 1 step and starting the loop with `i = 0` costs 1. The test `i < n` runs $n + 1$ times, once before each of the $n$ passes and once more when it fails. The body and the increment `i++` run $n$ times each, and the return costs 1. In total

$$
\begin{aligned}
T(n) &= 1 + 1 + (n + 1) + n + n + 1\\
&= 3n + 4.
\end{aligned}
$$

```text output-of="steps.c"
n =  0   sum =  0   steps = 4
n =  5   sum = 14   steps = 19
n = 10   sum = 39   steps = 34
```

The program agrees with the formula: 4, 19 and 34 steps for $n = 0$, 5 and 10.

Someone else might count differently. Charging two steps for `s += a[i]` (one to read `a[i]`, one to add and store) gives $4n + 4$, and counting only the additions gives $n$. Every reasonable way of counting gives a constant times $n$ plus a constant, so under every one of them doubling $n$ roughly doubles the work. That shared behaviour, the **rate of growth**, is what the rest of the chapter describes. The notation of the next sections keeps it and drops the constants that depend on how we chose to count.

## How functions grow {#growth}

For small inputs almost any algorithm is fast; the differences appear as $n$ grows. The table shows the running times that occur most often, at a few powers of two. Logarithms in this chapter are base 2 unless another base is written, and the section on [logarithm bases](#log-bases) explains why the base does not matter inside $O$.

| $n$ | $\log_2 n$ | $n \log_2 n$ | $n^2$ | $n^3$ | $2^n$ |
|---|---|---|---|---|---|
| 8 | 3 | 24 | 64 | 512 | 256 |
| 16 | 4 | 64 | 256 | 4096 | 65536 |
| 32 | 5 | 160 | 1024 | 32768 | $4.3 \times 10^{9}$ |
| 64 | 6 | 384 | 4096 | 262144 | $1.8 \times 10^{19}$ |

Each time $n$ doubles, $\log_2 n$ grows by 1, $n$ doubles, $n \log_2 n$ a little more than doubles, $n^2$ grows four times and $n^3$ eight times, while $2^n$ is squared.

![Five curves for n from 0 to 20 and up to 100 steps. log2 n stays below 5, n rises to 20, n log2 n rises to about 86 at n = 20, n squared reaches 100 at n = 10, and 2 to the n reaches 100 before n = 7.](figures/growth.svg)

*Figure 1. The common running times for small n. The faster-growing curves leave the picture early.*

To turn steps into time, suppose a machine executes $10^9$ simple steps per second, a round figure for a modern processor. For $n = 10^6$ elements, an algorithm that makes $n \log_2 n \approx 2 \times 10^{7}$ steps finishes in about 0.02 seconds, while one that makes $n^2 = 10^{12}$ steps needs 1000 seconds, about 17 minutes. An algorithm that makes $2^n$ steps is hopeless already at $n = 64$: $1.8 \times 10^{19}$ steps take about 585 years.

The classes that come up in this series, from the slowest-growing to the fastest, are:

- constant, $1$: reading `a[i]`;
- logarithmic, $\log n$: [binary search](/binary-search) in a sorted array;
- square root, $\sqrt{n}$: trying divisors up to $\sqrt{n}$ to test whether $n$ is prime;
- linear, $n$: [linear search](/introduction-to-searching);
- linearithmic, $n \log n$: [merge sort](/merge-sort);
- quadratic, $n^2$: [insertion sort](/insertion-sort) on reverse sorted input;
- cubic, $n^3$: multiplying two $n \times n$ matrices with three nested loops;
- exponential, $2^n$: trying every subset of $n$ items;
- factorial, $n!$: trying every ordering of $n$ items.

Each class grows more slowly than the next in a precise sense: the ratio of the next to the previous grows without bound as $n$ grows.

**Constants still matter when $n$ is small.** Suppose one algorithm makes $100\,n \log_2 n$ steps and another makes $n^2$. At $n = 512$ the first makes 460800 steps and the second only 262144. At $n = 1024$ the first makes 1024000 and the second 1048576, so the quadratic algorithm has fallen behind. For inputs of a few hundred elements the algorithm with the worse growth rate is faster here. This is why library sorts switch to insertion sort for short pieces of the array, as the [insertion sort chapter](/insertion-sort#small-n-cutoff) explains.

## O, Omega and Theta {#notation}

Asymptotic notation describes a function by comparing it with a simple function such as $n^2$, ignoring constant factors and ignoring small $n$. Throughout, $f$ and $g$ are functions from the positive integers to the non-negative real numbers. The three notations are statements about such functions. They do not yet say which input of an algorithm we are talking about; that choice is the subject of the [next section](#cases).

### Big-O: an upper bound {#big-o}

> [!DEFINITION] Big-O
> $f(n) = O(g(n))$ if there are constants $c > 0$ and $n_0 \ge 1$ such that $f(n) \le c \cdot g(n)$ for every $n \ge n_0$.

The pair $c$, $n_0$ is called a **witness**, because exhibiting it proves the claim. The constant $c$ absorbs constant factors, and $n_0$ lets us ignore the small values of $n$ where lower-order terms still dominate. In words: from $n_0$ on, $f$ never exceeds $c$ times $g$.

As a running example take

$$
f(n) = 3n^2 + 2n \log_2 n + 5,
$$

and claim that $f(n) = O(n^2)$. A witness is quick to find. For $n \ge 1$ we have $\log_2 n \le n$ and $1 \le n^2$, so each term is at most a multiple of $n^2$:

$$
f(n) \le 3n^2 + 2n^2 + 5n^2 = 10n^2.
$$

So $c = 10$ and $n_0 = 1$ is a witness. Witnesses are not unique, and a smaller $c$ needs a larger $n_0$. With $c = 5$:

| $n$ | $f(n)$ | $5n^2$ |
|---|---|---|
| 1 | 8 | 5 |
| 2 | 21 | 20 |
| 3 | 41.5 | 45 |
| 4 | 69 | 80 |
| 5 | 103.2 | 125 |

The bound fails at $n = 2$, where $21 > 20$, and holds from $n = 3$ on. To prove that it holds for every $n \ge 3$, we need $2n \log_2 n + 5 \le 2n^2$. For $n \ge 4$ we have $\log_2 n \le n/2$: the two sides are equal at $n = 4$, and each step from $n$ to $n + 1$ raises $n/2$ by $1/2$ but raises $\log_2 n$ by $\log_2 \frac{n+1}{n} \le \log_2 \frac{5}{4}$, which is less than $1/2$. Hence $2n \log_2 n \le n^2$, and with $5 \le n^2$ the two terms add up to at most $2n^2$. The table covers $n = 3$. So $c = 5$, $n_0 = 3$ is also a witness.

![For n from 1 to 6, three curves: 3n squared at the bottom, f(n) in the middle and 5n squared at the top from n = 3 on. At n = 1 and n = 2, f is above 5n squared; a dashed line at n0 = 3 marks where f falls below it for good.](figures/witness.svg)

*Figure 2. f(n) between 3n² and 5n². The upper bound needs n₀ = 3; the lower bound holds from n = 1.*

Three points about the notation come up again and again.

- **The equals sign is one-way.** $f(n) = O(g(n))$ means that $f$ belongs to the set of functions bounded above by a multiple of $g$. We write $n = O(n^2)$, and it is true, but $n^2 = O(n)$ is false, and "$O(n^2) = n$" has no meaning.
- **An upper bound need not be tight.** Our $f$ is also $O(n^3)$ and $O(2^n)$. Those statements are true but say less than $O(n^2)$.
- **Constant factors and lower-order terms disappear.** $2n = O(n)$ with witness $c = 2$, $n_0 = 1$, so $O(2n)$ and $O(n)$ are the same set; likewise $O(n^2 + n)$ is $O(n^2)$.

To show that a bound fails, show that no witness can exist. Take the claim $n^2 = O(n)$. If $n^2 \le c\,n$ held for every $n \ge n_0$, dividing by $n$ would give $n \le c$ for every $n \ge n_0$, which is false for any $n$ larger than both $c$ and $n_0$. So $n^2$ is not $O(n)$.

### Big-Omega: a lower bound {#big-omega}

> [!DEFINITION] Big-Omega
> $f(n) = \Omega(g(n))$ if there are constants $c > 0$ and $n_0 \ge 1$ such that $f(n) \ge c \cdot g(n)$ for every $n \ge n_0$.

For the running example, $2n \log_2 n + 5 \ge 0$ for every $n \ge 1$ (note that $\log_2 1 = 0$), so $f(n) \ge 3n^2$ and $f(n) = \Omega(n^2)$ with $c = 3$, $n_0 = 1$. Like $O$, $\Omega$ need not be tight: $f(n) = \Omega(n)$ is true and weaker. The two notations mirror each other: $f(n) = \Omega(g(n))$ exactly when $g(n) = O(f(n))$, with the constant $1/c$.

### Big-Theta: a tight bound {#big-theta}

> [!DEFINITION] Big-Theta
> $f(n) = \Theta(g(n))$ if there are constants $c_1 > 0$, $c_2 > 0$ and $n_0 \ge 1$ such that $c_1 \, g(n) \le f(n) \le c_2 \, g(n)$ for every $n \ge n_0$.

Equivalently, $f(n) = \Theta(g(n))$ exactly when $f(n) = O(g(n))$ and $f(n) = \Omega(g(n))$. To combine two witnesses, take the larger $n_0$. For the running example,

$$
3n^2 \le f(n) \le 5n^2 \quad \text{for every } n \ge 3,
$$

so $f(n) = \Theta(n^2)$ with $c_1 = 3$, $c_2 = 5$ and $n_0 = 3$. The same argument shows that every polynomial of degree $d$ with a positive leading coefficient is $\Theta(n^d)$. A $\Theta$ statement is the most informative of the three, and it is the one to aim for when you state the cost of an algorithm.

**Problem.** Show that $n \log_2 n + 3 = \Theta(n \log n)$, and find the smallest $n_0$ that works with $c_1 = 1$ and $c_2 = 2$.

> [!SOLUTION] Show solution
>
> 1. Lower bound: $n \log_2 n + 3 \ge n \log_2 n$ for every $n \ge 1$, so $c_1 = 1$ works from $n = 1$.
> 2. Upper bound: $n \log_2 n + 3 \le 2n \log_2 n$ holds exactly when $3 \le n \log_2 n$. At $n = 1$ the right side is 0, at $n = 2$ it is 2, and at $n = 3$ it is about 4.75. Since $n \log_2 n$ increases with $n$, the inequality holds for every $n \ge 3$.
> 3. At $n = 1$ we have $g(1) = 1 \cdot \log_2 1 = 0$ while $f(1) = 3$, so no constant $c_2$ at all works there. This is why the definition allows an $n_0$.
> 4. The smallest $n_0$ is 3:
>
>    $$
>    \begin{aligned}
>    n \log_2 n &\le n \log_2 n + 3\\
>    &\le 2n \log_2 n \quad (n \ge 3).
>    \end{aligned}
>    $$

> [!DEEPER] Going deeper
> **Limits.** If $f(n)/g(n)$ tends to a limit $L$ as $n$ grows, the limit settles the question: $0 < L < \infty$ gives $f(n) = \Theta(g(n))$; $L = 0$ gives $f(n) = O(g(n))$ but not $\Theta$, written $f(n) = o(g(n))$ (little-o); $L = \infty$ gives $f(n) = \Omega(g(n))$ but not $\Theta$, written $f(n) = \omega(g(n))$. For example $(n \log n)/n^2 = (\log n)/n \to 0$, so $n \log n = o(n^2)$. When the ratio has no limit, go back to the definitions: $n$ and $n^{1 + \sin n}$ are not comparable at all, since the second keeps swinging between $1$ and $n^2$. **Polynomials.** For $n \ge 1$, every term $a_i n^i$ of a polynomial of degree $d$ is at most $|a_i| n^d$, so the sum of the $|a_i|$ is a valid $c_2$; for the lower bound, the leading term $a_d n^d$ outgrows the sum of the others, so $c_1 = a_d / 2$ works once $n$ is large enough.

<Quiz id="q1" />

## Best, worst and average case {#cases}

The running time of most algorithms depends on the input itself as well as on its size. Linear search over 8 elements may stop after one comparison or need all eight. Before we can describe $T(n)$, we must say which inputs of size $n$ we mean.

- The **worst case** $T_{\text{worst}}(n)$ is the largest number of steps over all inputs of size $n$.
- The **best case** $T_{\text{best}}(n)$ is the smallest.
- The **average case** $T_{\text{avg}}(n)$ is the expected number of steps when the input is drawn from a stated probability distribution over the inputs of size $n$.

Each of these is a single function of $n$, and each can then be described with $O$, $\Omega$ or $\Theta$. The choice of case and the choice of bound are independent decisions. $O$ belongs to the worst case no more than $\Omega$ belongs to the best. "The worst case of insertion sort is $\Theta(n^2)$" and "the best case of insertion sort is $\Theta(n)$" are both exact statements. "The best case is $O(n)$" is also true, but it only says that the best case is at most linear.

### Linear search {#linear-search-cases}

Linear search compares the key with each element in turn and stops at the first match. The program below searches for each of the eight elements in turn, then for a key that is absent, and counts key comparisons, the comparisons `a[i] == key`.

```c title="search.c"
#include <stdio.h>

int comparisons;  // key comparisons a[i] == key

int linear_search(const int a[], int n, int key) {
    for (int i = 0; i < n; i++) {
        comparisons++;
        if (a[i] == key) return i;
    }
    return -1;
}

int main(void) {
    int a[] = {42, 17, 8, 23, 91, 4, 56, 30};
    int n = 8, total = 0;
    printf("found:");
    for (int i = 0; i < n; i++) {          // search for each element in turn
        comparisons = 0;
        linear_search(a, n, a[i]);
        printf(" %d", comparisons);
        total += comparisons;
    }
    comparisons = 0;
    linear_search(a, n, 99);
    printf("\nmissing: %d\naverage when found: %.1f\n", comparisons, (double)total / n);
    return 0;
}
```

```text output-of="search.c"
found: 1 2 3 4 5 6 7 8
missing: 8
average when found: 4.5
```

A key at index $i$ costs $i + 1$ comparisons. The three cases follow.

- **Best case**: the key is at index 0, so 1 comparison, and $T_{\text{best}}(n) = \Theta(1)$.
- **Worst case**: the key is last or absent, so $n$ comparisons, and $T_{\text{worst}}(n) = \Theta(n)$. Searching for 99 compares all 8 elements.
- **Average case**, for a key that is present and equally likely to be at each position:

$$
\frac{1 + 2 + \cdots + n}{n} = \frac{n + 1}{2},
$$

which is 4.5 for $n = 8$, so $T_{\text{avg}}(n) = \Theta(n)$.

<StruxReplay input="verify/strux/perf-linear-missing.json" label="Watch the unsuccessful search in Strux" />

So "linear search is $O(n)$" is true in every case, while "linear search is $\Theta(n)$" is true for the worst and average cases and false for the best. A statement about the cost of an algorithm should name its case. Some algorithms have only one case: the `sum` function runs its loop $n$ times on every input, so its count $3n + 4$ is the same for all inputs of size $n$, and its best, worst and average cases are all $\Theta(n)$.

Binary search, the subject of [its own chapter](/binary-search#probe-bound), gives a classic interview question: what is its best case? If the first probe lands on the key, the search stops after one comparison whatever $n$ is, so the best case is $\Theta(1)$. Its worst case is $\Theta(\log n)$.

<Quiz id="q2" />

### One algorithm, two inputs {#insertion-cases}

Insertion sort, taught in [its own chapter](/insertion-sort), builds a sorted prefix by taking the elements one at a time and sliding each one left past the larger elements before it. Its cost depends heavily on the input.

On the sorted input 5 12 19 26 33 40 47 54, each element is compared once with its left neighbour and stays where it is: $n - 1 = 7$ key comparisons and no slides.

<StruxReplay input="verify/strux/perf-ins-sorted.json" label="Watch insertion sort on sorted input in Strux" />

On the reverse sorted input 80 70 60 50 40 30 20 10, each element slides all the way to the front. The element at index $i$ is compared with all $i$ elements before it, so the total is

$$
1 + 2 + \cdots + (n - 1) = \frac{n(n-1)}{2},
$$

which is 28 key comparisons and 28 slides for $n = 8$. Strux's comparison counter shows 35 here, because it also counts the 7 tests that stop at the left end of the array; the narration reports the 28 comparisons of two values.

<StruxReplay input="verify/strux/perf-ins-reverse.json" label="Watch insertion sort on reverse sorted input in Strux" />

So the same algorithm has best case $\Theta(n)$ and worst case $\Theta(n^2)$. Its average case over random orders of distinct keys is also $\Theta(n^2)$, with about half as many comparisons as the worst case, as the [insertion sort chapter](/insertion-sort#cases) shows.

[Selection sort](/introduction-to-sorting#selection-sort) behaves differently. Every pass scans the whole unsorted part to find its minimum, whatever the values are, so it makes $n(n-1)/2$ comparisons on every input of size $n$: 28 for $n = 8$ on sorted input, and 28 on reverse sorted input too. Its best, worst and average cases are all $\Theta(n^2)$.

<StruxReplay input="verify/strux/perf-sel-sorted.json" label="Watch selection sort on sorted input in Strux" />

Two more words are easily confused with the average case. An **expected** running time belongs to a randomized algorithm: for each fixed input, the algorithm's own random choices are averaged, so no assumption about the input is needed ([quick sort](/quick-sort#pivot-choice) uses this). An **amortized** cost is the average cost per operation over a worst-case sequence of operations, previewed [at the end of this chapter](#previews).

<Quiz id="q3" />

> [!STRUX] Practice in Strux
> - [Linear search against binary search](strux:compare/linear-search,binary-search) runs both on the same sorted values; type 12 sorted values and search for the last one, then for a value that is missing, and compare the counters.
> - [Bubble sort against insertion sort](strux:compare/bubble-sort,insertion-sort) runs both on the same values; type a sorted list first and a reverse sorted one second, and predict both counts before pressing play.
> - [Selection sort](strux:topic/selection-sort) has presets for sorted and reverse input; predict the comparison count for each before playing.

## Counting loops {#loops}

Most of the time we do not count every step as in `steps.c`. We pick one operation that runs at least as often as any other, such as the innermost loop body, count how many times it runs, and state the result with $\Theta$. The program below counts the body executions of five common loop shapes for $n = 100$; the table at the end of this section lists the five counts it prints.

```c title="loops.c"
#include <stdio.h>

int main(void) {
    int n = 100;
    long single = 0, triangle = 0, root = 0, halving = 0, nlogn = 0;

    for (int i = 0; i < n; i++) single++;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < i; j++) triangle++;
    for (int i = 1; i <= n; i++)
        for (int j = 1; j * j <= n; j++) root++;
    for (int i = n; i > 0; i /= 2) halving++;
    for (int i = 0; i < n; i++)
        for (int j = 1; j < n; j *= 2) nlogn++;

    printf("single   %ld\n", single);
    printf("triangle %ld\n", triangle);
    printf("root     %ld\n", root);
    printf("halving  %ld\n", halving);
    printf("nlogn    %ld\n", nlogn);
    return 0;
}
```

### Simple and nested loops {#nested-loops}

A single loop whose body costs a constant number of steps runs $n$ times and costs $\Theta(n)$. Three rules then cover most code.

- **Sequence: add.** One part after another costs the sum, and the larger term dominates: $\Theta(n) + \Theta(n^2) = \Theta(n^2)$.
- **Nesting: multiply,** when the inner loop runs the same number of times on every pass of the outer loop. An outer loop of $n$ passes around an inner loop of $m$ passes runs the body $n \cdot m$ times.
- **Branches: take the more expensive branch** when bounding the worst case.

When the inner count changes from one outer pass to the next, multiplication no longer applies, and we add up the inner counts instead.

### Dependent inner loops {#dependent-loops}

In the `triangle` loop the inner loop runs $i$ times on pass $i$, so the body runs

$$
0 + 1 + \cdots + (n - 1) = \frac{n(n-1)}{2}
$$

times, which is 4950 for $n = 100$. This is about half of the $n^2$ pairs, but a factor of one half is a constant, so the loop is $\Theta(n^2)$. A common mistake is to call such a loop $\Theta(n \log n)$ or "better than quadratic" because the inner loop is shorter on average.

![A 6 by 6 grid of cells, rows i = 0 to 5 and columns j = 0 to 5. The cells with j less than i, below the diagonal, hold a dot: 0 dots in row 0, then 1, 2, 3, 4 and 5 dots, 15 in all.](figures/triangle.svg)

*Figure 3. The triangular loop for n = 6. The body runs once for each dotted cell, about half the square.*

The `root` loop is a question that often appears in exams. Its inner loop runs while $j^2 \le n$, that is, for $j = 1, \ldots, \lfloor \sqrt{n} \rfloor$, which is 10 times for $n = 100$. The inner count does not depend on $i$, so the rule for nesting applies, and the body runs $n \lfloor \sqrt{n} \rfloor$ times, 1000 for $n = 100$. The loop is $\Theta(n \sqrt{n}) = \Theta(n^{3/2})$.

### Halving and doubling loops {#halving-loops}

The `halving` loop divides $i$ by 2 on every pass. For $n = 100$, $i$ takes the values 100, 50, 25, 12, 6, 3 and 1, so the body runs 7 times. In general, after $k$ passes $i$ is at most $n / 2^k$, and the loop stops once $i$ reaches 0, so it runs

$$
\lfloor \log_2 n \rfloor + 1
$$

times, which for $n = 100$ is $6 + 1 = 7$. A loop that doubles, `for (j = 1; j < n; j *= 2)`, runs $\lceil \log_2 n \rceil$ times for $n \ge 2$, taking the values 1, 2, 4, 8, 16, 32 and 64 when $n = 100$. Whenever the loop variable is multiplied or divided by a constant, the number of passes is logarithmic. In the `nlogn` shape that doubling loop sits inside a loop of $n$ passes, so the body runs $n \lceil \log_2 n \rceil$ times, $100 \cdot 7 = 700$, and the loop is $\Theta(n \log n)$.

| Loop shape | Body runs ($n = 100$) | Growth |
|---|---|---|
| single | 100 | $\Theta(n)$ |
| triangle, inner up to $i$ | 4950 | $\Theta(n^2)$ |
| inner while $j^2 \le n$ | 1000 | $\Theta(n^{3/2})$ |
| halving | 7 | $\Theta(\log n)$ |
| $n$ passes around a doubling loop | 700 | $\Theta(n \log n)$ |

A loop can look nested and still be linear. In the following function, which comes from an exam, `j` is declared outside both loops and is never reset:

```c id="shared-func"
void func(const int arr[], int n) {
    int i, j = 0;
    for (i = 0; i < n; i++) {
        while (j < n && arr[i] < arr[j]) {
            j++;
        }
    }
}
```

Each run of the `while` body increases `j`, and `j` never exceeds $n$, so across the whole call the body runs at most $n$ times in total, however those runs are spread over the outer passes. The condition is tested once for each run of the body plus one failing test per outer pass, at most $2n$ tests. The outer loop itself makes $n$ passes, so the total work is at least proportional to $n$ and at most proportional to $n$: the function is $\Theta(n)$. On the array 5 5 5 5 5 5 5 1, the first seven outer passes do no inner work at all, and the last pass moves `j` across all seven 5s in one go. Bounding the total over all passes, instead of multiplying the worst pass by the number of passes, is the idea behind [amortized analysis](/dynamic-arrays-and-amortized-analysis#loop-counting), which returns to this function.

<details><summary>Full program</summary>

```c title="shared.c"
#include <stdio.h>

long inner;  // how many times the while body runs

void func(const int arr[], int n) {
    int i, j = 0;
    for (i = 0; i < n; i++) {
        while (j < n && arr[i] < arr[j]) {
            j++;
            inner++;
        }
    }
}

int main(void) {
    int arr[] = {5, 5, 5, 5, 5, 5, 5, 1};
    func(arr, 8);
    printf("outer passes 8, inner steps %ld\n", inner);
    return 0;
}
```

```text output-of="shared.c"
outer passes 8, inner steps 7
```

</details>

> [!DEEPER] Going deeper
> A harmonic loop: let $i$ run from 1 to $n$ and, for each $i$, let $j$ run over $i, 2i, 3i, \ldots$ up to $n$. The body runs $\lfloor n/1 \rfloor + \lfloor n/2 \rfloor + \cdots + \lfloor n/n \rfloor$ times. This is at most $n(1 + 1/2 + \cdots + 1/n) = n H_n$ and at least $n H_n - n$, because each floor loses less than 1, and the harmonic number $H_n$ lies between $\ln(n+1)$ and $1 + \ln n$, so the loop is $\Theta(n \log n)$, although no loop in it halves or doubles anything. For $n = 100$ the body runs 482 times, while $n H_n$ is about 519. Loops like this one count divisors. The sieve of Eratosthenes runs the inner loop only for prime $i$, which brings its total down to $\Theta(n \log \log n)$.

<Quiz id="q4" />

<Quiz id="q5" />

## Logarithm bases {#log-bases}

Logarithms come from halving: a problem that shrinks by half at each step reaches size 1 after about $\log_2 n$ steps. Different texts write $\log_2 n$, $\ln n$ or $\log_{10} n$, and inside $O$, $\Omega$ and $\Theta$ the choice makes no difference. The change-of-base rule says that

$$
\log_a n = \frac{\log_b n}{\log_b a}
$$

for any bases $a, b > 1$, so two logarithms of the same $n$ differ by the constant factor $\log_b a$. For example $\log_2 n = \log_2 10 \cdot \log_{10} n \approx 3.32 \log_{10} n$ for every $n$: at $n = 1024$, $\log_2 n = 10$ and $\log_{10} n \approx 3.01$. A constant factor is exactly what the notation ignores, so $O(\log_2 n)$, $O(\ln n)$ and $O(\log_{10} n)$ are the same set, written $O(\log n)$. That is the answer to the interview question "why is the base of the logarithm irrelevant?". For [exact counts](/binary-search#probe-bound) the base matters: binary search on 1000 sorted values makes at most $\lfloor \log_2 1000 \rfloor + 1 = 10$ probes, and that number is computed in base 2.

A constant in an exponent is a different matter. $2^{n+1} = 2 \cdot 2^n$, so $2^{n+1} = \Theta(2^n)$. But $4^n / 2^n = 2^n$ grows without bound, so $4^n$ is not $O(2^n)$, and exponentials with different bases are different classes. Inside a logarithm, powers turn into constant factors: $\log(n^3) = 3 \log n = \Theta(\log n)$. Two related growth rates come up later in the series: $\log(n!) = \Theta(n \log n)$, which bounds how fast comparison sorts can be ([sorting lower bound](/sorting-lower-bound-and-linear-sorts#log-factorial)), and $\log \log n$, which grows even more slowly than $\log n$.

<Quiz id="q6" />

## Space complexity {#space}

Memory is the second resource an algorithm uses. **Space complexity** counts the memory cells (machine words) an algorithm needs as a function of $n$, with the same notation as for time.

### Auxiliary and total space {#aux-space}

The **total space** of an algorithm is the space taken by its input plus the extra space it uses while it runs. That extra part is the **auxiliary space**. This series reports auxiliary space unless a sentence says otherwise, because total space hides the differences we care about: any algorithm that keeps its input of $n$ elements in memory uses $\Omega(n)$ total space, so linear search and a search that copied the whole array would look alike.

- `sum` and `linear_search` use a few variables (`s` or `comparisons`, `i`, `n`) whatever the input size: auxiliary space $\Theta(1)$, total space $\Theta(n)$ counting the array.
- A function that copies its input into a local array `int b[n]` uses $\Theta(n)$ auxiliary space, and one that builds an $n \times n$ table `int t[n][n]` uses $\Theta(n^2)$. In C, such arrays declared inside a function live on the stack, which is small, so large tables belong on the heap ([dynamic memory in C](/dynamic-memory-in-c)).
- An algorithm that uses $O(1)$ auxiliary space is called **in place**. The sorting chapters use this term. Some books also call an algorithm in place when its only extra memory is an $O(\log n)$ recursion stack, which is how quicksort counts as in place; when the difference matters, state the space bound itself.

### The recursion stack {#stack-space}

Recursion uses memory that does not appear in any declaration. Every call that has started and not yet returned keeps a **stack frame** with its parameters, its local variables and the place to return to ([frames in recursion in C](/recursion-in-c#frames)). So the auxiliary space of a recursive function is the largest number of calls active at the same time, multiplied by the size of one frame. With frames of constant size, the space is $\Theta(\text{maximum depth})$.

The program below measures the depth of two recursive functions on 1000 elements: a recursive sum of `a[0..n-1]`, which calls itself on $n - 1$ elements, and a recursive binary search, which calls itself on half the range. Each function calls `enter()` on entry, which keeps the deepest count seen so far. Here is the search; the full program follows.

```c id="depth-search"
int search(const int a[], int lo, int hi, int key) {
    enter();
    int mid = lo + (hi - lo) / 2, r;
    if (lo > hi) r = -1;                         // empty range: not found
    else if (a[mid] == key) r = mid;
    else if (a[mid] < key) r = search(a, mid + 1, hi, key);
    else r = search(a, lo, mid - 1, key);
    depth--;
    return r;
}
```

<details><summary>Full program</summary>

```c title="depth.c"
#include <stdio.h>

int depth, deepest;  // calls active now, and the most active at once

void enter(void) { if (++depth > deepest) deepest = depth; }

long sum(const int a[], int n) {                 // a[0] + ... + a[n-1]
    enter();
    long s = (n == 0) ? 0 : sum(a, n - 1) + a[n - 1];
    depth--;
    return s;
}

int search(const int a[], int lo, int hi, int key) {
    enter();
    int mid = lo + (hi - lo) / 2, r;
    if (lo > hi) r = -1;                         // empty range: not found
    else if (a[mid] == key) r = mid;
    else if (a[mid] < key) r = search(a, mid + 1, hi, key);
    else r = search(a, lo, mid - 1, key);
    depth--;
    return r;
}

int main(void) {
    static int a[1000];
    for (int i = 0; i < 1000; i++) a[i] = 2 * i;  // 0, 2, 4, ..., 1998
    deepest = 0;
    printf("sum = %ld, ", sum(a, 1000));
    printf("deepest stack %d calls\n", deepest);
    deepest = 0;
    printf("search for 1999 = %d, ", search(a, 0, 999, 1999));
    printf("deepest stack %d calls\n", deepest);
    return 0;
}
```

</details>

```text output-of="depth.c"
sum = 999000, deepest stack 1001 calls
search for 1999 = -1, deepest stack 11 calls
```

The recursive sum calls itself with $n$ = 1000, 999, and so on down to 0 before any call returns, so 1001 frames are on the stack at once: $\Theta(n)$ auxiliary space for a job that a loop does in $\Theta(1)$. The binary search looks for 1999, which is larger than every element, so each call keeps the upper half of its range: 1000 elements, then 500, 250, 125, 62, 31, 15, 7, 3 and 1, which makes 10 probes, and an eleventh call finds the range empty. Its depth is $\lfloor \log_2 n \rfloor + 2$ at most, so its auxiliary space is $\Theta(\log n)$. The same search written as a loop keeps only `lo`, `hi` and `mid`, and needs $\Theta(1)$.

Space counts the frames alive at the same moment, which can be far fewer than the calls made. The naive recursive Fibonacci function, `fib(n) = fib(n-1) + fib(n-2)` with `fib(0) = 0` and `fib(1) = 1`, makes 9 calls for `fib(4)`, and the number of calls grows exponentially with $n$. But a call returns before its sibling starts, so at most one path from the top call down to a base case is on the stack at any moment, and that path is at most $n$ calls long. Its time is exponential while its auxiliary space is only $\Theta(n)$.

![The call tree of fib(4): fib(4) calls fib(3) and fib(2), fib(3) calls fib(2) and fib(1), and each fib(2) calls fib(1) and fib(0), 9 calls in all. The path fib(4), fib(3), fib(2), fib(1) is highlighted, and beside the tree the stack at that moment holds those 4 frames, with fib(1) on top.](figures/fib-stack.svg)

*Figure 4. All 9 calls of fib(4) happen over time, but at most 4 frames are on the stack at once.*

> [!DEEPER] Going deeper
> A call is a **tail call** when it is the very last thing a function does, as in `return search(a, mid + 1, hi, key)`. An optimizing compiler may then reuse the current frame instead of pushing a new one, which turns the recursion into a loop and its space into $\Theta(1)$. The C standard does not require this, and compilers usually do it only with optimization turned on, so analyse recursive C code as if every call takes a frame. Neither recursive function in this chapter's program has a tail call: the sum adds `a[n - 1]` after the inner call returns, and the instrumented search runs `depth--` after its call. Only the plain search that ends in `return search(a, mid + 1, hi, key);` has one.

<Quiz id="q7" />

## Recurrences and amortized cost: two previews {#previews}

Two tools that build on this chapter have chapters of their own.

**Recurrences.** The running time of a recursive algorithm is naturally written in terms of itself. Binary search does a constant amount of work $c$ and then searches half the range, so $T(n) = T(n/2) + c$. Unrolling the equation gives $T(n) = T(n/4) + 2c = T(n/8) + 3c$, and after $\log_2 n$ halvings $T(n) = T(1) + c \log_2 n$, so $T(n) = \Theta(\log n)$. Merge sort splits the input in two, sorts both halves and merges them in linear time, so $T(n) = 2T(n/2) + cn$, which solves to $\Theta(n \log n)$. Recursion trees and the master theorem, which solve such equations in general, are in [divide and conquer and recurrences](/divide-and-conquer-and-recurrences#master).

**Amortized cost.** Some operations are usually cheap and occasionally expensive. Appending to an array that doubles its capacity when it is full sometimes copies every element, yet any sequence of $n$ appends copies fewer than $2n$ elements in total, so each append costs $O(1)$ amortized. Like the shared `j` in the exam function, the argument bounds a total over a whole sequence. Amortized cost is a worst-case guarantee for every sequence, and it needs no assumption about random inputs. [Dynamic arrays and amortized analysis](/dynamic-arrays-and-amortized-analysis#aggregate) develops it.

**Measuring.** Asymptotic analysis predicts how time grows; a timer measures it on one machine. The two together make a good check of an analysis: double $n$ and see whether the measured time roughly doubles, quadruples or grows eight times. How to time C code reliably is covered in [profiling for performance tuning in C](/profiling-for-performance-tuning-in-c), and [performance of modern Java](/performance-of-modern-java) shows what a just-in-time compiler adds to the picture.

## Interview questions {#interview}

These questions come up again and again in interviews, and each has a short exact answer.

**Is $O(2n)$ different from $O(n)$?** No. Any $f(n) \le c \cdot 2n$ also satisfies $f(n) \le (2c)\,n$, and the converse holds with $c/2$, so the two sets are equal. Constant factors never change a class. They still decide which of two algorithms is faster on a real machine: between algorithms of the same class at every size, and between different classes below the crossover point, as in the [comparison of $100\,n \log_2 n$ with $n^2$](#growth).

**What is the best case of binary search?** $\Theta(1)$: the first probe can hit the key. Its worst case is $\Theta(\log n)$, and the recursive version also uses $\Theta(\log n)$ stack space where the loop needs $\Theta(1)$.

**What is the complexity of this loop?** The answer depends on how the loop variable changes, so read each loop header carefully.

**Problem.** An outer loop `for (i = 1; i < n; i *= 2)` contains an inner loop `for (j = 0; j < i; j++)`, whose body costs one step. How many times does the body run, as an exact count for $n = 100$ and as a $\Theta$ class?

> [!SOLUTION] Show solution
>
> 1. The outer loop takes $i = 1, 2, 4, 8, 16, 32, 64$, which are the 7 powers of two below 100.
> 2. The inner loop runs $i$ times on each outer pass, so the body runs
>
>    $$
>    1 + 2 + 4 + \cdots + 64 = 127
>    $$
>
>    times.
>
> 3. In general the outer loop makes $k = \lceil \log_2 n \rceil$ passes and the sum is $2^k - 1$. Since $2^{k-1} < n$, this is less than $2n$, and since the last term $2^{k-1}$ is at least $n/2$, it is at least $n/2$.
> 4. The loop is $\Theta(n)$. Multiplying "$\log n$ outer passes" by "up to $n$ inner passes" gives the true but loose bound $O(n \log n)$; adding up the passes gives the exact answer.

<Quiz id="q8" />

The question to carry into every later chapter is the one this problem asks: how many times does each line run, in which case, and how much is alive on the stack at once. The [next chapter](/dsa-arrays) applies it to the simplest data structure, the array, where reading `a[i]` costs $\Theta(1)$ and inserting at the front costs $\Theta(n)$.
