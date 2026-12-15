---
title: "Prefix Sums, Difference Arrays and Subarray Problems"
slug: "prefix-sums-and-subarray-problems"
date: "2026-12-14"
updated: "2026-12-14"
description: "One extra array of running totals answers any range sum with a single subtraction. This chapter builds prefix sums in one and two dimensions, runs them backwards as difference arrays for range updates, combines them with a hash map to count subarrays with a given sum, and derives Kadane's algorithm for the maximum subarray."
tags: [data-structures, algorithms, arrays, prefix-sums, difference-arrays, hash-map, kadane, subarray, c]
series: "Data Structures and Algorithms"
series_order: 25
teaches: [prefix-sums, range-sum-query, prefix-sums-2d, difference-arrays, subarray-sum-problems, subarray-sum-equals-k-with-hashmap, prefix-xor, kadane-maximum-subarray]
mentions: [sliding-window-fixed, sliding-window-variable, hash-set-hash-map-applications, separate-chaining, load-factor, frequency-counting, maximum-subarray-divide-and-conquer, optimal-substructure, tabulation, segment-tree, fenwick-tree, big-theta, auxiliary-vs-total-space, integer-overflow, xor-tricks-single-number, stable-counting-sort-prefix-sums]
prerequisites: [dsa-arrays, array-problem-patterns, hashing]
merged_from: []
---

Many array questions are about a contiguous stretch of elements, a **subarray**: the total sales between two dates, the number of stretches whose sum is exactly some target, or the stretch with the largest sum. Adding up the elements of each stretch again costs time proportional to its length, and an interview problem usually asks about thousands of stretches.

This chapter builds one extra array of running totals, the **prefix sums**, in a single pass. After that, the sum of any subarray is one subtraction. The same idea works on grids, runs backwards as the **difference array** for many range updates, combines with a hash map to count the subarrays with a given sum, and leads to **Kadane's algorithm** for the subarray with the largest sum.

**Prerequisites:** [Arrays](/dsa-arrays), [two pointers and sliding windows](/array-problem-patterns), which this chapter compares with prefix sums, and [hashing](/hashing) for the hash map used in the counting problems.

## Prefix sums and range-sum queries {#prefix-sums}

Suppose an array $a$ of $n$ numbers never changes, and many queries ask for the sum of $a[l..r]$, the elements from index $l$ to index $r$ inclusive. A loop over the range costs $\Theta(r - l + 1)$ per query, so $q$ queries can cost $\Theta(nq)$ in the worst case.

**The prefix array.** Define an array $P$ with $n + 1$ entries by

$$
P[0] = 0, \qquad P[i+1] = P[i] + a[i].
$$

So $P[i]$ is the sum of the first $i$ elements, $a[0] + \dots + a[i-1]$, and $P[n]$ is the sum of the whole array. For $a = (2, 5, 1, 4, 3, 6)$ the running totals are $P = (0, 2, 7, 8, 12, 15, 21)$.

**A range sum is a difference.** The sum of $a[1..3]$ is $5 + 1 + 4 = 10$. The prefix $P[4] = 12$ covers $a[0..3]$ and the prefix $P[1] = 2$ covers $a[0..0]$, so their difference leaves exactly $a[1..3]$: $12 - 2 = 10$. Figure 1 shows the two prefixes.

![The array a = 2, 5, 1, 4, 3, 6 with indices 0 to 5, and below it the prefix array P = 0, 2, 7, 8, 12, 15, 21, whose entry P[i] sits on the boundary before a[i]. The cells a[1] to a[3] are shaded, dashed lines drop from the boundaries before a[1] and after a[3] to P[1] = 2 and P[4] = 12, and the text reads 5 + 1 + 4 = 12 − 2 = 10.](figures/prefix-query.svg)

*Figure 1. Each P[i] sits on the boundary before a[i], so the sum of a[1..3] is the difference of the prefixes at its two boundaries.*

> [!THEOREM] Range sums from prefix sums
>
> For $0 \le l \le r < n$,
>
> $$
> \sum_{i=l}^{r} a[i] = P[r+1] - P[l].
> $$

The proof is one line: $P[r+1]$ adds $a[0]$ to $a[r]$, $P[l]$ adds $a[0]$ to $a[l-1]$, and the first $l$ terms cancel.

**Why P starts with a zero.** Some books define the prefix array inclusively, with $n$ entries $a[0] + \dots + a[i]$. Then the sum of $a[l..r]$ is $P[r] - P[l-1]$, and a query with $l = 0$ reads outside the array and needs a special case. The leading zero stands for the **empty prefix** and removes that case. The same zero returns in the hash-map solution later in this chapter.

**Costs.** Building $P$ takes $\Theta(n)$ time and $\Theta(n)$ extra space, and each query then costs $\Theta(1)$, so $q$ queries cost $\Theta(n + q)$ in total. This is LeetCode 303, Range Sum Query - Immutable, where a class is built once from the array and answers many calls `sumRange(left, right)`.

