---
title: "Monotonic Stack, Round 2, 4: Sum of Subarray Minimums and Sum of Subarray Ranges"
slug: "monotonic-stack-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems that add up a quantity over every subarray: the sum of all subarray minimums and the sum of all subarray ranges. A monotonic stack tells each element how many subarrays it decides, so the sum runs over elements in linear time."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 234
teaches: [lc907-sum-of-subarray-minimums, lc2104-sum-of-subarray-ranges]
mentions: [sliding-window-min-max-sum]
prerequisites: [dsa-queues, monotonic-stack-and-queue, monotonic-stack-problems-3]
merged_from: []
---

A [monotonic stack](/monotonic-stack-and-queue#invariant) keeps indices whose values stay in sorted order. A new value pops every index it beats and is then pushed. Each index is pushed once and popped at most once, so a whole scan takes linear time, as the [amortized argument](/monotonic-stack-and-queue#amortized) shows. The earlier problem chapters used the stack to find, for each element, the nearest smaller or larger value on one side. Here the stack runs in both directions, and the two distances are multiplied to count subarrays.

## How to recognise this pattern {#recognise}

Four signals point to a monotonic stack that counts.

1. The question needs, for every element, the nearest smaller or larger value to the left or to the right, or the distance to it. This is the one question a monotonic stack answers. The earlier chapters asked it on one side, and here it is asked on both.
2. The answer is a sum or a count over all subarrays of their minimum, maximum or range. Flip the sum: instead of visiting each subarray, visit each element and ask how many subarrays it decides. The answer is the sum over elements of the value times that count, and the two boundaries from the stack give the count, as the [table of questions and pop rules](/monotonic-stack-and-queue#recognise) in the theory chapter lists.
3. The direct method visits every subarray, which takes time proportional to $n^2$. When $n$ is in the tens of thousands, or when the answer is asked modulo a prime, that method is too slow or the sum too large.
4. Equal values are allowed. Each subarray must be credited to exactly one copy of its minimum, so the comparison is strict on one side and not strict on the other. The theory chapter explains this in [ties and strictness](/monotonic-stack-and-queue#ties).

Three look-alikes need other tools. The maximum of every window of a fixed size is a job for a monotonic deque. The $k$-th smallest value calls for a heap. The sum of all subarray sums needs no stack, since element $i$ lies in $(i + 1)(n - i)$ subarrays and that count is known without looking at any value.

This chapter has two problems. The first adds up the minimum of every subarray. The second adds up the range of every subarray and reuses the first solution on a negated copy of the array.

## Adding up subarray minimums {#lc907}

Practise it on LeetCode: 907. Sum of Subarray Minimums.

We are given an array `a` of $n$ positive whole numbers. Every contiguous subarray has a smallest value, and we must add up the smallest values of all $n(n+1)/2$ subarrays. The sum can be huge, so it is reported modulo 1,000,000,007, a prime that appears in many problems and is called `M` in the code.

Take `a` = 4 2 5 2 3, which has $n$ = 5 and 15 subarrays. Written by length, the minimums are:

| Length | Minimums | Sum |
|:--|:--|:--|
| 1 | 4, 2, 5, 2, 3 | 16 |
| 2 | 2, 2, 2, 2 | 8 |
| 3 | 2, 2, 2 | 6 |
| 4 | 2, 2 | 4 |
| 5 | 2 | 2 |

The total is 16 + 8 + 6 + 4 + 2 = 36. Twelve of the fifteen subarrays have the minimum 2, and the array holds two copies of the value 2, at positions 1 and 3 when counting from 0. Which copy gets the credit for a subarray that contains both will turn out to matter.

Pause here and ask a different question. Instead of asking for the minimum of each of the 15 subarrays, ask once per element: in how many subarrays is this element the minimum? For the 5 at position 2, how far can a subarray reach to the left and to the right before a smaller value enters it?

### Brute force {#lc907-brute}

The direct method fixes a start `i` and moves the end `j` to the right, keeping the smallest value seen since `i`. Each step adds that running minimum to the total, taking the remainder modulo `M` so the total stays small. Every one of the $n(n+1)/2$ subarrays is visited once, and each visit costs one comparison and one addition. Recomputing the minimum from scratch for each subarray would multiply the cost by another factor of $n$, and the running minimum avoids that.

For $n$ = 30,000 the loop makes about 450 million additions, which is slow, and the interviewer can always ask for a larger $n$. The program in the box prints 36 for our example, the same as the fast solution below.

<details><summary>Brute force program</summary>

```c title="sum_min_brute.c"
#include <stdio.h>

#define M 1000000007

/* Brute force: every start i, then every end j, keeping the smallest
   value seen since i. n * (n + 1) / 2 subarrays, each added modulo M. */
int sum_min_brute(const int a[], int n)
{
    int i, j, small, total = 0;
    for (i = 0; i < n; i++) {
        small = a[i];
        for (j = i; j < n; j++) {
            if (a[j] < small)
                small = a[j];
            total = (total + small) % M;
        }
    }
    return total;
}

int main(void)
{
    int a[] = {4, 2, 5, 2, 3};
    printf("sum of minimums = %d\n", sum_min_brute(a, 5));
    return 0;
}
```

```text output-of="sum_min_brute.c"
sum of minimums = 36
```

</details>

### The key observation {#lc907-idea}

Flip the sum. Instead of adding over subarrays, add over elements: the element `a[i]` contributes its value once for every subarray in which it is the minimum. Let `left[i]` be the number of positions where such a subarray may start and `right[i]` the number of positions where it may end. Any start can be paired with any end, so there are `left[i] * right[i]` such subarrays, and the answer is the sum of `a[i] * left[i] * right[i]` over all $i$.

A subarray around position $i$ stays valid as long as no smaller value enters it. For the 5 at position 2, the value 2 at position 1 is smaller, so the start cannot move left, and the value 2 at position 3 is smaller, so the end cannot move right. The 5 is the minimum of one subarray, [5], and contributes 5. For the second 2, at position 3, nothing before it is smaller, so the start can be any of the positions 0 to 3, which is 4 choices. The end can be position 3 or 4, which is 2 choices. That gives 8 subarrays and a contribution of 16.

Equal values need a rule. The subarray [2 5 2] has two minimums, and both 2s would claim it. Give every subarray to the rightmost copy of its minimum. The start of a subarray may move back past an equal value and must stop at a strictly smaller one. The end must stop before the next value that is smaller or equal. Then the left 2 cannot reach the right 2, because the right 2 stops it, and the right 2 can reach the left 2. Position 1 gets 2 starts (positions 0 and 1) and 2 ends (positions 1 and 2), which is 4 subarrays and a contribution of 8. Together with the 8 subarrays of position 3 this gives the twelve subarrays whose minimum is 2, each counted once.

The stack finds both boundaries. Scan from the left and keep indices whose values increase from bottom to top. Before pushing $i$, pop every index whose value is greater than or equal to `a[i]`. Those indices can never be the previous strictly smaller value of $i$ or of anything after it, since $i$ is later and no larger. The index left on top, if any, is the previous strictly smaller value. The scan from the right is the mirror image with one change: pop while the top value is strictly greater than `a[i]`, so an equal value stays and becomes the boundary.

<Quiz id="q1" />

### The solution in C {#lc907-code}

The function has three passes. The first pass fills `left`, where `left[i]` is the distance from `i` back to the previous strictly smaller value, and the distance to the imaginary position -1 when there is none. The stack `st` holds indices, and `top` is the number of indices on it.

```c id="lc907-core"
/* a holds n positive whole numbers (n at most MAXN). Returns the sum
   of the smallest value of every subarray, modulo M.
   left[i] = how many places the start can take so that a[i] is the
   rightmost minimum: back to the previous STRICTLY smaller value.
   right[i] = places for the end: up to the next smaller OR EQUAL. */
int sum_min(const int a[], int n)
{
    int left[MAXN], right[MAXN], st[MAXN];
    int top = 0, i, total = 0;
    for (i = 0; i < n; i++) {
        while (top > 0 && a[st[top - 1]] >= a[i])
            top--;
        left[i] = i - (top > 0 ? st[top - 1] : -1);
        st[top++] = i;
    }
```

The second pass runs from the right and fills `right`. The comparison changes from `>=` to `>`, and `right[i]` is the distance from `i` to the next smaller-or-equal value, or to position `n` when there is none. The stack is emptied first by setting `top` to 0, because the indices left over from the first pass would give wrong answers.

```c id="lc907-core-2"
    top = 0;
    for (i = n - 1; i >= 0; i--) {
        while (top > 0 && a[st[top - 1]] > a[i])
            top--;
        right[i] = (top > 0 ? st[top - 1] : n) - i;
        st[top++] = i;
    }
    for (i = 0; i < n; i++) {
        int both = left[i] * right[i];
        total = addmod(total, mulmod(a[i], both));
    }
    return total;
}
```

The third pass adds `a[i] * left[i] * right[i]` for every element. The product `left[i] * right[i]` is at most about $n^2$ and fits in an int, but multiplying it by `a[i]` can reach about 27 trillion when values and length are as large as 30,000, which no int holds. The full program therefore uses `mulmod` and `addmod`, which multiply and add modulo `M` while every intermediate value stays below $2M$, as in [products without a wider type](/math-and-number-theory#mulmod-doubling). The box below holds the complete program, and its output on our example follows the box.

<details><summary>Full program</summary>

```c title="sum_min.c"
#include <stdio.h>

#define MAXN 1000
#define M 1000000007

/* a + b modulo M, a and b already below M (from the number theory
   episode: 2 * M still fits in an int) */
static int addmod(int a, int b)
{
    int s = a + b;
    return s >= M ? s - M : s;
}

/* a * b modulo M with no value above 2 * M: double a, halve b */
static int mulmod(int a, int b)
{
    int r = 0;
    while (b > 0) {
        if (b % 2 == 1)
            r = addmod(r, a);
        a = addmod(a, a);
        b = b / 2;
    }
    return r;
}

/* a holds n positive whole numbers (n at most MAXN). Returns the sum
   of the smallest value of every subarray, modulo M.
   left[i] = how many places the start can take so that a[i] is the
   rightmost minimum: back to the previous STRICTLY smaller value.
   right[i] = places for the end: up to the next smaller OR EQUAL. */
int sum_min(const int a[], int n)
{
    int left[MAXN], right[MAXN], st[MAXN];
    int top = 0, i, total = 0;
    for (i = 0; i < n; i++) {
        while (top > 0 && a[st[top - 1]] >= a[i])
            top--;
        left[i] = i - (top > 0 ? st[top - 1] : -1);
        st[top++] = i;
    }
    top = 0;
    for (i = n - 1; i >= 0; i--) {
        while (top > 0 && a[st[top - 1]] > a[i])
            top--;
        right[i] = (top > 0 ? st[top - 1] : n) - i;
        st[top++] = i;
    }
    for (i = 0; i < n; i++) {
        int both = left[i] * right[i];
        total = addmod(total, mulmod(a[i], both));
    }
    return total;
}

int main(void)
{
    int a[] = {4, 2, 5, 2, 3};
    printf("sum of minimums = %d\n", sum_min(a, 5));
    return 0;
}
```

</details>

```text id="lc907-out" output-of="sum_min.c"
sum of minimums = 36
```

<SeeLink src="verify/see/sum_min.c" output="lc907-out" label="Step through this in See" />

### Trace on our example {#lc907-trace}

The trace in the box prints both stack passes and the contributions for `a` = 4 2 5 2 3. It shows the stack as a list of indices, bottom first.

In the first pass, index 0 (value 4) finds an empty stack, so `left[0]` is 1. Index 1 (value 2) pops index 0 because 4 is at least 2, finds the stack empty, and gets `left[1]` = 2. Index 2 (value 5) pops nothing, since the top value 2 is smaller. The previous smaller value is at position 1, so `left[2]` = 1. Index 3 (value 2) pops index 2 and then index 1, because the value 2 on top is equal to the new 2. The stack is empty, so `left[3]` is 4. This pop of an equal value is the strict side of the tie rule: the first 2 does not stop the second 2. Index 4 (value 3) keeps index 3 on the stack and gets `left[4]` = 1. The array `left` is 1, 2, 1, 4, 1.

In the second pass the stack is built from the right. Index 4 gets `right[4]` = 1 because nothing lies to its right. Index 3 pops index 4 because 3 is greater than 2, and `right[3]` is 2. Index 2 finds the top value 2 smaller than 5, so the next smaller-or-equal value is at position 3 and `right[2]` = 1. Index 1 pops index 2, and then the top is index 3 with the value 2. The test is 2 greater than 2, which is false, so index 3 stays and `right[1]` = 3 - 1 = 2. This is the non-strict side: the second 2 stops the first one. Index 0 stops at index 1, so `right[0]` = 1. The array `right` is 1, 2, 1, 2, 1.

The third pass multiplies. The contributions are 4, 8, 5, 16 and 3, and their running total ends at 36, which equals the sum by length in the table above.

<details><summary>Trace of the run</summary>

```text id="lc907-trace" output-of="sum_min_trace.c"
a = [4 2 5 2 3], n = 5, 15 subarrays
pass 1, left to right: pop while the top value >= a[i]
i=0 a[i]=4: no smaller before, left[0] = 0 - (-1) = 1, push 0 | stack [0]
i=1 a[i]=2: pop 0 (a=4 >= 2) no smaller before, left[1] = 1 - (-1) = 2, push 1 | stack [1]
i=2 a[i]=5: previous smaller at 1, left[2] = 2 - 1 = 1, push 2 | stack [1 2]
i=3 a[i]=2: pop 2 (a=5 >= 2) pop 1 (a=2 >= 2) no smaller before, left[3] = 3 - (-1) = 4, push 3 | stack [3]
i=4 a[i]=3: previous smaller at 3, left[4] = 4 - 3 = 1, push 4 | stack [3 4]
pass 2, right to left: pop while the top value > a[i]
i=4 a[i]=3: none after, right[4] = 5 - 4 = 1, push 4 | stack [4]
i=3 a[i]=2: pop 4 (a=3 > 2) none after, right[3] = 5 - 3 = 2, push 3 | stack [3]
i=2 a[i]=5: next smaller or equal at 3, right[2] = 3 - 2 = 1, push 2 | stack [3 2]
i=1 a[i]=2: pop 2 (a=5 > 2) next smaller or equal at 3, right[1] = 3 - 1 = 2, push 1 | stack [3 1]
i=0 a[i]=4: next smaller or equal at 1, right[0] = 1 - 0 = 1, push 0 | stack [3 1 0]
pass 3, contributions a[i] * left[i] * right[i]
i=0: 4 * 1 * 1 = 4, total 4
i=1: 2 * 2 * 2 = 8, total 12
i=2: 5 * 1 * 1 = 5, total 17
i=3: 2 * 4 * 2 = 16, total 33
i=4: 3 * 1 * 1 = 3, total 36
sum of minimums = 36
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc907-cost}

In each stack pass an index is pushed once and popped at most once, so a pass makes at most $2n$ stack moves. The third pass makes $n$ calls of `mulmod`. In `mulmod` the second argument is halved each round and starts below $2^{30}$, so a call takes at most 30 rounds, which is a constant. The total is $O(n)$ time, against $n(n+1)/2$ steps for the direct method. The arrays `left`, `right` and `st` hold $n$ integers each, so the space is $O(n)$.

The edge cases and their answers, all of which the brute force confirms:

- An empty array gives 0, since no loop runs.
- A single element gives its own value. For 7 the answer is 7.
- All values equal, such as 1 1 1, give 6. The left counts are 1, 2, 3 and the right counts are 1, 1, 1, so each subarray is counted once.
- A decreasing array 5 4 3 2 1 and an increasing array 1 2 3 4 5 both give 35. In the increasing one every start-end pair has its minimum at the start, so the sum is 1 times 5, plus 2 times 4, plus 3 times 3, plus 4 times 2, plus 5 times 1.
- With 1000 copies of 30,000, the true sum is 15,015,000,000, and the answer modulo 1,000,000,007 is 14,999,895. The modulus is needed only for large inputs, and the brute force reduces modulo `M` at every addition too.

> [!NOTE] Interview corner
> **Say aloud.** The direct method takes a running minimum from every start, which is quadratic. Flip the sum: each element contributes its value times the number of subarrays it is the minimum of. That number is `left * right`, where `left` reaches back to the previous strictly smaller value and `right` reaches forward to the next smaller-or-equal value. Two monotonic stack passes give these in linear time. Strict on one side and non-strict on the other credits every subarray to its rightmost minimum, so repeated values are counted once. On our example the answer is 36.
>
> **Usual follow-ups.**
> - What if the question asks for the sum of maximums? Flip both comparisons, or negate the array and reuse the function, as the next problem does.
> - Why must the tie rule be asymmetric? For 1 1 1, strict on both sides counts left 1, 2, 3 and right 3, 2, 1, which totals 10 and counts subarrays twice. Non-strict on both sides counts 1 for each element and gives 3, which misses subarrays. The mixed rule gives 6.
> - Can it be done in one pass? Yes. Add a contribution when an index is popped: the index that pops it is its right boundary and the new top is its left boundary, and a sentinel value at the end pops everything.
> - What if the values are large? The product `a[i] * left[i] * right[i]` needs a 64-bit type or a modular multiply, and the remainder must be taken as the sum grows.
> - What about the minimum of each window of a fixed size? That calls for a monotonic deque.
>
> **Classic mistakes.** Using the same comparison on both sides, which counts repeated values twice or misses them. Forgetting that an empty stack means the boundary -1 on the left and $n$ on the right. Multiplying three factors in an int. Copying the first pass for the second without flipping `>=` to `>`. Forgetting to reset `top` between the passes.

<Quiz id="q3" />

## Adding up subarray ranges {#lc2104}

Practise it on LeetCode: 2104. Sum of Subarray Ranges.

We are given an array `a` of $n$ whole numbers, and negative values are allowed. The range of a subarray is its largest value minus its smallest value. We must add up the ranges of all $n(n+1)/2$ subarrays. Here $n$ is at most 1000 and every value lies between -1000 and 1000, so every sum fits in an int and no modulus is needed.

Take `a` = 3 -1 4 2, with $n$ = 4 and 10 subarrays. The four single elements have range 0. The pairs [3 -1], [-1 4] and [4 2] have ranges 4, 5 and 2. The triples [3 -1 4] and [-1 4 2] have range 5 each, and the whole array has range 5. The total is 4 + 5 + 2 + 5 + 5 + 5 = 26.

Pause here. A range is a maximum minus a minimum, so the sum of ranges is the sum of the maximums minus the sum of the minimums. The first problem already gives the sum of minimums. How can the sum of maximums come from the same function?

### Brute force {#lc2104-brute}

The direct method is the first one with one more variable. For every start `i` it moves the end `j` to the right, keeps both a running smallest and a running largest value, and adds their difference at every step. It visits $n(n+1)/2$ subarrays. For $n$ = 1000 that is 500,500 steps, which is fine, and for $n$ = 100,000 it is about 5 billion, which is not.

<details><summary>Brute force program</summary>

```c title="sum_ranges_brute.c"
#include <stdio.h>

/* Brute force: every start i, every end j, keeping the smallest and
   the largest value seen since i; add large - small for each of the
   n * (n + 1) / 2 subarrays. */
int sum_ranges_brute(const int a[], int n)
{
    int i, j, small, large, total = 0;
    for (i = 0; i < n; i++) {
        small = large = a[i];
        for (j = i; j < n; j++) {
            if (a[j] < small)
                small = a[j];
            if (a[j] > large)
                large = a[j];
            total += large - small;
        }
    }
    return total;
}

int main(void)
{
    int a[] = {3, -1, 4, 2};
    printf("sum of ranges = %d\n", sum_ranges_brute(a, 4));
    return 0;
}
```

```text output-of="sum_ranges_brute.c"
sum of ranges = 26
```

</details>

### The key observation {#lc2104-idea}

The maximum of a subarray is minus the minimum of the same subarray with every sign changed. For the subarray [3 -1 4], the maximum is 4, and the negated subarray [-3 1 -4] has the minimum -4. So the sum of all maximums of `a` equals minus the sum of all minimums of the negated array.

This gives a solution with one function and two calls. Let `min_sum` compute the sum of subarray minimums as in the first problem, with exact integers and no modulus. Then the sum of ranges is `-min_sum(neg) - min_sum(a)`, where `neg` holds the negated values. That is 4 stack passes in total. Negative values need no special treatment, because a stack only compares values, and the tie rule travels with the function, so repeated values stay correct.

<Quiz id="q4" />

### The solution in C {#lc2104-code}

The function `sum_ranges` builds `neg`, an array holding the negated values, and combines two calls of `min_sum`. The helper `min_sum` is the three passes of the first problem with the line `total += a[i] * left[i] * right[i];` in place of the modular arithmetic. It sits in the Full program box, which also holds `main`.

```c id="lc2104-core"
/* range of a subarray = its largest value - its smallest value.
   Sum over every subarray = (sum of maximums) - (sum of minimums).
   The maximum of a subarray is minus the minimum of the negated
   subarray, so one function does both halves. */
int sum_ranges(const int a[], int n)
{
    int neg[MAXN], i;
    for (i = 0; i < n; i++)
        neg[i] = -a[i];
    return -min_sum(neg, n) - min_sum(a, n);
}
```

<details><summary>Full program</summary>

```c title="sum_ranges.c"
#include <stdio.h>

#define MAXN 1000

/* The sum of the smallest value of every subarray, exact: n at most
   MAXN and values between -1000 and 1000, so every sum fits an int.
   The same 2 stack passes as sum_min: left[i] counts back to the
   previous strictly smaller value, right[i] up to the next smaller
   or equal one, so every subarray is counted at its rightmost
   minimum exactly once. */
static int min_sum(const int a[], int n)
{
    int left[MAXN], right[MAXN], st[MAXN];
    int top = 0, i, total = 0;
    for (i = 0; i < n; i++) {
        while (top > 0 && a[st[top - 1]] >= a[i])
            top--;
        left[i] = i - (top > 0 ? st[top - 1] : -1);
        st[top++] = i;
    }
    top = 0;
    for (i = n - 1; i >= 0; i--) {
        while (top > 0 && a[st[top - 1]] > a[i])
            top--;
        right[i] = (top > 0 ? st[top - 1] : n) - i;
        st[top++] = i;
    }
    for (i = 0; i < n; i++)
        total += a[i] * left[i] * right[i];
    return total;
}

/* range of a subarray = its largest value - its smallest value.
   Sum over every subarray = (sum of maximums) - (sum of minimums).
   The maximum of a subarray is minus the minimum of the negated
   subarray, so one function does both halves. */
int sum_ranges(const int a[], int n)
{
    int neg[MAXN], i;
    for (i = 0; i < n; i++)
        neg[i] = -a[i];
    return -min_sum(neg, n) - min_sum(a, n);
}

int main(void)
{
    int a[] = {3, -1, 4, 2};
    printf("sum of ranges = %d\n", sum_ranges(a, 4));
    return 0;
}
```

</details>

```text id="lc2104-out" output-of="sum_ranges.c"
sum of ranges = 26
```

<SeeLink src="verify/see/sum_ranges.c" output="lc2104-out" label="Step through this in See" />

### Trace on our example {#lc2104-trace}

The trace prints `neg` = -3 1 -4 -2 and then the results of both calls. The stack steps are the same as in the first problem, so only the arrays and the products matter here.

For `neg`, the arrays are `left` = 1, 1, 3, 1 and `right` = 2, 1, 2, 1. The contributions are -3 times 1 times 2, which is -6, then 1, then -4 times 3 times 2, which is -24, then -2. They add up to -31, so the sum of maximums is 31. A direct check agrees: the value 4 is the maximum of 6 subarrays and gives 24, the value 3 is the maximum of 2 subarrays and gives 6, the value 2 is the maximum of 1 subarray and gives 2, and the value -1 is the maximum of 1 subarray and gives -1. The total is 24 + 6 + 2 - 1 = 31.

For `a`, the arrays are `left` = 1, 2, 1, 2 and `right` = 1, 3, 1, 1. The contributions are 3, then -1 times 2 times 3, which is -6, then 4, then 4. They add up to 5, the sum of minimums. The answer is 31 - 5 = 26, the same as the direct count above.

<details><summary>Trace of the run</summary>

```text id="lc2104-trace" output-of="sum_ranges_trace.c"
a = [3 -1 4 2], n = 4, 10 subarrays
neg = [-3 1 -4 -2]
min_sum(neg):
 pass 1, left to right, pop while top value >= a[i]
  i=0 a[i]=-3: left[0]=1, push 0 | stack [0]
  i=1 a[i]=1: left[1]=1, push 1 | stack [0 1]
  i=2 a[i]=-4: pop 1 pop 0 left[2]=3, push 2 | stack [2]
  i=3 a[i]=-2: left[3]=1, push 3 | stack [2 3]
 pass 2, right to left, pop while top value > a[i]
  i=3 a[i]=-2: right[3]=1, push 3 | stack [3]
  i=2 a[i]=-4: pop 3 right[2]=2, push 2 | stack [2]
  i=1 a[i]=1: right[1]=1, push 1 | stack [2 1]
  i=0 a[i]=-3: pop 1 right[0]=2, push 0 | stack [2 0]
 pass 3, contributions: -3*1*2=-6 1*1*1=1 -4*3*2=-24 -2*1*1=-2 -> -31
min_sum(a):
 pass 1, left to right, pop while top value >= a[i]
  i=0 a[i]=3: left[0]=1, push 0 | stack [0]
  i=1 a[i]=-1: pop 0 left[1]=2, push 1 | stack [1]
  i=2 a[i]=4: left[2]=1, push 2 | stack [1 2]
  i=3 a[i]=2: pop 2 left[3]=2, push 3 | stack [1 3]
 pass 2, right to left, pop while top value > a[i]
  i=3 a[i]=2: right[3]=1, push 3 | stack [3]
  i=2 a[i]=4: right[2]=1, push 2 | stack [3 2]
  i=1 a[i]=-1: pop 2 pop 3 right[1]=3, push 1 | stack [1]
  i=0 a[i]=3: right[0]=1, push 0 | stack [1 0]
 pass 3, contributions: 3*1*1=3 -1*2*3=-6 4*1*1=4 2*2*1=4 -> 5
sum of maximums = -min_sum(neg) = 31
sum of minimums = min_sum(a) = 5
sum of ranges = 31 - 5 = 26
```

</details>

<Quiz id="q5" />

### Cost and edge cases {#lc2104-cost}

Negating the array takes $n$ steps. Each of the two calls of `min_sum` makes three passes of $O(n)$ work, so the whole function is $O(n)$ in time. The array `neg` and the three arrays inside `min_sum` each hold $n$ integers, so the space is $O(n)$. The direct method takes $n(n+1)/2$ steps.

The edge cases and their answers, each confirmed by the direct method:

- An empty array gives 0, and a single element gives 0, since its range is 0.
- All values equal, such as 2 2 2 or -5 -5 -5 -5, give 0, because every range is 0.
- An increasing array 1 2 3 4 gives 10.
- The two extremes -1000 and 1000 give 2000.
- Alternating extremes 1000, -1000, 1000, -1000 give 12000, because the 6 subarrays with at least two elements have range 2000 each.
- With 1000 alternating extremes the sum is 999,000,000, which still fits in an int. If the limits grow, the sum can pass what an int holds, and a 64-bit type is needed.

> [!NOTE] Interview corner
> **Say aloud.** A range is a maximum minus a minimum, so the sum of ranges is the sum of maximums minus the sum of minimums. Each of these is a contribution sum: every element times the number of subarrays it decides. The maximum of a subarray is minus the minimum of the negated subarray, so one function `min_sum`, called on `-a` and on `a`, gives both parts. That is four stack passes and $O(n)$ time. On our example it is 31 minus 5, which is 26.
>
> **Usual follow-ups.**
> - What if the values reach $10^9$ and $n$ reaches $10^5$? The sum can reach about $10^{19}$, which needs a 64-bit type or a modulus as in the first problem.
> - Can the maximum version be written directly? Yes, with the comparisons flipped, but the negation avoids a second copy of the code, and the tie rule is mirrored for free.
> - What about the sum of $|a_i - a_j|$ over all pairs? Sort, then use prefix sums. No stack is involved.
> - What about the range of each window of a fixed size? Two monotonic deques, one for the maximum and one for the minimum.
>
> **Classic mistakes.** A copied maximum function in which one comparison is not flipped. A missing minus in front of `min_sum(neg, n)`, or the subtraction in the wrong order. Reusing the modular version with negative values, since a remainder can then come out negative. Choosing `int` without saying the limits aloud.

## Counting subarrays from the elements {#closing}

Both problems turned a sum over subarrays into a sum over elements. For each element, one stack pass found how far a subarray can extend to the left and another how far to the right, and the product of the two distances counted the subarrays that element decides. The tie rule, strict on one side only, made every subarray count once.

The same idea gives the sum of maximums directly, and the negation trick shows that one function can serve both. A question that asks for a sum over all subarrays of a minimum, a maximum or a range is a candidate for this method.

<Quiz id="q6" />
