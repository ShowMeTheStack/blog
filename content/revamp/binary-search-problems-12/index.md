---
title: "Binary Search, Round 2, 12: Median of Two Sorted Arrays by Partition"
slug: "binary-search-problems-12"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finding the median of two sorted arrays without merging them, by binary searching for the cut that splits all the values into a lower half and an upper half."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 189
teaches: [lc4-median-of-two-sorted-arrays]
mentions: [sorted-precondition]
prerequisites: [binary-search, binary-search-problems-11]
merged_from: []
---

Binary search keeps a range in which the answer can still lie and discards half of it in every round. The chapter on [binary search](/binary-search) built the loop from an [invariant](/binary-search#invariant), and the earlier chapters of this series searched for a position, for a value, and for the best answer to a yes or no question. The [previous chapter](/binary-search-problems-11) found a k-th smallest value by counting how many entries are at most a candidate.

This chapter searches for something different: a cut position. Two sorted arrays are given, and the task is to find where to cut each of them so that the cuts together split all the values into a lower half and an upper half. The test at a candidate cut has three outcomes (too many values from the first array, too few, or just right), just as the classic search has three outcomes (smaller, larger, found). The loop therefore has the closed-range shape of the [classic search](/binary-search#algorithm), with `lo <= hi` and a return in the middle of the loop. The chapter has one problem, the median of two sorted arrays, and it needs $O(\log \min(m, n))$ time where merging the arrays costs $O(m + n)$.

## One cut through two sorted arrays: the median {#lc4}

Practise it on LeetCode: 4. Median of Two Sorted Arrays.

Two arrays `a` and `b` hold $m$ and $n$ numbers, each in increasing order, with $m + n \ge 1$. Consider all $m + n$ numbers together. The median is the middle value when $m + n$ is odd, and the average of the two middle values when $m + n$ is even. The task is to return the median without building the merged array, in time $O(\log \min(m, n))$.

Our example is `a` = 1, 5, 8, 12 and `b` = 2, 3, 10, 14, 16, so $m = 4$, $n = 5$ and there are 9 values. In sorted order they are 1, 2, 3, 5, 8, 10, 12, 14, 16, and the 5th of the 9 is 8, so the median is 8.0. A second example drops the 16 from `b`, which leaves 8 values: 1, 2, 3, 5, 8, 10, 12, 14. The two middle values are 5 and 8, and the median is 6.5.

### Brute force {#lc4-brute}

The direct method merges the two arrays into one sorted array with two indices, as in the [merge step of merge sort](/merge-sort#merge), and then reads the middle. For an odd total the answer is the entry at index $\lfloor (m+n)/2 \rfloor$, which is index 4 in our first example. For an even total it is the average of the entries at indices $(m+n)/2 - 1$ and $(m+n)/2$, which are indices 3 and 4 in the second example. The merge makes one pass over all $m + n$ values, so it takes $O(m + n)$ time and $O(m + n)$ memory. For two arrays of a million values each, that is about 2,000,000 steps for a question whose answer sits in the middle. Counting the steps of the merge without storing the array saves the memory but still needs $O(m + n)$ time.

<details><summary>Brute force program</summary>

```c title="median_two_brute.c"
#include <stdio.h>

#define MAXM 200

/* merge into one sorted array, O(m + n), and read the middle */
double median_two_brute(const int a[], int m,
        const int b[], int n)
{
    int all[MAXM], i = 0, j = 0, t = 0;
    int total = m + n;
    while (i < m && j < n)
        all[t++] = a[i] <= b[j] ? a[i++] : b[j++];
    while (i < m)
        all[t++] = a[i++];
    while (j < n)
        all[t++] = b[j++];
    if (total % 2 == 1)
        return all[total / 2];
    return (all[total / 2 - 1]
            + (double)all[total / 2]) / 2;
}

int main(void)
{
    int a[4] = {1, 5, 8, 12};
    int b[5] = {2, 3, 10, 14, 16};
    printf("median of 9 values: %.1f\n", median_two_brute(a, 4, b, 5));
    printf("median of 8 values: %.1f\n", median_two_brute(a, 4, b, 4));
    return 0;
}
```

```text output-of="median_two_brute.c"
median of 9 values: 8.0
median of 8 values: 6.5
```

</details>

### The key observation {#lc4-idea}

Think of the median as a cut. The 9 values of the first example have a lower half of 5 values and an upper part of 4. Some of the lower half comes from `a`, say the first $i$ values `a[0..i-1]`, and the rest, $j = 5 - i$ values `b[0..j-1]`, comes from `b`. For the even example the lower half has 4 values, and in general the lower half has $\text{half} = \lfloor (m+n+1)/2 \rfloor$ values. Once $i$ is chosen, $j = \text{half} - i$ follows, so the cut is described by one number.

Inside each array nothing needs checking, because the arrays are sorted: `a[i-1] <= a[i]` and `b[j-1] <= b[j]` always hold. The cut is correct exactly when the same also holds across the arrays: `a[i-1] <= b[j]` and `b[j-1] <= a[i]`. Then every value of the lower half is at most every value of the upper part. Name the four border values `aL = a[i-1]`, `aR = a[i]`, `bL = b[j-1]` and `bR = b[j]`.

If the cut is wrong, one of the two cross comparisons fails, and it says which way to move.

- If `aL > bR`, the value `aL` is larger than `bR` and at least as large as the values of `a` before it, so at least `half` values come before it in sorted order. It cannot be in the lower half, which means the cut in `a` must be at $i - 1$ or earlier, and the search sets `hi = i - 1`.
- If `bL > aR`, the same argument applied to `b` shows that too few values were taken from `a`, so the search sets `lo = i + 1`.

As $i$ grows, `aL` grows and `bR` shrinks (because $j$ shrinks), so the test `aL > bR` is false up to some $i$ and true from then on. The test is monotone in $i$, and binary search on $i$ applies.

When the cut is correct, the median follows from the four borders. The biggest value of the lower half is $L = \max(\text{aL}, \text{bL})$ and the smallest value of the upper part is $R = \min(\text{aR}, \text{bR})$. For an odd total the lower half has one more value than the upper part because of the $+1$ in `half`, so the median is $L$. For an even total the median is $(L + R)/2$.

Two details make the borders safe. When a side is empty (`i = 0`, `i = m`, `j = 0` or `j = n`) the border does not exist, so the code uses `INT_MIN` for a missing left border and `INT_MAX` for a missing right border, and the comparisons still work. And the search runs over the shorter array. With $m \le n$, every $i$ from 0 to $m$ gives $j = \text{half} - i$ between 0 and $n$, so no index leaves its array. If the longer array were searched, $j$ could become negative or pass the end.

<Quiz id="q1" />

<Quiz id="q2" />

### The solution in C {#lc4-code}

The function first swaps the arrays when `a` is longer, so that `a` is the shorter one, and computes `half`. The loop searches `i` in the range `lo..hi` = 0 to $m$, which has $m + 1$ candidates because all of `a`, or none of it, may belong to the lower half. The first block sets this up.

```c id="lc4-core"
double median_two(const int a[], int m,
        const int b[], int n)
{
    int lo, hi, i, j, half, aL, aR, bL, bR, L, R;
    if (m > n) /* search the shorter array */
        return median_two(b, n, a, m);
    half = (m + n + 1) / 2; /* left part size */
    lo = 0;
    hi = m;
```

The second block is the loop. Each round forms `i` from the range, derives `j`, reads the four borders with the sentinels, and then either narrows the range or returns the median.

```c id="lc4-core-2"
    while (lo <= hi) {
        i = lo + (hi - lo) / 2; /* from a */
        j = half - i; /* from b */
        aL = i == 0 ? INT_MIN : a[i - 1];
        aR = i == m ? INT_MAX : a[i];
        bL = j == 0 ? INT_MIN : b[j - 1];
        bR = j == n ? INT_MAX : b[j];
        if (aL > bR)
            hi = i - 1; /* too much of a */
        else if (bL > aR)
            lo = i + 1; /* too little of a */
        else {
            L = aL > bL ? aL : bL; /* max left */
            R = aR < bR ? aR : bR; /* min right */
            if ((m + n) % 2 == 1)
                return L;
            return (L + (double)R) / 2;
        }
    }
    return 0; /* not reached for sorted input */
}
```

Two lines carry the idea. The test `aL > bR` means the lower half holds too much of `a`, so `hi = i - 1`. The test `bL > aR` means it holds too little, so `lo = i + 1`. When neither fires, both cross comparisons hold, and the lines with `L` and `R` turn the borders into the median. The final `return 0` is only there to satisfy the compiler, because sorted input with $m + n \ge 1$ always finds a cut.

<details><summary>Full program</summary>

```c title="median_two.c"
#include <stdio.h>
#include <limits.h>

/* a[0..m-1] and b[0..n-1] are sorted, m + n >= 1: the median of all
   m + n values. Cut a after i values and b after j values so that
   the left parts hold half of everything; the cut is right when
   nothing on the left is bigger than anything on the right. Binary
   search for i in the shorter array; j follows from i. */
double median_two(const int a[], int m,
        const int b[], int n)
{
    int lo, hi, i, j, half, aL, aR, bL, bR, L, R;
    if (m > n) /* search the shorter array */
        return median_two(b, n, a, m);
    half = (m + n + 1) / 2; /* left part size */
    lo = 0;
    hi = m;
    while (lo <= hi) {
        i = lo + (hi - lo) / 2; /* from a */
        j = half - i; /* from b */
        aL = i == 0 ? INT_MIN : a[i - 1];
        aR = i == m ? INT_MAX : a[i];
        bL = j == 0 ? INT_MIN : b[j - 1];
        bR = j == n ? INT_MAX : b[j];
        if (aL > bR)
            hi = i - 1; /* too much of a */
        else if (bL > aR)
            lo = i + 1; /* too little of a */
        else {
            L = aL > bL ? aL : bL; /* max left */
            R = aR < bR ? aR : bR; /* min right */
            if ((m + n) % 2 == 1)
                return L;
            return (L + (double)R) / 2;
        }
    }
    return 0; /* not reached for sorted input */
}

int main(void)
{
    int a[4] = {1, 5, 8, 12};
    int b[5] = {2, 3, 10, 14, 16};
    printf("median of 9 values: %.1f\n", median_two(a, 4, b, 5));
    printf("median of 8 values: %.1f\n", median_two(a, 4, b, 4));
    return 0;
}
```

</details>

```text id="lc4-out" output-of="median_two.c"
median of 9 values: 8.0
median of 8 values: 6.5
```

<SeeLink src="verify/see/median_two.c" output="lc4-out" label="Step through this in See" />

### Trace on our example {#lc4-trace}

The trace prints one line per round. For the first example, $m = 4$, $n = 5$, so `half` is 5 and the search starts with `lo = 0` and `hi = 4`.

In round 1, `i = 2` and `j = 3`. The lower half would be 1, 5 from `a` and 2, 3, 10 from `b`. The borders are `aL = 5`, `aR = 8`, `bL = 10` and `bR = 14`. The check `aL > bR` is false (5 is not larger than 14), but `bL > aR` is true (10 is larger than 8). The 10 from `b` would sit in the lower half while the 8 from `a` stays in the upper part, which is wrong. Too few values were taken from `a`, so `lo = 3`.

In round 2, `lo = 3`, `hi = 4`, `i = 3` and `j = 2`. The lower half is 1, 5, 8 from `a` and 2, 3 from `b`. The borders are `aL = 8`, `aR = 12`, `bL = 3` and `bR = 10`. Now 8 is not larger than 10 and 3 is not larger than 12, so the cut is right. Then $L = \max(8, 3) = 8$ and $R = \min(12, 10) = 10$. The total is odd, so the median is $L = 8$, which matches the merged order.

For the second example, $m = n = 4$ and `half` is 4. Round 1 has `i = 2` and `j = 2`, with `aL = 5`, `aR = 8`, `bL = 3` and `bR = 10`. Both cross comparisons pass, so the cut is right at once: $L = 5$ and $R = 8$. The total is even, so the median is $(5 + 8)/2 = 6.5$.

<details><summary>Trace of the run</summary>

```text id="lc4-trace" output-of="median_two_trace.c"
start: m=4 n=5 half=5 lo=0 hi=4
round 1: lo=0 hi=4 i=2 j=3 aL=5 aR=8 bL=10 bR=14 -> bL > aR, lo = 3
round 2: lo=3 hi=4 i=3 j=2 aL=8 aR=12 bL=3 bR=10 -> cut is right: L=8 R=10
odd total 9: median = L = 8
median of 9 values: 8.0
start: m=4 n=4 half=4 lo=0 hi=4
round 1: lo=0 hi=4 i=2 j=2 aL=5 aR=8 bL=3 bR=10 -> cut is right: L=5 R=8
even total 8: median = (L + R) / 2 = 6.5
median of 8 values: 6.5
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

### Cost and edge cases {#lc4-cost}

The search range for $i$ has $m + 1$ candidates, where $m$ is the length of the shorter array. Each round either returns or removes `mid` together with a half of the candidates, so the number of rounds is at most $\lfloor \log_2 (m + 1) \rfloor + 1$. In the first example $m + 1 = 5$, and the search finished in 2 rounds, while the bound is 3. Each round reads four array entries and makes two comparisons, which is $O(1)$ work. The time is therefore $O(\log \min(m, n))$. For two arrays of a million values the bound is 20 rounds, against about 2,000,000 steps for the merge. The function uses a handful of variables, so the space is $O(1)$ apart from the single swapped call.

Edge cases follow from the sentinels and the swap.

- One array empty: with `a` = 7 and `b` empty, the swap makes the empty array the searched one, so $m = 0$ and the loop tries only `i = 0`. Both `aL` and `aR` are sentinels, and the borders come from the other array alone. For `a` empty and `b` = 1, 5, 8, 12 the answer is 6.5.
- One element in each array: `a` = 7 and `b` = 9 give $L = 7$, $R = 9$ and the median 8.0.
- All of `a` before all of `b`, for example 1, 2, 3 and 4, 5, 6: the search ends with `i = 3` and `j = 0`, so `aR` and `bL` are sentinels, and the median is $(3 + 4)/2 = 3.5$.
- Equal values: for 3, 3, 3 and 3, 3 every comparison is a tie, the strict tests do not fire, and the answer is 3.0.
- Negative values need nothing special, since only comparisons are used. For `a` = $-5$, $-2$, 0 and `b` = $-9$, 4 the median is $-2$.
- Overflow: the sum of the two middle values can pass the largest `int`. With the values 2147483647 and 2147483647 the median is 2147483647, and the code computes the average as `(L + (double)R) / 2`, so the addition happens in `double`. The array values `INT_MIN` and `INT_MAX` also equal the sentinels, and the strict comparisons keep the search correct.

> [!NOTE] Interview corner
> **What to say aloud.** "I binary search on how many values of the shorter array fall in the lower half. The lower half has $(m + n + 1)/2$ values, so $j$ follows from $i$. The cut is valid when `a[i-1] <= b[j]` and `b[j-1] <= a[i]`. If `a[i-1] > b[j]` I took too many from `a` and move `hi` down; if `b[j-1] > a[i]` I took too few and move `lo` up. Empty sides use `INT_MIN` and `INT_MAX`. For an odd total the median is the largest value on the left; for an even total it is the average of the largest on the left and the smallest on the right. The time is $O(\log \min(m, n))$ and the space is $O(1)$."
>
> **Usual follow-ups.** The k-th smallest of two sorted arrays, which uses the same search with `half` replaced by $k$. Why the shorter array is searched (the index $j$ would leave its array otherwise, and there are fewer rounds). The median of three or more sorted arrays, which can binary search on the value with a counting test, as in the [previous chapter](/binary-search-problems-11). How to avoid sentinels, by writing separate branches for the four empty-side cases. Why the loop always returns: the cut at the true median passes the test, so the range never becomes empty on sorted input.
>
> **Classic mistakes.** Using `half = (m + n) / 2`, which gives the wrong answer for every odd total. Searching the longer array, which reads outside `b`. Comparing `aL` with `aR`, which is always true and tests nothing. Computing `(L + R) / 2` in `int`, which loses the .5 and can overflow. Returning the average when the total is odd. Using `while (lo < hi)`, which can leave the loop without finding the cut. Calling the function with $m + n = 0$, where no median exists.

<Quiz id="q5" />

## One cut that finds any rank {#rank}

The search above is a search over a cut: how many values of the shorter array go to the lower side, with the other array filling the rest. The median is the special case where the lower side holds half of the values. If the lower side holds $k$ values instead, the same four borders and the same two comparisons find the k-th smallest of the two arrays together, and the answer is $L$.

As an exercise, change `half` to $k$ in the function, taking care that $i$ may not exceed $k$ and $j$ may not exceed $n$, and run it on our first example with $k = 4$. The merged order 1, 2, 3, 5, 8, 10, 12, 14, 16 says the answer is 5.

<Quiz id="q6" />
