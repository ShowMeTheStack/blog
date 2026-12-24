---
title: "Sliding Window 1: Best Average of a Fixed Window, Duplicates Within a Distance and More"
slug: "sliding-window-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three easy sliding-window problems: the best total over k days in a row, two equal ids within a distance of k positions and the longest run of 1s, each solved in one pass."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 34
teaches: [lc643-maximum-average-subarray-i, lc219-contains-duplicate-ii, lc485-max-consecutive-ones]
mentions: [remove-duplicates-sorted, sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns]
merged_from: []
---

A sliding window is a run of neighbouring cells $a[lo..hi]$ that moves along the array. The chapter on [fixed-size windows](/array-problem-patterns#fixed-window) shows how a window of length $k$ is updated by adding the cell that enters and removing the cell that leaves. The chapter on [variable-size windows](/array-problem-patterns#variable-window) lets the window grow on the right and shrink on the left while a rule is broken. In both kinds the two ends only move forward, so the total number of moves is proportional to $n$, and each cell enters the window once and leaves it once.

## How to recognise this pattern {#recognise}

Four signals suggest a sliding window.

- The answer is a run of neighbouring cells, such as the best stretch of days, or a pair of positions that lie close together.
- The window can be summarised by a value that changes in constant time when one cell enters and one cell leaves: a sum, a count for each value, or a single counter.
- The window has a fixed size, or it obeys a rule that only gets harder to satisfy as the window grows, so that a violated rule is repaired by moving the left end forward.
- Trying every window from scratch would cost about $n^2$ steps, which is too slow for large $n$.

Some problems look similar and need other tools. A subsequence does not have to consist of neighbouring cells. A sum of exactly $k$ in an array with negative values breaks the rule that growing the window only moves in one direction. A pair with a given sum in a sorted array is handled by two pointers that start at opposite ends.

This chapter has three easy problems: the best total over $k$ days in a row, two equal ids within a distance of $k$ positions, and the longest run of 1s. Their window summaries are a sum, a count array and a single counter.

## The best stretch of k days {#lc643}

Practise it on LeetCode: 643. Maximum Average Subarray I.

A shop writes down its profit for each of `n` days, and a profit may be negative. Given the profits and a number `k` that is at least 1 and at most `n`, find the largest total profit over any `k` days in a row. The average of that best stretch is its total divided by `k`. Totals are small enough to fit in an `int`.

Our example has the eight profits 4, -2, 7, 3, -8, 9, 6, -1 and `k` = 3. There are six windows of three days, with totals 9, 8, 2, 4, 7 and 14. The largest total is 14, from the three days that start at day 5 (counting from day 0), and the average is 14/3, which prints as 4.67.

### Brute force {#lc643-brute}

For every start position, add the `k` values from scratch and keep the largest total. A window can start at any of `n - k + 1` positions and each costs `k` additions, so our example needs 6 windows times 3 additions, which is 18 additions. The product $(n-k+1)k$ is largest when `k` is about $n/2$, where it is about $n^2/4$, so the cost is $\Theta(n^2)$. For `n` = 100000 and `k` = 50000 that is 50001 windows of 50000 additions each, about 2.5 billion additions. The program below gives the same answer on our example. It starts `best` from the first window, because starting from 0 would be wrong when every total is negative.

<details><summary>Brute force program</summary>

```c title="best_window_brute.c"
#include <stdio.h>

/* Brute force: adds up every group of k values from scratch. */
int best_window_brute(const int a[], int n, int k)
{
    int start, j, s, best = 0;
    for (start = 0; start + k <= n; start++) {
        s = 0;
        for (j = 0; j < k; j++)
            s += a[start + j];
        if (start == 0 || s > best)
            best = s;
    }
    return best;
}

int main(void)
{
    int a[] = {4, -2, 7, 3, -8, 9, 6, -1};
    int best = best_window_brute(a, 8, 3);
    printf("best sum %d, average %.2f\n", best, (double)best / 3);
    return 0;
}
```

```text output-of="best_window_brute.c"
best sum 14, average 4.67
```

</details>

### The key observation {#lc643-idea}

Two neighbouring windows share `k - 1` cells. The next window is the old one with one cell added on the right and one cell removed on the left, so the new total is the old total plus `a[i]` minus `a[i - k]`. The first window is added up once, and every later window costs one addition and one subtraction. In an interview the sentence to say is: neighbouring windows differ by one cell in and one cell out, so I update the sum instead of recomputing it.

### The solution in C {#lc643-code}

The first loop adds the first `k` values into `s` and the best total starts as that window. The second loop starts at `i = k`. When the window moves so that `a[i]` is its last cell, the cell that falls out is `a[i - k]`, because the previous window covered `a[i - k]` up to `a[i - 1]`. The line `s += a[i] - a[i - k]` makes both changes at once. The function returns the best total as an exact integer, and `main` divides by `k` as a `double` only when printing, so no fraction is lost along the way.

```c title="best_window.c"
#include <stdio.h>

/* Largest sum of any k consecutive values of a[0..n-1]. Needs 1 <= k <= n.
   Values are small enough that every sum fits in an int. */
int best_window(const int a[], int n, int k)
{
    int s = 0, best, i;
    for (i = 0; i < k; i++)
        s += a[i];
    best = s;
    for (i = k; i < n; i++) {
        s += a[i] - a[i - k];
        if (s > best)
            best = s;
    }
    return best;
}

int main(void)
{
    int a[] = {4, -2, 7, 3, -8, 9, 6, -1};
    int best = best_window(a, 8, 3);
    printf("best sum %d, average %.2f\n", best, (double)best / 3);
    return 0;
}
```

```text id="lc643-out" output-of="best_window.c"
best sum 14, average 4.67
```

<SeeLink src="verify/see/best_window.c" output="lc643-out" label="Step through this in See" />

### Trace on our example {#lc643-trace}

The first window holds 4, -2 and 7, so `s` starts at 9 and `best` at 9. At `i` = 3 the value 3 enters and 4 leaves, which makes `s` = 8, below the best. At `i` = 4 the value -8 enters and -2 leaves, so `s` drops to 2. At `i` = 5 the value 9 enters and 7 leaves, giving 4. At `i` = 6 the value 6 enters and 3 leaves, giving 7. At `i` = 7 the value -1 enters and -8 leaves, which lifts `s` to 14. This beats 9, so `best` becomes 14. The six totals 9, 8, 2, 4, 7 and 14 match the list of windows made by hand above, and 14/3 gives the average 4.67.

<details><summary>Trace of the run</summary>

```text id="lc643-trace" output-of="best_window_trace.c"
start: first 3 values sum s = 9, best = 9
i = 3: add a[3] = 3, drop a[0] = 4
        s = 8, best = 9
i = 4: add a[4] = -8, drop a[1] = -2
        s = 2, best = 9
i = 5: add a[5] = 9, drop a[2] = 7
        s = 4, best = 9
i = 6: add a[6] = 6, drop a[3] = 3
        s = 7, best = 9
i = 7: add a[7] = -1, drop a[4] = -8
        s = 14, best = 14
best sum 14, average 4.67
```

</details>

### Cost and edge cases {#lc643-cost}

The first loop runs `k` times. The second loop runs `n - k` times and does one addition and one subtraction each time. In total that is $k + 2(n - k) = 2n - k$ operations, which is below $2n$, so the time is $\Theta(n)$ whatever the value of `k`. The extra space is $\Theta(1)$: the variables `s`, `best` and `i`. For `n` = 100000 this is about 200000 operations, against about 2.5 billion for the brute force.

Edge cases: when `k` equals 1 every value is its own window. When `k` equals `n` there is one window and the second loop does not run. When all values are negative, as in -4, -9, -2, -7 with `k` = 1, the answer is -2, which is why `best` starts from the first window and not from 0. When all values are equal, every window has the same total. The statement needs `k` between 1 and `n`, so a caller should check that first: with `k` = 0 or `k` larger than `n` the loops read the wrong cells. Totals stay below 100000000 here, because every value has magnitude at most 10000 and `n` is at most 10000. With larger values, keep `s` in a `long`.

> [!NOTE] Interview corner
> **What to say aloud.** Adding every window from scratch costs about `k` times `n`. Neighbouring windows share `k - 1` cells, so I add the cell that enters and subtract the cell that leaves. I keep the best sum as an exact integer and divide by `k` once at the end. The time is $O(n)$ and the space is $O(1)$.
>
> **Follow-ups.** To report where the best window starts, store `i - k + 1` whenever `best` improves. If the numbers arrive one at a time, keep the last `k` values in a circular buffer, so that the value that leaves is still available. If many queries ask for sums of different ranges, a table of running totals answers each one in constant time.
>
> **Classic mistakes.** Starting `best` at 0 gives a wrong answer when every window is negative. Using `a[i - k + 1]` for the leaving cell is an off-by-one slip. Dividing in integers loses the fraction, and comparing averages at every step is slower than comparing sums.

<Quiz id="q1" />

## A repeat within distance k {#lc219}

Practise it on LeetCode: 219. Contains Duplicate II.

A scanner logs `n` product ids, one per cell, and every id is a number from 0 to 999. Given the log and a distance `k` of at least 0, are there two equal ids at positions `i < j` with `j - i` at most `k`? The task is to report the position of the later copy of the first such repeat, or -1 when no two equal ids are that close.

Our example is the log 7, 2, 5, 7, 1, 5, 1 with `k` = 2. The equal pairs are the 7s at positions 0 and 3 (distance 3), the 5s at positions 2 and 5 (distance 3) and the 1s at positions 4 and 6 (distance 2). Only the 1s are close enough, so the answer is position 6, and `main` then scans back to find the partner at position 4.

### Brute force {#lc219-brute}

For every position `j`, look at the `k` cells before it, from `a[j - 1]` down to `a[j - k]`, and stop at the first equal one. When nothing is found that is about `n` times `k` comparisons, and when `k` is at least `n` every pair is compared, which is $n(n-1)/2$ comparisons. On our example the positions 0 to 6 need 0, 1, 2, 2, 2, 2 and 2 comparisons, which is 11 in total, and the last two find the hit. For `n` = 100000 and `k` = 50000 the count is about 3.75 billion.

<details><summary>Brute force program</summary>

```c title="near_repeat_brute.c"
#include <stdio.h>

/* Brute force: for every position j, look at the k cells before it. */
int near_repeat_brute(const int a[], int n, int k)
{
    int i, j;
    for (j = 0; j < n; j++)
        for (i = j - 1; i >= 0 && i >= j - k; i--)
            if (a[i] == a[j])
                return j;
    return -1;
}

int main(void)
{
    int a[] = {7, 2, 5, 7, 1, 5, 1};
    int q = near_repeat_brute(a, 7, 2), p;
    if (q < 0) {
        printf("no repeat within distance 2\n");
        return 0;
    }
    p = q - 1;
    while (a[p] != a[q])
        p--;
    printf("repeat within distance 2: a[%d] = a[%d] = %d\n", p, q, a[q]);
    return 0;
}
```

```text output-of="near_repeat_brute.c"
repeat within distance 2: a[4] = a[6] = 1
```

</details>

### The key observation {#lc219-idea}

Two positions that are at most `k` apart always lie inside one window of `k + 1` neighbouring cells. So slide a window of `k + 1` cells and keep a count of how many times each id occurs inside it. When the new cell has an id whose count is already above 0, an equal id lies within distance `k`, and the pair is found. Each step costs one decrement for the cell that leaves, one test and one increment for the cell that enters. The sentence to say is: positions at most `k` apart share a window of `k + 1` cells, so I count the ids in that window.

### The solution in C {#lc219-code}

The array `count[1000]` starts as all zeros, one counter for each possible id. The window that ends at `right` covers `a[right - k]` up to `a[right]`, which is `k + 1` cells. Before the cell `right` is tested, the window of the previous step is shortened by one cell on the left, and that cell is `a[right - k - 1]`. It exists only when `right > k`, which explains the `if`. The order of the three actions matters. The cell that leaves is removed first, so that a copy which is already too far away cannot cause a false hit. Then the new id is tested, and only if the test fails is it added to the counts. The full program below also finds the partner position for printing.

```c id="lc219-core"
int near_repeat(const int a[], int n, int k)
{
    int count[1000] = {0};
    int right;
    for (right = 0; right < n; right++) {
        if (right > k)
            count[a[right - k - 1]]--;
        if (count[a[right]] > 0)
            return right;
        count[a[right]]++;
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="near_repeat.c"
#include <stdio.h>

/* Values are between 0 and 999. Returns the first position whose value also
   occurs at most k cells before it, or -1 when no 2 equal values are that close. */
int near_repeat(const int a[], int n, int k)
{
    int count[1000] = {0};
    int right;
    for (right = 0; right < n; right++) {
        if (right > k)
            count[a[right - k - 1]]--;
        if (count[a[right]] > 0)
            return right;
        count[a[right]]++;
    }
    return -1;
}

int main(void)
{
    int a[] = {7, 2, 5, 7, 1, 5, 1};
    int q = near_repeat(a, 7, 2), p;
    if (q < 0) {
        printf("no repeat within distance 2\n");
        return 0;
    }
    p = q - 1;
    while (a[p] != a[q])
        p--;
    printf("repeat within distance 2: a[%d] = a[%d] = %d\n", p, q, a[q]);
    return 0;
}
```

</details>

```text id="lc219-out" output-of="near_repeat.c"
repeat within distance 2: a[4] = a[6] = 1
```

<SeeLink src="verify/see/near_repeat.c" output="lc219-out" label="Step through this in See" />

### Trace on our example {#lc219-trace}

The window covers `k + 1` cells, so for `k` = 2 it has at most 3 cells. At `right` = 0, 1 and 2 nothing leaves, and the ids 7, 2 and 5 are added, each with count 0 before. At `right` = 3 the cell `a[0]` = 7 leaves, the window is `a[1..3]`, and the new id 7 has count 0, so it is added. This is a near miss: the earlier 7 is at distance 3, one cell too far, and it was dropped in this very step. At `right` = 4 the cell `a[1]` = 2 leaves and the new id 1 has count 0. At `right` = 5 the cell `a[2]` = 5 leaves, and the new id 5 has count 0, a second near miss at distance 3. At `right` = 6 the cell `a[3]` = 7 leaves, the window is `a[4..6]`, and the new id 1 has count 1, so the function returns position 6. The pair is `a[4]` and `a[6]`, both equal to 1.

<details><summary>Trace of the run</summary>

```text id="lc219-trace" output-of="near_repeat_trace.c"
right = 0: nothing to drop, window is a[0..0]
   a[0] = 7 is in the window 0 time(s), add it
right = 1: nothing to drop, window is a[0..1]
   a[1] = 2 is in the window 0 time(s), add it
right = 2: nothing to drop, window is a[0..2]
   a[2] = 5 is in the window 0 time(s), add it
right = 3: drop a[0] = 7, window is a[1..3]
   a[3] = 7 is in the window 0 time(s), add it
right = 4: drop a[1] = 2, window is a[2..4]
   a[4] = 1 is in the window 0 time(s), add it
right = 5: drop a[2] = 5, window is a[3..5]
   a[5] = 5 is in the window 0 time(s), add it
right = 6: drop a[3] = 7, window is a[4..6]
   a[6] = 1 is in the window 1 time(s): repeat found
repeat within distance 2: a[4] = a[6] = 1
```

</details>

### Cost and edge cases {#lc219-cost}

The loop runs at most `n` times and each round does at most one decrement, one test and one increment, so the time is $\Theta(n)$ whatever the value of `k`. The space is the count array, one counter for each possible id, which is 1000 integers here. On our example that is 7 rounds, against 11 comparisons for the brute force.

Edge cases: an empty log and a log with one id have no pair. With `k` = 0 the window has one cell and nothing can repeat, so the answer is -1 even for the log 4, 4. Two ids exactly `k` apart do count: for the log 1, 2, 3, 1 the answer is position 3 when `k` = 3 and -1 when `k` = 2. If `k` is larger than `n`, nothing is ever dropped and the program becomes an ordinary duplicate check. When all ids are equal, the first pair gives position 1 for any `k` of at least 1. The ids must lie between 0 and 999. Any other value would index outside the array, so a different range needs a larger table or a structure that keeps only the ids present in the window, with insert, remove and membership test in constant time on average. Counts never exceed `k + 1`, so they cannot overflow.

> [!NOTE] Interview corner
> **What to say aloud.** Two equal ids at distance at most `k` fit in a window of `k + 1` cells. I keep a count of the ids in the last `k + 1` cells, and when the new id is already counted, I have the pair. One cell enters and one leaves per step, so the time is $O(n)$ and the space is $O(V)$ for $V$ possible ids.
>
> **Follow-ups.** For ids up to a billion, keep the ids of the window in a structure that stores only the values present and supports insert, remove and membership test, instead of a table indexed by id. To find the smallest distance between two equal ids, remember the last position of every id and take the smallest difference. To count all close pairs, add `count[a[right]]` to a total instead of returning at the first hit.
>
> **Classic mistakes.** Dropping `a[right - k]` instead of `a[right - k - 1]` gives a window of `k` cells and misses pairs that are exactly `k` apart. Testing the new id before dropping the old cell can report a copy that is already too far. Treating `k` = 0 as allowing a cell to match itself is wrong, and so is using an id as an index without the guarantee on its range.

<Quiz id="q2" />

## The longest run of 1s {#lc485}

Practise it on LeetCode: 485. Max Consecutive Ones.

A sensor writes 1 for every minute in which a machine was on and 0 for every minute in which it was off, giving `n` values. Find the length of the longest run of consecutive 1s, which is the longest time the machine stayed on without a break. An empty log gives 0.

Our example is 1, 1, 0, 1, 1, 1, 0, 1. The runs of 1s are at positions 0 to 1 (length 2), 3 to 5 (length 3) and 7 (length 1), so the answer is 3.

### Brute force {#lc485-brute}

From every start `i`, walk right while the cells are 1. The distance walked is the length of the run that starts at `i`, and the largest such length is the answer. When the whole array is 1s the starts walk $n + (n-1) + \dots + 1 = n(n+1)/2$ steps, which is $\Theta(n^2)$, and for `n` = 100000 that is about 5 billion steps. On our example the walks have lengths 2, 1, 0, 3, 2, 1, 0 and 1, which makes 10 steps. The waste is that a start in the middle of a run walks over the tail of a run that an earlier start has already measured.

<details><summary>Brute force program</summary>

```c title="ones_run_brute.c"
#include <stdio.h>

/* Brute force: from every start, walk right while the cells are 1. */
int ones_run_brute(const int a[], int n)
{
    int i, j, best = 0;
    for (i = 0; i < n; i++) {
        for (j = i; j < n && a[j] == 1; j++)
            ;
        if (j - i > best)
            best = j - i;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 1, 1, 0, 1};
    printf("longest run of 1s: %d\n", ones_run_brute(a, 8));
    return 0;
}
```

```text output-of="ones_run_brute.c"
longest run of 1s: 3
```

</details>

### The key observation {#lc485-idea}

Think of a window with the rule that it contains no 0. When a 0 enters the window, every window that contains this cell breaks the rule, so the left end jumps to the cell just after the 0, and the window is empty again. Nothing before the 0 ever matters again, so there is no need to remember the left end. It is enough to keep the length of the current run, reset it to 0 when a 0 appears, and keep the best length so far. The sentence to say is: a 0 kills every run that contains it, so I restart the run after the 0 and keep a counter and a maximum.

### The solution in C {#lc485-code}

The loop reads each cell once. A 1 extends the current run by one. A 0 sets `run` to 0, which is the window restarting after the 0. After each cell, `best` is compared with `run`. This comparison sits inside the loop and not after a 0, so that a run which ends at the end of the array is also counted. The function needs no special case for an empty array, because the loop does not run and `best` is still 0.

```c title="ones_run.c"
#include <stdio.h>

/* a[0..n-1] holds only 0 and 1. Length of the longest run of consecutive 1s. */
int ones_run(const int a[], int n)
{
    int i, run = 0, best = 0;
    for (i = 0; i < n; i++) {
        if (a[i] == 1)
            run++;
        else
            run = 0;
        if (run > best)
            best = run;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 1, 1, 0, 1};
    printf("longest run of 1s: %d\n", ones_run(a, 8));
    return 0;
}
```

```text id="lc485-out" output-of="ones_run.c"
longest run of 1s: 3
```

<SeeLink src="verify/see/ones_run.c" output="lc485-out" label="Step through this in See" />

### Trace on our example {#lc485-trace}

The first two cells are 1s, so `run` becomes 1 and then 2, and `best` follows to 2. The cell at position 2 is 0, so `run` returns to 0 and `best` stays 2. Positions 3, 4 and 5 are 1s, so `run` counts 1, 2 and 3, and at position 5 `best` rises to 3. Position 6 is a 0 and resets `run`. Position 7 is a 1, so `run` is 1 and `best` stays 3. The answer is 3, the length of the run at positions 3 to 5.

<details><summary>Trace of the run</summary>

```text id="lc485-trace" output-of="ones_run_trace.c"
i = 0: a[0] = 1, run = 1, best = 1
i = 1: a[1] = 1, run = 2, best = 2
i = 2: a[2] = 0, run = 0, best = 2
i = 3: a[3] = 1, run = 1, best = 2
i = 4: a[4] = 1, run = 2, best = 2
i = 5: a[5] = 1, run = 3, best = 3
i = 6: a[6] = 0, run = 0, best = 3
i = 7: a[7] = 1, run = 1, best = 3
longest run of 1s: 3
```

</details>

### Cost and edge cases {#lc485-cost}

The loop makes one pass of `n` rounds. Each round does a comparison, an increment or a reset, and a comparison with `best`, so the time is $\Theta(n)$ and the extra space is $\Theta(1)$, only `run` and `best`. For `n` = 100000 that is 100000 rounds against about 5 billion steps.

Edge cases: an empty log and a single 0 give 0. A single 1 gives 1. A log of only 0s gives 0, because `best` never moves. A log of only 1s, such as 1, 1, 1, 1, gives its whole length, 4, and `best` is updated at every step. A log whose longest run is at the end, such as 1, 0, 1, 1, 0, 1, 1, 1, gives 3, which is why `best` is updated inside the loop. The statement allows only the values 0 and 1. The test `a[i] == 1` would treat any other value as off, and a test of `a[i] != 0` would treat it as on, so decide which one applies if other values can occur. No overflow can happen, because the answer is at most `n`.

> [!NOTE] Interview corner
> **What to say aloud.** A 0 kills every run that contains it, so the run restarts right after the 0. I keep the length of the current run and the best length, in one pass with $O(n)$ time and $O(1)$ space.
>
> **Follow-ups.** To report where the best run starts, store `i - run + 1` whenever `best` improves. For the longest run of equal values of any kind, compare `a[i]` with `a[i - 1]` instead of with 1. If at most `k` zeros may be flipped to ones, keep a count of the zeros inside the window and move the left end forward while that count is above `k`. If the values arrive one at a time, call the same code once per value and keep `run` and `best` between calls.
>
> **Classic mistakes.** Updating `best` only when a 0 appears misses a run at the end of the array. Resetting `run` to 1 instead of 0 after a 0 counts a cell that is off. Returning `run` instead of `best` gives the last run only. In the brute force, writing `j - i + 1` is an off-by-one slip, because the inner loop stops on the cell after the run.

<Quiz id="q3" />

## What the three summaries share {#shared}

The problems had three different summaries of the window: a running sum, a table of counts and a single counter. In each case one step changes the summary in constant time, because only the cell that enters and the cell that leaves matter. This is what turns a brute force that revisits every window into a single pass. When a new problem asks about a run of neighbouring cells, ask first what small summary the window needs and how one cell in and one cell out change it.

As practice, change each problem a little and compare your version with the brute force on random inputs. Report where the best stretch of `k` days starts. Report the smallest distance between two equal ids. Find the longest run of 1s when you may delete one element. Write each one with a single pass and check it before reading the solutions again.

<Quiz id="q4" />
