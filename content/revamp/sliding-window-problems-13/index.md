---
title: "Sliding Window, Round 2, 13: Windows with Exactly K Distinct Values"
slug: "sliding-window-problems-13"
date: "2026-12-24"
updated: "2026-12-24"
description: "Count the windows of an array that hold exactly k different values, as the number with at most k values minus the number with at most k - 1 values, in two linear passes."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 214
teaches: [lc992-subarrays-with-k-different-integers]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, sliding-window-problems-12]
merged_from: []
---

A variable sliding window keeps a summary of the elements between two pointers. The right pointer takes in an element, the left pointer drops elements while a rule is broken, and neither pointer moves left, so the whole scan makes at most 2n pointer moves. The [variable window](/array-problem-patterns#variable-window) in the pattern chapter kept a count per value and a counter of kinds, the number of values whose count is above 0. The counter goes up when a count becomes 1 and goes down when a count becomes 0, and the window rule was "at most k different values".

This chapter has one hard problem, and the new word in it is "exactly". A window with exactly k different values does not stay valid when it grows or when it shrinks, so the usual grow-and-shrink loop cannot keep it. The way out is the trick of the [chapter on exactly k odd numbers](/sliding-window-problems-8#lc1248): count the windows with at most k values, count those with at most k - 1 values, and subtract.

## Counting the windows with exactly k different values {#lc992}

Practise it on LeetCode: 992. Subarrays with K Different Integers.

We are given an array a of n values, each between 1 and n, and a number k that is at least 1. A window is a run of neighbouring elements a[l..r], of any length. We want the number of windows that hold exactly k different values. Two windows with the same elements in different places count separately, because they are different pairs (l, r).

Our example is a = 1 1 2 1 3 2 3, so n = 7, with k = 2. The window 0..2 is 1 1 2 and has 2 different values, so it counts. The window 2..4 is 2 1 3 and has 3 different values, so it does not. The window 3..3 is the single element 1 and has only 1 value, so it does not count either. Listing all of them gives 9 windows: 0..2, 0..3, 1..2, 1..3, 2..3, 3..4, 4..5, 4..6 and 5..6. The answer is 9. A small test of understanding: for the array 2 2 2 2 and k = 1, every window counts, so the answer is 4 × 5 / 2 = 10, and for k = 2 it is 0.

### Brute force {#lc992-brute}

For every start l we extend the end r one step at a time. An array seen[] marks the values met so far and a counter kinds counts them, and seen[] is cleared for each new start. When kinds goes above k we stop this start, because a longer window can only add values. When kinds equals k the window is counted.

Every pair (l, r) with l at most r can be visited, and when the array has few different values nothing stops early. That is n(n + 1) / 2 windows: 28 for n = 7, and 200,010,000 for n = 20000. The cost is Θ(n²). The waste is clear from the example: the windows from index 1 to 2 and from index 1 to 3 share their first elements, but the brute force counts the values of each from scratch.

<details><summary>Brute force program</summary>

```c title="exactly_k_brute.c"
#include <stdio.h>

/* The slow way: every window l..r, counting its
   different values from scratch with seen[]
   (room for n + 1 ints; values are in 1..n). */
long exactly_k_brute(const int a[], int n, int k,
                     int seen[])
{
    int l, r, v, kinds;
    long total = 0;
    for (l = 0; l < n; l++) {
        for (v = 0; v <= n; v++)
            seen[v] = 0;
        kinds = 0;
        for (r = l; r < n; r++) {
            if (!seen[a[r]])
                kinds++;
            seen[a[r]] = 1;
            if (kinds > k)
                break;  /* more kinds */
            if (kinds == k)
                total++;
        }
    }
    return total;
}

int main(void)
{
    int a[] = {1, 1, 2, 1, 3, 2, 3};
    int seen[8];
    long w = exactly_k_brute(a, 7, 2, seen);
    printf("%ld windows\n", w);
    return 0;
}
```

```text output-of="exactly_k_brute.c"
9 windows
```

</details>

### The key observation {#lc992-idea}

First, why the loop of the pattern chapter does not count "exactly k" directly. Fix the right end r = 6 in our example. Moving the start l to the left only adds values to the window. At l = 6 the window holds the single value 3, at l = 5 and l = 4 it holds 2 values, and from l = 3 it also holds a 1, so it holds 3 values, and it stays at 3 down to l = 0. The starts with exactly 2 values are 4 and 5, a range with two ends. When r changes, both ends of that range can move, and one left pointer cannot follow both.

The windows with at most k values are easier. For a fixed r, let l be the smallest start such that a[l..r] has at most k values. Widening never removes a value, so every start from l to r works and no start before l does. That gives r - l + 1 windows ending at r, and the sum over all r is the number of windows with at most k values. Only one end of the range moves, and it is the ordinary left pointer.

Now the subtraction. A window with at most k values has either exactly k values or at most k - 1 values, and never both. So

$$\text{exactly } k = \text{at most } k - \text{at most } (k - 1).$$

At r = 6 the starts with at most 2 values are 4, 5 and 6, which is 3 windows. The starts with at most 1 value are only 6, which is 1 window. The difference is 3 - 1 = 2, the starts 4 and 5. Each at-most count is one linear pass, so the answer takes two passes. The counts live in an array indexed by the value, which is possible because the values lie between 1 and n.

<Quiz id="q1" />

### The solution in C {#lc992-code}

The solution is two functions. The helper at_most counts the windows with at most k different values and is shown in the full program below. The function exactly_k calls it twice and subtracts.

The helper clears cnt[0..n] itself. The second call receives the array the first call left behind, so clearing at the start of every call is what makes the second pass correct. Inside the loop, v = a[r] enters, and kinds increases only when its count was 0. While kinds is above k, the value a[l] leaves, kinds decreases only when a count falls to 0, and l moves right. After the loop, total += r - l + 1 adds the windows that end at r. The total is a long, because the number of windows grows like n². The guard k < 1 returns 0 at once: no window has 0 different values, and at_most(k - 1) would otherwise run with a limit of -1, a window that can never be valid, and shrink past the start of the array.

```c id="lc992-core"
/* Counts the windows with exactly k different
   values: at most k, minus at most k - 1. */
long exactly_k(const int a[], int n, int k,
               int cnt[])
{
    long more, fewer;
    if (k < 1)
        return 0;
    more = at_most(a, n, k, cnt);
    fewer = at_most(a, n, k - 1, cnt);
    return more - fewer;
}
```

<details><summary>Full program</summary>

```c title="exactly_k.c"
#include <stdio.h>

/* Counts the windows of a[0..n-1] that hold at most
   k different values. Every a[i] is in 1..n, so
   cnt[v] counts value v; cnt has room for n + 1. */
long at_most(const int a[], int n, int k,
             int cnt[])
{
    int l = 0, r, v, kinds = 0;
    long total = 0;
    for (v = 0; v <= n; v++)
        cnt[v] = 0;
    for (r = 0; r < n; r++) {
        v = a[r];  /* enters */
        if (cnt[v] == 0)
            kinds++;  /* a new value */
        cnt[v]++;
        while (kinds > k) {  /* shrink */
            v = a[l];  /* leaves */
            cnt[v]--;
            if (cnt[v] == 0)
                kinds--;  /* a value gone */
            l++;
        }
        total += r - l + 1;  /* end at r */
    }
    return total;
}

/* Counts the windows with exactly k different
   values: at most k, minus at most k - 1. */
long exactly_k(const int a[], int n, int k,
               int cnt[])
{
    long more, fewer;
    if (k < 1)
        return 0;
    more = at_most(a, n, k, cnt);
    fewer = at_most(a, n, k - 1, cnt);
    return more - fewer;
}

int main(void)
{
    int a[] = {1, 1, 2, 1, 3, 2, 3};
    int cnt[8];
    long w = exactly_k(a, 7, 2, cnt);
    printf("%ld windows\n", w);
    return 0;
}
```

</details>

```text id="lc992-out" output-of="exactly_k.c"
9 windows
```

<SeeLink src="verify/see/exactly_k.c" output="lc992-out" label="Step through this in See" />

### Trace on our example {#lc992-trace}

The trace has two passes. In the pass for k = 2, the values 1, 1, 2, 1 enter at r = 0 to 3 and nothing is dropped. The kinds stay at 1 or 2, so the new windows are 1, 2, 3 and 4 and the total is 10. At r = 4 the value 3 enters and kinds becomes 3, above 2. The value a[0] = 1 leaves, but cnt[1] only drops from 3 to 2, so kinds stays 3. A second 1 leaves with the same result. Then a[2] = 2 leaves, cnt[2] becomes 0, and kinds returns to 2 with l = 3. The window 3..4 is 1 3, and it adds 2 windows, so the total is 12.

At r = 5 the value 2 enters and kinds is 3 again. One leave of a[3] = 1 brings cnt[1] to 0, kinds to 2 and l to 4. The window 4..5 adds 2, giving 14. At r = 6 the value 3 enters, and its count becomes 2, so kinds stays 2 and there is no shrinking. The window 4..6 adds 3, and at_most(2) is 17.

The pass for k = 1 asks for runs of equal values. The windows it counts are 1, 2, 1, 1, 1, 1 and 1 per right end, which adds up to 8. So the number of windows with exactly 2 values is 17 - 8 = 9, which matches the 9 windows listed at the beginning. The 28 windows of our array split into three groups: 8 with one value, 9 with exactly two values and 11 with three values.

<details><summary>Trace of the run</summary>

```text id="lc992-trace" output-of="exactly_k_trace.c"
a = 1 1 2 1 3 2 3 (n = 7), k = 2
windows with exactly 2 different values: 0..2 0..3 1..2 1..3 2..3 3..4 4..5 4..6 5..6 (9)
at_most(k = 2): l = 0, kinds = 0, total = 0
 r = 0: a[r] = 1 enters, cnt[1] = 1, kinds = 1
    window 0..0: 1 new window(s), total = 1
 r = 1: a[r] = 1 enters, cnt[1] = 2, kinds = 1
    window 0..1: 2 new window(s), total = 3
 r = 2: a[r] = 2 enters, cnt[2] = 1, kinds = 2
    window 0..2: 3 new window(s), total = 6
 r = 3: a[r] = 1 enters, cnt[1] = 3, kinds = 2
    window 0..3: 4 new window(s), total = 10
 r = 4: a[r] = 3 enters, cnt[3] = 1, kinds = 3
    kinds 3 > 2: a[0] = 1 leaves, cnt[1] = 2, kinds = 3, l = 1
    kinds 3 > 2: a[1] = 1 leaves, cnt[1] = 1, kinds = 3, l = 2
    kinds 3 > 2: a[2] = 2 leaves, cnt[2] = 0, kinds = 2, l = 3
    window 3..4: 2 new window(s), total = 12
 r = 5: a[r] = 2 enters, cnt[2] = 1, kinds = 3
    kinds 3 > 2: a[3] = 1 leaves, cnt[1] = 0, kinds = 2, l = 4
    window 4..5: 2 new window(s), total = 14
 r = 6: a[r] = 3 enters, cnt[3] = 2, kinds = 2
    window 4..6: 3 new window(s), total = 17
 at_most(2) = 17
at_most(k = 1): l = 0, kinds = 0, total = 0
 r = 0: a[r] = 1 enters, cnt[1] = 1, kinds = 1
    window 0..0: 1 new window(s), total = 1
 r = 1: a[r] = 1 enters, cnt[1] = 2, kinds = 1
    window 0..1: 2 new window(s), total = 3
 r = 2: a[r] = 2 enters, cnt[2] = 1, kinds = 2
    kinds 2 > 1: a[0] = 1 leaves, cnt[1] = 1, kinds = 2, l = 1
    kinds 2 > 1: a[1] = 1 leaves, cnt[1] = 0, kinds = 1, l = 2
    window 2..2: 1 new window(s), total = 4
 r = 3: a[r] = 1 enters, cnt[1] = 1, kinds = 2
    kinds 2 > 1: a[2] = 2 leaves, cnt[2] = 0, kinds = 1, l = 3
    window 3..3: 1 new window(s), total = 5
 r = 4: a[r] = 3 enters, cnt[3] = 1, kinds = 2
    kinds 2 > 1: a[3] = 1 leaves, cnt[1] = 0, kinds = 1, l = 4
    window 4..4: 1 new window(s), total = 6
 r = 5: a[r] = 2 enters, cnt[2] = 1, kinds = 2
    kinds 2 > 1: a[4] = 3 leaves, cnt[3] = 0, kinds = 1, l = 5
    window 5..5: 1 new window(s), total = 7
 r = 6: a[r] = 3 enters, cnt[3] = 1, kinds = 2
    kinds 2 > 1: a[5] = 2 leaves, cnt[2] = 0, kinds = 1, l = 6
    window 6..6: 1 new window(s), total = 8
 at_most(1) = 8
exactly 2 = 17 - 8 = 9
9 windows
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc992-cost}

**Time.** In one call of at_most the pointer r moves n times and l moves at most n times, since it never passes r + 1. Each move costs a constant amount of work, one count update and one comparison. Clearing the counts costs n + 1 steps. So one call takes at most 3n + 1 steps, and the two calls of exactly_k take Θ(n) time in total. For n = 20000 that is at most 120,002 steps, against 200,010,000 for the brute force.

**Space.** The array cnt has n + 1 counters, so the extra space is Θ(n). If the values lie between 1 and m instead, it is Θ(m).

**Overflow.** The number of windows is at most n(n + 1) / 2. This exceeds the range of a 32-bit int once n reaches 65536, and for n = 100000 it is 5,000,050,000. The type long avoids the problem on machines where long has 64 bits.

**Edge cases.**
- k larger than the number of different values in the array gives 0. For our array, k = 4 gives 0.
- k = 0 is guarded and gives 0.
- An empty array gives 0, and the array 1 with k = 1 gives 1.
- When all values are equal, as in 2 2 2 2, the answer for k = 1 is 10 and for k = 2 it is 0.
- When all values are different, as in 1 2 3 4, the answer for k = 2 is 3, the neighbouring pairs, and for k = 4 it is 1, the whole array.
- On our array, k = 1 gives 8 and k = 3 gives 11.

> [!NOTE] Interview corner
> **What to say aloud.** "Exactly k is hard to keep as a window rule, because for a fixed right end the valid starts form a range with two moving ends. At most k is easy: after the shrink, every start from l to r works, so r - l + 1 windows end at r. I count the windows with at most k values, subtract those with at most k - 1 values, and use a count array indexed by value. That is two linear passes."
>
> **Follow-ups.**
> - Can it be done in one pass? Yes, with two left pointers: one at the smallest start with at most k values and one at the smallest start with at most k - 1 values. The windows ending at r number the difference of the two starts.
> - Values that are not between 1 and n? Use a hash map for the counts, or replace the values by their ranks after sorting, which costs Θ(n log n).
> - Where else does this trick work? Whenever widening a window can never undo the property: exactly k odd numbers, exactly k ones, a sum of exactly S with non-negative values.
> - Why is "at most k values" monotone? Widening a window never removes a value.
> - The longest window with at most k values? The same loop, with best = max(r - l + 1) in place of total += r - l + 1.
>
> **Classic mistakes.**
> - Shrinking while kinds >= k. This removes windows that have exactly k values, and for k = 0 the loop never stops.
> - Subtracting at most k instead of at most k - 1, which gives 0 every time.
> - Using a seen[] flag instead of counts. A flag cannot tell when a value has left the window, so kinds never goes down.
> - Forgetting the guard for k < 1.
> - Not clearing cnt before the second pass.
> - Counting r - l instead of r - l + 1 in at_most. In exactly_k the two errors cancel, so test at_most on its own as well.

<Quiz id="q3" />

## The difference of two counts {#difference}

For a fixed right end, the starts with at most k values form one range that always ends at r, so one left pointer finds it and r - l + 1 windows are counted. The starts with exactly k values form a range with two moving ends, so the problem becomes two easy counts and a subtraction. Our array has 17 windows with at most 2 values and 8 with at most 1 value, which leaves 9.

As an exercise, count the windows with exactly k odd numbers in an array with the same two passes, and then test your at_most function on its own against a brute force as well as the difference.

<Quiz id="q4" />
