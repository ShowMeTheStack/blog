---
title: "Prefix Sums 1: Range Sums from Running Totals, Balance Point of an Array and More"
slug: "prefix-sums-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three interview problems solved with one running total: the sum of any stretch of an array, the balance point where left and right sums match, and the smallest starting value that keeps a running total positive."
tags: [data-structures, algorithms, interview-problems, prefix-sums, c]
series: "Data Structures and Algorithms"
series_order: 74
teaches: [lc303-range-sum-query-immutable, lc724-find-pivot-index, lc1413-minimum-value-to-get-positive-step-by-step-sum]
mentions: [prefix-sums, range-sum-query, prefix-sums-2d, subarray-sum-problems]
prerequisites: [prefix-sums-and-subarray-problems]
merged_from: []
---

[Prefix sums](/prefix-sums-and-subarray-problems#prefix-sums) turn an array into a table of running totals. Once the table `P` exists, where `P[i]` is the sum of the first `i` elements, the sum of any stretch of the array is the difference of two table entries. This chapter uses that one idea on three problems: the sum of a stretch, the position where the left and right sides balance, and the smallest starting value that keeps a running total positive.

## How to recognise this pattern {#recognise}

Four signs point to a prefix sum.

1. The question is about a stretch `a[l..r]`, such as the sum between two positions, and it is asked again and again.
2. For every position `i` the answer depends on everything before `i` and everything after `i`, for example the left sum and the right sum, or the lowest running total so far.
3. The array does not change between questions, so one setup pass can pay for all later answers.
4. The obvious solution is a nested loop, and a running total brings it down from $n^2$ steps to $n$.

The pattern does not fit when the array changes between questions, because the table would have to be rebuilt after every change. It also does not fit when the question asks for the largest value of a stretch, because a maximum cannot be undone the way a sum can be undone by subtraction.

## The sum of any stretch {#lc303}

Practise it on LeetCode: 303. Range Sum Query - Immutable.

An array `a` of $n$ integers never changes. We will be asked many questions of the form "what is the sum of `a[l..r]`", where both ends are included. The goal is to answer each question in constant time after a single setup pass.

Our example is the array 4, -1, 3, 2, -5, 6, 1, which has $n = 7$ elements. The questions are the stretches from index 0 to 2, from 2 to 5, and the single position 4. The answers are 6, 6 and -5.

### Brute force {#lc303-brute}

The direct way adds `a[l]` through `a[r]` for every question, which is `r - l + 1` additions and at most $n$. With $q$ questions the total is $\Theta(nq)$. For $n = q = 100000$ that is 10 billion additions, far too slow, and most of it is repeated work because neighbouring questions overlap.

<details><summary>Brute force program</summary>

```c title="range_sum_brute.c"
#include <stdio.h>

/* Sum of a[l..r] by adding every element: cost r - l + 1. */
long rs_brute(const int a[], int l, int r)
{
    long s = 0;
    int i;
    for (i = l; i <= r; i++)
        s += a[i];
    return s;
}

int main(void)
{
    int a[7] = {4, -1, 3, 2, -5, 6, 1};
    printf("%ld\n", rs_brute(a, 2, 5));
    return 0;
}
```

```text output-of="range_sum_brute.c"
6
```

</details>

### The key observation {#lc303-idea}

Let `P[i]` be the sum of the first `i` elements, with `P[0] = 0` for the empty prefix. The sum of `a[l..r]` is everything up to `r` minus everything before `l`, so it equals `P[r+1] - P[l]`. The first `l` terms appear in both prefixes and cancel in the subtraction.

The table needs $n + 1$ entries. The leading 0 means that a query starting at index 0 needs no special case, because `P[0]` is simply 0.

### The solution in C {#lc303-code}

`rs_build` fills the table in one pass using `P[i + 1] = P[i] + a[i]`, and `rs_query` answers a question with one subtraction. The table is declared `long` because many large values can add up beyond the range of an `int`.

```c id="lc303-core"
void rs_build(const int a[], int n,
              long P[])
{
    int i;
    P[0] = 0;
    for (i = 0; i < n; i++)
        P[i + 1] = P[i] + a[i];
}

/* Sum of a[l..r], both ends included, 0 <= l <= r < n. */
long rs_query(const long P[], int l, int r)
{
    return P[r + 1] - P[l];
}
```

<details><summary>Full program</summary>

```c title="range_sum.c"
#include <stdio.h>

/* Build once: P[0] = 0, P[i + 1] = P[i] + a[i]. P has n + 1 slots. */
void rs_build(const int a[], int n,
              long P[])
{
    int i;
    P[0] = 0;
    for (i = 0; i < n; i++)
        P[i + 1] = P[i] + a[i];
}

/* Sum of a[l..r], both ends included, 0 <= l <= r < n. */
long rs_query(const long P[], int l, int r)
{
    return P[r + 1] - P[l];
}

int main(void)
{
    int a[7] = {4, -1, 3, 2, -5, 6, 1};
    long P[8];
    int q[3][2] = {{0, 2}, {2, 5}, {4, 4}};
    int i, t;

    rs_build(a, 7, P);
    for (i = 0; i <= 7; i++)
        printf("%ld%c", P[i], i < 7 ? ' ' : '\n');
    for (t = 0; t < 3; t++)
        printf("sum of a[%d..%d] = %ld\n",
               q[t][0], q[t][1], rs_query(P, q[t][0], q[t][1]));
    return 0;
}
```

</details>

```text id="lc303-out" output-of="range_sum.c"
0 4 3 6 8 3 9 10
sum of a[0..2] = 6
sum of a[2..5] = 6
sum of a[4..4] = -5
```

<SeeLink src="verify/see/range_sum.c" output="lc303-out" label="Step through this in See" />

### Trace on our example {#lc303-trace}

The build loop runs seven times and produces the table 0, 4, 3, 6, 8, 3, 9, 10. Each line adds the current element to the previous entry. For example, at `i=4` the element is -5 and the entry `P[4]` is 8, so `P[5]` becomes 3.

The last line answers the question for the stretch from index 2 to 5. It takes `P[6]`, which is 9, and subtracts `P[2]`, which is 3. The result is 6, and the direct sum 3 + 2 + (-5) + 6 confirms it.

<details><summary>Trace of the run</summary>

```text id="lc303-trace" output-of="range_sum_trace.c"
P[0] = 0
i=0 a[i]=4 P[1]=4
i=1 a[i]=-1 P[2]=3
i=2 a[i]=3 P[3]=6
i=3 a[i]=2 P[4]=8
i=4 a[i]=-5 P[5]=3
i=5 a[i]=6 P[6]=9
i=6 a[i]=1 P[7]=10
query l=2 r=5: P[6]=9 minus P[2]=3 = 6
```

</details>

### Cost and edge cases {#lc303-cost}

The build is one loop of $n$ steps, so it takes $\Theta(n)$ time and $\Theta(n)$ space for the $n + 1$ table entries. A query is one subtraction, which is $O(1)$. For $q$ queries the total is $\Theta(n + q)$, against $\Theta(nq)$ for the brute force.

Edge cases follow from the formula. A stretch of one element, such as `a[4..4]`, gives `P[5] - P[4]`, which is the element itself. A stretch that starts at index 0 uses `P[0] = 0`. An all-zero array gives all-zero answers. Negative values need no special handling, since subtraction works for them as well. The table must be `long`: with 100000 values of 1 billion each, the total reaches 100 trillion, which an `int` cannot hold.

> [!NOTE] Interview corner
> **Say aloud.** "I precompute the prefix sums once in $O(n)$. The sum of `a[l..r]` is `P[r+1] - P[l]` because the first `l` terms cancel. Each query is $O(1)$ and the table has $n + 1$ entries."
>
> **Follow-ups.** Sums over rectangles of a matrix use the same idea in two dimensions, covered in [prefix sums in two dimensions](/prefix-sums-and-subarray-problems#prefix-sums-2d). Every window of length `k` has the sum `P[i+k] - P[i]`. If the array changes between queries, the table has to be rebuilt or replaced by a structure that supports updates.
>
> **Classic mistakes.** Allocating `P` with $n$ entries instead of $n + 1$. Writing `P[r] - P[l]`, which leaves out `a[r]`. Storing `P` as `int`. Looping over the range inside the query, which brings back the slow solution.



<Quiz id="q1" />

## The balance point {#lc724}

Practise it on LeetCode: 724. Find Pivot Index.

Find the leftmost index `i` such that the sum of the elements to the left of `i` equals the sum of the elements to the right of `i`. The element `a[i]` belongs to neither side, and an empty side counts as 0. If no index qualifies, return -1.

For the array 3, 1, 2, 9, 4, 2 the answer is index 3. The left side is 3 + 1 + 2 = 6 and the right side is 4 + 2 = 6. For the array 2, 3, 4, 1 there is no balance point. The left sums for the four positions are 0, 2, 5 and 9, and the right sums are 8, 5, 1 and 0, and they never match, so the answer is -1.

### Brute force {#lc724-brute}

For each index, add the elements on the left and the elements on the right from scratch and compare. Each index costs about $n$ additions, so the whole search costs $\Theta(n^2)$. The array is read again and again although only one element changes sides from one index to the next.

<details><summary>Brute force program</summary>

```c title="pivot_brute.c"
#include <stdio.h>

/* For every i add both sides again: cost about n * n. */
int pivot_brute(const int a[], int n)
{
    int i, j;
    for (i = 0; i < n; i++) {
        long l = 0, r = 0;
        for (j = 0; j < i; j++)
            l += a[j];
        for (j = i + 1; j < n; j++)
            r += a[j];
        if (l == r)
            return i;
    }
    return -1;
}

int main(void)
{
    int a[6] = {3, 1, 2, 9, 4, 2};
    printf("pivot %d\n", pivot_brute(a, 6));
    return 0;
}
```

```text output-of="pivot_brute.c"
pivot 3
```

</details>

### The key observation {#lc724-idea}

Let `total` be the sum of the whole array and `left` the sum of the elements before `i`. The right side is then `total - left - a[i]`, because the three parts add up to the total. No second loop is needed for the right side.

One pass computes `total`. A second pass keeps a running `left`. In each round it compares `left` with `total - left - a[i]` first and adds `a[i]` to `left` afterwards. At the start of round `i`, `left` equals `P[i]` from the previous problem, but the table itself is never stored.

### The solution in C {#lc724-code}

The first loop computes `total`. The second loop returns at the first index where the two sides match, which is the leftmost one. If the loop ends without a match, the function returns -1. The second call in `main` uses the array 2, 3, 4, 1, which has no balance point.

```c title="pivot.c"
#include <stdio.h>

/* Leftmost index i with a[0] + ... + a[i-1] == a[i+1] + ... + a[n-1].
   An empty side counts as 0. Returns -1 if there is none. */
int pivot(const int a[], int n)
{
    long total = 0, left = 0;
    int i;
    for (i = 0; i < n; i++)
        total += a[i];
    for (i = 0; i < n; i++) {
        /* right = total - left - a[i] */
        if (left == total - left - a[i])
            return i;
        left += a[i];
    }
    return -1;
}

int main(void)
{
    int a[6] = {3, 1, 2, 9, 4, 2};
    int b[4] = {2, 3, 4, 1};
    printf("pivot %d\n", pivot(a, 6));
    printf("pivot %d\n", pivot(b, 4));
    return 0;
}
```

```text id="lc724-out" output-of="pivot.c"
pivot 3
pivot -1
```

<SeeLink src="verify/see/pivot.c" output="lc724-out" label="Step through this in See" />

### Trace on our example {#lc724-trace}

The total is 21. At index 0 the left side is empty, so `left` is 0, and the right side is 21 - 0 - 3 = 18. Nothing matches. After the round `left` becomes 3. At index 1 the right side is 21 - 3 - 1 = 17, and `left` becomes 4. At index 2 the right side is 21 - 4 - 2 = 15, and `left` becomes 6.

At index 3 the element is 9, `left` is 6 and the right side is 21 - 6 - 9 = 6. The two sides are equal, so the function returns 3.

<details><summary>Trace of the run</summary>

```text id="lc724-trace" output-of="pivot_trace.c"
total=21
i=0 a[i]=3 left=0 right=18 not equal
i=1 a[i]=1 left=3 right=17 not equal
i=2 a[i]=2 left=4 right=15 not equal
i=3 a[i]=9 left=6 right=6 equal, pivot
```

</details>

### Cost and edge cases {#lc724-cost}

There are two passes of $n$ steps with one comparison per step, so the time is $\Theta(n)$. The extra space is $\Theta(1)$: only `total`, `left` and the loop index are kept.

Edge cases. A single element, such as the array 7, has both sides empty, so the answer is index 0. The array 0, 0, 0 also gives index 0, because the leftmost index wins and its right side sums to 0. The array 1, -1 gives -1, and the array 0, 3, -3 gives index 0, because the right side sums to 0, which equals the empty left side. The array 1, 2, 1 gives index 1, and the all-equal array 2, 2, 2, 2, 2 gives its middle index 2. `total` is a `long` so that large values do not overflow.

> [!NOTE] Interview corner
> **Say aloud.** "For index `i`, left is the sum of `a[0..i-1]` and right is `total - left - a[i]`. I compute the total in one pass and then scan once with a running left sum. Time is $O(n)$ and extra space is $O(1)$. A one-element array returns 0, since both sides are empty."
>
> **Follow-ups.** Return every balance point instead of the first. Ask for the index where the left sum is twice the right sum. Build the prefix array first and compare `P[i]` with `P[n] - P[i+1]`, which is the same test with $O(n)$ extra space.
>
> **Classic mistakes.** Adding `a[i]` to `left` before the comparison, so that `a[i]` lands on the left side. Using an inner loop for the right side. Forgetting that index 0 can be the answer.



<Quiz id="q2" />

## The smallest safe starting value {#lc1413}

Practise it on LeetCode: 1413. Minimum Value to Get Positive Step by Step Sum.

You are given an array of integers, positive and negative. You choose a starting value `v`, a whole number that is at least 1. You then walk from left to right, adding each element to a running total that begins at `v`. The running total must be at least 1 after every addition. Find the smallest `v` that keeps you safe.

Our example is the array 3, -6, 2, -4, 1. Starting at `v = 1` the totals are 4, -2, 0, -4, -3, which fails at the second element. Starting at 6 the totals are 9, 3, 5, 1, 2, and none is below 1. Starting at 5 they are 8, 2, 4, 0, 1, and the 0 breaks the rule, so the answer is 6. For the array 2, 1, 3 the total never goes down, so the answer is 1.

### Brute force {#lc1413-brute}

Try `v = 1, 2, 3, ...` and for each value walk the whole array, stopping at the first total below 1. The first `v` that survives is the answer. Each try costs up to $n$ steps. The answer can be as large as 1 plus the total of all the drops, so with values down to -100 it can reach about $100n$. That makes the cost about $100n^2$ steps, which grows quickly. The walk re-reads the array each time although a larger `v` changes nothing about the shape of the totals.

<details><summary>Brute force program</summary>

```c title="min_start_brute.c"
#include <stdio.h>

/* 1 if the start value v keeps the running total >= 1 all the way. */
static int works(const int a[], int n, long v)
{
    long run = v;
    int i;
    for (i = 0; i < n; i++) {
        run += a[i];
        if (run < 1)
            return 0;
    }
    return 1;
}

/* Try v = 1, 2, 3, ... with a full pass each: n steps per try. */
int min_start_brute(const int a[], int n)
{
    long v = 1;
    while (!works(a, n, v))
        v++;
    return (int)v;
}

int main(void)
{
    int a[5] = {3, -6, 2, -4, 1};
    printf("start value %d\n", min_start_brute(a, 5));
    return 0;
}
```

```text output-of="min_start_brute.c"
start value 6
```

</details>

### The key observation {#lc1413-idea}

The starting value shifts every running total by the same amount. With start `v` the total after `a[i]` is `v + P[i+1]`, where `P` is the prefix sum. So only the lowest prefix sum matters. Call it `low`. We need `v + low >= 1`, which means `v >= 1 - low`.

The value `v` must also be at least 1. Start `low` at 0, the empty prefix, and take the minimum of 0 and all prefix sums. Then `1 - low` is at least 1 automatically, and an array whose totals never dip gives exactly 1.

### The solution in C {#lc1413-code}

One pass with two variables does the job. `run` is the current prefix sum and `low` is the smallest value `run` has had so far, starting from 0. The return statement computes `1 - low`. Both variables are `long` so that long arrays of large values do not overflow.

```c title="min_start.c"
#include <stdio.h>

/* Smallest start value v >= 1 such that the running total
   v + a[0] + ... + a[i] stays >= 1 at every i. */
int min_start(const int a[], int n)
{
    /* low: the lowest running total */
    long run = 0, low = 0;
    int i;
    for (i = 0; i < n; i++) {
        run += a[i];
        if (run < low)
            low = run;
    }
    return (int)(1 - low);  /* >= 1 */
}

int main(void)
{
    int a[5] = {3, -6, 2, -4, 1};
    int b[3] = {2, 1, 3};
    printf("start value %d\n", min_start(a, 5));
    printf("start value %d\n", min_start(b, 3));
    return 0;
}
```

```text id="lc1413-out" output-of="min_start.c"
start value 6
start value 1
```

<SeeLink src="verify/see/min_start.c" output="lc1413-out" label="Step through this in See" />

### Trace on our example {#lc1413-trace}

The prefix sums are 3, -3, -1, -5, -4. At `i=0` the run is 3, which is above `low = 0`, so nothing changes. At `i=1` the run drops to -3, which is a new low. At `i=2` the run is -1, still above -3. At `i=3` the run reaches -5, a new low. At `i=4` the run is -4, above -5.

The answer is 1 - (-5) = 6. The check line shows the totals for `v = 6`, which are 9, 3, 5, 1, 2. Every total moved up by 6, and the lowest point lands exactly on 1.

<details><summary>Trace of the run</summary>

```text id="lc1413-trace" output-of="min_start_trace.c"
start run=0 low=0
i=0 a[i]=3 run=3 low=0
i=1 a[i]=-6 run=-3 low=-3 new low
i=2 a[i]=2 run=-1 low=-3
i=3 a[i]=-4 run=-5 low=-5 new low
i=4 a[i]=1 run=-4 low=-5
answer 1 - low = 1 - (-5) = 6
check with v=6: 9 3 5 1 2
```

</details>

### Cost and edge cases {#lc1413-cost}

The loop runs $n$ times with one addition and one comparison each, so the time is $\Theta(n)$ and the space is $\Theta(1)$. The brute force costs $\Theta(n \cdot \text{answer})$.

Edge cases. An empty array gives 1, since nothing can dip. The array 7, and any array of non-negative values, gives 1. A single 0 also gives 1, because the total must still reach 1 and the starting value 1 already does. The array -5 gives 6. The array -1, -1, -1 gives 1 - (-3) = 4. The array 5, -3, -2, 4 has a prefix sum that touches 0, and the answer is 1, because 1 + 0 = 1 is allowed. For the array -100, 100, -100 two equal dips give 101. With values in the millions the totals are large, which is why `run` is a `long`.

> [!NOTE] Interview corner
> **Say aloud.** "The starting value shifts every running total by the same amount, so only the lowest prefix sum matters. The answer is `1 - low`, where `low` is the minimum of 0 and the prefix sums. Starting `low` at 0 makes the answer at least 1. One pass, $O(n)$ time, $O(1)$ space."
>
> **Follow-ups.** If the total must stay at least `t` instead of 1, the answer is `t - low`. To report where the lowest total happens, remember `i` whenever `low` changes. The same idea decides the lowest balance of an account or the fuel needed on a trip.
>
> **Classic mistakes.** Starting `low` at the first prefix sum, which can give an answer below 1 for an array that never dips. Using a floor of 0 instead of 1. Trying values one by one. Keeping `run` in an `int` on large inputs.



<Quiz id="q3" />

## One running total, many answers {#running-total}

Three questions about an array were answered with the same running total. A range sum is one subtraction of two table entries. The balance point is a comparison between the left sum, kept as a running value, and the right sum, found from the total. The safe starting value comes from the lowest point of the running total. In every case a nested loop of about $n^2$ steps became a single pass of $n$ steps.

The next chapter in this series asks for the stretch with the largest sum, first on an ordinary array and then on a circular one. A good exercise before it is to compute the sum of every window of length `k` from the table `P`, and to print the index where the lowest running total occurs.

<Quiz id="q4" />
