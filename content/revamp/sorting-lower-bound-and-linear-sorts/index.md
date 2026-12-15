---
title: "How Fast Can We Sort? The Comparison Lower Bound, Counting Sort and Radix Sort"
slug: "sorting-lower-bound-and-linear-sorts"
date: "2026-12-14"
updated: "2026-12-14"
description: "Why every sort that only compares keys needs about n log n comparisons in the worst case and on average, and how counting sort, radix sort and bucket sort go below that bound by using the keys themselves. The chapter ends with a table of every sort in the series and a guide to choosing one."
tags: [data-structures, algorithms, sorting, lower-bound, decision-tree, counting-sort, radix-sort, bucket-sort, c]
series: "Data Structures and Algorithms"
series_order: 35
teaches: [decision-tree-model, comparison-sort-lower-bound, log-factorial-stirling, counting-sort, stable-counting-sort-prefix-sums, radix-sort-lsd, radix-sort-correctness-by-stability, radix-base-choice, negative-keys-in-radix, bucket-sort, when-linear-sorts-apply, quadratic-vs-nlogn-landscape, choosing-a-sort]
mentions: [comparison-sort-model, stability, in-place-sorting, adaptive-sorting, inversions, big-omega, big-theta, best-worst-average-case, insertion-sort, shell-sort, merge-sort, heapsort, randomized-quicksort, introsort, three-way-partition-duplicates, k-way-merge, twos-complement, dutch-national-flag, qsort-comparator, trie, strux-workbench]
prerequisites: [introduction-to-sorting, insertion-sort, merge-sort, heaps-priority-queues-and-heapsort, performance-of-algorithms]
merged_from: []
---

Merge sort and heapsort sort $n$ values with $\Theta(n \log n)$ comparisons in the worst case, and quicksort does so on average. This chapter proves that no algorithm that learns about the keys only by comparing them can do better: every such algorithm needs about $n \log_2 n$ comparisons on some input, and on average as well. "Can you sort faster than $n \log n$?" is a classic interview question.

The second half shows how to go below that bound by stepping outside the comparison model. Counting sort uses each small integer key as an array index, radix sort applies counting sort one digit at a time, and bucket sort spreads evenly distributed keys over buckets. The chapter ends with a table of every sort in this series and a guide to choosing one.

