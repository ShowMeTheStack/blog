---
title: "Sorting 1: Even Numbers First, Closest Pairs After Sorting and More"
slug: "sorting-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four easy sorting problems: putting even values first, finding the closest pairs after a sort, ordering values by how often they appear, and the largest product of three numbers."
tags: [data-structures, algorithms, interview-problems, sorting, c]
series: "Data Structures and Algorithms"
series_order: 98
teaches: [lc905-sort-array-by-parity, lc1200-minimum-absolute-difference, lc1636-sort-array-by-increasing-frequency, lc628-maximum-product-of-three-numbers]
mentions: [comparison-sort-lower-bound, counting-sort, stable-counting-sort-prefix-sums, radix-sort-lsd]
prerequisites: [sorting-lower-bound-and-linear-sorts]
merged_from: []
---

Three tools from the earlier chapters carry this chapter. The [partition step of quicksort](/quick-sort#partitioning) rearranges an array around a yes-or-no test in a single pass. The [comparison lower bound](/sorting-lower-bound-and-linear-sorts#lower-bound) says that sorting by comparisons needs about $n \log_2 n$ steps, and [counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort) beats that only when the values lie in a small known range. The library function `qsort` gives the $n \log n$ sort for any values: `qsort(a, n, sizeof a[0], cmp)` takes a comparison function `cmp` that returns a negative number, zero or a positive number.

The idea of the chapter is that sorting costs $n \log n$ once, and after it many questions become local. The closest values are neighbours, the largest values sit at the end, and values that belong together form a group. This chapter has four problems of that kind: the even values first, the closest pairs, the values ordered by how often they appear, and the largest product of three values.

## How to recognise this pattern {#recognise}

A problem is likely to be solved by sorting or by a sort-like pass when one of these signals is present.

- The question asks for the closest values, the smallest difference or the neighbours of something. After sorting, only adjacent values matter. This is the second problem.
- The order is defined by a derived key such as how often a value appears, the length of a string or a custom rule. A comparator passed to `qsort` expresses the rule, and the cost is $O(n \log n)$. This is the third problem.
- The question asks for the largest or smallest product or sum of a few values. After sorting, the answer sits at the two ends of the array. This is the fourth problem.
- The statement wants all values of one kind before all values of another kind and does not care about the order inside a group. A partition in one pass is enough, and a full sort would be wasted work. This is the first problem.

The pattern has limits. If the order inside each group must be kept, the partition has to copy values into a second array instead of swapping them. If only the few smallest values are needed, a heap is cheaper than a full sort. If the values lie in a tiny known range, counting needs no comparisons at all. When none of these applies, a good sentence to say aloud is: sort first, then the answer is next door or at the ends.

## Evens first, odds after {#lc905}

Practise it on LeetCode: 905. Sort Array By Parity.

We are given `n` integers, some of them possibly negative. The task is to rearrange the array in place so that every even value stands before every odd value. The order inside each group is free, and no second array may be used.

Our example is `3 8 -5 6 7 4`. Any arrangement that holds `8`, `6` and `4` in some order in the first three cells and `3`, `-5` and `7` in some order in the last three cells is correct. The program below produces one such arrangement, and the brute force produces another.

### Brute force {#lc905-brute}

For every position `i` that holds an odd value, scan to the right for an even value and swap the two. Each scan can run over the rest of the array, so the program looks at no more than $n(n-1)/2$ pairs, which is 15 for our six values and about 5 billion for 100000 values. The cost is $\Theta(n^2)$. On our example the brute force prints `8 6 4 3 7 -5`, which is a correct answer even though it differs from the one above.

<details><summary>Brute force program</summary>

```c title="evens_first_brute.c"
#include <stdio.h>

/* Brute force: for every position i that holds an odd value, look
   right for an even value and swap it in. About n * n / 2 steps. */
void evens_first_brute(int a[], int n)
{
    int i, j, t;
    for (i = 0; i < n; i++) {
        if (a[i] % 2 == 0)
            continue;
        for (j = i + 1; j < n; j++)
            if (a[j] % 2 == 0) {
                t = a[i];
                a[i] = a[j];
                a[j] = t;
                break;
            }
    }
}

int main(void)
{
    int a[] = {3, 8, -5, 6, 7, 4};
    int i;
    evens_first_brute(a, 6);
    for (i = 0; i < 6; i++)
        printf("%d%c", a[i], i < 5 ? ' ' : '\n');
    return 0;
}
```

```text output-of="evens_first_brute.c"
8 6 4 3 7 -5
```

</details>

### The key observation {#lc905-idea}

Place a marker `i` at the left end and a marker `j` at the right end. We keep the rule that every cell left of `i` holds an even value and every cell right of `j` holds an odd value. Look at the two cells under the markers.

- If `a[i]` is even, it is already on the correct side, so `i` moves right.
- If `a[j]` is odd, it is already on the correct side, so `j` moves left.
- Otherwise `a[i]` is odd and `a[j]` is even. Both are on the wrong side, so we swap them, and then both markers move.

This is the partition step of quicksort with the test "is the value even" in place of "is the value smaller than the pivot". Every step moves at least one marker toward the other, so the loop ends after at most $n - 1$ steps. In an interview the sentence is: two markers close in from the ends and swap the pairs that are on the wrong sides.

### The solution in C {#lc905-code}

The loop runs while `i < j`. The test for an even value is `a[i] % 2 == 0`, and the test for an odd value is `a[j] % 2 != 0`. The second test is written as "not zero" on purpose. In C the sign of `%` follows the left operand, so `-5 % 2` is -1, and a test such as `a[j] % 2 == 1` would treat -5 as even. The swap uses a temporary variable `t`.

```c id="lc905-core"
void evens_first(int a[], int n)
{
    int i = 0, j = n - 1, t;
    while (i < j) {
        if (a[i] % 2 == 0)
            i++;
        else if (a[j] % 2 != 0)
            j--;
        else {
            /* odd left, even right */
            t = a[i];
            a[i] = a[j];
            a[j] = t;
            i++;
            j--;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="evens_first.c"
#include <stdio.h>

/* Puts every even value of a[0..n-1] before every odd value,
   in place. The order inside each group is free. */
void evens_first(int a[], int n)
{
    int i = 0, j = n - 1, t;
    while (i < j) {
        if (a[i] % 2 == 0)
            i++;
        else if (a[j] % 2 != 0)
            j--;
        else {
            /* odd left, even right */
            t = a[i];
            a[i] = a[j];
            a[j] = t;
            i++;
            j--;
        }
    }
}

int main(void)
{
    int a[] = {3, 8, -5, 6, 7, 4};
    int i;
    evens_first(a, 6);
    for (i = 0; i < 6; i++)
        printf("%d%c", a[i], i < 5 ? ' ' : '\n');
    return 0;
}
```

</details>

```text id="lc905-out" output-of="evens_first.c"
4 8 6 -5 7 3
```

<SeeLink src="verify/see/evens_first.c" output="lc905-out" label="Step through this in See" />

### Trace on our example {#lc905-trace}

Start with `i = 0`, `j = 5` and the array `3 8 -5 6 7 4`. In step 1 the value 3 under `i` is odd and the value 4 under `j` is even, so they are swapped and the markers move to `i = 1` and `j = 4`. In step 2 the value 8 under `i` is even, so only `i` moves, to 2. In step 3 the value -5 under `i` is odd and the value 7 under `j` is also odd, so `j` moves to 3. In step 4 the value -5 is odd and the value 6 is even, so they are swapped and the markers cross: `i = 3` and `j = 2`. The loop stops with `4 8 6 -5 7 3`, after four steps and two swaps.

<details><summary>Trace of the run</summary>

```text id="lc905-trace" output-of="evens_first_trace.c"
start: i = 0, j = 5, a = 3 8 -5 6 7 4
step 1: i = 0, j = 5, a[i] = 3, a[j] = 4, a[i] % 2 = 1, a[j] % 2 = 0 -> swap a[0] and a[5], both move; now i = 1, j = 4, a = 4 8 -5 6 7 3
step 2: i = 1, j = 4, a[i] = 8, a[j] = 7, a[i] % 2 = 0, a[j] % 2 = 1 -> a[i] is even, i moves; now i = 2, j = 4, a = 4 8 -5 6 7 3
step 3: i = 2, j = 4, a[i] = -5, a[j] = 7, a[i] % 2 = -1, a[j] % 2 = 1 -> a[j] is odd, j moves; now i = 2, j = 3, a = 4 8 -5 6 7 3
step 4: i = 2, j = 3, a[i] = -5, a[j] = 6, a[i] % 2 = -1, a[j] % 2 = 0 -> swap a[2] and a[3], both move; now i = 3, j = 2, a = 4 8 6 -5 7 3
stop: i = 3, j = 2
```

</details>

### Cost and edge cases {#lc905-cost}

Every step moves `i` right, moves `j` left, or does both, and the loop stops when they meet. The distance `j - i` starts at $n - 1$ and shrinks in every step, so there are at most $n - 1$ steps and the time is $\Theta(n)$. Only the temporary variable is extra, so the space is $\Theta(1)$. For 100000 values that is at most 99999 steps, against about 5 billion pairs for the brute force.

Edge cases: with `n = 0` the right marker starts at -1, the loop never runs and nothing is read. One element needs no work. An array that is all even or all odd is scanned once without any swap. Duplicates and negative values need no special treatment. The order inside each group changes, because the program swaps values over a distance. In our example 3 and 4 trade places, and 3 ends up after -5 and 7 although it came before them.

> [!NOTE] Interview corner
> **What to say aloud.** The brute force swaps each odd value with an even value found by scanning, which is quadratic. Because the order inside a group is free, this is a partition: two markers close in from the ends, `i` skips even values, `j` skips odd values, and a pair that is wrong on both sides is swapped. It is linear in time and constant in space.
>
> **Follow-ups.** If the order inside the groups must be kept, copy the even values to a second array first and the odd values after them, which takes $\Theta(n)$ extra space. For three groups, such as three kinds of colour, the same idea needs a third marker. For odd values first, swap the two tests.
>
> **Classic mistakes.** Testing oddness with `% 2 == 1` fails for negative values. Moving only one marker after a swap is safe but wastes work, and forgetting to move either marker gives an endless loop. Running the loop while `i <= j` reads a cell twice when the markers meet.

<Quiz id="q1" />

## Closest pairs in a list {#lc1200}

Practise it on LeetCode: 1200. Minimum Absolute Difference.

We are given `n` different integers, with `n` at least 2, each between -1000000 and 1000000. The task is to find the smallest difference between any two of them and to list every pair that has this difference. Each pair is written with the smaller value first, and the pairs are listed in increasing order.

Our example is `9 1 6 12 4 14`. The smallest difference is 2, and two pairs have it: 4 and 6, and 12 and 14.

### Brute force {#lc1200-brute}

Look at every pair of values twice. The first pass over all pairs finds the smallest difference, and the second pass collects the pairs whose difference equals it. There are $n(n-1)/2$ pairs in each pass, which is 15 for our six values and about 5 billion for 100000 values, so the cost is $\Theta(n^2)$. The pairs come out in the order in which the loops meet them, which is not always increasing order, so a further sort could be needed. On our example the brute force prints the same two pairs as the faster program.

<details><summary>Brute force program</summary>

```c title="closest_pairs_brute.c"
#include <stdio.h>

/* Brute force: look at every pair twice, once to find the
   smallest difference and once to collect the pairs that
   have it. About n * n steps. The pairs come out in scan
   order, not sorted. */
static int gap(int x, int y)
{
    return x > y ? x - y : y - x;
}

int closest_pairs_brute(const int a[], int n,
                        int out[][2])
{
    int i, j, best = -1, k = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (best < 0 || gap(a[i], a[j]) < best)
                best = gap(a[i], a[j]);
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            if (gap(a[i], a[j]) != best)
                continue;
            out[k][0] = a[i] < a[j] ? a[i] : a[j];
            out[k][1] = a[i] < a[j] ? a[j] : a[i];
            k++;
        }
    return k;
}

int main(void)
{
    int a[] = {9, 1, 6, 12, 4, 14};
    int out[15][2];
    int k, i;
    k = closest_pairs_brute(a, 6, out);
    for (i = 0; i < k; i++)
        printf("%d %d\n", out[i][0], out[i][1]);
    printf("%d pairs with gap %d\n", k, out[0][1] - out[0][0]);
    return 0;
}
```

```text output-of="closest_pairs_brute.c"
4 6
12 14
2 pairs with gap 2
```

</details>

### The key observation {#lc1200-idea}

Take three values $x < y < z$. The difference $z - x$ equals $(z - y) + (y - x)$, so it is larger than both $z - y$ and $y - x$. A pair with another value standing between its members can therefore never have the smallest difference. If the values are sorted, the pairs that can win are exactly the neighbours.

So we sort once, then walk over the $n - 1$ neighbour differences to find the smallest, and walk over them again to collect every neighbour pair that has it. The pairs come out in increasing order without any extra work, because the array is sorted.

### The solution in C {#lc1200-code}

The helper `cmp_int` is the comparison function for `qsort`. It returns `(u > v) - (u < v)`, which is -1, 0 or 1. Writing `u - v` instead is shorter but overflows when the two values are far apart, and signed overflow is undefined behaviour in C. The function `closest_pairs` sorts the array, takes `a[1] - a[0]` as the first candidate for the smallest difference, lowers it in the first loop, and in the second loop copies every neighbour pair with that difference into `out`. The array `out` needs room for $n - 1$ pairs, because in the worst case every neighbour difference is the smallest one. The return value is the number of pairs. The function sorts the caller's array, which is worth saying aloud.

```c id="lc1200-core"
static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a holds n >= 2 different values, each within a million of 0.
   Sorts a, writes every pair with the smallest difference into
   out (smaller value first, pairs in increasing order) and
   returns how many pairs there are. */
int closest_pairs(int a[], int n, int out[][2])
{
    int i, best, k = 0;
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    best = a[1] - a[0];
    for (i = 2; i < n; i++)
        if (a[i] - a[i - 1] < best)
            best = a[i] - a[i - 1];
    for (i = 1; i < n; i++)
        if (a[i] - a[i - 1] == best) {
            out[k][0] = a[i - 1]; out[k][1] = a[i];
            k++;
        }
    return k;
}
```

<details><summary>Full program</summary>

```c title="closest_pairs.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a holds n >= 2 different values, each within a million of 0.
   Sorts a, writes every pair with the smallest difference into
   out (smaller value first, pairs in increasing order) and
   returns how many pairs there are. */
int closest_pairs(int a[], int n, int out[][2])
{
    int i, best, k = 0;
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    best = a[1] - a[0];
    for (i = 2; i < n; i++)
        if (a[i] - a[i - 1] < best)
            best = a[i] - a[i - 1];
    for (i = 1; i < n; i++)
        if (a[i] - a[i - 1] == best) {
            out[k][0] = a[i - 1]; out[k][1] = a[i];
            k++;
        }
    return k;
}

int main(void)
{
    int a[] = {9, 1, 6, 12, 4, 14};
    int out[5][2];
    int k, i;
    k = closest_pairs(a, 6, out);
    for (i = 0; i < k; i++)
        printf("%d %d\n", out[i][0], out[i][1]);
    printf("%d pairs with gap %d\n", k, out[0][1] - out[0][0]);
    return 0;
}
```

</details>

```text id="lc1200-out" output-of="closest_pairs.c"
4 6
12 14
2 pairs with gap 2
```

<SeeLink src="verify/see/closest_pairs.c" output="lc1200-out" label="Step through this in See" />

### Trace on our example {#lc1200-trace}

After `qsort` the array is `1 4 6 9 12 14`, and its five neighbour differences are 3, 2, 3, 3 and 2. The variable `best` starts at 4 - 1 = 3. At `i = 2` the difference 6 - 4 = 2 is below `best`, so `best` becomes 2. The differences at `i = 3` and `i = 4` are both 3, and the difference 14 - 12 = 2 at `i = 5` equals `best`, so it does not lower it. The second loop then skips the differences of 3 and stores the pair (4, 6) from `i = 2` and the pair (12, 14) from `i = 5`. The function returns 2.

<details><summary>Trace of the run</summary>

```text id="lc1200-trace"
closest_pairs: a = 9 1 6 12 4 14
 after qsort: a = 1 4 6 9 12 14
 best = a[1] - a[0] = 4 - 1 = 3
 i = 2: a[2] - a[1] = 6 - 4 = 2 < best, best = 2
 i = 3: a[3] - a[2] = 9 - 6 = 3, not below best 2
 i = 4: a[4] - a[3] = 12 - 9 = 3, not below best 2
 i = 5: a[5] - a[4] = 14 - 12 = 2, not below best 2
 collect pairs with gap 2:
 i = 1: gap 3, skip
 i = 2: gap 2 == best, out[0] = (4, 6)
 i = 3: gap 3, skip
 i = 4: gap 3, skip
 i = 5: gap 2 == best, out[1] = (12, 14)
 return 2
```

</details>

### Cost and edge cases {#lc1200-cost}

The sort costs about $n \log_2 n$ comparisons, which is about 1.7 million for 100000 values. The two passes over the neighbours add $2(n - 1)$ steps, which the sort dominates, so the time is $\Theta(n \log n)$. Beyond `out` and the sort itself the program uses a few variables, so the extra space is $\Theta(1)$. The brute force needs about 5 billion steps for the same input.

Edge cases: with exactly two values there is one pair, and `a[1]` exists, so the initial `best` is valid. If all neighbour differences are equal, as for `10 20 30 40`, every neighbour pair is returned, which is $n - 1$ pairs. Negative values need no special treatment. The values lie within a million of 0, so any difference is at most 2000000 and the subtraction cannot overflow; with values anywhere in the range of `int` it could. The values are different, so no difference is 0. If repeated values were allowed, the answer would be the repeated values with difference 0.

> [!NOTE] Interview corner
> **What to say aloud.** In a sorted array the closest pair must be neighbours, because a value standing between two others makes their difference larger. So I sort, scan the neighbour differences for the smallest, and scan once more to collect the pairs. That is $O(n \log n)$, and the pairs come out in sorted order.
>
> **Follow-ups.** One pass after the sort is enough if the list of pairs is emptied whenever a smaller difference appears and extended when an equal one appears. If the values lie in a small range, counting sort replaces `qsort` and the total is linear in the number of values plus the range. If only the smallest difference is wanted, the same pass returns it. If the `k` closest pairs are wanted, sort the neighbour differences or keep a heap.
>
> **Classic mistakes.** Comparing `a[i]` with `a[i + 1]` before sorting finds nothing useful. Forgetting the pairs that tie for the minimum, giving `out` fewer than $n - 1$ rows, and writing the pair with the larger value first are the other usual slips, together with the `u - v` comparator.

<Quiz id="q2" />

## Rare values first {#lc1636}

Practise it on LeetCode: 1636. Sort Array by Increasing Frequency.

We are given `n` integers, each between -100 and 100. The task is to rearrange them so that values that appear fewer times come first. Values that appear equally often stand in decreasing order.

Our example is `4 4 1 7 7 7 2 2`. The value 1 appears once, 4 and 2 appear twice each, and 7 appears three times. The answer is `1 4 4 2 2 7 7 7`. The values 4 and 2 are tied, and the larger one, 4, comes first.

### Brute force {#lc1636-brute}

Run a selection sort, and every time two values must be compared, find how often each appears by scanning the whole array. There are about $n$ positions, about $n$ candidates for each position, and a scan of $n$ cells for each count, so the cost is about $n^3$. For 1000 values that is about a billion steps, and for 10000 values about a trillion. The program prints `1 4 4 2 2 7 7 7` on our example, which is the same answer as the fast one, since the tie rule leaves no freedom.

<details><summary>Brute force program</summary>

```c title="rare_first_brute.c"
#include <stdio.h>

/* how often v appears in a (a scan, no table) */
static int count_of(const int a[], int n, int v)
{
    int i, c = 0;
    for (i = 0; i < n; i++)
        c += a[i] == v;
    return c;
}

/* 1 when x must stand before y: rarer first, then larger first */
static int before(const int a[], int n, int x, int y)
{
    int cx = count_of(a, n, x);
    int cy = count_of(a, n, y);
    if (cx != cy)
        return cx < cy;
    return x > y;
}

/* Brute force: selection sort on (count up, value down), where
   every count is found by scanning the array again. About
   n * n * n steps. */
void rare_first_brute(int a[], int n)
{
    int i, j, best, t;
    for (i = 0; i < n - 1; i++) {
        best = i;
        for (j = i + 1; j < n; j++)
            if (before(a, n, a[j], a[best]))
                best = j;
        t = a[i];
        a[i] = a[best];
        a[best] = t;
    }
}

int main(void)
{
    int a[] = {4, 4, 1, 7, 7, 7, 2, 2};
    int i;
    rare_first_brute(a, 8);
    for (i = 0; i < 8; i++)
        printf("%d%c", a[i], i < 7 ? ' ' : '\n');
    return 0;
}
```

```text output-of="rare_first_brute.c"
1 4 4 2 2 7 7 7
```

</details>

### The key observation {#lc1636-idea}

This is sorting by a derived key. The key of a value is the pair (how often it appears, then the value in decreasing order). Computing a key by scanning is expensive, so we count once. The values lie between -100 and 100, so a table `cnt` with one cell per possible value does the counting in a single pass over the array. After that, `qsort` sorts with a comparison function that looks up two counts in the table, which costs constant time per comparison.

### The solution in C {#lc1636-code}

The table is `cnt[v + 100]`. Adding 100 turns the values -100 to 100 into the indices 0 to 200, so the table has 201 cells. It is a `static` array outside every function, because the comparison function receives only two pointers to array elements and has no other way to see it. In `cmp_rare` the first test compares the counts and returns their difference, which cannot overflow because a count is at most `n`. For equal counts, `(u < v) - (u > v)` is positive when `u` is the smaller value, so the smaller value is placed after the larger one. The loop at the start of `rare_first` clears the table, so the function can be called more than once. `qsort` is not a stable sort, but here that does not matter, because the key decides the order of any two different values, and two equal values are interchangeable.

```c id="lc1636-core"
static int cnt[201];

/* rarer value first; same count: the larger value first */
static int cmp_rare(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    if (cnt[u + 100] != cnt[v + 100])
        return cnt[u + 100] - cnt[v + 100];
    return (u < v) - (u > v);
}

/* a holds n values from -100 to 100. Rearranges a so that the
   values that appear fewer times come first; values that appear
   equally often stand in decreasing order. */
void rare_first(int a[], int n)
{
    int i;
    for (i = 0; i < 201; i++)
        cnt[i] = 0;
    for (i = 0; i < n; i++)
        cnt[a[i] + 100]++;
    qsort(a, (size_t)n, sizeof a[0], cmp_rare);
}
```

<details><summary>Full program</summary>

```c title="rare_first.c"
#include <stdio.h>
#include <stdlib.h>

/* cnt[v + 100] = how often the value v appears */
static int cnt[201];

/* rarer value first; same count: the larger value first */
static int cmp_rare(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    if (cnt[u + 100] != cnt[v + 100])
        return cnt[u + 100] - cnt[v + 100];
    return (u < v) - (u > v);
}

/* a holds n values from -100 to 100. Rearranges a so that the
   values that appear fewer times come first; values that appear
   equally often stand in decreasing order. */
void rare_first(int a[], int n)
{
    int i;
    for (i = 0; i < 201; i++)
        cnt[i] = 0;
    for (i = 0; i < n; i++)
        cnt[a[i] + 100]++;
    qsort(a, (size_t)n, sizeof a[0], cmp_rare);
}

int main(void)
{
    int a[] = {4, 4, 1, 7, 7, 7, 2, 2};
    int i;
    rare_first(a, 8);
    for (i = 0; i < 8; i++)
        printf("%d%c", a[i], i < 7 ? ' ' : '\n');
    return 0;
}
```

</details>

```text id="lc1636-out" output-of="rare_first.c"
1 4 4 2 2 7 7 7
```

<SeeLink src="verify/see/rare_first.c" output="lc1636-out" label="Step through this in See" />

### Trace on our example {#lc1636-trace}

The first loop visits the eight values from left to right. The two 4s raise `cnt[104]` to 1 and then 2, the 1 sets `cnt[101]` to 1, the three 7s raise `cnt[107]` to 1, 2 and 3, and the two 2s raise `cnt[102]` to 1 and 2. The counts are now 1 for the value 1, 2 for the values 4 and 2, and 3 for the value 7. The sort keys of the eight cells, in the order of the array, are 2, 2, 1, 3, 3, 3, 2, 2. `qsort` puts the cell with count 1 first, then the four cells with count 2 with 4 before 2, then the three 7s. The result is `1 4 4 2 2 7 7 7`.

<details><summary>Trace of the run</summary>

```text id="lc1636-trace"
rare_first: a = 4 4 1 7 7 7 2 2
 i = 0: a[i] = 4, cnt[4 + 100] becomes 1
 i = 1: a[i] = 4, cnt[4 + 100] becomes 2
 i = 2: a[i] = 1, cnt[1 + 100] becomes 1
 i = 3: a[i] = 7, cnt[7 + 100] becomes 1
 i = 4: a[i] = 7, cnt[7 + 100] becomes 2
 i = 5: a[i] = 7, cnt[7 + 100] becomes 3
 i = 6: a[i] = 2, cnt[2 + 100] becomes 1
 i = 7: a[i] = 2, cnt[2 + 100] becomes 2
 sort key of each value (count, then larger first): 4:(2) 4:(2) 1:(1) 7:(3) 7:(3) 7:(3) 2:(2) 2:(2)
 after qsort with cmp_rare: a = 1 4 4 2 2 7 7 7
```

</details>

### Cost and edge cases {#lc1636-cost}

Clearing the table takes 201 steps, counting takes $n$ steps, and `qsort` makes about $n \log_2 n$ comparisons that each take constant time. The total is $\Theta(n \log n)$. The table has 201 cells, whatever the value of `n` is, so the extra space is $\Theta(1)$.

Edge cases: an empty array and an array of one value are returned unchanged. If all values are equal, as in `2 2 2`, nothing moves. If every value appears once, the counts tie everywhere and the result is the values in decreasing order, so `1 2 3` becomes `3 2 1`. Negative values work because of the offset of 100. The extreme values -100 and 100 land in cells 0 and 200, which exist.

> [!NOTE] Interview corner
> **What to say aloud.** The order is defined by a derived key, so I compute the key once. The values are in a small range, so a table counts them in one pass. Then `qsort` runs with a comparison function that compares counts first and values second, in the direction the statement asks for. The total is $O(n \log n)$. The table is a global because the comparison function cannot take extra arguments.
>
> **Follow-ups.** If the values are not in a small range, count with a hash table, or sort first and count the runs of equal values. To avoid `qsort`, count the values, group them by count, and inside each group write the values in decreasing order. If ties must keep their original order, a stable sort is needed.
>
> **Classic mistakes.** Writing the comparison as `a - b` for the values works only because the range is small. Sorting ties in increasing order, indexing `cnt[v]` with a negative `v`, and forgetting to clear `cnt` between calls are the other usual errors. It is also an error to test the two directions with the same sign.

<Quiz id="q3" />

## Largest product of three values {#lc628}

Practise it on LeetCode: 628. Maximum Product of Three Numbers.

We are given `n` integers, with `n` at least 3, each between -1000 and 1000. The task is to return the largest product of any three of them.

Our example is `-8 -6 1 3 5`. The three largest values give 5 * 3 * 1 = 15. The two negative values and the largest value give (-8) * (-6) * 5 = 240, which is the answer. Two negative numbers multiply to a positive number, so they can help.

### Brute force {#lc628-brute}

Try every triple of positions $i < j < k$ and keep the largest product. There are $n(n-1)(n-2)/6$ triples, which is 10 for our five values. The cost is $\Theta(n^3)$, and for 10000 values there are about 170 billion triples, which is far too many. The brute force prints 240 on our example.

<details><summary>Brute force program</summary>

```c title="max3_product_brute.c"
#include <stdio.h>

/* Brute force: try every triple. n(n - 1)(n - 2)/6 products. */
int max3_product_brute(const int a[], int n)
{
    int i, j, k, p, best = a[0] * a[1] * a[2];
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++) {
                p = a[i] * a[j] * a[k];
                if (p > best)
                    best = p;
            }
    return best;
}

int main(void)
{
    int a[] = {-8, -6, 1, 3, 5};
    int r;
    r = max3_product_brute(a, 5);
    printf("largest product %d\n", r);
    return 0;
}
```

```text output-of="max3_product_brute.c"
largest product 240
```

</details>

### The key observation {#lc628-idea}

Sort the array. A product is positive when it uses no negative value or exactly two. With no negative value, the best choice is the three largest values. With two negative values, the best choice is the two smallest values, which are the most negative and have the largest absolute value, times the largest value of the array. If no positive product exists, for example when all values are negative, the best product is the one closest to zero, and that again comes from the three largest values. So the answer is the larger of two candidates: the product of the three largest values, and the product of the two smallest values with the largest one.

### The solution in C {#lc628-code}

After `qsort` the code computes the two candidates, `p` for the three values at the end of the array and `q` for the two values at the start times the last value. It returns the larger one. The comment above the function states the range of the values, -1000 to 1000, because that range keeps the products inside an `int`. The largest possible product is 1000 * 1000 * 1000, which is one billion, and an `int` holds values up to about 2.1 billion. With values up to 2000 the product could reach 8 billion and would overflow, and a wider integer type would be needed.

```c id="lc628-core"
static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a holds n >= 3 values from -1000 to 1000, so any product of
   three of them fits in an int. Sorts a and returns the largest
   product of three values: the three largest, or the two most
   negative times the largest. */
int max3_product(int a[], int n)
{
    int p, q;
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    p = a[n - 1] * a[n - 2] * a[n - 3];
    q = a[0] * a[1] * a[n - 1];
    return p > q ? p : q;
}
```

<details><summary>Full program</summary>

```c title="max3_product.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a holds n >= 3 values from -1000 to 1000, so any product of
   three of them fits in an int. Sorts a and returns the largest
   product of three values: the three largest, or the two most
   negative times the largest. */
int max3_product(int a[], int n)
{
    int p, q;
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    p = a[n - 1] * a[n - 2] * a[n - 3];
    q = a[0] * a[1] * a[n - 1];
    return p > q ? p : q;
}

int main(void)
{
    int a[] = {-8, -6, 1, 3, 5};
    int r;
    r = max3_product(a, 5);
    printf("largest product %d\n", r);
    return 0;
}
```

</details>

```text id="lc628-out" output-of="max3_product.c"
largest product 240
```

<SeeLink src="verify/see/max3_product.c" output="lc628-out" label="Step through this in See" />

### Trace on our example {#lc628-trace}

The array is already sorted, so it stays `-8 -6 1 3 5`. The first candidate is `p = 5 * 3 * 1 = 15`, the three largest. The second candidate is `q = (-8) * (-6) * 5 = 240`, the two smallest times the largest. Since 240 is larger than 15, the function returns 240.

<details><summary>Trace of the run</summary>

```text id="lc628-trace"
max3_product: a = -8 -6 1 3 5
 after qsort: a = -8 -6 1 3 5
 p = a[4] * a[3] * a[2] = 5 * 3 * 1 = 15
 q = a[0] * a[1] * a[4] = -8 * -6 * 5 = 240
 return q = 240
trace matches the real functions: yes
```

</details>

### Cost and edge cases {#lc628-cost}

The sort costs $\Theta(n \log n)$, and the two products take constant time, so the time is $\Theta(n \log n)$ and the extra space is $\Theta(1)$. The sort does more work than the question needs, because only five values matter. A single pass can keep the three largest and the two smallest values seen so far and then compute the same two candidates, which takes $\Theta(n)$ time. Choose the sort first in an interview, because it is short and easy to check, and mention the pass as the improvement.

Edge cases: with exactly three values both candidates use the same three values. If all values are negative, as in `-1 -2 -3`, the answer is the negative product -6, because every triple has a negative product and the three largest give the one closest to zero. A zero can be the answer, for example for `-5 -4 0`, where the best triple has the product 0. With all values equal to 1000 the answer is one billion, which fits in an `int`.

> [!NOTE] Interview corner
> **What to say aloud.** After sorting, the answer is one of two products: the three largest values, or the two smallest values times the largest. Two negative numbers can make a positive product, so the second candidate matters. I compute both and return the larger. It is $O(n \log n)$, or $O(n)$ with one pass that tracks the extremes.
>
> **Follow-ups.** What if the values are large? Then the products need a wider type, and the question of overflow should be raised before writing code. What about the largest product of `k` values? The answer then takes pairs of negative values from the left end and single values from the right end, and the same sorted array decides it. What about an answer that must also report the three values? Return the winning candidate's positions.
>
> **Classic mistakes.** Returning only the product of the three largest values fails when two negative values are large in magnitude. Using the two smallest values times the second largest value, or leaving out the largest value, is wrong. Forgetting that an all-negative array has a negative answer is a further slip.

<Quiz id="q4" />

## Sort first, then look nearby {#shared}

Each problem became easy once the right question was asked. For the even values, the question was which side each value belongs on, and a partition answered it. For the closest pairs and the largest product, sorting moved the answer to the neighbours or to the ends of the array. For the frequency order, a count table turned an expensive key into a cheap lookup, and `qsort` did the rest. In every brute force the same work was repeated, such as scanning for counts or comparing far-apart values, and the better solution did that work once.

As practice, change each problem a little. Make the even-first program keep the order inside each group. Return only the smallest difference of the closest-pairs problem, and then allow repeated values. Sort by frequency with ties in increasing order. Find the largest product of four values. Write each version and compare it with a brute force on random small arrays.

<Quiz id="q5" />
