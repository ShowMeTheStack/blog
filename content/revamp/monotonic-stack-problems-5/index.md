---
title: "Monotonic Stack, Round 2, 5: Widest Ramp"
slug: "monotonic-stack-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the widest pair of positions i < j with a[i] <= a[j] in linear time, using a stack of candidate left ends that is built from the left and emptied from the right."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 235
teaches: [lc962-maximum-width-ramp]
mentions: [sliding-window-maximum]
prerequisites: [dsa-queues, monotonic-stack-and-queue, monotonic-stack-problems-4]
merged_from: []
---

A monotonic stack keeps only the elements that can still matter, ordered so that each newcomer removes the ones it makes useless. The [invariant](/monotonic-stack-and-queue#invariant) of the stack and the argument that [each index is pushed once and popped once](/monotonic-stack-and-queue#amortized) give a total cost proportional to the length of the array. The [previous chapter](/monotonic-stack-problems-4) used the nearest smaller value on both sides to count subarrays.

This chapter has one problem with a twist. The stack is built completely in a first pass from the left end, and a second pass from the right end empties it. The problem is the widest ramp in an array.

## Widest ramp in an array {#lc962}

Practise it on LeetCode: 962. Maximum Width Ramp.

An array `a` holds `n` whole numbers, which may be negative and may repeat. A ramp is a pair of positions `i < j` whose values do not fall, that is `a[i] <= a[j]`. The width of the ramp is `j - i`. The task is to return the width of the widest ramp, or 0 when every later value is smaller than every earlier one and no ramp exists.

Our example is `a = {7, 2, 9, 3, 1, 8, 4, 6}` at positions 0 to 7. The answer is 6, from position 1 (value 2) to position 7 (value 6), because 2 <= 6. Two tempting pairs do not win. Positions 0 and 7 would give width 7, but 7 <= 6 is false. The largest value, 9 at position 2, pairs only with position 0 for width 2, and the 8 at position 5 pairs with position 0 for width 5, which is still narrower than 6.

Before reading on, ask whether the left end of the widest ramp can be a position that has an equal or smaller value somewhere before it.

### Brute force {#lc962-brute}

The direct method tries every pair `i < j`, keeps those with `a[i] <= a[j]` and remembers the largest `j - i`. There are n(n - 1)/2 pairs. For n = 50,000 that is about 1.25 billion comparisons, which is too slow for an interview limit, and it grows with the square of the length.

<details><summary>Brute force program</summary>

```c title="widest_ramp_brute.c"
#include <stdio.h>

/* Brute force: try every pair i < j and keep the widest
   one with a[i] <= a[j]. n(n - 1) / 2 pairs. */
int widest_ramp_brute(const int a[], int n)
{
    int i, j, best = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (a[i] <= a[j] && j - i > best)
                best = j - i;
    return best;
}

int main(void)
{
    int a[] = {7, 2, 9, 3, 1, 8, 4, 6};
    printf("widest ramp: %d\n", widest_ramp_brute(a, 8));
    return 0;
}
```

```text output-of="widest_ramp_brute.c"
widest ramp: 6
```

</details>

### The key observation {#lc962-idea}

Suppose some position `p < i` has `a[p] <= a[i]`. Then `p` pairs with every `j` that `i` pairs with, because `a[p] <= a[i] <= a[j]`, and the pair `(p, j)` is wider than `(i, j)`. So position `i` can never be the left end of the widest ramp. The only possible left ends are the positions whose value is smaller than every value before them, the new minimums met while reading from the left.

In our example these are 7 at position 0, 2 at position 1 and 1 at position 4. Their values fall from left to right, so they are exactly the contents of a monotonic stack with the smallest value on top.

For the right end, walk `j` from the last position towards the first. While the top of the stack pairs with `j` (its value is at most `a[j]`), pop it and record `j - top`. This `j` is the farthest right end that left end will ever have, because every position visited later is further left. If the top does not pair with `j`, nothing below it does either, since the values below are larger. So each candidate is popped at the first `j` that accepts it, and that is its best partner.

<Quiz id="q1" />

### The solution in C {#lc962-code}

The stack stores positions, because the width needs `j - i`, and the comparisons read the values through them. The code has two loops. The first builds the stack of left ends. The second walks `j` from the right and pops.

Four details of the code carry the argument. The first pass pushes position `i` only when `a[i]` is strictly smaller than the value at the top, so equal values are skipped: the earlier of two equal positions is the better left end. The second loop stops as soon as the stack is empty, since no left end remains to be paired. The inner `while` is a loop and not an `if` because several left ends can be accepted by the same `j`. When `j` reaches the position of the top itself, `a[top] <= a[top]` holds and the pop gives width 0, so the width is never negative.

```c id="lc962-core"
#define MAXN 100

/* A ramp is a pair of positions i < j with a[i] <= a[j];
   its width is j - i. Returns the width of the widest
   ramp, or 0 when there is none.
   Pass 1 keeps the candidate left ends on a stack: the
   positions whose value is smaller than every value
   before them (bottom to top the values fall).
   Pass 2 walks j from the right end: every left end on
   the stack that pairs with this j is popped, because
   this j is the farthest right end it will ever get. */
int widest_ramp(const int a[], int n)
{
    int st[MAXN];
    int top = 0, i, j, best = 0;
    for (i = 0; i < n; i++)
        if (top == 0 || a[i] < a[st[top - 1]])
            st[top++] = i;
    for (j = n - 1; j >= 0 && top > 0; j--)
        while (top > 0 && a[st[top - 1]] <= a[j]) {
            int w = j - st[--top];
            if (w > best)
                best = w;
        }
    return best;
}
```

<details><summary>Full program</summary>

```c title="widest_ramp.c"
#include <stdio.h>

#define MAXN 100

/* A ramp is a pair of positions i < j with a[i] <= a[j];
   its width is j - i. Returns the width of the widest
   ramp, or 0 when there is none.
   Pass 1 keeps the candidate left ends on a stack: the
   positions whose value is smaller than every value
   before them (bottom to top the values fall).
   Pass 2 walks j from the right end: every left end on
   the stack that pairs with this j is popped, because
   this j is the farthest right end it will ever get. */
int widest_ramp(const int a[], int n)
{
    int st[MAXN];
    int top = 0, i, j, best = 0;
    for (i = 0; i < n; i++)
        if (top == 0 || a[i] < a[st[top - 1]])
            st[top++] = i;
    for (j = n - 1; j >= 0 && top > 0; j--)
        while (top > 0 && a[st[top - 1]] <= a[j]) {
            int w = j - st[--top];
            if (w > best)
                best = w;
        }
    return best;
}

int main(void)
{
    int a[] = {7, 2, 9, 3, 1, 8, 4, 6};
    printf("widest ramp: %d\n", widest_ramp(a, 8));
    return 0;
}
```

</details>

```text id="lc962-out" output-of="widest_ramp.c"
widest ramp: 6
```

<SeeLink src="verify/see/widest_ramp.c" output="lc962-out" label="Step through this in See" />

### Trace on our example {#lc962-trace}

The first pass finds three left ends: positions 0, 1 and 4, with values 7, 2 and 1. Every other position has some smaller or equal value before it and is skipped, which the trace explains line by line. The stack therefore ends as `[0 1 4]` with the value 1 on top.

The second pass starts at `j = 7` where `a[7] = 6`. The top is position 4 with value 1, and 1 <= 6, so it is popped with width 7 - 4 = 3. The next top is position 1 with value 2, and 2 <= 6, so it is popped with width 7 - 1 = 6, and the best width becomes 6. The next top is position 0 with value 7, and 7 > 6, so the loop stops with only position 0 left.

At `j = 6` the value is 4 and 7 > 4, so nothing happens. At `j = 5` the value is 8 and 7 <= 8, so position 0 is popped with width 5 - 0 = 5. That does not beat 6, and the stack is now empty. The loop over `j` ends there, and positions 4 down to 0 are never visited as right ends. The function returns 6, matching the brute force.

<details><summary>Trace of the run</summary>

```text id="lc962-trace" output-of="widest_ramp_trace.c"
pass 1: candidate left ends (smaller than everything before)
i=0 a[i]=7: stack empty, push 0, stack=[0] values=[7] top=1
i=1 a[i]=2: 2 < 7, push 1, stack=[0 1] values=[7 2] top=2
i=2 a[i]=9: 9 >= 2, skip (position 1 is a better left end)
i=3 a[i]=3: 3 >= 2, skip (position 1 is a better left end)
i=4 a[i]=1: 1 < 2, push 4, stack=[0 1 4] values=[7 2 1] top=3
i=5 a[i]=8: 8 >= 1, skip (position 4 is a better left end)
i=6 a[i]=4: 4 >= 1, skip (position 4 is a better left end)
i=7 a[i]=6: 6 >= 1, skip (position 4 is a better left end)
pass 2: j from the right end, best=0
j=7 a[j]=6: a[4]=1 <= 6: pop 4, width 7 - 4 = 3, best = 3; a[1]=2 <= 6: pop 1, width 7 - 1 = 6, best = 6; a[0]=7 > 6: stop, stack=[0] values=[7] top=1
j=6 a[j]=4: a[0]=7 > 4: stop, stack=[0] values=[7] top=1
j=5 a[j]=8: a[0]=7 <= 8: pop 0, width 5 - 0 = 5, best stays 6; stack empty, stack=[] values=[] top=0
return best = 6
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc962-cost}

**Time.** The first pass takes n steps, each with one comparison and at most one push. In the second pass every position is popped at most once, so there are at most n pops in all, and every `j` adds at most one failing comparison. The total is at most about 3n steps, so the time is linear. The brute force needs n(n - 1)/2 comparisons for the same input.

**Space.** The stack is the only extra storage. On a strictly falling array every position is a new minimum and goes on the stack, so the space is proportional to n.

**Edge cases.**

- An empty array and a single element give 0, because no pair exists.
- Two elements give 1 when `a[0] <= a[1]` and 0 otherwise.
- When all values are equal, equal values count as a ramp, so an array of four 6s gives 3, the full width n - 1. This is the reason for `<=` in the second pass.
- A rising array gives n - 1, since only position 0 reaches the stack. A falling array gives 0, since every position is on the stack and each pops itself with width 0.
- Negative values need no special care, because values are only compared. The array `{-3, -8, -1, -8, -5}` gives 3, from position 1 to position 4.
- Repeated values are fine. The array `{9, 1, 1, 9}` gives 3, from position 1 to position 3, since 1 <= 9. The second 1 is skipped in the first pass because the first 1 is the better left end.
- Large values cannot overflow, because they are only compared and never added. The array `{0, 1000000000, -1000000000, 0}` gives 3, from position 0 to position 3.

> [!NOTE] Interview corner
> **What to say aloud.** Start with the brute force over all pairs and its square cost. Then state the observation: a left end with an equal or smaller value before it is dominated, so the candidates are the new minimums from the left, and their values fall, so they form a stack. Say that the second pass walks `j` from the right, pops every candidate that pairs with `j` and records the width, because this `j` is the farthest partner that candidate can get. Finish with each position pushed once and popped once, so the time and the space are linear, and walk through the example.
>
> **Usual follow-ups.**
> - Is there another linear method? Yes. Build an array `rmax` where `rmax[j]` is the largest value at positions `j` and later. Then move two indices `i` and `j` to the right: while `a[i] <= rmax[j]` advance `j`, otherwise advance `i`, and record `j - i` along the way.
> - Is there an n log n method? Sort the positions by value, breaking ties by position, and walk that order while remembering the smallest position seen so far. The width of each position against that smallest position is a candidate. Binary search on the falling stack for each `j` also works.
> - What if equal values must not count? Use `<` in the second pass.
> - How do I return the two positions? Save them at the pop that improves `best`.
>
> **Classic mistakes.**
> - Pushing every position in the first pass. The answer stays correct, but the stack grows for nothing and the key observation is hidden.
> - Walking `j` from the left in the second pass. The first `j` that pairs is then the nearest partner and not the farthest.
> - Leaving the `while` after one pop. Several left ends can share one `j`: in our example `j = 7` pops positions 4 and 1.
> - Using `<` instead of `<=` in the second pass when equal values count. Arrays with ties then give answers that are too small.

<Quiz id="q3" />
<Quiz id="q4" />

## Two passes, one stack {#close}

The widest ramp uses a monotonic stack in a different order from the earlier problems. The left-to-right pass keeps only the positions whose value is smaller than everything before them, because any other position has a better left end earlier in the array. The right-to-left pass pops each of these candidates at the first `j` that accepts it, which is the farthest partner it will ever have. Every position is pushed once and popped at most once, so the answer comes in linear time with a stack of at most n positions.

The next chapter keeps the same push and pop discipline with a stack of rising bars, to find the largest rectangle under a bar chart.
