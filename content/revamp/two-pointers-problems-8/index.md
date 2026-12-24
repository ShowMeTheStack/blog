---
title: "Two Pointers, Round 2, 8: Counting Triangle Triples and Counting Pairs in a Range"
slug: "two-pointers-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two counting problems solved with two pointers on a sorted array: how many triples of side lengths form a triangle, and how many pairs have a sum inside a range."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 200
teaches: [lc611-valid-triangle-number, lc2563-count-the-number-of-fair-pairs]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-7]
merged_from: []
---

[Two pointers](/array-problem-patterns#two-sum-sorted) on a sorted array finds a pair with a given sum by keeping one index at each end. If the sum is too small, the left index moves right, and if it is too large, the right index moves left. Each move discards a whole row or column of the grid of pairs, so one pass replaces a double loop. The [previous chapter](/two-pointers-problems-7) fixed some numbers at the front and ran this pair search on the rest.

Both problems here ask for a count. The new idea is that when the sum fits, every partner between the two pointers fits as well, so one step can add many pairs to the count at once. The first problem counts triples of side lengths that form a triangle, and the second counts pairs whose sum lies in a range.

## Triples that make a triangle {#lc611}

Practise it on LeetCode: 611. Valid Triangle Number.

You get $n$ side lengths, which are integers that may be 0. Count the triples of positions whose three lengths can be the sides of a triangle with a real area. Each side must be shorter than the other two added together. Positions are counted, so two different 2s in the array give different triples.

Sides 2, 3 and 4 close up into a triangle. Sides 1, 2 and 3 lie flat on a line because $1 + 2 = 3$, and a flat triangle does not count. If the three lengths are sorted as $x \le y \le z$, only one of the three inequalities can fail, namely $x + y > z$. The other two hold automatically, because $z$ is at least as large as $y$ and $y$ is at least as large as $x$.

Our example is a = {8, 2, 6, 3, 2, 4}. There are 20 triples of positions, and 6 of them are triangles. By values they are (2, 2, 3), (2, 3, 4) twice, once for each 2 in the array, then (3, 4, 6), (3, 6, 8) and (4, 6, 8). The triple (2, 6, 8) is flat, since $2 + 6 = 8$, and (2, 2, 4) is flat too.

### Brute force {#lc611-brute}

The direct method tries every triple of positions $i < j < k$ and tests all three inequalities. That is $\binom{n}{3}$ triples, so 20 for our example and 166167000 for $n = 1000$. The time is $\Theta(n^3)$, and no sorting is needed because all three inequalities are tested.

<details><summary>Brute force program</summary>

```c title="triangles_brute.c"
#include <stdio.h>

/* Brute force: every triple i < j < k, kept when each side is
   shorter than the other two together. Returns the count. */
int triangles_brute(const int a[], int n)
{
    int i, j, k, count = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++)
                if (a[i] + a[j] > a[k] && a[i] + a[k] > a[j] &&
                    a[j] + a[k] > a[i])
                    count++;
    return count;
}

int main(void)
{
    int a[] = {8, 2, 6, 3, 2, 4};
    printf("%d triangles\n", triangles_brute(a, 6));
    return 0;
}
```

```text output-of="triangles_brute.c"
6 triangles
```

</details>

### The key observation {#lc611-idea}

Sort the array. Fix the longest side of the triple as a[k], moving k from the right end down to 2. The other two sides are then some pair of positions before k. Because a[k] is the largest, the only inequality left to check is a[lo] + a[hi] > a[k]. That is a question about a pair sum being larger than a value, and the pair search on a sorted array answers such questions.

Start with lo = 0 and hi = k - 1. Suppose a[lo] + a[hi] > a[k]. Every position between lo and hi - 1 holds a value at least as large as a[lo], so each of them also beats a[k] when paired with a[hi]. That gives hi - lo triangles with this hi, all counted in one step, and a[hi] has no more partners to offer, so hi moves left. If a[lo] + a[hi] is not larger than a[k], then a[lo] is too short for a[hi] and for every smaller partner, so lo moves right.

The reason for fixing the longest side is the shape of the inequality. With the shortest side fixed, the condition would involve the sum of the other two being compared with a value that is not the largest, and the same moves would not be correct.

### The solution in C {#lc611-code}

The function sorts the array with `qsort`, using a comparison function that returns -1, 0 or 1 without subtracting, so it cannot overflow. The outer loop gives k the values $n - 1$ down to 2, because a triple needs two positions before its longest side. The inner loop is the pair search with the counting step: the branch for a fitting sum adds `hi - lo` to the count and moves hi, and the other branch moves lo. Zero-length sides need no special code, since 0 + x > a[k] fails when x is at most a[k].

```c id="lc611-core"
static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Sorts a. Returns how many triples of positions hold
   side lengths that make a triangle (positive area):
   the two shorter sides together beat the longest. */
int triangles(int a[], int n)
{
    int k, count = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (k = n - 1; k >= 2; k--) {
        int lo = 0, hi = k - 1;
        while (lo < hi) {
            if (a[lo] + a[hi] > a[k]) {
                count += hi - lo;
                hi--;
            } else
                lo++;
        }
    }
    return count;
}
```

<details><summary>Full program</summary>

```c title="triangles.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Sorts a. Returns how many triples of positions hold
   side lengths that make a triangle (positive area):
   the two shorter sides together beat the longest. */
int triangles(int a[], int n)
{
    int k, count = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (k = n - 1; k >= 2; k--) {
        int lo = 0, hi = k - 1;
        while (lo < hi) {
            if (a[lo] + a[hi] > a[k]) {
                count += hi - lo;
                hi--;
            } else
                lo++;
        }
    }
    return count;
}

int main(void)
{
    int a[] = {8, 2, 6, 3, 2, 4};
    printf("%d triangles\n", triangles(a, 6));
    return 0;
}
```

</details>

```text id="lc611-out" output-of="triangles.c"
6 triangles
```

<SeeLink src="verify/see/triangles.c" output="lc611-out" label="Step through this in See" />

### Trace on our example {#lc611-trace}

The program prints 6, which matches the hand count. The trace lists every step on the sorted array 2 2 3 4 6 8. The count column shows the count after the step.

For k = 5 the longest side is 8, with lo = 0 and hi = 4. Steps 1 and 2 test 2 + 6 = 8, which is not larger than 8, so lo moves twice. In step 3, lo is at the 3 and 3 + 6 = 9 beats 8. Here hi - lo = 2, so the triples (3, 6, 8) and (4, 6, 8) are counted, and the count becomes 2. Then hi moves to the 4, and step 4 tests 3 + 4 = 7, which fails, so lo moves and the pointers meet.

For k = 4 the longest side is 6. Steps 5 and 6 test 2 + 4 = 6, which is not larger than 6, so lo moves twice. Step 7 tests 3 + 4 = 7, which beats 6, and counts 1 triple, (3, 4, 6). The count is 3.

For k = 3 the longest side is 4. Step 8 tests 2 + 3 = 5, which beats 4. With lo = 0 and hi = 2 it counts 2 triples, (2, 3, 4) once for each 2. The count is 5. Step 9 tests 2 + 2 = 4, which does not beat 4, so lo moves. For k = 2 the longest side is 3, and step 10 tests 2 + 2 = 4, which beats 3 and counts the triple (2, 2, 3). The final count is 6. The whole run took 10 steps, against 20 triples for the brute force.

<details><summary>Trace of the run</summary>

```text id="lc611-trace" output-of="trace_triangles.c"
sorted: 2 2 3 4 6 8
step  k lo hi   a[lo] a[hi] a[k]  a[lo]+a[hi]  count  action
      k = 5: longest side a[k] = 8, lo = 0, hi = 4
   1  5  0  4       2     6    8            8      0  not > a[k]: lo++
   2  5  1  4       2     6    8            8      0  not > a[k]: lo++
   3  5  2  4       3     6    8            9      2  > a[k]: 2 triangle(s) with hi, hi--
   4  5  2  3       3     4    8            7      2  not > a[k]: lo++
      k = 4: longest side a[k] = 6, lo = 0, hi = 3
   5  4  0  3       2     4    6            6      2  not > a[k]: lo++
   6  4  1  3       2     4    6            6      2  not > a[k]: lo++
   7  4  2  3       3     4    6            7      3  > a[k]: 1 triangle(s) with hi, hi--
      k = 3: longest side a[k] = 4, lo = 0, hi = 2
   8  3  0  2       2     3    4            5      5  > a[k]: 2 triangle(s) with hi, hi--
   9  3  0  1       2     2    4            4      5  not > a[k]: lo++
      k = 2: longest side a[k] = 3, lo = 0, hi = 1
  10  2  0  1       2     2    3            4      6  > a[k]: 1 triangle(s) with hi, hi--
6 triangles
```

</details>

### Cost and edge cases {#lc611-cost}

After sorting, which costs $\Theta(n \log n)$, each value of k starts the pointers $k - 1$ places apart, and every step moves one of them by one place. So the inner loop takes at most $k - 1$ steps. Adding over all k gives $1 + 2 + \dots + (n - 2) = (n - 2)(n - 1)/2$ steps, which is less than $n^2 / 2$. For $n = 1000$ that is at most 498501 steps, against 166167000 triples for the brute force. The total time is $\Theta(n^2)$, and the extra space is $\Theta(1)$ besides the sort.

The edge cases need no special code. An array with fewer than 3 values, or an empty array, never enters the outer loop, and the answer is 0. Three equal sides, such as 1 1 1, give 1 triangle. Sides 1 2 3 give 0, because the sum only equals the longest side. Zeros never help, since a triangle with a zero side is flat. If all five values are equal, every triple counts, which gives $\binom{5}{3} = 10$. The sum a[lo] + a[hi] can overflow an int when the sides are close to the largest int, so use a wider type there. The count fits in an int for $n = 1000$, and a `long` is safer for larger arrays.

> [!NOTE] Interview corner
> **Say aloud.** "A triple makes a triangle when the two shorter sides together are longer than the longest. I sort, fix the longest side from the right, and run two pointers on the part before it. When a[lo] + a[hi] beats the longest side, all hi - lo choices for lo work at once, so I add them in one step. The total is quadratic."
>
> **Follow-ups.** Why hi - lo? Every value between lo and hi is at least a[lo], so it also beats the longest side together with a[hi]. Could binary search replace the inner loop? For each pair, binary search finds the first value that is too long, which gives $\Theta(n^2 \log n)$, slower than the two pointers. What if flat triangles should count? Change `>` to `>=`.
>
> **Classic mistakes.** Adding 1 to the count, or `hi - lo - 1`, instead of `hi - lo`. Forgetting to sort. Checking only one inequality on unsorted values. Fixing the shortest side and reusing the same pointer moves.

<Quiz id="q1" />
<Quiz id="q2" />

## Pairs with a sum in a range {#lc2563}

Practise it on LeetCode: 2563. Count the Number of Fair Pairs.

You get $n$ integers, which may be negative, and two numbers lower and upper with lower at most upper. Count the pairs of positions $i < j$ whose sum is at least lower and at most upper. The function returns a `long`, because for $n = 100000$ the number of pairs is 4999950000, which is larger than the largest 32-bit int, 2147483647.

Our example is a = {5, 1, 7, 3, 4, 2} with lower 6 and upper 8. The pairs of values with a sum in the range are (5, 1), (5, 3), (5, 2), (1, 7), (3, 4) and (4, 2). Their sums are 6, 8, 7, 8, 7 and 6, so the answer is 6, out of 15 pairs.

### Brute force {#lc2563-brute}

The direct method tests every pair $i < j$ and counts it when the sum lies in the range. There are $n(n-1)/2$ pairs, which is 15 for our example and 4999950000 for $n = 100000$. The time is $\Theta(n^2)$.

<details><summary>Brute force program</summary>

```c title="range_pairs_brute.c"
#include <stdio.h>

/* Brute force: every pair i < j, counted when its sum lies
   between lower and upper (both included). */
long range_pairs_brute(const int a[], int n, int lower, int upper)
{
    int i, j;
    long count = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (a[i] + a[j] >= lower && a[i] + a[j] <= upper)
                count++;
    return count;
}

int main(void)
{
    int a[] = {5, 1, 7, 3, 4, 2};
    printf("%ld pairs\n", range_pairs_brute(a, 6, 6, 8));
    return 0;
}
```

```text output-of="range_pairs_brute.c"
6 pairs
```

</details>

### The key observation {#lc2563-idea}

The sum of a pair does not depend on the positions, so the array may be sorted first. Counting pairs with a sum at most some value x is easy on a sorted array with two pointers, lo = 0 and hi = n - 1. If a[lo] + a[hi] is at most x, every position from lo + 1 to hi gives a fitting partner for lo, because those values are at least a[lo] and at most a[hi]. So hi - lo pairs are counted at once and lo moves right. Otherwise a[hi] is too large for a[lo] and for everything after a[lo], so hi moves left.

A range is then a difference of two such counts. The pairs with a sum in the range lower to upper are the pairs with a sum at most upper, minus the pairs with a sum at most lower - 1. The subtraction must use lower - 1. Subtracting the count for lower would also remove the pairs whose sum equals lower exactly, and those belong in the answer.

### The solution in C {#lc2563-code}

The helper `pairs_upto` in the full program below runs the pass for one value of x and returns a `long`. The function `range_pairs` sorts the array, then returns the pass for upper minus the pass for lower - 1.

```c id="lc2563-core"
/* Sorts a. Returns how many pairs of positions have a
   sum between lower and upper, both ends included. */
long range_pairs(int a[], int n, int lower, int upper)
{
    qsort(a, n, sizeof a[0], cmp_int);
    return pairs_upto(a, n, upper)
         - pairs_upto(a, n, lower - 1);
}
```

<details><summary>Full program</summary>

```c title="range_pairs.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a is sorted. Counts the pairs lo < hi whose sum is
   at most x. */
static long pairs_upto(const int a[], int n, int x)
{
    int lo = 0, hi = n - 1;
    long count = 0;
    while (lo < hi) {
        if (a[lo] + a[hi] <= x) {
            count += hi - lo;
            lo++;
        } else
            hi--;
    }
    return count;
}

/* Sorts a. Returns how many pairs of positions have a
   sum between lower and upper, both ends included. */
long range_pairs(int a[], int n, int lower, int upper)
{
    qsort(a, n, sizeof a[0], cmp_int);
    return pairs_upto(a, n, upper)
         - pairs_upto(a, n, lower - 1);
}

int main(void)
{
    int a[] = {5, 1, 7, 3, 4, 2};
    printf("%ld pairs\n", range_pairs(a, 6, 6, 8));
    return 0;
}
```

</details>

```text id="lc2563-out" output-of="range_pairs.c"
6 pairs
```

<SeeLink src="verify/see/range_pairs.c" output="lc2563-out" label="Step through this in See" />

### Trace on our example {#lc2563-trace}

The program prints 6, matching the brute force. The sorted array is 1 2 3 4 5 7. The first pass uses x = 8. Step 1 tests 1 + 7 = 8, which fits, and counts 5 pairs, all of 1 with the five values after it, so the count is 5. Step 2 tests 2 + 7 = 9, which is too large, so hi moves left. Step 3 tests 2 + 5 = 7 and counts 3 pairs, giving 8. Step 4 tests 3 + 5 = 8 and counts 2 pairs, giving 10. Step 5 tests 4 + 5 = 9, which is too large, so hi moves and the pointers meet. The first pass gives 10.

The second pass uses x = 5, which is lower - 1. Steps 1 and 2 test 1 + 7 = 8 and 1 + 5 = 6, and both are too large. Step 3 tests 1 + 4 = 5, which fits, and counts 3 pairs. Step 4 tests 2 + 4 = 6, which is too large. Step 5 tests 2 + 3 = 5, which fits, and counts 1 pair, so the second pass gives 4. The answer is $10 - 4 = 6$.

<details><summary>Trace of the run</summary>

```text id="lc2563-trace" output-of="trace_range_pairs.c"
sorted: 1 2 3 4 5 7   lower 6 upper 8
pairs_upto(8):
step lo hi  a[lo] a[hi]  sum  count  action
   1  0  5      1     7    8      5  <= 8: 5 pair(s) with lo, lo++
   2  1  5      2     7    9      5  > 8: hi--
   3  1  4      2     5    7      8  <= 8: 3 pair(s) with lo, lo++
   4  2  4      3     5    8     10  <= 8: 2 pair(s) with lo, lo++
   5  3  4      4     5    9     10  > 8: hi--
pairs_upto(8) = 10
pairs_upto(5):
step lo hi  a[lo] a[hi]  sum  count  action
   1  0  5      1     7    8      0  > 5: hi--
   2  0  4      1     5    6      0  > 5: hi--
   3  0  3      1     4    5      3  <= 5: 3 pair(s) with lo, lo++
   4  1  3      2     4    6      3  > 5: hi--
   5  1  2      2     3    5      4  <= 5: 1 pair(s) with lo, lo++
pairs_upto(5) = 4
10 - 4 = 6 pairs
```

</details>

### Cost and edge cases {#lc2563-cost}

Sorting costs $\Theta(n \log n)$. Each pass starts the pointers $n - 1$ places apart and moves one of them by one place per step, so a pass takes at most $n - 1$ steps. Two passes take at most $2(n - 1)$ steps, which is far smaller than the sort for large n. The total time is $\Theta(n \log n)$, and the extra space is $\Theta(1)$. For $n = 100000$ that is at most 199998 pointer steps, against 4999950000 pairs for the brute force.

Edge cases follow. With all values equal, as in {3, 3, 3, 3} with lower = upper = 6, all 6 pairs have the sum 6, and the lower - 1 rule keeps them. With negative values, as in {-4, -1, 2, 6} and the range -5 to 1, the answer is 3, and nothing in the code depends on the sign. An array with one value or none has no pairs, and the loops end at once. A range that covers every sum, such as 3 to 9 on {1, 2, 3, 4, 5}, counts all 10 pairs. Sums near the limits of an int can overflow, and so can lower - 1 when lower is the smallest int, so use a wider type there.

> [!NOTE] Interview corner
> **Say aloud.** "Pair sums do not depend on positions, so I sort. Counting pairs with a sum at most x takes one two-pointer pass: when the sum fits, all hi - lo partners fit, so I add them and move lo. The answer is the count for upper minus the count for lower - 1. The time is $\Theta(n \log n)$, and the count is a `long`."
>
> **Follow-ups.** Binary search instead? For each i, find the range of j in the sorted rest with two binary searches, which is also $\Theta(n \log n)$. Why lower - 1 and not lower? Pairs summing to exactly lower must stay in the answer. Triples with a sum in a range? Fix one number and run the same pass on the rest, for $\Theta(n^2)$.
>
> **Classic mistakes.** Subtracting the count for lower, which loses the pairs that sum to lower. Using an int for the count. Adding `hi - lo + 1` instead of `hi - lo`. Forgetting to sort.

<Quiz id="q3" />
<Quiz id="q4" />

## What the two problems share {#summary}

Both problems count with two pointers on a sorted array, and both rely on one fact: when the pair at lo and hi fits the condition, the whole run of positions between them fits too. That lets one step add `hi - lo` to the count and retire one pointer, so each pass over the pair search stays linear.

The triangle problem fixes the longest side and runs the pass for every k, which gives $\Theta(n^2)$. The range problem runs the pass twice and subtracts, which leaves the sort as the dominant cost at $\Theta(n \log n)$. The next chapter keeps the same sorted-array habit for two further problems.

