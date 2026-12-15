---
title: "Array Patterns: Two Pointers and Sliding Windows"
slug: "array-problem-patterns"
date: "2024-05-10T05:21:54.515Z"
updated: "2026-12-14"
description: "Many array problems ask about a pair of elements or a run of neighbours, and checking every candidate takes quadratic time. Two indices that only move forwards, or towards each other, do the same work in linear time; this chapter shows the two-pointer and sliding-window patterns, why they miss nothing, and how to tell which one a problem needs."
tags: [data-structures, algorithms, arrays, two-pointers, sliding-window, interview-problems, c]
series: "Data Structures and Algorithms"
series_order: 13
teaches: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted, remove-duplicates-sorted, three-sum, dutch-national-flag, sliding-window-fixed, sliding-window-variable, pattern-selection]
mentions: [loop-invariant, sorted-precondition, in-place-reverse, merge-sorted-arrays, three-way-partition-duplicates, stability, amortized-analysis, aggregate-method, frequency-counting, hash-set-hash-map-applications, prefix-sums, subarray-sum-equals-k-with-hashmap, sliding-window-maximum, monotonic-deque, kadane-maximum-subarray, big-theta, auxiliary-vs-total-space, strux-workbench]
prerequisites: [dsa-arrays, introduction-to-sorting, performance-of-algorithms]
merged_from: [problems-on-arrays]
---

Many array questions ask about a pair of elements or about a run of neighbouring elements: two values that add up to a target, the longest stretch of text without a repeated letter, the best total over k days in a row. An array of $n$ elements has $n(n-1)/2$ pairs and $n(n+1)/2$ runs, so checking each candidate takes $\Theta(n^2)$ time. This chapter shows two patterns that do the same work in $\Theta(n)$. With **two pointers**, two indices walk through the array, either towards each other or in the same direction. With a **sliding window**, two indices mark the ends of a run that moves to the right. In both, each step uses what is already known to rule out many candidates at once, and no index ever moves back.