**Use a wide type.** A sum of many `int` values can be far larger than any one of them. With $10^5$ elements of size up to $10^9$, a prefix sum can reach $10^{14}$, while the largest 32-bit `int` is $2^{31} - 1 = 2147483647$. Signed overflow is undefined behaviour in C ([integer overflow](/secure-coding-in-c#integer-overflow) shows what goes wrong), so the programs keep prefix sums in `long long`.

```c title="prefix.c"
#include <stdio.h>

#define N 6

int main(void) {
    int a[N] = {2, 5, 1, 4, 3, 6};
    long long P[N + 1];          // P[i] = a[0] + ... + a[i-1]
    P[0] = 0;
    for (int i = 0; i < N; i++)
        P[i + 1] = P[i] + a[i];

    for (int i = 0; i <= N; i++)
        printf("%lld%c", P[i], i < N ? ' ' : '\n');

    int q[2][2] = {{1, 3}, {2, 5}};
    for (int t = 0; t < 2; t++) {
        int l = q[t][0], r = q[t][1];
        printf("sum of a[%d..%d] = %lld\n", l, r, P[r + 1] - P[l]);
    }
    return 0;
}
```

```text output-of="prefix.c"
0 2 7 8 12 15 21
sum of a[1..3] = 10
sum of a[2..5] = 14
```

<SeeLink src="verify/see/prefix.c" label="Step through this in See" />

The word "immutable" matters. If one element $a[i]$ changes, every prefix after it changes, and repairing $P$ costs $\Theta(n)$. When updates and queries alternate, a [Fenwick tree](/segment-trees-and-fenwick-trees#fenwick-tree) or a [segment tree](/segment-trees-and-fenwick-trees#segment-tree) handles each in $\Theta(\log n)$. Prefix sums also work inside other algorithms: [counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort) takes the prefix sums of its key counts to find where the block of each key starts in the output.

<Quiz id="q1" />

## Prefix sums in two dimensions {#prefix-sums-2d}

The same idea answers rectangle sums in a grid, such as the total of a block of cells in a spreadsheet or of a region in an image. For a grid $g$ with $R$ rows and $C$ columns, let $S[i][j]$ be the sum of all cells above row $i$ and left of column $j$:

$$
S[i][j] = \sum_{r < i} \; \sum_{c < j} g[r][c].
$$

$S$ has $R + 1$ rows and $C + 1$ columns, and its row 0 and column 0 are zero, for the same reason that $P[0]$ is.

**Building S.** The block for $S[i+1][j+1]$ is the cell $g[i][j]$ plus the block above it and the block to its left. Those two blocks overlap in the block $S[i][j]$, which is counted twice and must be subtracted once:

$$
\begin{aligned}
S[i+1][j+1] = {} & g[i][j] + S[i][j+1]\\
&+ S[i+1][j] - S[i][j].
\end{aligned}
$$

**A rectangle query.** The sum over rows $r_1..r_2$ and columns $c_1..c_2$ starts from the block that ends at the rectangle's bottom-right corner, removes the strip above the rectangle and the strip to its left, and adds back the corner block that both removals took away:

$$
\begin{aligned}
\text{sum} = {} & S[r_2+1][c_2+1] - S[r_1][c_2+1]\\
&- S[r_2+1][c_1] + S[r_1][c_1].
\end{aligned}
$$

Take the grid with rows $(3, 0, 1, 4)$, $(5, 6, 3, 2)$ and $(1, 2, 0, 1)$, and the rectangle of rows 1 to 2 and columns 1 to 2, which holds $6 + 3 + 2 + 0 = 11$. The four corner values are $S[3][3] = 21$, $S[1][3] = 4$, $S[3][1] = 9$ and $S[1][1] = 3$, and $21 - 4 - 9 + 3 = 11$. Figure 2 shades the block each term covers.

![Top: a grid with three rows and four columns holding 3 0 1 4, 5 6 3 2 and 1 2 0 1, with the rectangle of rows 1 to 2 and columns 1 to 2 outlined. Bottom: four small copies of the grid, each shading the block one corner sum covers: S[3][3] = 21, S[1][3] = 4, S[3][1] = 9 and S[1][1] = 3, followed by the line 21 − 4 − 9 + 3 = 11.](figures/prefix-2d.svg)

*Figure 2. Inclusion and exclusion with four corner sums. The cell at row 0, column 0 is removed twice by the two strips and added back once.*

```c title="prefix2d.c"
#include <stdio.h>

#define R 3
#define C 4

int main(void) {
    int g[R][C] = {{3, 0, 1, 4}, {5, 6, 3, 2}, {1, 2, 0, 1}};
    long long S[R + 1][C + 1] = {0};   // row 0 and column 0 stay 0
    for (int i = 0; i < R; i++)
        for (int j = 0; j < C; j++)
            S[i + 1][j + 1] = g[i][j] + S[i][j + 1]
                            + S[i + 1][j] - S[i][j];

    int r1 = 1, c1 = 1, r2 = 2, c2 = 2;
    long long sum = S[r2 + 1][c2 + 1] - S[r1][c2 + 1]
                  - S[r2 + 1][c1] + S[r1][c1];
    printf("whole grid: %lld\n", S[R][C]);
    printf("rows %d..%d, columns %d..%d: %lld\n", r1, r2, c1, c2, sum);
    return 0;
}
```

It prints the total of the whole grid, 28, and the rectangle sum, 11. Building $S$ costs $\Theta(RC)$ time and space, and every rectangle query costs $\Theta(1)$. This is LeetCode 304, Range Sum Query 2D - Immutable.

> [!DEEPER] Going deeper: more dimensions, and building S in two passes
>
> In $d$ dimensions a box query needs one corner sum for every choice of "low" or "high" end in each dimension, so $2^d$ terms with alternating signs: 4 in a plane and 8 in three dimensions. Building $S$ can also be split by dimension. First replace every row by its own prefix sums, then replace every column of the result by its prefix sums. Each pass is a one-dimensional prefix sum, the total cost is the same $\Theta(RC)$, and the code needs no inclusion and exclusion at all.

<Quiz id="q2" />

## Difference arrays for range updates {#difference-arrays}

Prefix sums make queries cheap when the array never changes. The opposite situation is just as common: many updates of the form "add $v$ to every element of $a[l..r]$", and a single look at the array after all of them. Applying each update with a loop costs $\Theta(r - l + 1)$.

**The idea.** Store the array through its differences,

$$
\begin{aligned}
D[0] &= a[0],\\
D[i] &= a[i] - a[i-1] \quad (i \ge 1).
\end{aligned}
$$

The prefix sums of $D$ give $a$ back, because the sum $D[0] + D[1] + \dots + D[i]$ telescopes to $a[i]$. Adding $v$ to $a[l..r]$ changes only two differences: $a[l]$ rises by $v$ while $a[l-1]$ does not, so $D[l]$ grows by $v$, and $a[r+1]$ no longer rises while $a[r]$ does, so $D[r+1]$ shrinks by $v$. Every update therefore costs two array writes:

$$
D[l] \mathrel{+}= v, \qquad D[r+1] \mathrel{-}= v.
$$

$D$ gets one extra slot, $D[n]$, so that an update ending at the last index has somewhere to write its $-v$.

**An example.** Start from six zeros and apply three updates: add 2 on indices 1 to 3, add 3 on indices 2 to 5, and add 1 on indices 0 to 2. The six writes give $D = (1, 2, 3, -1, -2, 0, -3)$, and the prefix sums of $D$ give $a = (1, 3, 6, 5, 3, 3)$. As a check, index 2 lies inside all three ranges and indeed holds $2 + 3 + 1 = 6$.

![Index labels 0 to 6 head the columns. Three bars show the updates: add 2 on indices 1 to 3, add 3 on indices 2 to 5, add 1 on indices 0 to 2. Below them the difference array D = 1, 2, 3, −1, −2, 0, −3 has a +v where an update starts and a −v one place after it ends. An arrow labelled prefix sums of D leads to the final array a = 1, 3, 6, 5, 3, 3.](figures/difference-array.svg)

*Figure 3. Each update writes only at its two ends. One prefix-sum pass over D spreads every update over its range.*

```c title="diff.c"
#include <stdio.h>

#define N 6

int main(void) {
    int upd[3][3] = {{1, 3, 2}, {2, 5, 3}, {0, 2, 1}};  // l, r, v
    int D[N + 1] = {0};          // one extra slot for r + 1 = N
    for (int t = 0; t < 3; t++) {
        int l = upd[t][0], r = upd[t][1], v = upd[t][2];
        D[l] += v;               // from l onwards, add v
        D[r + 1] -= v;           // from r + 1 onwards, take it back
    }
    int run = 0;
    for (int i = 0; i < N; i++) {
        run += D[i];             // a[i] is the prefix sum of D
        printf("%d%c", run, i < N - 1 ? ' ' : '\n');
    }
    return 0;
}
```

It prints the final array 1 3 6 5 3 3. With $u$ updates on $n$ elements the total cost is $\Theta(n + u)$, where the direct loops cost $\Theta(nu)$ in the worst case. If the array does not start at zero, start $D$ from the differences of the starting array, or add the starting array to the result at the end.

Prefix sums and differences undo each other, much as integration and differentiation do: the differences of $P$ are $a$, and the prefix sums of $D$ are $a$. The difference array works when all updates come before the reads. When a read can arrive between updates, a [Fenwick tree](/segment-trees-and-fenwick-trees#fenwick-build) stores the same differences and answers a point read in $\Theta(\log n)$.

A common use is counting overlaps. Meetings and trips usually occupy half-open stretches $[s, e)$: one that ends at time 10 frees its room for one that starts at 10. So write $+1$ at each start $s$ and $-1$ at each end $e$. The prefix sums then give the number of intervals active at each time, and their maximum is the number of rooms needed for a set of meetings. (For closed intervals $[s, e]$, write the $-1$ at $e + 1$, as in the range updates above.) LeetCode 1094, Car Pooling, solved in the [interview section](#interview), is this problem with passengers.

<Quiz id="q3" />

## Counting subarrays with sum k {#subarray-sum-k}

LeetCode 560, Subarray Sum Equals K, gives an integer array that may contain negative numbers and zeros, and asks how many subarrays have a sum of exactly $k$.

**Why a sliding window does not work.** When every element is positive, growing a window raises its sum and shrinking it lowers the sum, so a [variable sliding window](/array-problem-patterns#variable-window) can chase the target. A negative element breaks this: in $(1, -1, 5, -2, 3)$ growing the window $(1)$ to $(1, -1)$ lowers its sum, so the window cannot tell whether to grow or shrink. Checking every pair of ends with prefix sums is correct and costs $\Theta(n^2)$.

**The identity.** A subarray $a[i..j-1]$ has sum $P[j] - P[i]$. So

$$
P[j] - P[i] = k \iff P[i] = P[j] - k.
$$

For each $j$, the subarrays with sum $k$ that end at index $j - 1$ therefore match one to one the earlier prefixes $P[i]$, with $i < j$, whose value is $P[j] - k$. A hash map from each prefix value to how often it has occurred so far answers that in expected constant time. It starts with the entry $\{0 : 1\}$ for the empty prefix $P[0]$.

**A trace.** For $a = (1, -1, 5, -2, 3)$ and $k = 3$, the running prefix and the lookups are:

| $j$ | $a[j-1]$ | $P[j]$ | $P[j] - 3$ | earlier matches | count |
|:-:|:-:|:-:|:-:|:--|:-:|
| 1 | 1 | 1 | −2 | none | 0 |
| 2 | −1 | 0 | −3 | none | 0 |
| 3 | 5 | 5 | 2 | none | 0 |
| 4 | −2 | 3 | 0 | $P[0]$ and $P[2]$ | 2 |
| 5 | 3 | 6 | 3 | $P[4]$ | 3 |

At $j = 4$ the value 0 has occurred twice, so two subarrays end at index 3: $a[0..3] = 1 - 1 + 5 - 2$ and $a[2..3] = 5 - 2$. At $j = 5$ the subarray $a[4..4] = 3$ is found. The answer is 3. Figure 4 draws each pair as an arc.

![The prefix sums of a = 1, −1, 5, −2, 3 are drawn as boxes P[0] to P[5] holding 0, 1, 0, 5, 3, 6, with the array values written between them. Three arcs join pairs whose difference is 3: P[0] to P[4] for a[0..3], P[2] to P[4] for a[2..3], and P[4] to P[5] for a[4..4].](figures/subarray-k.svg)

*Figure 4. Every subarray with sum 3 is a pair of prefix sums that differ by 3. The map counts the left ends of the arcs before it reaches the right end.*

Two details decide whether the count is right.

- **The entry for $P[0]$.** Without $\{0 : 1\}$ the map misses every subarray that starts at index 0. Here it would report 2, losing $a[0..3]$.
- **Look up first, then insert.** The program looks up $P[j] - k$ before it adds $P[j]$. With the order reversed, the case $k = 0$ finds $P[j]$ itself and counts the empty subarray at every $j$.

**Costs.** The loop makes $n$ lookups and $n$ insertions, each in expected $\Theta(1)$ time under the assumptions of [hashing](/hashing#load-factor), so the algorithm runs in expected $\Theta(n)$ time with $\Theta(n)$ extra space for up to $n + 1$ distinct prefix values. If every key lands in one bucket, each lookup costs $\Theta(n)$ and the total degrades to $\Theta(n^2)$.

### The longest subarray with sum k {#longest-sum-k}

A close relative asks for the length of the longest subarray with sum $k$ (LeetCode 325, a Premium problem). The identity is the same, but now the best $i$ for a given $j$ is the earliest index with $P[i] = P[j] - k$. So the map stores, for each prefix value, the first index at which it occurred, and an index already stored is never overwritten. In the trace, at $j = 4$ both $P[0]$ and $P[2]$ match: the first gives $a[0..3]$ of length 4, the second gives $a[2..3]$ of length 2. The longest subarray with sum 3 has length 4.

The program below keeps both numbers in one map entry: how often a prefix value occurred, and where it occurred first. The map itself is a small chained hash table with head insertion, as built in [hashing](/hashing#chaining), and sits in the full program.

```c id="subk-core"
void subarray_sum_k(const int *a, int n, long long k,
                    long long *count, int *longest) {
    Map m;
    map_init(&m, 2 * (size_t)n + 2);  // load factor at most 1/2
    map_add(&m, 0, 0);                // the empty prefix: P[0] = 0
    long long P = 0;
    *count = 0;
    *longest = 0;
    for (int j = 1; j <= n; j++) {
        P += a[j - 1];                // now P = P[j]
        Entry *e = map_find(&m, P - k);
        if (e != NULL) {              // a[i..j-1] sums to k for each such i
            *count += e->count;
            if (j - e->first > *longest)
                *longest = j - e->first;
        }
        map_add(&m, P, j);            // only after the lookup
    }
    map_free(&m);
}
```

<details><summary>Full program</summary>

```c title="subarray_k.c"
#include <stdio.h>
#include <stdlib.h>

// A small chained hash map from a prefix sum to how often it has
// occurred and the first prefix index where it occurred.
typedef struct Entry {
    long long key;
    long long count;
    int first;
    struct Entry *next;
} Entry;

typedef struct {
    Entry **bucket;
    size_t M;
} Map;

static void map_init(Map *m, size_t M) {
    m->M = M;
    m->bucket = calloc(M, sizeof *m->bucket);
    if (m->bucket == NULL) exit(1);
}

static size_t slot(const Map *m, long long key) {
    return (size_t)((unsigned long long)key % m->M);
}

static Entry *map_find(const Map *m, long long key) {
    for (Entry *e = m->bucket[slot(m, key)]; e != NULL; e = e->next)
        if (e->key == key)
            return e;
    return NULL;
}

// Count one more prefix with this sum; remember only its first index.
static void map_add(Map *m, long long key, int index) {
    Entry *e = map_find(m, key);
    if (e != NULL) {
        e->count++;
        return;
    }
    e = malloc(sizeof *e);
    if (e == NULL) exit(1);
    size_t s = slot(m, key);
    *e = (Entry){key, 1, index, m->bucket[s]};   // insert at the head
    m->bucket[s] = e;
}

static void map_free(Map *m) {
    for (size_t s = 0; s < m->M; s++)
        for (Entry *e = m->bucket[s], *nx; e != NULL; e = nx) {
            nx = e->next;
            free(e);
        }
    free(m->bucket);
}

void subarray_sum_k(const int *a, int n, long long k,
                    long long *count, int *longest) {
    Map m;
    map_init(&m, 2 * (size_t)n + 2);  // load factor at most 1/2
    map_add(&m, 0, 0);                // the empty prefix: P[0] = 0
    long long P = 0;
    *count = 0;
    *longest = 0;
    for (int j = 1; j <= n; j++) {
        P += a[j - 1];                // now P = P[j]
        Entry *e = map_find(&m, P - k);
        if (e != NULL) {              // a[i..j-1] sums to k for each such i
            *count += e->count;
            if (j - e->first > *longest)
                *longest = j - e->first;
        }
        map_add(&m, P, j);            // only after the lookup
    }
    map_free(&m);
}

int main(void) {
    int a[] = {1, -1, 5, -2, 3};
    long long count;
    int longest;
    subarray_sum_k(a, 5, 3, &count, &longest);
    printf("sum 3: %lld subarrays, longest has length %d\n", count, longest);
    return 0;
}
```

```text output-of="subarray_k.c"
sum 3: 3 subarrays, longest has length 4
```

</details>

The table has $2n + 2$ buckets for at most $n + 1$ distinct keys, so the load factor is at most one half and no rehashing is needed. Negative sums are fine as keys, because converting a negative `long long` to `unsigned long long` is defined in C (it wraps modulo $2^{64}$).

LeetCode 525, Contiguous Array, is the free cousin of the longest version: in a 0/1 array, replace each 0 by $-1$, and the longest subarray with equal numbers of zeros and ones is the longest subarray with sum 0.

> [!STRUX] Practice in Strux
> - [Largest sum of k in a row](strux:topic/window-max-sum) slides a fixed window across the array; try each preset and compare the window update with $P[i+k] - P[i]$, which gives the same sums from a prefix array.
> - [Search with chaining](strux:topic/chain-search) follows a lookup down one chain, the step the counting loop makes for every $P[j] - k$; try each preset and predict how many keys are compared.

<Quiz id="q4" />

<Quiz id="q5" />

## Divisible sums and parity {#divisible-sums}

LeetCode 974, Subarray Sums Divisible by K, asks how many subarrays have a sum divisible by $k$. The difference $P[j] - P[i]$ is divisible by $k$ exactly when $P[j]$ and $P[i]$ leave the same remainder modulo $k$. So the prefixes fall into $k$ classes by remainder, and every pair of prefixes in the same class is one subarray. A class with $c$ prefixes contributes $c(c-1)/2$ pairs. The remainders lie in $0..k-1$, so a plain array of $k$ counters replaces the hash map.

**An example.** For $a = (2, -5, 4, 1, -3, 6)$ and $k = 5$, the prefix sums are $0, 2, -3, 1, 2, -1, 5$ and their remainders modulo 5 are $0, 2, 2, 1, 2, 4, 0$. Remainder 0 occurs twice (one pair) and remainder 2 three times (three pairs), so $1 + 3 = 4$ subarrays have a sum divisible by 5: $a[0..5]$ with sum 5, $a[1..1]$ with sum $-5$, $a[1..3]$ with sum 0, and $a[2..3]$ with sum 5.

**The remainder of a negative number in C.** The C standard says that integer division truncates toward zero, so the remainder takes the sign of the dividend: `-3 % 5` is $-3$, and the prefix $-3$ would land in a class of its own instead of class 2, losing two of the four pairs. Worse, $-3$ used as an array index is undefined behaviour. The program [normalises the remainder](/what-handles-operations-in-c#true-modulo) with `((P % k) + k) % k`, which lies in $0..k-1$ for every `P`. Java's `%` behaves like C's; Python's `%` already returns a non-negative remainder for a positive divisor.

**Parity.** LeetCode 1524 counts the subarrays with an odd sum. A subarray sum $P[j] - P[i]$ is odd exactly when one of the two prefixes is even and the other odd, so the answer is (number of even prefixes) × (number of odd prefixes). For $a = (1, 2, 3, 4, 5)$ the prefixes are $0, 1, 3, 6, 10, 15$: three even and three odd, so $3 \times 3 = 9$ of the 15 subarrays have an odd sum. The program reaches the same number another way, as all 15 subarrays minus the 6 whose sum is divisible by 2.

```c title="divisible.c"
#include <stdio.h>
#include <stdlib.h>

// How many subarrays of a[0..n-1] have a sum divisible by k (k > 0)?
long long divisible(const int *a, int n, int k) {
    long long *cnt = calloc(k, sizeof *cnt);   // prefixes per remainder
    if (cnt == NULL) exit(1);
    long long P = 0, pairs = 0;
    cnt[0] = 1;                                // the empty prefix
    for (int j = 0; j < n; j++) {
        P += a[j];
        int r = (int)(((P % k) + k) % k);      // 0..k-1, also for P < 0
        pairs += cnt[r];                       // same remainder earlier
        cnt[r]++;
    }
    free(cnt);
    return pairs;
}

int main(void) {
    int a[] = {2, -5, 4, 1, -3, 6};
    int b[] = {1, 2, 3, 4, 5};
    printf("divisible by 5: %lld\n", divisible(a, 6, 5));
    printf("odd sums: %lld\n", 5 * 6 / 2 - divisible(b, 5, 2));
    return 0;
}
```

It prints 4 subarrays divisible by 5 and 9 subarrays with an odd sum. The loop adds each class's pairs one prefix at a time, which totals $c(c-1)/2$ per class. Time is $\Theta(n + k)$ and extra space $\Theta(k)$.

<Quiz id="q6" />

## Prefix XOR and which operations work {#prefix-xor}

Nothing in the range-sum identity is special to addition. With the [bitwise XOR](/are-you-logical#bitwise-operators) operator `^`, define $X[0] = 0$ and $X[i+1] = X[i] \oplus a[i]$. Since $x \oplus x = 0$, the common part $a[0..l-1]$ cancels and

$$
a[l] \oplus \dots \oplus a[r] = X[r+1] \oplus X[l].
$$

For $a = (5, 3, 6, 1)$ the prefix XORs are $X = (0, 5, 6, 0, 1)$. The XOR of $a[1..2]$ is $X[3] \oplus X[1] = 0 \oplus 5 = 5$, which matches $3 \oplus 6 = 5$. Because $X[3] = X[0]$, the subarray $a[0..2]$ has XOR 0, and counting subarrays with XOR equal to $k$ is the hash-map method again with $X[j] \oplus k$ in place of $P[j] - k$. LeetCode 1310, XOR Queries of a Subarray, is the query version.

The trick needs an operation that is associative and can be undone. Addition is undone by subtraction and XOR by itself. Multiplication can be undone by division only while no element is zero. Maximum and minimum cannot be undone: knowing the maximum of $a[0..r]$ and of $a[0..l-1]$ says nothing about the maximum of $a[l..r]$ when the overall maximum lies before $l$. Range minimum and maximum queries need other structures, such as a [segment tree](/segment-trees-and-fenwick-trees#segment-tree).

## The maximum subarray: Kadane's algorithm {#kadane}

LeetCode 53, Maximum Subarray, asks for the largest sum of a non-empty subarray. For $a = (-2, 1, -3, 4, -1, 2, 1, -5, 4)$ the answer is 6, from $a[3..6] = 4 - 1 + 2 + 1$.

**From prefix sums.** The best subarray that ends just before prefix $j$ has sum $P[j] - \min_{i < j} P[i]$, so one pass that keeps the smallest prefix seen so far solves the problem. Here $P = (0, -2, -1, -4, 0, -1, 1, 2, -3, 1)$; at $j = 7$, $P[7] = 2$ and the smallest earlier prefix is $P[3] = -4$, giving $2 - (-4) = 6$.

**Kadane's form.** Let $\text{cur}(j)$ be the largest sum of a subarray that ends at index $j$. Such a subarray is either $a[j]$ alone or $a[j]$ appended to a subarray ending at $j - 1$, and the best of those is $\text{cur}(j-1)$. Hence

$$
\begin{aligned}
\text{cur}(0) &= a[0],\\
\text{cur}(j) &= a[j] + \max(\text{cur}(j-1), 0),
\end{aligned}
$$

and the answer is the largest $\text{cur}(j)$. In words, a running sum that has gone negative only lowers whatever follows, so the algorithm drops it and starts again at $a[j]$. The trace keeps two numbers:

| $j$ | $a[j]$ | cur | best |
|:-:|:-:|:-:|:-:|
| 0 | −2 | −2 | −2 |
| 1 | 1 | 1 | 1 |
| 2 | −3 | −2 | 1 |
| 3 | 4 | 4 | 4 |
| 4 | −1 | 3 | 4 |
| 5 | 2 | 5 | 5 |
| 6 | 1 | 6 | 6 |
| 7 | −5 | 1 | 6 |
| 8 | 4 | 5 | 6 |

At $j = 3$ the running sum $-2$ is dropped and a new subarray starts at index 3; it reaches 6 at index 6, and nothing later beats it.

```c title="kadane.c"
#include <stdio.h>

int main(void) {
    int a[] = {-2, 1, -3, 4, -1, 2, 1, -5, 4};
    int n = sizeof a / sizeof a[0];
    int cur = a[0], best = a[0];   // best sum ending at j, best overall
    int start = 0, bs = 0, be = 0;
    for (int j = 1; j < n; j++) {
        if (cur < 0) {             // a negative running sum only hurts
            cur = a[j];
            start = j;
        } else {
            cur += a[j];
        }
        if (cur > best) {
            best = cur;
            bs = start;
            be = j;
        }
    }
    printf("best sum %d in a[%d..%d]\n", best, bs, be);
    return 0;
}
```

<SeeLink src="verify/see/kadane.c" label="Step through this in See" />

It prints the best sum 6, for the subarray from index 3 to index 6, using $\Theta(n)$ time and $\Theta(1)$ extra space. The recurrence for $\text{cur}$ is the smallest example of [dynamic programming](/dynamic-programming#state-design): a state ("the best subarray ending here"), a rule that builds each state from the one before, and an answer read off the states. A divide-and-conquer solution in $\Theta(n \log n)$ is derived in [divide and conquer](/divide-and-conquer-and-recurrences#max-subarray).

**All negative numbers.** For $(-3, -1, -2)$ the answer is $-1$. A popular variant starts with `best = 0` and resets the running sum to 0, and it returns 0 here, which is the sum of the empty subarray that the problem excludes. Starting both `cur` and `best` at $a[0]$, as the program does, avoids that bug. If a problem does allow the empty subarray, 0 is the correct answer, so read the statement first.

> [!DEEPER] Going deeper: the circular version and a little history
>
> LeetCode 918, Maximum Sum Circular Subarray, lets a subarray wrap from the end of the array to its start. A wrapping subarray is the whole array minus a non-wrapping middle part, so the best wrapping sum is the total minus the smallest subarray sum, which Kadane's algorithm finds with min in place of max. The answer is the larger of the ordinary maximum and that wrapping value. One case needs care: if every element is negative, the smallest subarray is the whole array and the wrapping value describes the empty subarray, so the answer is the ordinary maximum alone. For $(8, -1, -3, 8)$ the total is 12, the ordinary maximum is 12 (the whole array) and the smallest subarray is $-1 - 3 = -4$, so the wrapping value is $12 - (-4) = 16$, the sum $8 + 8$ across the end.
>
> The linear-time algorithm is due to Jay Kadane in 1977, and Jon Bentley's Programming Pearls column in Communications of the ACM made it famous in 1984, together with the cubic, quadratic and divide-and-conquer solutions it replaces.

<Quiz id="q7" />

## Choosing a technique {#choosing}

Subarray questions look alike, and the first step is to name the tool. The table lists the questions of this chapter and of [two pointers and sliding windows](/array-problem-patterns).

| Question about subarrays | Tool | Time |
|:--|:--|:--|
| Sum of $a[l..r]$, many queries, no updates | prefix sums | $\Theta(n)$ build, $\Theta(1)$ per query |
| Sum of a rectangle in a grid | 2-D prefix sums | $\Theta(RC)$ build, $\Theta(1)$ per query |
| Many range updates, then one read | difference array | $\Theta(1)$ per update, $\Theta(n)$ rebuild |
| Sum of every window of length $k$ | sliding window, or $P[i+k] - P[i]$ | $\Theta(n)$ |
| Shortest window with sum at least $s$, positive values | variable sliding window | $\Theta(n)$ |
| Count or longest with sum exactly $k$, any signs | prefix sums and a hash map | expected $\Theta(n)$ |
| Sum divisible by $k$ | remainder counts | $\Theta(n + k)$ |
| Largest sum | Kadane's algorithm | $\Theta(n)$ |
| Updates and queries interleaved | Fenwick tree or segment tree | $\Theta(\log n)$ each |

The fixed-window row covers problems such as LeetCode 1176, Diet Plan Performance (Premium): a score goes down by one for every window of $k$ days whose calorie sum is below a lower limit, and up by one for every window above an upper limit. For calories $(1, 2, 3, 4, 5)$, $k = 3$, lower limit 5 and upper limit 10, the window sums are 6, 9 and 12, so only the last window counts and the score is 1.

With negative values allowed, the shortest window with sum at least $s$ needs a [monotonic deque over the prefix sums](/dsa-queues#amortized) instead of a sliding window.

## Interview questions {#interview}

The classic questions on this topic are LeetCode 303 and 304 (range sums in one and two dimensions), 560 (subarray sum equals $k$), 974 (sums divisible by $k$), 53 and 918 (maximum subarray, plain and circular), and 1094 (Car Pooling), plus the four problems below. Each solution names the prefix idea it uses.

**Problem 1. Product of Array Except Self (LeetCode 238).** Given $a$, return an array whose entry $i$ is the product of every element except $a[i]$, in $\Theta(n)$ time and without division. For $a = (2, 3, 4, 5)$ the result is $(60, 40, 30, 24)$.

> [!SOLUTION] Show solution
>
> 1. The product without $a[i]$ is the product of everything left of $i$ times the product of everything right of $i$. Compute prefix products $L$ and suffix products $R$, each starting from the empty product 1:
>
>    $$
>    \begin{aligned}
>    L &= (1, 2, 6, 24),\\
>    R &= (60, 20, 5, 1).
>    \end{aligned}
>    $$
>
> 2. Multiply entry by entry: $1 \cdot 60 = 60$, $2 \cdot 20 = 40$, $6 \cdot 5 = 30$, $24 \cdot 1 = 24$.
>
> 3. To save space, write $L$ into the output array, then sweep from the right with a single running suffix product. Extra space beyond the output is $\Theta(1)$.
>
> 4. Dividing the total product by $a[i]$ fails when an element is zero, and the problem forbids it. The prefix-and-suffix method has no such case, which is why it is the expected answer.

**Problem 2. Car Pooling (LeetCode 1094).** A car with 4 seats drives east. Trip $(p, s, e)$ carries $p$ passengers who board at kilometre $s$ and leave at kilometre $e$. Can the car take the trips $(2, 0, 4)$, $(3, 2, 6)$ and $(2, 4, 7)$?

> [!SOLUTION] Show solution
>
> 1. Passengers of trip $(p, s, e)$ are in the car on the half-open stretch $[s, e)$, because they leave at $e$ before anyone boarding there gets in. In a difference array this is $D[s] \mathrel{+}= p$ and $D[e] \mathrel{-}= p$.
>
> 2. The writes are: $D[0] \mathrel{+}= 2$, $D[4] \mathrel{-}= 2$, $D[2] \mathrel{+}= 3$, $D[6] \mathrel{-}= 3$, $D[4] \mathrel{+}= 2$, $D[7] \mathrel{-}= 2$.
>
> 3. The prefix sums give the load at kilometres 0 to 6:
>
>    $$
>    2, 2, 5, 5, 5, 5, 2.
>    $$
>
> 4. The load reaches 5 at kilometre 2, more than the 4 seats, so the answer is no. At kilometre 4 one group leaves and another boards, and the load stays at 5. Time is $\Theta(n + L)$ for $n$ trips over $L$ kilometres.

**Problem 3. Continuous Subarray Sum (LeetCode 523).** Does $a$ have a subarray of length at least 2 whose sum is a multiple of $k$? Try $a = (5, 2, 4, 1)$ with $k = 6$, and $a = (6, 1)$ with $k = 6$.

> [!SOLUTION] Show solution
>
> 1. As in the section on [divisible sums](#divisible-sums), $a[i..j-1]$ has a sum divisible by $k$ exactly when $P[i]$ and $P[j]$ have the same remainder. Its length is $j - i$, so a hash map (or an array, if $k$ is small) stores the first index of each remainder, starting with remainder 0 at index 0, and the test is $j - i \ge 2$.
>
> 2. For $(5, 2, 4, 1)$ the prefixes are $0, 5, 7, 11, 12$ with remainders $0, 5, 1, 5, 0$. At $j = 3$ the remainder 5 was first seen at index 1, and $3 - 1 = 2$, so $a[1..2] = 2 + 4 = 6$ qualifies. The answer is yes.
>
> 3. For $(6, 1)$ the prefixes are $0, 6, 7$ with remainders $0, 0, 1$. The remainder 0 repeats at $j = 1$, but $1 - 0 = 1$: the subarray $(6)$ is too short. The answer is no.
>
> 4. Storing the first index, and never the latest, is what makes the length test right: the earliest match gives the longest subarray.

**Problem 4. The largest sum of length at least k.** Find the largest sum of a subarray with at least $k$ elements, for $a = (2, -1, -4, 3, 1, -2)$ and $k = 3$.

> [!SOLUTION] Show solution
>
> 1. A subarray $a[i..j-1]$ has at least $k$ elements when $i \le j - k$. So the best sum ending just before $j$ is $P[j]$ minus the smallest prefix among $P[0..j-k]$, and one pass that keeps that minimum solves the problem in $\Theta(n)$.
>
> 2. The prefixes are $P = (0, 2, 1, -3, 0, 1, -1)$. For $j = 3, 4, 5, 6$ the smallest allowed prefix is $0, 0, 0, -3$, giving the candidates
>
>    $$
>    -3,\; 0,\; 1,\; -1 - (-3) = 2.
>    $$
>
> 3. The answer is 2, from $a[3..5] = 3 + 1 - 2$. Kadane's algorithm alone would return 4 from $(3, 1)$, which has only two elements.
>
> 4. When every element is positive, as in $(4, 3, 5, 2, 1, 3, 2)$ with $k = 3$, the whole array is best, with sum 20.

<Quiz id="q8" />

The next chapter, [trees and binary trees](/introduction-to-trees#terminology), turns from arrays and lists to structures that store their items in a hierarchy.
