---
title: "Sliding Window, Round 2, 10: Longest Ones After Deleting One"
slug: "sliding-window-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Longest run of 1s left after deleting exactly one element of a 0/1 array, solved with a sliding window that holds at most one 0, in linear time and constant space."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 211
teaches: [lc1493-longest-subarray-of-1s-after-deleting-one-element]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, sliding-window-problems-9]
merged_from: []
---

A sliding window is a run of neighbouring cells $a[lo..hi]$ whose two ends only move to the right. The chapter on [fixed-size windows](/array-problem-patterns#fixed-window) updates a window of constant length by adding the cell that enters and removing the cell that leaves. The chapter on [variable-size windows](/array-problem-patterns#variable-window) lets the right end grow the window and moves the left end forward while a rule is broken. Each cell enters the window once and leaves it once, so the work is proportional to $n$.

The direct ancestor of this chapter is the [longest run of 1s after k flips](/sliding-window-problems-3#lc1004), where the window may hold at most $k$ zeros and the answer is the window length. Here $k$ is 1, and one element must be deleted, which changes the answer by exactly one. This chapter has one problem, a medium one.

## Longest run of 1s after one deletion {#lc1493}

Practise it on LeetCode: 1493. Longest Subarray of 1's After Deleting One Element.

An array holds only 0s and 1s. We must delete exactly one element, any one we like. After the deletion the neighbours close up, and we want the length of the longest run of 1s in what is left. If no 1 is left, the answer is 0.

Our example is the array 1, 1, 0, 1, 1, 1, 0, 1, 1, 1 with $n = 10$ elements and two zeros, at indices 2 and 6. Deleting the 0 at index 6 gives 1, 1, 0, 1, 1, 1, 1, 1, 1, and the last six elements form a run of 6. Deleting the 0 at index 2 gives 1, 1, 1, 1, 1, 0, 1, 1, 1, whose longest run is only 5. The zero at index 6 is the better choice because the runs on its two sides have lengths 3 and 3, which add up to more than the 2 and 3 around the zero at index 2. The answer is 6.

Before reading on, consider the array 1, 1, 1, 1. There is no zero to delete, yet one element must still go, so the answer is 3.

### Brute force {#lc1493-brute}

Try every index $d$ as the deleted element. For each $d$, scan the array once, skip index $d$, and measure the longest run of 1s among the other elements. There are $n$ choices of $d$ and each scan visits $n$ elements, so the cost is $n \times n = \Theta(n^2)$. For $n$ = 100000, a usual limit, that is 10 billion steps.

The scan after deleting $d$ differs from the scan after deleting $d + 1$ only near those two indices, so the brute force repeats almost all of its work $n$ times.

<details><summary>Brute force program</summary>

```c title="ones_del_brute.c"
#include <stdio.h>

/* Try every index d as the deleted one: scan the
   array skipping d and measure the longest run
   of 1s. n indices times a scan of n: n squared. */
int ones_del_brute(const int a[], int n)
{
    int d, i, run, best = 0;
    for (d = 0; d < n; d++) {
        run = 0;
        for (i = 0; i < n; i++) {
            if (i == d)
                continue;           /* skipped */
            if (a[i] == 1) {
                run++;
                if (run > best)
                    best = run;
            } else
                run = 0;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 1, 1, 0, 1, 1, 1};
    int n = (int)(sizeof a / sizeof a[0]);
    printf("longest run after one deletion: %d\n", ones_del_brute(a, n));
    return 0;
}
```

```text output-of="ones_del_brute.c"
longest run after one deletion: 6
```

</details>

### The key observation {#lc1493-idea}

Deleting an element helps only when it is a 0 that sits between 1s, because then the two runs beside it join. Deleting a 1 never makes a run longer. This suggests asking which window can be repaired by a single deletion. A window with no 0 or with exactly one 0 can: delete the 0, and every other element of the window is a 1. A window with two 0s cannot, because one deletion leaves the other 0 inside.

So the answer is the longest window that contains at most one 0, minus 1. The minus 1 is there because the deleted element belongs to the window but is not one of the 1s that remain. This is the variable window of the earlier chapters. The right end $hi$ enters and a counter `zeros` counts the 0s inside. While `zeros` is above 1, the left end $lo$ leaves. After each step the candidate answer is the window length minus 1, which is $hi - lo$.

The minus 1 also handles an array of only 1s without a special case. The window is the whole array, it holds no 0, and the answer is $n - 1$, which is correct because one element has to go.

<Quiz id="q1" />

### The solution in C {#lc1493-code}

The function keeps four integers: `lo` and `hi` for the window, `zeros` for the number of 0s inside it, and `best` for the answer so far. The loop variable `hi` is the right end. The first `if` lets `a[hi]` enter the window and counts it when it is a 0.

The `while` loop repairs the window. Because `zeros` can rise by at most 1 per step, an `if` would be enough here, but the `while` is the general shape of the pattern and works for any limit. Each pass removes `a[lo]` from the window: when that element is a 0, `zeros` goes down, and in every case `lo` moves right. The loop stops as soon as one 0 has left, so `lo` never passes `hi`.

The last test records the candidate. The window $a[lo..hi]$ has length $hi - lo + 1$, and one element of it is deleted, so $hi - lo$ elements remain.

```c id="lc1493-core"
int ones_del(const int a[], int n)
{
    int lo = 0, hi, zeros = 0, best = 0;
    for (hi = 0; hi < n; hi++) {
        if (a[hi] == 0)
            zeros++;
        /* 2 zeros in the window: shrink */
        while (zeros > 1) {
            if (a[lo] == 0)
                zeros--;
            lo++;
        }
        /* length - 1 = ones that stay */
        if (hi - lo > best)
            best = hi - lo;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="ones_del.c"
#include <stdio.h>

/* a[] holds only 0s and 1s. Delete exactly
   one element: return the longest run of
   1s that can remain (0 if none). */
int ones_del(const int a[], int n)
{
    int lo = 0, hi, zeros = 0, best = 0;
    for (hi = 0; hi < n; hi++) {
        if (a[hi] == 0)
            zeros++;
        /* 2 zeros in the window: shrink */
        while (zeros > 1) {
            if (a[lo] == 0)
                zeros--;
            lo++;
        }
        /* length - 1 = ones that stay */
        if (hi - lo > best)
            best = hi - lo;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 1, 1, 0, 1, 1, 1};
    int n = (int)(sizeof a / sizeof a[0]);
    printf("longest run after one deletion: %d\n", ones_del(a, n));
    return 0;
}
```

</details>

```text id="lc1493-out" output-of="ones_del.c"
longest run after one deletion: 6
```

<SeeLink src="verify/see/ones_del.c" output="lc1493-out" label="Step through this in See" />

### Trace on our example {#lc1493-trace}

The trace shows the state after each step on our example.

For hi = 0 and hi = 1 the elements are 1s, `zeros` stays 0, and the candidates are 0 and 1. At hi = 2 the first 0 enters and `zeros` becomes 1. The window $a[0..2]$ has length 3, so the candidate is 2. This is allowed, since one 0 can be deleted. For hi = 3, 4 and 5 the window grows to $a[0..5]$ of length 6, and `best` rises to 5, which is the run we get by deleting the 0 at index 2.

At hi = 6 the second 0 enters and `zeros` becomes 2, which is too many. The left end moves three times. The elements at indices 0 and 1 are 1s, so they leave without changing `zeros`. The element at index 2 is a 0, so when it leaves `zeros` drops to 1 and `lo` stops at 3. The window is $a[3..6]$ of length 4, with candidate 3, and `best` stays 5.

Then hi = 7 and hi = 8 give candidates 4 and 5, which do not beat 5. At hi = 9 the window is $a[3..9]$ of length 7 and the candidate is 6. This is the new best, and the deleted element is the 0 at index 6. The answer is 6, the same as the brute force.

<details><summary>Trace of the run</summary>

```text id="lc1493-trace" output-of="trace_ones_del.c"
a = 1 1 0 1 1 1 0 1 1 1   (n = 10)
start: lo = 0, zeros = 0, best = 0
hi = 0, a[hi] = 1 enters: zeros = 0
  window [0..0], length 1, minus 1 = 0, best stays 0
hi = 1, a[hi] = 1 enters: zeros = 0
  window [0..1], length 2, minus 1 = 1, new best 1
hi = 2, a[hi] = 0 enters: zeros = 1
  window [0..2], length 3, minus 1 = 2, new best 2
hi = 3, a[hi] = 1 enters: zeros = 1
  window [0..3], length 4, minus 1 = 3, new best 3
hi = 4, a[hi] = 1 enters: zeros = 1
  window [0..4], length 5, minus 1 = 4, new best 4
hi = 5, a[hi] = 1 enters: zeros = 1
  window [0..5], length 6, minus 1 = 5, new best 5
hi = 6, a[hi] = 0 enters: zeros = 2 (too many)
  shrink: a[0] = 1 leaves, lo = 1, zeros = 2
  shrink: a[1] = 1 leaves, lo = 2, zeros = 2
  shrink: a[2] = 0 leaves, lo = 3, zeros = 1
  window [3..6], length 4, minus 1 = 3, best stays 5
hi = 7, a[hi] = 1 enters: zeros = 1
  window [3..7], length 5, minus 1 = 4, best stays 5
hi = 8, a[hi] = 1 enters: zeros = 1
  window [3..8], length 6, minus 1 = 5, best stays 5
hi = 9, a[hi] = 1 enters: zeros = 1
  window [3..9], length 7, minus 1 = 6, new best 6
answer 6
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc1493-cost}

The right end `hi` moves exactly $n$ times. The left end `lo` only moves right and never passes `hi`, so it moves at most $n$ times in total. Each move costs a constant amount of work, so the time is at most about $2n$ moves, which is $\Theta(n)$. The extra memory is `lo`, `hi`, `zeros` and `best`, so the space is $\Theta(1)$. For $n$ = 100000 that is at most 200000 moves, against 10 billion steps for the brute force.

Edge cases follow from the formula:

- An empty array never enters the loop and returns 0.
- A single element returns 0, whether it is a 0 or a 1, because that element has to be deleted and nothing is left.
- An array of only 1s, such as 1, 1, 1, 1, returns $n - 1$, which is 3.
- An array of only 0s, such as 0, 0, 0, returns 0, since no window with at most one 0 contains a 1.
- Two 0s side by side, as in 1, 1, 0, 0, 1, 1, give 2. One deletion leaves the other 0 in place, so the runs never join.
- The array 1, 0, 1 gives 2, because deleting the 0 joins both sides.
- Zeros at the ends, as in 0, 1, 1, 0, give 2. Deleting either 0 keeps the run of 2.

Only indices and small counters are compared, so nothing can overflow.

> [!NOTE] Interview corner
> **What to say aloud.** I keep the longest window with at most one 0, and the answer is its length minus 1, because exactly one element must be deleted. The right end enters and counts zeros, and the left end leaves while there are two. This takes $O(n)$ time and $O(1)$ space, and the minus 1 covers an array of only 1s.
>
> **Follow-ups.** For at most $k$ deletions, allow `zeros <= k` and return the window length minus the zeros inside it. If deletion is optional, this is the flips problem with $k = 1$ and the answer is the window length. To report which index to delete, take the first 0 in the best window, or any index when the window has no 0. If the elements arrive one at a time, remember the index of the last 0: when a new 0 arrives, the left end becomes that index plus 1, and the memory stays constant.
>
> **Classic mistakes.** Returning the window length gives 4 for 1, 1, 1, 1, which is impossible after a deletion. Treating the all-1s array as a special case is easy to get wrong for $n = 1$. Forgetting to lower `zeros` when the leaving element is a 0 makes the window shrink too far. Using `zeros > 0` as the shrink test forbids every 0 and finds the plain longest run instead.

<Quiz id="q3" />

## One deletion is a window with one 0 {#summary}

A deletion that must happen turns the question into a window question: find the longest window with at most one 0, and report its length minus 1. The right end brings in one element at a time, the left end moves while two 0s are inside, and one pass of $\Theta(n)$ replaces the $\Theta(n^2)$ search over deleted indices.

As practice, change the problem a little and check each version against the brute force on random arrays. Allow at most $k$ deletions. Report the index to delete. Write the version that remembers only the index of the last 0.

<Quiz id="q4" />