**Prerequisites:** [Arrays](/dsa-arrays), where two indices already [reversed an array in place](/dsa-arrays#reverse) and [merged two sorted arrays](/dsa-arrays#merge); [sorting](/introduction-to-sorting); and the $\Theta$ notation of [measuring algorithms](/performance-of-algorithms).

## A pair with a given sum in a sorted array {#two-sum-sorted}

LeetCode 167 gives a sorted array and a target and asks for two elements at different positions whose sum is the target. Take the array 1 3 4 6 8 11 13 15 and the target 17. Trying every pair $i < j$ means checking up to $8 \cdot 7 / 2 = 28$ pairs.

Two pointers do much better. Put $i$ at the smallest value and $j$ at the largest, and look at the sum $a[i] + a[j]$:

- if the sum equals the target, the pair is found;
- if the sum is too small, move $i$ one step right;
- if the sum is too large, move $j$ one step left.

On the example:

1. $a[0] + a[7] = 1 + 15 = 16$, too small, so $i$ moves to 1.
2. $a[1] + a[7] = 3 + 15 = 18$, too large, so $j$ moves to 6.
3. $a[1] + a[6] = 3 + 13 = 16$, too small, so $i$ moves to 2.
4. $a[2] + a[6] = 4 + 13 = 17$, and the pair is found.

The pointers computed four sums where the brute force may need 28.

**Why no pair is missed.** Suppose $a[i] + a[j]$ is smaller than the target. Every partner of $a[i]$ that is still possible sits at some $k$ with $i < k \le j$, and because the array is sorted, $a[k] \le a[j]$. So $a[i] + a[k] \le a[i] + a[j]$, which is too small as well: no pair that uses $a[i]$ can work, and $i$ may move on. In the same way, when the sum is too large, every remaining partner of $a[j]$ is at least $a[i]$, so every pair with $a[j]$ is too large and $j$ may move. Each step therefore rules out a whole row or a whole column of the grid of pairs in Figure 1. This gives the loop invariant: if a pair with the target sum exists, one such pair lies inside $a[i..j]$.

![A triangle of cells, one for every pair i < j of the sorted array 1 3 4 6 8 11 13 15, with rows for a[i] and columns for a[j]; each cell holds the sum a[i] + a[j]. Sums grow to the right along a row and downwards along a column. Four cells are outlined, the sums the pointers compute: 16 at the top right rules out the whole row of 1, 18 rules out the whole column of 15, the next 16 rules out the row of 3, and 17 is the pair 4 + 13.](figures/pair-grid.svg)

*Figure 1. Each sum the pointers compute rules out a row (too small) or a column (too large) of the pair grid.*

Each step moves one pointer by one position, and the pointers start $n - 1$ positions apart, so the loop runs at most $n - 1$ times. The worst case is $\Theta(n)$ time with $\Theta(1)$ auxiliary space.

```c title="two_sum.c"
#include <stdbool.h>
#include <stdio.h>

// Finds i < j with a[i] + a[j] == target in the sorted array a.
bool two_sum(const int a[], int n, int target, int *pi, int *pj) {
    int i = 0, j = n - 1;
    while (i < j) {
        int s = a[i] + a[j];
        if (s == target) {
            *pi = i;  *pj = j;
            return true;
        }
        if (s < target)
            i++;    // a[i] is too small even with the largest partner left
        else
            j--;    // a[j] is too large even with the smallest partner left
    }
    return false;
}

int main(void) {
    int a[] = {1, 3, 4, 6, 8, 11, 13, 15};
    int i, j;
    if (two_sum(a, 8, 17, &i, &j))
        printf("a[%d] + a[%d] = %d\n", i, j, a[i] + a[j]);
    return 0;
}
```

```text output-of="two_sum.c"
a[2] + a[6] = 17
```

The function reports success through its return value and passes the two indices back through pointers, so no index has to double as a "not found" signal.

<StruxReplay input="verify/strux/two-sum-17.json" label="Watch the two pointers in Strux" />

**When the array is not sorted.** LeetCode 1, Two Sum, gives an unsorted array and asks for the original positions. Sorting first costs $\Theta(n \log n)$ and moves the elements, so the positions have to travel with the values. A hash map from each value seen so far to its position solves it in one pass in expected $\Theta(n)$ time, as [the hashing chapter](/hashing#two-sum) shows.

> [!DEEPER] Going deeper
> **Overflow.** In C, `a[i] + a[j]` overflows when both values are near `INT_MAX`, and signed overflow is undefined behaviour. Computing the sum as `long long` (cast one operand before adding) avoids it for any two 32-bit `int` values, the size of `int` on all common platforms.
>
> **Repeated values.** With 3 3 5 5 9 and target 10 the pointers stop at the two 5s, positions 2 and 3: equal values are fine because the positions differ. To count all pairs instead of finding one, a match where $a[i] \neq a[j]$ contributes (copies of $a[i]$) times (copies of $a[j]$) pairs, and a match with $a[i] = a[j]$ covering $m$ equal elements contributes $m(m-1)/2$.
>
> **Related questions.** "How many pairs have a sum below the target?" uses the same moves: when $a[i] + a[j]$ is below the target, all $j - i$ pairs $(i, i+1), \dots, (i, j)$ are, so count them and move $i$.

<Quiz id="q1" />

### Container with most water {#container}

LeetCode 11 gives the heights $h[0..n-1]$ of vertical lines standing at $x = 0, 1, \dots, n-1$. Two lines and the $x$-axis form a container holding $(j - i) \cdot \min(h[i], h[j])$ units of water. Which two lines hold the most?

Start with the widest container, $i = 0$ and $j = n - 1$. Its height is set by the shorter line, say $h[i]$. Any other container that uses line $i$ with a partner between $i$ and $j$ is narrower, and its height is still at most $h[i]$, so it holds no more water than the one just measured. Line $i$ is therefore finished, and $i$ moves right. In general, the pointer at the shorter line moves inward; when the two heights are equal, both lines are finished and either may move. The best area seen is the answer. The loop runs $n - 1$ times, so the time is $\Theta(n)$.

**Problem.** Find the largest container for the heights 1 8 6 2 5 4 8 3 7.

> [!SOLUTION] Show solution
>
> 1. Start with $i = 0$, $j = 8$: the area is $8 \cdot \min(1, 7) = 8$. Line 0 is shorter, so $i$ moves to 1.
> 2. $i = 1$, $j = 8$: the area is $7 \cdot \min(8, 7) = 49$. Line 8 is shorter, so $j$ moves to 7.
> 3. The remaining containers keep $i = 1$, because $h[1] = 8$ is at least as tall as every line that $j$ reaches:
>
>    $$
>    \begin{aligned}
>    (1, 7)&: 6 \cdot 3 = 18,\\
>    (1, 6)&: 5 \cdot 8 = 40,\\
>    (1, 5)&: 4 \cdot 4 = 16,\\
>    (1, 4)&: 3 \cdot 5 = 15,\\
>    (1, 3)&: 2 \cdot 2 = 4,\\
>    (1, 2)&: 1 \cdot 6 = 6.
>    \end{aligned}
>    $$
>
>    At $(1, 6)$ the heights are equal, and $j$ moves.
> 4. The largest area is 49, between the lines at $x = 1$ and $x = 8$, found after 8 areas instead of 36 pairs.

### Three numbers that sum to zero {#three-sum}

LeetCode 15 asks for every triple of elements at three different positions with sum 0, each set of values reported once. Sort the array first. Then for each position $i$, the other two values must add up to $-a[i]$, which is the pair problem on $a[i+1..n-1]$ with two pointers $lo$ and $hi$.

Take $-1, 0, 1, 2, -1, -4$, which sorts to $-4, -1, -1, 0, 1, 2$.

- With $a[0] = -4$ the other two must add up to 4, but the largest pair left is $1 + 2 = 3$.
- With $a[1] = -1$ they must add up to 1: the pointers find $-1 + 2$ and then $0 + 1$, giving the triples $(-1, -1, 2)$ and $(-1, 0, 1)$.
- $a[2] = -1$ is the same value as $a[1]$, so it would find the same triples again and is skipped.
- With $a[3] = 0$ only the pair $1 + 2$ is left, and its sum is not 0.

Two rules report each triple once: skip $i$ when $a[i] = a[i-1]$, and after a match move $lo$ past every copy of the value just used. The sort costs $\Theta(n \log n)$, and each of the $n$ choices of $i$ runs a pair search of $\Theta(n)$ steps, so the whole method takes $\Theta(n^2)$ time in the worst case. Its auxiliary space is whatever the sort needs. The same idea solves 3Sum Closest (LeetCode 16), and 4Sum (LeetCode 18) fixes two values and searches a pair, in $\Theta(n^3)$.

<details><summary>Full program</summary>

```c title="three_sum.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *p, const void *q) {
    int x = *(const int *)p, y = *(const int *)q;
    return (x > y) - (x < y);    // x - y could overflow
}

// Prints every triple with sum 0 once, as values a[i] <= a[lo] <= a[hi].
void three_sum(int a[], int n) {
    qsort(a, n, sizeof a[0], cmp_int);
    for (int i = 0; i + 2 < n; i++) {
        if (i > 0 && a[i] == a[i - 1])
            continue;                       // same first value, same triples
        int lo = i + 1, hi = n - 1;
        while (lo < hi) {
            long long s = (long long)a[i] + a[lo] + a[hi];
            if (s < 0)
                lo++;
            else if (s > 0)
                hi--;
            else {
                printf("%d %d %d\n", a[i], a[lo], a[hi]);
                lo++;
                hi--;
                while (lo < hi && a[lo] == a[lo - 1])
                    lo++;                   // skip repeats of the middle value
            }
        }
    }
}

int main(void) {
    int a[] = {-1, 0, 1, 2, -1, -4};
    three_sum(a, 6);
    return 0;
}
```

```text output-of="three_sum.c"
-1 -1 2
-1 0 1
```

</details>

The comparison function for [`qsort`](/quick-sort#in-practice) returns `(x > y) - (x < y)`. The shorter `x - y` is a classic bug: for $x$ near `INT_MAX` and negative $y$ the subtraction overflows and the sign of the result is wrong.

> [!DEEPER] Going deeper
> No algorithm for three-sum is known that runs in $O(n^{2-\varepsilon})$ time for a constant $\varepsilon > 0$. The 3SUM conjecture states that none exists, and many problems in computational geometry are shown to be "3SUM-hard" by reduction from it, which explains why they too have no known algorithm running in $O(n^{2-\varepsilon})$ time.

<Quiz id="q2" />

## Read and write pointers {#read-write}

Both pointers can also move in the same direction. A **read** pointer $r$ visits every element once, and a **write** pointer $w$ marks the end of the part of the array that is kept. The kept part is built in place, at the front of the same array, so no second array is needed.

LeetCode 26 removes repeated values from a sorted array in place and returns the new count. In a sorted array equal values sit next to each other, so a value is new exactly when it differs from the last value kept. The invariant is that $a[0..w-1]$ holds, once each and in order, the distinct values of $a[0..r-1]$. The first element is always kept, so $w$ starts at 1.

On 1 1 2 3 3 3 5 8 8, the read pointer finds new values at positions 2, 3, 6 and 7 and copies them to positions 1, 2, 3 and 4. The function makes 8 comparisons, one for each element after the first, and 4 copies, and returns 5. Positions 5 to 8 still hold old values, but the returned count says they are no longer part of the array.

```c title="dedup.c"
#include <stdio.h>

// Removes repeated values from the sorted array a in place; returns the new count.
int dedup(int a[], int n) {
    if (n == 0)
        return 0;
    int w = 1;                     // a[0..w-1] holds the values kept so far
    for (int r = 1; r < n; r++)    // r reads every element once
        if (a[r] != a[w - 1])
            a[w++] = a[r];
    return w;
}

int main(void) {
    int a[] = {1, 1, 2, 3, 3, 3, 5, 8, 8};
    int n = dedup(a, 9);
    printf("n = %d:", n);
    for (int i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

It prints n = 5: 1 2 3 5 8. The write pointer never passes the read pointer ($w \le r$), so a copy never overwrites a value that has not been read yet. The time is $\Theta(n)$ and the auxiliary space $\Theta(1)$.

<StruxReplay input="verify/strux/dedup-runs.json" label="Watch the read and write pointers in Strux" />

The same loop solves many filtering problems: keep the elements that pass a test, in their original order. LeetCode 27 removes every copy of a given value. LeetCode 80 lets each value appear at most twice by comparing $a[r]$ with $a[w-2]$ instead of $a[w-1]$, so 1 1 1 2 2 3 becomes 1 1 2 2 3.

**Problem.** LeetCode 283, Move Zeroes, moves every 0 to the end of the array while keeping the order of the other values, in place. Do it for 0 1 0 3 12.

> [!SOLUTION] Show solution
>
> 1. Keep the non-zero values with read and write pointers: $r$ reads every element, and each non-zero value is copied to $a[w]$, after which $w$ advances. The values 1, 3 and 12 land in positions 0, 1 and 2, in their original order.
> 2. After the pass $w = 3$, the number of non-zero values. Fill positions 3 and 4 with 0.
> 3. The array is 1 3 12 0 0. Each element is read once and each position written at most once, so the time is $\Theta(n)$ with $\Theta(1)$ auxiliary space. Swapping $a[r]$ with $a[w]$ instead of copying gives the same result in a single loop.

<Quiz id="q3" />

## The Dutch national flag {#dutch-flag}

LeetCode 75, Sort Colors, gives an array of 0s, 1s and 2s and asks to sort it in place in a single pass. Counting the three values and then rewriting the array works, but takes two passes. Dijkstra's **Dutch national flag** algorithm, named after the three stripes of the flag, does it in one pass with three pointers $lo$, $mid$ and $hi$ that split the array into four regions (Figure 2):

- $a[0..lo-1]$ holds 0s;
- $a[lo..mid-1]$ holds 1s;
- $a[mid..hi]$ has not been examined yet;
- $a[hi+1..n-1]$ holds 2s.

![An array drawn as four regions from left to right: all 0, all 1, not yet examined, all 2. The pointer lo marks the first 1, mid the first unexamined element and hi the last unexamined element. Below, the three rules: if a[mid] is 0, swap a[mid] and a[lo] and advance lo and mid; if a[mid] is 1, advance mid; if a[mid] is 2, swap a[mid] and a[hi] and move hi left.](figures/dutch-flag.svg)

*Figure 2. The invariant of the Dutch national flag. Each step moves one element out of the unexamined region.*

At the start $lo = mid = 0$ and $hi = n - 1$, so everything is unexamined. Each step looks at $a[mid]$:

- A 0 is swapped with $a[lo]$, and both $lo$ and $mid$ advance. The value that comes back from $a[lo]$ is a 1 that was already examined (or the same 0, when $lo = mid$), so $mid$ may pass it.
- A 1 is already in the right region, and $mid$ advances.
- A 2 is swapped with $a[hi]$, and $hi$ moves left. Here $mid$ stays, because the value that came from $a[hi]$ has not been examined.

Every step shrinks the unexamined region $a[mid..hi]$ by exactly one, so the loop runs exactly $n$ times and makes at most $n$ swaps. On 2 0 2 1 1 0 it takes 6 steps and 4 swaps (steps 1 to 4 swap, steps 5 and 6 only advance $mid$). Each row gives the step, the value $a[mid]$ it looks at in brackets, the array after the step and the three pointers:

| Step ($a[mid]$) | Array after | $lo, mid, hi$ |
|:--|:--|:--|
| 1 (2) | 0 0 2 1 1 2 | 0, 0, 4 |
| 2 (0) | 0 0 2 1 1 2 | 1, 1, 4 |
| 3 (0) | 0 0 2 1 1 2 | 2, 2, 4 |
| 4 (2) | 0 0 1 1 2 2 | 2, 2, 3 |
| 5 (1) | 0 0 1 1 2 2 | 2, 3, 3 |
| 6 (1) | 0 0 1 1 2 2 | 2, 4, 3 |

```c title="dnf.c"
#include <stdio.h>

static void swap(int *x, int *y) {
    int t = *x;
    *x = *y;
    *y = t;
}

// Sorts an array of 0s, 1s and 2s in one pass.
void dutch_flag(int a[], int n) {
    int lo = 0, mid = 0, hi = n - 1;
    while (mid <= hi) {
        if (a[mid] == 0)
            swap(&a[lo++], &a[mid++]);
        else if (a[mid] == 1)
            mid++;
        else
            swap(&a[mid], &a[hi--]);    // the value from hi is unread: mid stays
    }
}

int main(void) {
    int a[] = {2, 0, 2, 1, 1, 0};
    dutch_flag(a, 6);
    for (int i = 0; i < 6; i++)
        printf("%d%c", a[i], i < 5 ? ' ' : '\n');
    return 0;
}
```

It prints 0 0 1 1 2 2. Steps 2 and 3 swap an element with itself, which is harmless; skipping the swap when $lo = mid$ saves a few writes.

The algorithm is not stable: when the 0s, 1s and 2s are keys of larger records, records with equal keys can change their order, because a swap with $a[hi]$ jumps over everything in between. Three-way partitioning in [quicksort](/quick-sort#three-way) runs exactly this loop, with `lt`, `i` and `gt` in the roles of $lo$, $mid$ and $hi$, and with "less than the pivot", "equal to the pivot" and "greater than the pivot" in place of 0, 1 and 2, which is what makes quicksort fast on arrays with many repeated keys.

<Quiz id="q4" />

> [!STRUX] Practice in Strux
> - [Pair with a given sum (sorted)](strux:topic/two-sum-sorted) has a preset with no such pair; predict how many sums are computed before the pointers meet.
> - [Remove duplicates in place](strux:topic/dedup-sorted) has presets with no duplicates and with all values equal; predict the returned count for each.
> - [Quick sort with a three-way partition](strux:topic/quick-3way) grows the same three stripes as the Dutch national flag around a pivot; try the preset with many equal keys.

## Fixed-size sliding windows {#fixed-window}

A **window** is a run of neighbouring elements $a[lo..hi]$. Many problems ask about every window of one fixed length $k$: the largest sum, the average of each, how many contain a vowel. An array of $n$ elements has $n - k + 1$ windows of length $k$, since a window can start at any position from 0 to $n - k$.

Take the array 4 2 12 3 8 1 9 7 2 and $k = 3$. There are $9 - 3 + 1 = 7$ windows, and adding each one up from scratch costs $7 \cdot 3 = 21$ additions; in general this brute force costs $\Theta(k(n - k + 1))$, which is $\Theta(n^2)$ when $k$ is about $n/2$. But neighbouring windows share $k - 1$ elements. When the window moves one step right, one element enters and one leaves, so the new sum is the old sum plus the entering element minus the leaving one:

$$
\begin{aligned}
S_{i} &= a[i-k+1] + \dots + a[i]\\
&= S_{i-1} + a[i] - a[i-k].
\end{aligned}
$$

The first window costs $k$ additions and each of the other $n - k$ windows one addition and one subtraction, so the whole pass takes $\Theta(n)$ time whatever $k$ is. Figure 3 shows the seven windows of the example; the best is $a[2..4] = 12 + 3 + 8 = 23$.

![The array 4 2 12 3 8 1 9 7 2 with indices 0 to 8, and below it seven bars, one for each window of length 3, each one position to the right of the previous. The sums printed next to the bars are 18, 17, 23, 12, 18, 17 and 18. The bar for a[2..4], sum 23, is highlighted as the best.](figures/fixed-window.svg)

*Figure 3. The windows of length 3. Each sum follows from the previous one by one addition and one subtraction.*

```c title="max_window.c"
#include <stdbool.h>
#include <stdio.h>

// Stores the largest sum of k neighbouring elements in *best; false unless 1 <= k <= n.
bool max_window(const int a[], int n, int k, int *best) {
    if (k < 1 || k > n)
        return false;
    int sum = 0;
    for (int i = 0; i < k; i++)      // the first window, a[0..k-1]
        sum += a[i];
    *best = sum;
    for (int i = k; i < n; i++) {    // slide: a[i] enters, a[i-k] leaves
        sum += a[i];
        sum -= a[i - k];
        if (sum > *best)
            *best = sum;
    }
    return true;
}

int main(void) {
    int a[] = {4, 2, 12, 3, 8, 1, 9, 7, 2};
    int best;
    if (max_window(a, 9, 3, &best))
        printf("best: %d\n", best);
    return 0;
}
```

It prints best: 23. The function returns `false` when $k$ is not between 1 and $n$, because then there is no window at all. Returning a made-up sum such as $-1$ for that case would be wrong for arrays with negative numbers, where $-1$ can be a real answer. When two windows tie, the first one is kept, because the test is `sum > *best`.

<StruxReplay input="verify/strux/window-k3.json" label="Watch the window slide in Strux" />

LeetCode 643 asks for the largest average of $k$ neighbours. The window with the largest sum also has the largest average, so the loop stays the same and the division by $k$ happens once at the end. For 1 12 −5 −6 50 3 and $k = 4$ the best sum is 51 and the answer is $51/4 = 12.75$.

**Problem.** Compute the average of every window of length 5 in 1 3 2 6 −1 4 1 8 2.

> [!SOLUTION] Show solution
>
> 1. With $n = 9$ and $k = 5$ there are $9 - 5 + 1 = 5$ windows.
> 2. The first sum is $1 + 3 + 2 + 6 - 1 = 11$. Each slide adds the entering element and subtracts the leaving one:
>
>    $$
>    \begin{aligned}
>    11 + 4 - 1 &= 14,\\
>    14 + 1 - 3 &= 12,\\
>    12 + 8 - 2 &= 18,\\
>    18 + 2 - 6 &= 14.
>    \end{aligned}
>    $$
>
> 3. Dividing by 5 gives the averages 2.2, 2.8, 2.4, 3.6 and 2.8. Keeping the integer sum and dividing only when printing avoids accumulating rounding errors in a floating-point running sum.

A window can carry any summary that can be updated when one element enters and another leaves: a sum, a count of elements with some property, or a table of how often each value occurs. The maximum of each window is harder, because when the maximum leaves, the window does not know its next largest element. A double-ended queue that keeps candidates in decreasing order solves that in $\Theta(n)$; it is the subject of [the monotonic deque](/dsa-queues#monotonic-deque).

<Quiz id="q5" />

## Variable-size sliding windows {#variable-window}

Often the length of the window is the unknown. LeetCode 209 asks for the length of the shortest window whose sum is at least a target, for an array of positive numbers. Take 2 3 1 2 4 3 1 1 and the target 7.

The window $a[lo..hi]$ grows on the right and shrinks on the left:

- **grow:** move $hi$ one step right and add $a[hi]$ to the sum;
- **shrink:** while the sum is at least the target, the window qualifies, so record its length, subtract $a[lo]$ and move $lo$ right.

On the example, the sums of $a[0..0]$, $a[0..1]$ and $a[0..2]$ are 2, 5 and 6, all too small. Adding $a[3]$ gives $a[0..3]$ with sum 8, the first window that qualifies, of length 4. Dropping $a[0] = 2$ leaves 6, too little, so the window grows again. Figure 4 shows every window the loop records; the shortest is $a[4..5] = 4 + 3 = 7$, of length 2.

![The array 2 3 1 2 4 3 1 1 with indices 0 to 7 and target 7. Below it five bars, the windows the loop records, labelled with the right end hi: at hi 3 the window a[0..3] with sum 8 and length 4; at hi 4 the windows a[1..4] with sum 10 and length 4, and a[2..4] with sum 7 and length 3; at hi 5 the windows a[3..5] with sum 9 and length 3, and a[4..5] with sum 7 and length 2, which is highlighted as the shortest. Both ends move only to the right.](figures/variable-window.svg)

*Figure 4. Every window the loop records for target 7. Both ends of the window only move right.*

```c title="shortest.c"
#include <stdio.h>

// Length of the shortest run of neighbours with sum >= target, or 0 if there is none.
// Every element must be positive.
int shortest(const int a[], int n, int target) {
    int lo = 0, sum = 0, best = n + 1;    // n + 1: nothing found yet
    for (int hi = 0; hi < n; hi++) {
        sum += a[hi];                     // grow: a[hi] enters
        while (sum >= target) {           // shrink while the window still qualifies
            if (hi - lo + 1 < best)
                best = hi - lo + 1;
            sum -= a[lo];                 // a[lo] leaves
            lo++;
        }
    }
    return best <= n ? best : 0;
}

int main(void) {
    int a[] = {2, 3, 1, 2, 4, 3, 1, 1};
    printf("shortest: %d\n", shortest(a, 8, 7));
    return 0;
}
```

It prints shortest: 2. LeetCode asks for 0 when no window qualifies, and 0 is safe as that signal because a qualifying window always has at least one element.

<StruxReplay input="verify/strux/window-short-7.json" label="Watch the window grow and shrink in Strux" />

**Why it finds the shortest window.** Because every element is positive, adding an element raises the sum and removing one lowers it. When the inner loop finishes for some $hi$, the window $a[lo..hi]$ no longer qualifies. So when a later $hi$ makes $a[lo..hi]$ qualify, the window $a[lo..hi-1]$ did not, and $a[lo..hi]$ is the shortest qualifying window that starts at $lo$. The loop records it and moves $lo$ on. A start that $lo$ never leaves has no qualifying window at all, since at the end $a[lo..n-1]$ falls short and every window starting later is part of it. Every start is covered, so the best length recorded is the answer.

**Why it takes linear time.** A `while` loop inside a `for` loop looks like $\Theta(n^2)$. But every pass of the inner loop moves $lo$ one step right, and $lo$ never moves left or past $n$, so the inner body runs at most $n$ times over the whole run, however the passes are spread over the values of $hi$. Each element enters the window once, when $hi$ reaches it, and leaves at most once, when $lo$ passes it: at most $2n$ pointer moves in total, so the time is $\Theta(n)$. In the example 8 elements enter and 5 leave. Bounding the total work of a loop instead of each pass is the [aggregate method](/dynamic-arrays-and-amortized-analysis#aggregate) of amortized analysis.

**Negative numbers break it.** With a negative element, removing an element can raise the sum. For 1 −1 6 and target 6 the loop first qualifies with $a[0..2]$, sum 6, drops the 1, sees 5 and stops shrinking, so it answers 3. The right answer is 1, the window holding just the 6, which the loop never looks at. A sum of exactly $k$ when values can be negative needs [prefix sums with a hash map](/prefix-sums-and-subarray-problems#subarray-sum-k), and the shortest window with sum at least the target when values can be negative (LeetCode 862) needs prefix sums with [a monotonic deque](/dsa-queues#monotonic-deque).

<Quiz id="q6" />

### Longest substring without repeated characters {#no-repeats}

The same loop finds the **longest** window with a property, as long as the property survives shrinking: if a window has it, every window inside it has it too. Then the steps are: grow $hi$; while the window lacks the property, shrink from the left; now the window has the property, so record its length.

LeetCode 3 asks for the length of the longest substring with no repeated character. The property is "no character occurs twice", and it survives shrinking. To test it in constant time, keep a frequency array `count[256]` with one counter per byte value, updated as characters enter and leave. When a new character $c$ raises `count[c]` to 2, shrink from the left until the earlier copy of $c$ has left.

For "abcabcbb" the window grows to "abc". The next "a" repeats, so the first "a" leaves and the window becomes "bca"; in the same way it becomes "cab" and "abc" again. The next "b" forces out "a" and "b", leaving "cb", and the last "b" leaves just "b". The longest window had 3 characters.

```c title="longest_unique.c"
#include <stdio.h>

// Length of the longest substring of s in which no character repeats.
int longest_unique(const char *s) {
    int count[256] = {0};    // how often each byte occurs in the window
    int lo = 0, best = 0;
    for (int hi = 0; s[hi] != '\0'; hi++) {
        unsigned char c = (unsigned char)s[hi];
        count[c]++;
        while (count[c] > 1) {    // c repeats: shrink until it does not
            count[(unsigned char)s[lo]]--;
            lo++;
        }
        if (hi - lo + 1 > best)
            best = hi - lo + 1;
    }
    return best;
}

int main(void) {
    const char *tests[] = {"abcabcbb", "bbbbb", "araaci"};
    for (int t = 0; t < 3; t++)
        printf("%s: %d\n", tests[t], longest_unique(tests[t]));
    return 0;
}
```

```text output-of="longest_unique.c"
abcabcbb: 3
bbbbb: 1
araaci: 3
```

The cast to `unsigned char` matters. Plain `char` is signed on many machines (see [the three char types](/types-in-c#char-signedness)), so a byte above 127, such as one of the bytes that encode é in UTF-8 ([strings in C](/strings-in-c-are-special)), would become a negative index into `count`, which is undefined behaviour. A frequency array works because the alphabet is small and known in advance. For words or large integers a hash map does the same job, as in [counting with a map](/hashing#frequency-counting).

**Problem.** Find the longest substring of "araaci" with at most 2 distinct characters, and then with at most 1.

> [!SOLUTION] Show solution
>
> 1. Keep the frequency array and also a count of distinct characters in the window: it goes up when a counter goes from 0 to 1 and down when a counter goes from 1 to 0. The window is valid while the distinct count is at most $k$, and the property survives shrinking.
> 2. With $k = 2$ the window grows through "a", "ar", "ara" and "araa" (two distinct characters, length 4). The "c" makes three distinct characters, so the window shrinks until the "r" has left, giving "aac", and the "i" shrinks it to "ci". The answer is 4, for "araa".
> 3. With $k = 1$ the window can hold only copies of one character. The longest is "aa", so the answer is 2.
> 4. LeetCode 340 is this problem (it is Premium); LeetCode 904, Fruit Into Baskets, is the case $k = 2$ on an array.

> [!DEEPER] Going deeper
> A faster version of LeetCode 3 stores, for each character, the last position where it was seen, and jumps $lo$ directly past it: `lo = max(lo, last[c] + 1)`. The `max` is necessary, as "abba" shows: when the final "a" arrives its last position is 0, but $lo$ is already 2 because of the second "b"; without the `max`, $lo$ would jump back to 1 and the answer would be 3 instead of 2. The jump saves the inner loop, but the bound stays $\Theta(n)$.

<Quiz id="q7" />

> [!STRUX] Practice in Strux
> - [Largest sum of k in a row](strux:topic/window-max-sum) has a preset where the best window is at the end; predict when `best` changes before playing.
> - [Shortest window with sum ≥ target](strux:topic/window-shortest) has a preset where no window qualifies; watch the window grow to the whole array and the function return 0.
> - [Arrays, cell by cell](strux:course/arrays) is a course that ends with the pair sum and the fixed window.

## Choosing a pattern {#choosing}

Array problems look alike, and the first step is to name the pattern. The table collects the signals of this chapter, with the tools of later chapters for the cases these patterns cannot handle.

| The problem asks for | Pattern | Time |
|:--|:--|:--|
| a pair (or triple) with a given sum, array sorted or sortable | two pointers from both ends | $\Theta(n)$ per pair search |
| the best pair, where the smaller side limits the value | two pointers from both ends | $\Theta(n)$ |
| filtering or compacting in place, order kept | read and write pointers | $\Theta(n)$ |
| three kinds of values, in place, one pass | Dutch national flag | $\Theta(n)$ |
| something about every run of exactly $k$ neighbours | fixed window | $\Theta(n)$ |
| the shortest or longest run with a condition that survives growing or shrinking | variable window | $\Theta(n)$ |
| a sum of exactly $k$ when values can be negative | prefix sums and a hash map | expected $\Theta(n)$ |
| the maximum or minimum of every window | monotonic deque | $\Theta(n)$ |

Two questions decide most cases. First, does the problem involve a pair and a sorted array, or can the array be sorted without losing what the question asks for (the original positions, for example)? Then the pair search is a two-pointer search. Second, is the answer a contiguous run? Then ask whether the condition behaves the same way as the window changes: for a shortest-window question, does every longer window that contains a qualifying window also qualify; for a longest-window question, does every shorter window inside a valid window stay valid? Positive numbers with "sum at least the target", and "at most $k$ distinct characters", behave this way, and a variable window works. A sum of exactly $k$ with negative numbers does not, and [prefix sums](/prefix-sums-and-subarray-problems) take over.

<Quiz id="q8" />

## Interview questions {#interview}

The classic questions on these patterns are LeetCode 167, 26, 283, 11, 15, 75, 643, 209 and 3, all solved above, and the five below.

**Problem 1.** LeetCode 977, Squares of a Sorted Array: given a sorted array that may contain negative numbers, return the squares in sorted order. Do it for −4 −1 0 3 10.

> [!SOLUTION] Show solution
>
> 1. The largest square comes from one of the two ends, because the values with the largest absolute value sit at the ends of a sorted array.
> 2. Put $lo$ at the left end and $hi$ at the right end, and fill the result from its last position backwards. At each step copy the larger of $a[lo]^2$ and $a[hi]^2$ and move that pointer inward.
> 3. On the example: $10^2 = 100$ beats $(-4)^2 = 16$; then 16 beats $3^2 = 9$; then 9 beats $(-1)^2 = 1$; then 1 beats 0; then 0 is left. The result is 0 1 9 16 100, in $\Theta(n)$ time instead of $\Theta(n \log n)$ for squaring and sorting.

**Problem 2.** LeetCode 42, Trapping Rain Water: bars of width 1 have heights 0 1 0 2 1 0 1 3 2 1 2 1. How much water stays between them after rain?

> [!SOLUTION] Show solution
>
> 1. The water above bar $i$ is $\min(L_i, R_i) - h[i]$, where $L_i$ is the tallest bar from the left end up to $i$ and $R_i$ the tallest from $i$ to the right end.
> 2. Two pointers avoid storing these maxima. Keep $lo$, $hi$ and the running maxima $L$ and $R$. If $h[lo] < h[hi]$, the right side already has a bar at least as tall as everything seen on the left, so the water at $lo$ is set by $L$: add $L - h[lo]$ (or raise $L$) and move $lo$. Otherwise do the same on the right.
> 3. The water per bar is 0 0 1 0 1 2 1 0 0 1 0 0, and the total is 6 units, in $\Theta(n)$ time and $\Theta(1)$ auxiliary space.

**Problem 3.** LeetCode 844, Backspace String Compare: in each string "#" deletes the character before it. Are "ab#c" and "ad#c" equal after typing?

> [!SOLUTION] Show solution
>
> 1. Walk both strings from the end with one pointer each, and keep a count of pending backspaces: a "#" adds one, and a character is skipped while the count is positive.
> 2. Each pointer stops at the next character that survives, and the two characters are compared. In both strings the surviving characters from the end are "c" and then "a".
> 3. Both strings type "ac", so they are equal. This needs $\Theta(1)$ auxiliary space, where building the typed strings needs $\Theta(n)$.

**Problem 4.** LeetCode 1004, Max Consecutive Ones III: what is the longest run of 1s in 0 1 1 0 0 1 1 1 0 1 1 if at most 2 zeros may be turned into 1s?

> [!SOLUTION] Show solution
>
> 1. Rephrase: find the longest window with at most 2 zeros. That property survives shrinking, so the variable window applies, with a count of zeros in the window.
> 2. Grow $hi$; when the count of zeros exceeds 2, move $lo$ right until a zero has left.
> 3. A longest window is $a[1..7]$, the values 1 1 0 0 1 1 1, with two zeros ($a[4..10]$ is another), so the answer is 7.

**Problem 5.** LeetCode 424, Longest Repeating Character Replacement: in "AABABBA", at most 1 character may be replaced by any other. How long is the longest run of one repeated letter that can be made?

> [!SOLUTION] Show solution
>
> 1. A window can be made into one letter with $\text{length} - \text{maxcount}$ replacements, where maxcount is the count of its most frequent letter. The window is valid when this is at most 1.
> 2. Run the variable window with a frequency array for the letters. Grow $hi$; while the window needs more than 1 replacement, move $lo$ right.
> 3. Of the four windows of length 4, "AABA" and "BABB" need one replacement each, while "ABAB" and "ABBA" need two. No window of length 5 holds any letter four times, so the answer is 4.
> 4. A known shortcut keeps maxcount as the largest count ever seen instead of recomputing it when letters leave. The answer only grows when a window with a larger maxcount appears, so the stale value never makes the answer wrong.

Every pattern in this chapter works inside one block of memory, where any index is one step away. The next chapter, [singly linked lists](/introduction-to-linked-lists), gives up that block: each element lives in its own node, so inserting at the front moves nothing, but reaching position $k$ means following $k$ links one after another.