**Prerequisites:** [Sorting basics](/introduction-to-sorting) for the comparison model and stability, [merge sort](/merge-sort) and [heapsort](/heaps-priority-queues-and-heapsort#heapsort) for the $\Theta(n \log n)$ sorts, and [asymptotic analysis](/performance-of-algorithms) for $\Omega$ and $\Theta$.

## Sorting as a tree of questions {#decision-tree}

In the [comparison model](/introduction-to-sorting#comparison-model), a sorting algorithm may look at two keys only by asking whether one is less than or equal to the other. Everything it does afterwards, which keys it compares next and where it moves them, depends only on the answers it has received so far. This restriction makes a lower bound possible, and the answers are easiest to study when drawn as a tree.

Take [insertion sort](/insertion-sort) on three distinct keys a, b and c. It first asks whether a ≤ b. If so, it inserts c by asking whether b ≤ c, and if that fails, whether a ≤ c. If a > b, the sorted prefix is b a, and inserting c asks whether a ≤ c and then whether b ≤ c. Figure 1 draws every possible run.

![A binary tree. The root asks a ≤ b. Its yes branch asks b ≤ c: yes ends at the leaf a b c, no asks a ≤ c, whose yes leaf is a c b and whose no leaf is c a b. The root's no branch asks a ≤ c: yes ends at the leaf b a c, no asks b ≤ c, whose yes leaf is b c a and whose no leaf is c b a. Labels on the left mark the rows reached after 1, 2 and 3 comparisons; two leaves sit in the row after 2 comparisons and four in the row after 3.](figures/decision-tree.svg)

*Figure 1. The decision tree of insertion sort on three keys. Each internal node is one comparison, and each leaf is one of the 6 possible orders.*

> [!DEFINITION] Decision tree
> The decision tree of a comparison sort for input size $n$ has one internal node for each comparison $a_i \le a_j$ the algorithm may make, with one child for each answer. Each leaf is the end of a run and is labelled with the order the algorithm outputs. A run on one input follows one path from the root to a leaf, and the number of comparisons it makes is the number of edges on that path.

The worst-case number of comparisons is therefore the length of the longest root-to-leaf path, counted in edges. (This series measures the [height of a tree](/introduction-to-trees#height-depth) in nodes, which is one more.) In Figure 1 the runs that end at a b c and b a c make 2 comparisons and the other four make 3, so insertion sort on three keys needs 3 comparisons in the worst case.

The whole argument rests on one observation: **two inputs that need different rearrangements must end at different leaves.** Suppose the inputs 1 2 3 and 2 1 3 reached the same leaf. They gave the same answer to every comparison on the way, so the algorithm made the same moves on both and applied the same rearrangement of positions, which sorts at most one of them. A correct comparison sort on $n$ distinct keys therefore has at least $n!$ reachable leaves, one for each order of the input.

## The comparison lower bound {#lower-bound}

> [!THEOREM] Comparison lower bound
> Every comparison sort makes at least $\lceil \log_2(n!) \rceil$ comparisons on some input of $n$ distinct keys. Since $\log_2(n!) = \Theta(n \log n)$, the worst case of every comparison sort is $\Omega(n \log n)$.

> [!PROOF]
> Let $d$ be the number of comparisons on the longest root-to-leaf path. The root is the only node reached after 0 comparisons, and each comparison at most doubles the number of nodes reached, so the tree has at most $2^d$ leaves. The leaves include all $n!$ orders, so
>
> $$
> 2^d \ge n!, \quad \text{that is,} \quad d \ge \log_2(n!).
> $$
>
> A number of comparisons is a whole number, so $d \ge \lceil \log_2(n!) \rceil$.

For three keys, $\log_2 6 \approx 2.58$, so 3 comparisons are needed, and the tree in Figure 1 shows that insertion sort achieves exactly 3. Five keys have $5! = 120$ orders, and $2^6 = 64 < 120 \le 128 = 2^7$, so every comparison sort needs 7 comparisons on some input of five keys. For ten keys, $10! = 3\,628\,800$ lies between $2^{21}$ and $2^{22}$, so at least 22 comparisons are needed.

The program below prints the bound for up to 12 keys next to the worst case of merge sort, $n\lceil \log_2 n\rceil - 2^{\lceil \log_2 n\rceil} + 1$ comparisons, which the [merge sort chapter](/merge-sort#exact-counts) derives.

```c title="lower.c"
#include <math.h>
#include <stdio.h>

int ceil_log2(unsigned long long x) {      // smallest d with 2^d >= x
    int d = 0;
    while ((1ULL << d) < x) d++;
    return d;
}

int main(void) {
    unsigned long long fact = 1;
    printf(" n         n!  bound  merge sort\n");
    for (int n = 1; n <= 12; n++) {
        fact *= n;
        int k = ceil_log2(n);               // levels of merging
        printf("%2d %10llu %6d %11d\n", n, fact, ceil_log2(fact), n * k - (1 << k) + 1);
    }
    double n = 1e6;
    printf("n = 10^6: log2(n!) = %.0f, n log2 n = %.0f\n", lgamma(n + 1) / log(2), n * log2(n));
}
```

```text output-of="lower.c"
 n         n!  bound  merge sort
 1          1      0           0
 2          2      1           1
 3          6      3           3
 4         24      5           5
 5        120      7           8
 6        720     10          11
 7       5040     13          14
 8      40320     16          17
 9     362880     19          21
10    3628800     22          25
11   39916800     26          29
12  479001600     29          33
n = 10^6: log2(n!) = 18488885, n log2 n = 19931569
```

Merge sort meets the bound up to four keys and stays close to it after that, with 25 comparisons against 22 for ten keys. The gap grows in proportion to $n$, while both columns grow like $n \log_2 n$. The last line uses `lgamma(n + 1)`, which is $\ln(n!)$ computed without forming $n!$; the next section explains its value.

### How fast log2(n!) grows {#log-factorial}

The bound is useful only once we know how large $\log_2(n!)$ is, and two simple estimates settle its order. Each of the $n$ factors of $n!$ is at most $n$, so $n! \le n^n$. The largest half of the factors are each at least $n/2$, so $n! \ge (n/2)^{n/2}$. Taking logarithms gives

$$
\begin{aligned}
\log_2(n!) &\le n \log_2 n,\\
\log_2(n!) &\ge \tfrac{n}{2} \log_2 \tfrac{n}{2}.
\end{aligned}
$$

The lower estimate equals $\tfrac12 n \log_2 n - \tfrac12 n$, which is at least $\tfrac14 n \log_2 n$ once $n \ge 4$. So $\log_2(n!)$ lies between two constant multiples of $n \log_2 n$, that is, $\log_2(n!) = \Theta(n \log n)$. For 16 keys the estimates give $24 \le \log_2(16!) \approx 44.25 \le 64$.

Stirling's formula, $n! \approx \sqrt{2\pi n}\,(n/e)^n$, gives the leading terms:

$$
\begin{aligned}
\log_2(n!) \approx{} & n \log_2 n - n \log_2 e\\
&+ \tfrac12 \log_2(2\pi n),
\end{aligned}
$$

with $\log_2 e \approx 1.443$. For a million keys this is about 18.49 million comparisons, against $n \log_2 n \approx 19.93$ million, which matches the program's last line. So no comparison sort can sort every input of a million distinct keys with fewer than about 18.49 million comparisons.

Merge sort and heapsort take $O(n \log n)$ time in the worst case, so they are **asymptotically optimal** comparison sorts: no comparison sort has a worst case that grows more slowly. Merge sort is close even in the leading constant, since for $n$ a power of 2 its worst case is $n \log_2 n - n + 1$ comparisons.

<Quiz id="q1" />

### The average case is no better {#average-case}

The theorem bounds the worst case. A sort could still be fast on most inputs and slow on a few, as quicksort is, so one may hope for a better average. The decision tree rules that out as well. If all $n!$ orders of distinct keys are equally likely, the average number of comparisons is the average depth of the $n!$ leaves they reach, and in a binary tree with $L$ leaves the average leaf depth is at least $\log_2 L$.

To see why, give a leaf at depth $d$ the weight $2^{-d}$. The root has weight 1, and each comparison splits a node's weight evenly between its two children, so the weights of all leaves add up to at most 1. Now suppose the $L$ leaves had an average depth $\bar d$ below $\log_2 L$. The curve $2^{-x}$ bends upward (it is convex), so the average of the weights is at least the weight at the average depth, $2^{-\bar d}$. This is Jensen's inequality; for two leaves at depths 1 and 3 it reads $\tfrac12(\tfrac12 + \tfrac18) = \tfrac{5}{16} \ge \tfrac14 = 2^{-2}$. The weights would then add up to at least $L \cdot 2^{-\bar d} > L \cdot 2^{-\log_2 L} = 1$, which is impossible.

So every comparison sort makes at least $\log_2(n!)$ comparisons on average over random orders, which is again $\Omega(n \log n)$. In Figure 1 the six leaves have depths 2, 3, 3, 2, 3 and 3, so the average is $16/6 \approx 2.67$, just above $\log_2 6 \approx 2.58$. [Quicksort](/quick-sort#average-case) with a random pivot makes about $2n \ln n \approx 1.39\, n \log_2 n$ comparisons on average, so it is within a factor of about 1.39 of the best possible average.

> [!WARNING]
> The bound has limits that interviewers like to probe. It counts comparisons, so an algorithm that learns about the keys in another way is not covered, and the rest of this chapter is about such algorithms. It bounds the worst and the average case, so it allows a fast best case: insertion sort makes only $n - 1$ comparisons on sorted input. And it assumes distinct keys in any order; an input with only three distinct values has far fewer possible outcomes, and a three-way partition sorts it in one pass.

> [!DEEPER] Going deeper
> A randomized comparison sort, such as quicksort with a random pivot, is a random choice among decision trees, one tree for each sequence of random numbers. Every one of those trees has average leaf depth at least $\log_2(n!)$, so the expected number of comparisons on a random order is at least $\log_2(n!)$, and therefore some fixed input has an expected cost of at least $\log_2(n!)$ as well. Randomness does not beat the bound.
>
> The bound is not always exact. The smallest worst case of any algorithm for $n$ keys is known for small $n$: it equals $\lceil \log_2(n!) \rceil$ for every $n$ up to 11, but 12 keys need 30 comparisons although the bound is 29. Five keys can be sorted with 7 comparisons, one fewer than merge sort, by the Ford-Johnson merge insertion algorithm, which compares keys in pairs, sorts the winners recursively, and inserts the losers into that chain by binary search in a carefully chosen order. Volume 3 of Knuth's *The Art of Computer Programming* works these cases out.

<Quiz id="q2" />

## Counting sort {#counting-sort}

Counting sort leaves the comparison model in the simplest way. Suppose every key is an integer between 0 and $K$. Instead of comparing keys, the algorithm uses each key as an index into an array of $K + 1$ counters. Reading `count[a[i]]` selects one of $K + 1$ places in a single step, which is far more than the two outcomes of a comparison, so the decision-tree argument does not apply. The algorithm has three steps.

1. **Tally.** Set `count[v]` to the number of keys equal to $v$.
2. **Prefix sums.** Replace each counter by the running total, so that `count[v]` is the number of keys at most $v$. This is the index one past the last place where a $v$ belongs in the output.
3. **Place.** Walk the input from the last element to the first. For each key $v$, decrement `count[v]` and store the element at `out[count[v]]`.

The program is the version Strux animates, for keys from 0 to 9.

```c title="counting.c"
#include <stdio.h>
#define K 9                                 // every key is between 0 and K

void counting_sort(int a[], int out[], int n) {
    int count[K + 1] = {0};
    for (int i = 0; i < n; i++)             // 1. tally each key
        count[a[i]]++;
    for (int v = 1; v <= K; v++)            // 2. count[v] = keys <= v
        count[v] += count[v - 1];
    for (int i = n - 1; i >= 0; i--) {     // 3. place, last to first
        count[a[i]]--;
        out[count[a[i]]] = a[i];
    }
}

int main(void) {
    int a[] = {3, 6, 4, 1, 3, 4, 1, 4}, out[8];
    counting_sort(a, out, 8);
    for (int i = 0; i < 8; i++) printf("%d%c", out[i], i < 7 ? ' ' : '\n');
}
```

```text output-of="counting.c"
1 1 3 3 4 4 4 6
```

<StruxReplay input="verify/strux/counting-default.json" label="Watch this counting sort in Strux" />

On the input 3 6 4 1 3 4 1 4, the tally gives `count[1]` = 2, `count[3]` = 2, `count[4]` = 3 and `count[6]` = 1. The prefix sums turn the ten counters for the keys 0 to 9 into 0 2 2 4 7 7 8 8 8 8. They say, for example, that the 4s fill positions 4, 5 and 6, because 4 keys are at most 3 and 7 keys are at most 4. The backward pass meets the last 4 first, at index 7, and puts it at position 6. The last 1 goes to position 1, the middle 4 to position 5, and so on, until the first 3 lands at position 2. The output is 1 1 3 3 4 4 4 6, after 8 placements and no comparisons.

![Four rows of boxes. The input a holds 3 6 4 1 3 4 1 4 at indexes 0 to 7. The tally row shows the counters for the keys 0 to 9: 0 2 0 2 3 0 1 0 0 0. The prefix-sum row shows 0 2 2 4 7 7 8 8 8 8. The output row holds 1 1 3 3 4 4 4 6; under each output value is the input index it came from: 3, 6, 0, 4, 2, 5, 7 and 1, so the three 4s, from input indexes 2, 5 and 7, keep their order.](figures/counting-sort.svg)

*Figure 2. Counting sort on 3 6 4 1 3 4 1 4. The small numbers under the output give the input index each value came from.*

### Why the last pass runs backwards {#stable-counting}

The three 4s sit at input indexes 2, 5 and 7 and land at output positions 4, 5 and 6 in the same order, so counting sort is **stable**, and the direction of the last loop is the reason. After the prefix sums, `count[v]` points just past the block of $v$'s, so the block is filled from its right end, and the input must be read from its right end for the last $v$ to take the last place. A forward pass with the same counters would put the first 4 at position 6 and the last at position 4, reversing every group of equal keys. A forward pass is stable if the counters are first turned into start positions, so that `count[v]` is the number of keys less than $v$, and each counter is incremented after a placement; textbooks use both versions.

Stability does not matter for plain integers, because equal integers cannot be told apart, and a simpler program could just write each value $v$ out `count[v]` times. It matters as soon as each key carries other data, such as records sorted by age, and it is what makes radix sort work.

**Cost.** The tally and the placement take $n$ steps each and the prefix sums $K$ steps, so counting sort runs in $\Theta(n + K)$ time on every input and needs $\Theta(n + K)$ extra space for `out` and `count`. When $K$ is at most a constant times $n$, it sorts in linear time: a million integers between 0 and 999 take about two million simple steps plus a thousand for the counters, against roughly 20 million comparisons for merge sort. When $K$ is large the method fails. Keys up to $10^9$ would need a billion counters, about 4 GB of memory, even to sort ten numbers.

<Quiz id="q3" />

## Radix sort {#radix-sort}

Radix sort handles large keys by sorting on one digit at a time with a stable counting sort, so the counters only cover the values of one digit. The surprising rule is the order of the passes: LSD radix sort starts from the **least significant digit**. Figure 3 shows the three passes on 170, 45, 75, 90, 802, 24, 2, 66.

![Four columns of eight numbers each. The first column is the input 170, 45, 75, 90, 802, 24, 2, 66. The second, after sorting by the ones digit, is 170, 90, 802, 2, 24, 45, 75, 66. The third, after sorting by the tens digit, is 802, 2, 24, 45, 66, 170, 75, 90. The fourth, after sorting by the hundreds digit, is 2, 24, 45, 66, 75, 90, 170, 802. In each column the digit used by the next pass is underlined, and an underline with no digit above it marks a leading 0.](figures/radix-passes.svg)

*Figure 3. LSD radix sort on eight numbers. Each pass is a stable sort on one digit, and numbers with the same digit keep the order of the previous column.*

- Pass 1 sorts by the ones digit and gives 170, 90, 802, 2, 24, 45, 75, 66. Numbers with the same ones digit keep their input order: 170 before 90, 802 before 2, and 45 before 75.
- Pass 2 sorts by the tens digit and gives 802, 2, 24, 45, 66, 170, 75, 90. Both 170 and 75 have tens digit 7, and 170 stays ahead of 75 because it was ahead after pass 1.
- Pass 3 sorts by the hundreds digit, which is 0 for every number below 100, and gives 2, 24, 45, 66, 75, 90, 170, 802.

<StruxReplay input="verify/strux/radix-old.json" label="Watch these three passes in Strux" />

Strux's ten bins, emptied from bin 0 up, make the same stable pass as a counting sort on the digit, so its order after each pass is the one above. The program below uses counting sort for each pass and prints the array after it.

```c title="radix10.c"
#include <stdio.h>
#define N 8

void digit_pass(int a[], int n, int exp) {  // stable counting sort on one digit
    int out[N], count[10] = {0};
    for (int i = 0; i < n; i++) count[a[i] / exp % 10]++;
    for (int d = 1; d < 10; d++) count[d] += count[d - 1];
    for (int i = n - 1; i >= 0; i--) out[--count[a[i] / exp % 10]] = a[i];
    for (int i = 0; i < n; i++) a[i] = out[i];
}

int main(void) {
    int a[N] = {170, 45, 75, 90, 802, 24, 2, 66}, max = a[0];
    for (int i = 1; i < N; i++)
        if (a[i] > max) max = a[i];
    for (int exp = 1; max / exp > 0; exp *= 10) {
        digit_pass(a, N, exp);
        printf("exp %3d:", exp);
        for (int i = 0; i < N; i++) printf(" %d", a[i]);
        printf("\n");
    }
}
```

```text output-of="radix10.c"
exp   1: 170 90 802 2 24 45 75 66
exp  10: 802 2 24 45 66 170 75 90
exp 100: 2 24 45 66 75 90 170 802
```

The number of passes comes from the largest key. 802 has three digits, so the loop runs for `exp` equal to 1, 10 and 100 and stops when `max / exp` reaches 0. For keys of ten digits, the last `exp *= 10` would overflow an `int`, which is undefined behaviour, and that is one more reason to sort full-range integers by bytes, as a later section does.

### Why least significant digit first works {#radix-correctness}

> [!THEOREM] Radix sort is correct
> If every pass is stable, then after pass $t$ of LSD radix sort the keys are sorted by the number formed by their last $t$ digits. After the last pass they are sorted.

> [!PROOF]
> By induction on $t$. After pass 1 the keys are sorted by their last digit, since that is what the pass sorts by. Assume the claim after pass $t - 1$, and take two keys $x$ and $y$ whose last $t$ digits form a smaller number for $x$. If their digits in position $t$ differ, $x$ has the smaller one, and pass $t$ puts $x$ first. If those digits are equal, then the last $t - 1$ digits of $x$ form the smaller number, so $x$ is ahead of $y$ before pass $t$, and a stable pass keeps it ahead.

Both cases are needed, and stability is what the second case uses. Take 13 and 11. The ones pass gives 11 13. If the tens pass were not stable, it could see two keys with tens digit 1 and swap them, ending with 13 11. This is why radix sort is built on counting sort. The order of the passes matters too: stable passes from the most significant digit down would make the last digit the most important one.

With $d$ digits in base $b$, radix sort makes $d$ passes, each costing $\Theta(n + b)$, so it runs in $\Theta(d(n + b))$ time on every input, with $\Theta(n + b)$ extra space. The example made 3 passes over 8 numbers with 10 counters each.

> [!DEEPER] Going deeper
> MSD radix sort starts from the most significant digit instead. It splits the keys into one bucket per first digit and then sorts each bucket on its own, recursively, by the next digit. Since the buckets are never mixed again, the passes need not be stable, and a bucket with one key is finished at once. This suits strings of different lengths, which are compared in dictionary order from the first letter, and the recursion has exactly the shape of a [trie](/tries#shape). LSD radix sort suits keys of fixed length: integers of a fixed width, dates written as YYYYMMDD, or codes of a fixed number of characters.

<Quiz id="q4" />

### Choosing the base {#radix-base}

A key below $b^d$ has $d$ digits in base $b$, and each pass costs $\Theta(n + b)$, so a larger base means fewer passes but more counters. Computers make a power of 2 the natural base: a digit is then a group of $r$ bits, and the [shift and mask operators](/are-you-logical) extract it, so `(x >> (8 * p)) & 0xFF` is byte $p$ of `x`. A $w$-bit key has $\lceil w/r \rceil$ digits of $r$ bits, and each pass uses $2^r$ counters. For a million 32-bit keys:

| Digit size $r$ | Passes | Counters | Steps, $\lceil w/r \rceil (n + 2^r)$ |
|---|---|---|---|
| 4 bits | 8 | 16 | 8,000,128 |
| 8 bits | 4 | 256 | 4,001,024 |
| 11 bits | 3 | 2,048 | 3,006,144 |
| 16 bits | 2 | 65,536 | 2,131,072 |

The step count is smallest when the passes are few and $2^r$ stays well below $n$: 20-bit digits, with $2^{20} \approx n$, would cost 4,097,152 steps. Asymptotically, $r$ near $\log_2 n$ gives $\Theta(wn / \log n)$ time. In practice the count array should also stay small. 65,536 counters of 4 bytes take 256 KiB, and the placements scatter over 65,536 places in memory, which uses the caches poorly, so 8-bit digits, four passes for 32-bit keys, are the usual choice.

The same formula says when radix sort is really linear. Integers in the range 0 to $n^c - 1$ have $c$ digits in base $n$, so radix sort with base $n$ sorts them in $c$ passes of $\Theta(n)$ each. For keys that fit in a machine word, as in the table, the number of passes is a constant and the time is $\Theta(n)$.

<Quiz id="q5" />

### Negative keys {#negative-keys}

The base-10 program assumes that every key is at least 0. A negative key breaks it in two ways. In C, integer division truncates toward zero, so for $-45$ the digit `-45 / 1 % 10` is $-5$, and `count[-5]` lies outside the array, which is undefined behaviour. And the number of passes comes from the maximum, so if every key is negative, `max / exp > 0` is false at once and the array comes back unsorted. Three fixes are common.

- Subtract the minimum from every key, sort, and add it back. This works when the range, maximum minus minimum, fits in the key type.
- Move the negative keys to the front, sort them by absolute value, reverse that part, and sort the non-negative keys after it.
- For [two's complement](/type-promotion-in-c) integers, flip the sign bit. Read as unsigned 32-bit numbers, the values `x ^ 0x80000000` keep the order of the signed values: `INT32_MIN` becomes 0, $-1$ becomes `0x7FFFFFFF`, 0 becomes `0x80000000` and `INT32_MAX` becomes `0xFFFFFFFF`. A radix sort on the flipped bits therefore sorts the signed keys.

The program below uses the third fix with byte digits. Each pass is the counting sort of the base-10 program applied to one byte, writing into a second buffer that is copied back.

```c id="radix32-key"
// byte p of x (p = 0 is the lowest byte), after flipping the sign bit
// so that the unsigned order of the bits matches the signed order of x
static unsigned byte_of(int32_t x, int p) {
    return (((uint32_t)x ^ 0x80000000u) >> (8 * p)) & 0xFFu;
}

void radix_sort(int32_t a[], int32_t tmp[], int n) {
    for (int p = 0; p < 4; p++) {              // four passes, lowest byte first
        int count[256] = {0};
        for (int i = 0; i < n; i++) count[byte_of(a[i], p)]++;
        for (int d = 1; d < 256; d++) count[d] += count[d - 1];
        for (int i = n - 1; i >= 0; i--) tmp[--count[byte_of(a[i], p)]] = a[i];
        memcpy(a, tmp, (size_t)n * sizeof a[0]);
    }
}
```

<details><summary>Full program</summary>

```c title="radix32.c"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

// byte p of x (p = 0 is the lowest byte), after flipping the sign bit
// so that the unsigned order of the bits matches the signed order of x
static unsigned byte_of(int32_t x, int p) {
    return (((uint32_t)x ^ 0x80000000u) >> (8 * p)) & 0xFFu;
}

void radix_sort(int32_t a[], int32_t tmp[], int n) {
    for (int p = 0; p < 4; p++) {              // four passes, lowest byte first
        int count[256] = {0};
        for (int i = 0; i < n; i++) count[byte_of(a[i], p)]++;
        for (int d = 1; d < 256; d++) count[d] += count[d - 1];
        for (int i = n - 1; i >= 0; i--) tmp[--count[byte_of(a[i], p)]] = a[i];
        memcpy(a, tmp, (size_t)n * sizeof a[0]);
    }
}

int main(void) {
    int32_t a[] = {300, -7, INT32_MAX, 0, -300, 65536, INT32_MIN, 7}, tmp[8];
    radix_sort(a, tmp, 8);
    for (int i = 0; i < 8; i++) printf("%" PRId32 "%s", a[i], i < 7 ? " " : "\n");
}
```

```text output-of="radix32.c"
-2147483648 -300 -7 0 7 300 65536 2147483647
```

</details>

The flip costs one exclusive or per digit and no extra pass, so four passes with 256 counters each sort any array of 32-bit integers, negative or not.

> [!DEEPER] Going deeper
> Floating-point keys can be radix sorted by the same trick. For non-negative IEEE 754 numbers, the bit patterns read as unsigned integers are in the same order as the values, because the exponent sits above the fraction ([floating-point numbers](/know-your-floats-better) explains the layout). Negative numbers are stored as sign and magnitude, so their patterns run in the reverse order. Flipping every bit of a negative number and only the sign bit of a non-negative one makes the unsigned order match the numeric order for all values except NaNs.

> [!STRUX] Practice in Strux
> - [Counting sort](strux:topic/counting-sort) has presets such as "All the same" and "Only 0 and 9"; predict the prefix sums before pressing play.
> - [Radix sort against counting sort](strux:compare/radix-sort,counting-sort) runs both on the same numbers; type 7 3 9 1 5, which both can sort, and compare the move counters.

## Bucket sort {#bucket-sort}

Counting sort and radix sort use the digits of the keys. Bucket sort uses an assumption about how the keys are spread. If the keys are spread evenly over a known range, divide the range into equal intervals called buckets, put each key into its bucket with one arithmetic step, sort each bucket with insertion sort, and read the buckets out in order. Every key in bucket $b$ is smaller than every key in bucket $b + 1$, so the concatenation is sorted.

Strux's version takes values from 0 to 99 with 5 buckets of width 20. A value $v$ goes to bucket $\lfloor 5v/100 \rfloor$, so bucket $b$ holds the values from $20b$ to $20b + 19$.

```c id="bucket-key"
// values 0..99: bucket b takes the range 20b to 20b + 19
void bucket_sort(int a[], int n) {
    int bucket[B][MAXN], size[B] = {0};
    for (int i = 0; i < n; i++) {
        int b = a[i] * B / 100;
        bucket[b][size[b]++] = a[i];
    }
    for (int b = 0; b < B; b++)
        insertion_sort(bucket[b], size[b]);
    int k = 0;
    for (int b = 0; b < B; b++)
        for (int j = 0; j < size[b]; j++) a[k++] = bucket[b][j];
}
```

<details><summary>Full program</summary>

```c title="bucket.c"
#include <stdio.h>
#define B 5           // number of buckets
#define MAXN 12       // most values one bucket can hold
int comps;            // key comparisons v[j] > key

void insertion_sort(int v[], int m) {
    for (int i = 1; i < m; i++) {
        int key = v[i], j = i - 1;
        while (j >= 0) {
            comps++;
            if (v[j] <= key) break;
            v[j + 1] = v[j];
            j--;
        }
        v[j + 1] = key;
    }
}

// values 0..99: bucket b takes the range 20b to 20b + 19
void bucket_sort(int a[], int n) {
    int bucket[B][MAXN], size[B] = {0};
    for (int i = 0; i < n; i++) {
        int b = a[i] * B / 100;
        bucket[b][size[b]++] = a[i];
    }
    for (int b = 0; b < B; b++)
        insertion_sort(bucket[b], size[b]);
    int k = 0;
    for (int b = 0; b < B; b++)
        for (int j = 0; j < size[b]; j++) a[k++] = bucket[b][j];
}

void run(int a[], int n) {
    comps = 0;
    bucket_sort(a, n);
    for (int i = 0; i < n; i++) printf("%d ", a[i]);
    printf("| %d key comparisons\n", comps);
}

int main(void) {
    int spread[] = {56, 12, 94, 35, 70, 42, 7, 88, 29, 61, 23};
    int crowd[] = {49, 45, 43, 41, 47, 40, 44};
    run(spread, 11);
    run(crowd, 7);
}
```

```text output-of="bucket.c"
7 12 23 29 35 42 56 61 70 88 94 | 7 key comparisons
40 41 43 44 45 47 49 | 17 key comparisons
```

</details>

The 11 values 56 12 94 35 70 42 7 88 29 61 23 are spread out, so each bucket receives two or three of them, and sorting the buckets takes 7 key comparisons in all. The 7 values 49 45 43 41 47 40 44 all lie between 40 and 59, so they all land in bucket 2, and the insertion sort inside it does all the work: 17 key comparisons and 15 shifts, one shift per inversion, which is insertion sort's quadratic behaviour on a single bucket.

<StruxReplay input="verify/strux/bucket-one.json" label="Watch the crowded bucket in Strux" />

Strux's comparison counter shows 21 for this input, because it also counts the 4 loop tests that stop at the left end of the bucket without comparing two values.

![Two panels with five buckets each, labelled 0 to 19, 20 to 39, 40 to 59, 60 to 79 and 80 to 99. Top, spread-out input: the buckets hold 12 7, then 35 29 23, then 56 42, then 70 61, then 94 88, and sorting them costs 7 key comparisons. Bottom, crowded input: the first two and the last two buckets are empty and the middle bucket holds all seven values 49 45 43 41 47 40 44, and sorting it costs 17 key comparisons.](figures/bucket-sort.svg)

*Figure 4. Bucket sort with five buckets. Spread-out keys give short buckets; crowded keys give one long bucket and insertion sort's quadratic cost.*

**Expected time.** Take $n$ keys drawn independently and uniformly from $[0, 1)$ and $n$ buckets, where bucket $i$ holds $[i/n, (i+1)/n)$. Let $n_i$ be the number of keys in bucket $i$. Insertion sort on that bucket costs $O(n_i^2)$, so the question is the expected value of $n_i^2$. Each key lands in bucket $i$ with probability $1/n$, so $n_i$ is binomial with mean 1 and variance $n \cdot \frac1n (1 - \frac1n) = 1 - \frac1n$, and

$$
\begin{aligned}
E[n_i^2] &= \operatorname{Var}[n_i] + E[n_i]^2\\
&= 2 - \tfrac{1}{n}.
\end{aligned}
$$

Distributing and concatenating take $\Theta(n)$ time, and the $n$ buckets cost $\sum_i O(E[n_i^2]) = n \cdot O(2 - 1/n) = O(n)$ in expectation. So bucket sort runs in $\Theta(n)$ expected time on uniform keys.

The worst case is the crowded input: if all keys fall into one bucket, bucket sort is insertion sort on the whole array, $\Theta(n^2)$. Sorting each bucket with merge sort instead caps the worst case at $\Theta(n \log n)$. Bucket sort does not contradict the average-case lower bound, because putting a key into its bucket is arithmetic on the key, which a comparison sort may not do. It is stable when the inner sort is stable and each bucket keeps the arrival order, and it uses $\Theta(n + m)$ extra space for $m$ buckets.

<Quiz id="q6" />

> [!STRUX] Practice in Strux
> - [Bucket sort](strux:topic/bucket-sort) has the presets "Empty buckets" and "Repeats"; predict which bucket each value enters before pressing play.
> - [Bucket sort against radix sort](strux:compare/bucket-sort,radix-sort) runs both on the same numbers; type 49 45 43 41 47 40 44 and compare the counters; radix sort makes no comparisons at all.

## When linear-time sorts apply {#when-linear}

Counting sort, radix sort and bucket sort beat the lower bound only because they assume something about the keys.

- The keys must be integers, or values that map to integers without changing their order: characters, dates written as YYYYMMDD, fixed-length strings, and floating-point numbers through the bit trick above.
- Counting sort needs a range $K$ no larger than a small multiple of $n$, radix sort needs keys of a bounded length, and bucket sort needs a known and roughly even distribution.
- They cannot sort with a comparison function supplied by the caller. A general library sort such as C's [`qsort`](/function-pointers-are-easy) receives only a function that compares two elements, so it must be a comparison sort.
- They need $\Theta(n + K)$ extra memory and several passes over the data, and for small arrays the counters dominate: sorting 8 numbers with four byte passes clears 1,024 counters.

## Every sort in this series {#landscape}

The table collects the sorts of this series. Times are numbers of basic steps, $I$ is the number of [inversions](/introduction-to-sorting#inversions) of the input, and extra space is auxiliary space beyond the input array.

| Sort | Best | Average | Worst | Extra space | Stable | Adaptive |
|---|---|---|---|---|---|---|
| Bubble (with the flag) | $\Theta(n)$ | $\Theta(n^2)$ | $\Theta(n^2)$ | $O(1)$ | yes | partly |
| Selection | $\Theta(n^2)$ | $\Theta(n^2)$ | $\Theta(n^2)$ | $O(1)$ | no | no |
| Insertion | $\Theta(n)$ | $\Theta(n^2)$ | $\Theta(n^2)$ | $O(1)$ | yes | yes, $\Theta(n + I)$ |
| Shell (Knuth's gaps) | $\Theta(n \log n)$ | not known | $O(n^{3/2})$ | $O(1)$ | no | partly |
| Merge (top-down) | $\Theta(n \log n)$ | $\Theta(n \log n)$ | $\Theta(n \log n)$ | $\Theta(n)$ | yes | no |
| Quicksort (random pivot) | $\Theta(n \log n)$ | $\Theta(n \log n)$ | $\Theta(n^2)$ | $O(\log n)$, smaller side first | no | no |
| Heapsort | $\Theta(n \log n)$ | $\Theta(n \log n)$ | $\Theta(n \log n)$ | $O(1)$ | no | no |
| Counting (keys 0 to $K$) | $\Theta(n + K)$ | $\Theta(n + K)$ | $\Theta(n + K)$ | $\Theta(n + K)$ | yes | no |
| Radix ($d$ digits, base $b$) | $\Theta(d(n + b))$ | $\Theta(d(n + b))$ | $\Theta(d(n + b))$ | $\Theta(n + b)$ | yes | no |
| Bucket ($n$ buckets) | $\Theta(n)$ | $\Theta(n)$ on uniform keys | $\Theta(n^2)$ | $\Theta(n)$ | yes | no |

The quadratic sorts are short, in place and fast on small inputs, the $\Theta(n \log n)$ sorts are the general-purpose ones, and the linear sorts win when the keys allow them. Two cells need a note: [heapsort's](/heaps-priority-queues-and-heapsort#heapsort) best case is $\Theta(n \log n)$ for distinct keys but $\Theta(n)$ when all keys are equal, and quicksort's worst case comes from unlucky pivots, or from many equal keys with a two-way partition, which three-way partitioning fixes.

## Choosing a sort {#choosing}

Most programs should call the library sort, a tuned hybrid. Choosing an algorithm yourself, in an interview or for a special case, comes down to a few questions.

- **Is the array small?** For a few dozen elements, insertion sort is usually fastest, which is why [fast sorts finish with insertion sort](/insertion-sort#small-n-cutoff) on short subarrays.
- **Are the keys small integers or fixed-width integers?** Use counting sort for a small range and radix sort for 32-bit or 64-bit keys in large arrays.
- **Must equal keys keep their order?** Use merge sort, or counting or radix sort for integer keys. Quicksort, heapsort, selection sort and Shell sort are not stable.
- **Is a guaranteed worst case with $O(1)$ extra space needed?** Use heapsort. [Introsort](/quick-sort#in-practice) runs quicksort and switches to heapsort when the recursion gets too deep, which combines quicksort's speed with heapsort's guarantee.
- **Is the fastest average for an array in memory wanted, without stability?** Use [quicksort](/quick-sort) with a random or median-of-three pivot, and a three-way partition when many keys are equal.
- **Is the data a linked list?** Use [merge sort](/merge-sort#linked-lists), which needs no random access and no buffer on a list.
- **Is the input nearly sorted?** Insertion sort, or a merge sort that detects runs that are already sorted.
- **Is the data larger than memory?** Sort chunks that fit in memory, write them out as sorted runs, and merge the runs with a [k-way merge](/heaps-priority-queues-and-heapsort#k-way-merge) driven by a heap. This is external merge sort.

> [!DEEPER] Going deeper
> In Java's library, `Arrays.sort` on an array of primitives such as `int[]` is a dual-pivot quicksort, while `Arrays.sort` on objects and `List.sort` are TimSort, a stable merge sort that detects runs. Primitives can use an unstable sort because equal `int` values cannot be told apart; objects with equal keys can, so their sort must be stable. C's `qsort` makes no promise about the order of equal elements. See [collections in Java](/collections-in-java) for the Java side.

<Quiz id="q7" />

## Interview questions {#interview}

**Can you sort faster than $O(n \log n)$?** Not with comparisons alone: the decision tree needs $n!$ leaves, so some input costs at least $\log_2(n!) = \Theta(n \log n)$ comparisons, and so does the average input. Yes when the keys allow it: counting sort runs in $\Theta(n + K)$ for keys from 0 to $K$, radix sort in $\Theta(d(n + b))$, and bucket sort in expected $\Theta(n)$ on uniform keys.

**How would you sort a million integers between 0 and 999?** With counting sort and 1,000 counters, in $\Theta(n + K)$ time, about two million steps. If the values are plain integers with no attached data, writing each value $v$ out `count[v]` times is enough.

**LeetCode 75 (Sort Colors)** sorts an array of 0s, 1s and 2s. Counting sort with three counters solves it in two passes. The one-pass answer an interviewer usually wants is the [Dutch national flag partition](/array-problem-patterns#dutch-flag).

**LeetCode 451 (Sort Characters By Frequency)** counts each character and then lists the characters from the largest count down, using buckets indexed by frequency. Both steps are counting sorts, so the solution is linear in the length of the string.

**LeetCode 274 (H-Index)** asks for the largest $h$ such that $h$ papers have at least $h$ citations each. Counts above $n$ can be capped at $n$, so a counting sort with $n + 1$ counters followed by a scan from the top finds $h$ in $\Theta(n)$ time.

**Problem.** Sort $n$ integers in the range 0 to $n^2 - 1$ in $\Theta(n)$ time.

> [!SOLUTION] Show solution
>
> 1. Write each key $x$ in base $n$ as two digits, $x = qn + r$ with $q = \lfloor x/n \rfloor$ and $r = x \bmod n$. Both digits lie between 0 and $n - 1$, because $x < n^2$.
> 2. Run a stable counting sort on $r$, then one on $q$. Each pass has $n$ keys and $n$ counters, so it costs $\Theta(n)$, and two passes cost $\Theta(n)$.
> 3. By the correctness theorem for radix sort, the keys are now sorted. For example, with $n = 5$ the keys 23 4 17 10 8 have the digit pairs (4, 3), (0, 4), (3, 2), (2, 0) and (1, 3). The pass on $r$ gives 10 17 23 8 4, and the pass on $q$ gives 4 8 10 17 23.
> 4. A comparison sort would need $\Omega(n \log n)$ here, and counting sort alone would need $n^2$ counters.

<Quiz id="q8" />

**Problem (LeetCode 164, Maximum Gap).** Given $n \ge 2$ integers, find the largest difference between two neighbours in sorted order, in linear time. For example, 1 3 9 4 10 16 sorts to 1 3 4 9 10 16, whose largest gap is 6.

> [!SOLUTION] Show solution
>
> 1. Let $lo$ and $hi$ be the smallest and largest keys. The $n - 1$ gaps between sorted neighbours add up to $hi - lo$, so the largest gap is at least the average $w = (hi - lo)/(n - 1)$. If all keys are equal, the answer is 0.
> 2. Use $n$ buckets of width $w$, bucket $i$ holding the keys from $lo + iw$ up to but not including $lo + (i+1)w$, so $hi$ sits alone in the last one, and record only the smallest and largest key of each bucket. Two keys in the same bucket differ by less than $w$, so the largest gap is never inside a bucket. It is the difference between the minimum of a non-empty bucket and the maximum of the previous non-empty bucket.
> 3. In the example, $w = 15/5 = 3$, and the buckets from 1 hold 1 and 3, then 4, then 9, then 10, then nothing, then 16. The differences between neighbouring buckets are 1, 5, 1 and 6, so the answer is 6.
> 4. One pass fills the buckets and one pass scans them, so the time is $\Theta(n)$ with $\Theta(n)$ extra space. Radix sort followed by a scan also works.

LeetCode 912 (Sort an Array) asks for an $O(n \log n)$ sort such as merge sort or heapsort. LeetCode 56 (Merge Intervals) sorts the intervals by their start and then merges them in one sweep. LeetCode 977 (Squares of a Sorted Array) and 905 (Sort Array By Parity) look like sorting problems but are solved in $\Theta(n)$ with two pointers. LeetCode 229 (Majority Element II) is filed under sorting, but its linear-time answer is the Boyer-Moore voting algorithm.

The MSD radix sort of the deeper note above branches on the first letter of a string, then on the second, and so on. The next chapter, [tries](/tries), builds that tree of letters as a data structure, so that a word is found in time proportional to its length and a walk through the tree in letter order reads every stored word in sorted order.
