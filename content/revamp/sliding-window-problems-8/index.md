---
title: "Sliding Window, Round 2, 8: Raising Values to Match the Most Frequent and Windows with Exactly K Odd Numbers"
slug: "sliding-window-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two variable-window problems: the most equal values reachable with at most k increments, solved on a sorted copy, and the windows with exactly k odd numbers, counted as two at-most passes."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 209
teaches: [lc1838-frequency-of-the-most-frequent-element, lc1248-count-number-of-nice-subarrays]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, sliding-window-problems-7]
merged_from: []
---

A variable window grows on the right one cell at a time. While the window breaks its rule, the left end moves right. This works when the rule survives shrinking: a window inside an allowed window is allowed too. Every cell enters once and leaves at most once, so the loop makes at most $2n$ moves, which is $O(n)$. The [variable-size windows](/array-problem-patterns#variable-window) section of the array patterns chapter explains why.

Both problems here need one preparation step before the window applies. In the first, the array is sorted, because the values that are cheapest to raise towards a target are the ones just below it, and these are neighbours in sorted order. In the second, the rule "exactly k odd numbers" does not survive shrinking, so we count windows with at most k odd numbers, which does, and subtract.

## Most copies of one value after at most k increments {#lc1838}

Practise it on LeetCode: 1838. Frequency of the Most Frequent Element.

An array `a` holds `n` values between 1 and 100000, with `n` at most 10000, and we have a budget of `k` moves. One move adds 1 to one value. Using at most `k` moves in all, we want as many values as possible to become equal, and the function returns that count.

Take `a` = 3, 9, 6, 1, 4, 3 and `k` = 5. Raise the 1 to 4, which costs 3 moves, and raise each 3 to 4, which costs 1 move each. That is 5 moves, and the array now holds four 4s, so the answer is 4. Five equal values are out of reach: the cheapest five values to group are 1, 3, 3, 4 and 6, and raising them all to 6 costs 5 + 3 + 3 + 2 = 13 moves, which is more than 5.

### Brute force {#lc1838-brute}

Moves only raise values, so a group of equal values ends at some value of the array. The brute force tries every element `a[t]` as that target. Every element not above it can be raised to it, at cost `a[t] - a[x]`. It sorts these costs and takes the cheapest ones while the budget lasts. The largest count over all targets is the answer.

There are $n$ targets, and each one sorts up to $n$ costs, so the time is $O(n^2 \log n)$. For $n$ = 10000 that is about 100 million cost computations before the sorting is even counted.

<details><summary>Brute force program</summary>

```c title="raise_equal_brute.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_up(const void *x,
                  const void *y)
{
    int u = *(const int *)x;
    int v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Brute force: try every value a[t] as the target. The
   values not above it can be raised to it; sort those
   raise costs and take the cheapest ones while the
   budget k lasts. Largest count wins. Leaves a as is. */
int raise_equal_brute(const int a[],
                      int n, int k)
{
    int cost[10000];
    int t, x, m, spent, taken, best = 0;
    for (t = 0; t < n; t++) {
        m = 0;
        for (x = 0; x < n; x++)
            if (a[x] <= a[t])
                cost[m++] = a[t] - a[x];
        qsort(cost, m, sizeof(int), cmp_up);
        spent = 0;
        taken = 0;
        while (taken < m) {
            if (spent + cost[taken] > k)
                break;
            spent += cost[taken];
            taken++;
        }
        if (taken > best)
            best = taken;
    }
    return best;
}

int main(void)
{
    int a[] = {3, 9, 6, 1, 4, 3};
    printf("most equal values: %d\n", raise_equal_brute(a, 6, 5));
    return 0;
}
```

```text output-of="raise_equal_brute.c"
most equal values: 4
```

</details>

### The key observation {#lc1838-idea}

Suppose a group of equal values ends at the value $v = a[j]$. Raising the top of the group any higher only adds cost for every member, so the target is the largest value of the group, and it is a value of the array. For a fixed target, the cheapest members are the values closest below it. After sorting, the group is therefore a block `a[i..j]` that ends at `j`.

The cost of such a block is `a[j] * len - sum`, where `len` is its length and `sum` is the total of its values. The first term is what the block would hold if every value were `a[j]`, and the second is what it holds now. This cost is a window summary: `sum` changes in constant time when `j` grows and when `i` moves.

Two facts make the window work. For a fixed `j`, a shorter block costs less, so moving `i` right repairs a block that is too expensive. When `j` grows, `a[j]` does not get smaller and `len` grows, so the cost of a block with the same left end never goes down, and the left end never needs to move back. We therefore sort, grow `j`, move `i` while the cost exceeds `k`, and record `len`.

<Quiz id="q1" />

### The solution in C {#lc1838-code}

The function sorts `a` with `qsort` and the usual comparison function `cmp_int`, which appears in the full program below. The loop then follows the plan above. The `while` test is the cost `a[j] * len - sum` compared with `k`. It stops at `len` = 1 at the latest, because a block of one value costs `a[j] - a[j]` = 0.

```c id="lc1838-core"
/* a[0..n-1] holds values 1..100000 (n <= 10000). One move
   adds 1 to one value; at most k moves are allowed. Returns
   the largest number of equal values that can be reached.
   Sorts a. */
int raise_equal(int a[], int n, int k)
{
    int i = 0, j, len, sum = 0, best = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (j = 0; j < n; j++) {
        sum += a[j];      /* a[j] enters */
        len = j - i + 1;
        while (a[j] * len - sum > k) {
            sum -= a[i];  /* a[i] leaves */
            i++;
            len--;
        }
        if (len > best)
            best = len;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="raise_equal.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x,
                   const void *y)
{
    int u = *(const int *)x;
    int v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a[0..n-1] holds values 1..100000 (n <= 10000). One move
   adds 1 to one value; at most k moves are allowed. Returns
   the largest number of equal values that can be reached.
   Sorts a. */
int raise_equal(int a[], int n, int k)
{
    int i = 0, j, len, sum = 0, best = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (j = 0; j < n; j++) {
        sum += a[j];      /* a[j] enters */
        len = j - i + 1;
        while (a[j] * len - sum > k) {
            sum -= a[i];  /* a[i] leaves */
            i++;
            len--;
        }
        if (len > best)
            best = len;
    }
    return best;
}

int main(void)
{
    int a[] = {3, 9, 6, 1, 4, 3};
    printf("most equal values: %d\n", raise_equal(a, 6, 5));
    return 0;
}
```

</details>

```text id="lc1838-out" output-of="raise_equal.c"
most equal values: 4
```

<SeeLink src="verify/see/raise_equal.c" output="lc1838-out" label="Step through this in See" />

### Trace on our example {#lc1838-trace}

The sorted array is 1, 3, 3, 4, 6, 9 and `k` = 5. Each line of the trace below shows the entering value, the window, `len`, `sum` and the cost.

- For `j` = 0 to 3 the blocks 1; then 1 and 3; then 1, 3, 3; and then 1, 3, 3, 4 cost 0, 2, 2 and 5. None exceeds 5, so no value leaves, and `best` grows to 4. The last block is the one from our example, with 5 moves.
- For `j` = 4 the value 6 enters. The block of 5 values costs 13, which is too much. The 1 leaves and the cost is 8, still too much. A 3 leaves and the block 3, 4, 6 costs 5, which is allowed. `best` stays 4.
- For `j` = 5 the value 9 enters and the block 3, 4, 6, 9 costs 14. Two values leave, and the block 6, 9 costs 3. `best` is still 4.

The program prints 4, as we found by hand.

<details><summary>Trace of the run</summary>

```text id="lc1838-trace" output-of="raise_equal_trace.c"
sorted: 1 3 3 4 6 9, k = 5
j = 0: 1 enters, window 0..0, len = 1, sum = 1, cost = 1 * 1 - 1 = 0
   best = 1
j = 1: 3 enters, window 0..1, len = 2, sum = 4, cost = 3 * 2 - 4 = 2
   best = 2
j = 2: 3 enters, window 0..2, len = 3, sum = 7, cost = 3 * 3 - 7 = 2
   best = 3
j = 3: 4 enters, window 0..3, len = 4, sum = 11, cost = 4 * 4 - 11 = 5
   best = 4
j = 4: 6 enters, window 0..4, len = 5, sum = 17, cost = 6 * 5 - 17 = 13, too much
   1 leaves, window 1..4, len = 4, sum = 16, cost = 6 * 4 - 16 = 8, too much
   3 leaves, window 2..4, len = 3, sum = 13, cost = 6 * 3 - 13 = 5
   best = 4
j = 5: 9 enters, window 2..5, len = 4, sum = 22, cost = 9 * 4 - 22 = 14, too much
   3 leaves, window 3..5, len = 3, sum = 19, cost = 9 * 3 - 19 = 8, too much
   4 leaves, window 4..5, len = 2, sum = 15, cost = 9 * 2 - 15 = 3
   best = 4
most equal values: 4
```

</details>

### Cost and edge cases {#lc1838-cost}

The sort costs $O(n \log n)$. After it, `j` makes $n$ steps and `i` moves at most $n$ times in total, each with constant work, so the loop costs at most $2n$ steps. The total time is $O(n \log n)$, dominated by the sort, and the extra space is $O(1)$ because `qsort` works in place. The brute force costs $O(n^2 \log n)$.

Edge cases: with `k` = 0 no value can change, and the answer is the largest number of equal values already present, which is 2 for our array. With a budget of 100 every value can be raised to 9, and the answer is 6. A single value gives 1. For the values 1 and 4, a budget of 2 gives 1 and a budget of 3 gives 2, because raising 1 to 4 costs exactly 3 and the test is `> k`. For 1, 1, 100 with `k` = 5 the answer is 2, because the 100 is out of reach. An empty array gives 0. Overflow: `a[j] * len` is at most $10^5 \times 10^4 = 10^9$ under our bounds, which fits in an `int`. With 100000 values of size 100000 the product needs a `long`.

> [!NOTE] Interview corner
> **What to say aloud.** Moves only raise values, so the group ends at one of its own values, and the cheapest members are the ones just below it. I sort, so that the group is a block ending at `j`, whose cost is `a[j] * len - sum`. I grow `j`, move `i` while the cost exceeds `k`, and record the length. The sort is $O(n \log n)$ and the loop is $O(n)$.
>
> **Follow-ups.** Why is the final value one of the array's values? Raising the top higher costs more for every member. Why a contiguous block? Replacing a farther value by a nearer one never costs more. How do you avoid overflow? Use a `long` for the product. If decrements were allowed too, the target would be the median of the block, which has a different cost formula.
>
> **Classic mistakes.** Forgetting to sort breaks the block argument. Testing `>= k` instead of `> k` rejects a block that costs exactly `k`. Recomputing the sum of the block at every step makes the loop quadratic. Returning the cost or the number of moves instead of the length answers a different question.

<Quiz id="q2" />

## Counting the windows that hold exactly k odd numbers {#lc1248}

Practise it on LeetCode: 1248. Count Number of Nice Subarrays.

An array `a` holds positive integers, and `k` is at least 1. A window is a run of neighbouring cells of any length from 1. We count the windows that hold exactly `k` odd values.

Take `a` = 2, 1, 1, 4, 1, 2 and `k` = 2. The odd values sit at positions 1, 2 and 4. Windows built on the odd pair at positions 1 and 2 start at 0 or 1 and end at 2 or 3, which gives 4 windows. Windows built on the pair at positions 2 and 4 must start at 2, because starting at 1 would bring a third odd value in, and they end at 4 or 5, which gives 2 windows. The answer is 6.

### Brute force {#lc1248-brute}

The brute force tries every start `i` and every end `j`, carries the number of odd values of `a[i..j]` along as `j` grows, and counts the windows where that number equals `k`. There are $n(n+1)/2$ windows, so the time is $O(n^2)$. With $n$ = 50000 that is 1250025000 steps.

<details><summary>Brute force program</summary>

```c title="odd_windows_brute.c"
#include <stdio.h>

/* Brute force: every start i, every end j, count the odd
   values of a[i..j] and compare with k. */
int odd_windows_brute(const int a[],
                      int n, int k)
{
    int i, j, odd, count = 0;
    for (i = 0; i < n; i++) {
        odd = 0;
        for (j = i; j < n; j++) {
            if (a[j] % 2 != 0)
                odd++;
            if (odd == k)
                count++;
        }
    }
    return count;
}

int main(void)
{
    int a[] = {2, 1, 1, 4, 1, 2};
    printf("windows: %d\n", odd_windows_brute(a, 6, 2));
    return 0;
}
```

```text output-of="odd_windows_brute.c"
windows: 6
```

</details>

### The key observation {#lc1248-idea}

The usual window loop does not apply directly. A window with exactly 2 odd values can sit inside a window with 3, and a window with 3 can contain one with 1, so shrinking a window that is wrong can lead to a window that is wrong in the other direction. The rule does not survive shrinking.

"At most `k` odd values" does survive shrinking: a window inside a window with at most `k` odd values has at most `k` too. For every right end `j`, shrink from the left while the window holds more than `k` odd values. Then every window that ends at `j` and starts at `i` or later qualifies, and there are `j - i + 1` of them. Adding that number for every `j` counts every window with at most `k` odd values exactly once, at its right end.

The windows with at most `k` odd values are the windows with at most `k - 1` plus the windows with exactly `k`. Hence

$$\text{exactly}(k) = \text{atmost}(k) - \text{atmost}(k - 1).$$

That is two linear passes.

<Quiz id="q3" />

### The solution in C {#lc1248-code}

The helper `at_most` is the window loop. The test `a[j] % 2 != 0` finds an odd value and works for negative numbers too, since in C the value -3 gives a remainder of -1, which is not 0. The guard for `k < 0` matters when the caller asks for `k` = 0: then the second pass would use -1, and the function returns 0 because no window has fewer than 0 odd values. The function `odd_windows` takes the difference.

```c id="lc1248-core"
static int at_most(const int a[],
                   int n, int k)
{
    int i = 0, j, odd = 0, count = 0;
    if (k < 0)
        return 0;
    for (j = 0; j < n; j++) {
        if (a[j] % 2 != 0) /* enters */
            odd++;
        while (odd > k) {
            if (a[i] % 2 != 0) /* leaves */
                odd--;
            i++;
        }
        count += j - i + 1;
    }
    return count;
}

/* Number of windows of a[0..n-1] (positive values) that
   hold exactly k odd values. */
int odd_windows(const int a[], int n, int k)
{
    return at_most(a, n, k)
        - at_most(a, n, k - 1);
}
```

<details><summary>Full program</summary>

```c title="odd_windows.c"
#include <stdio.h>

/* Number of windows of a[0..n-1] that hold at most k odd
   values; 0 when k < 0. */
static int at_most(const int a[],
                   int n, int k)
{
    int i = 0, j, odd = 0, count = 0;
    if (k < 0)
        return 0;
    for (j = 0; j < n; j++) {
        if (a[j] % 2 != 0) /* enters */
            odd++;
        while (odd > k) {
            if (a[i] % 2 != 0) /* leaves */
                odd--;
            i++;
        }
        count += j - i + 1;
    }
    return count;
}

/* Number of windows of a[0..n-1] (positive values) that
   hold exactly k odd values. */
int odd_windows(const int a[], int n, int k)
{
    return at_most(a, n, k)
        - at_most(a, n, k - 1);
}

int main(void)
{
    int a[] = {2, 1, 1, 4, 1, 2};
    printf("windows: %d\n", odd_windows(a, 6, 2));
    return 0;
}
```

</details>

```text id="lc1248-out" output-of="odd_windows.c"
windows: 6
```

<SeeLink src="verify/see/odd_windows.c" output="lc1248-out" label="Step through this in See" />

### Trace on our example {#lc1248-trace}

The trace lists the two passes. In the pass for `k` = 2, the windows ending at each `j` add 1, 2, 3 and 4 while the odd count stays at most 2, so `count` is 10 after `j` = 3. At `j` = 4 the value 1 enters and `odd` becomes 3, which is too many. The 2 at the left leaves and `odd` stays 3, then a 1 leaves and `odd` drops to 2, with `i` = 2. The window 2..4 adds 3 windows, and the last step adds 4, which gives 17.

The pass for `k` = 1 has the same shape with a smaller window, and gives 11. The difference 17 - 11 is 6, the answer we counted by hand.

<details><summary>Trace of the run</summary>

```text id="lc1248-trace" output-of="odd_windows_trace.c"
at_most(2):
  j = 0: 2 enters (even), odd = 0, window 0..0 adds 1, count = 1
  j = 1: 1 enters (odd), odd = 1, window 0..1 adds 2, count = 3
  j = 2: 1 enters (odd), odd = 2, window 0..2 adds 3, count = 6
  j = 3: 4 enters (even), odd = 2, window 0..3 adds 4, count = 10
  j = 4: 1 enters (odd), odd = 3, 2 leaves, odd = 3, i = 1, 1 leaves, odd = 2, i = 2, window 2..4 adds 3, count = 13
  j = 5: 2 enters (even), odd = 2, window 2..5 adds 4, count = 17
  at_most(2) = 17
at_most(1):
  j = 0: 2 enters (even), odd = 0, window 0..0 adds 1, count = 1
  j = 1: 1 enters (odd), odd = 1, window 0..1 adds 2, count = 3
  j = 2: 1 enters (odd), odd = 2, 2 leaves, odd = 2, i = 1, 1 leaves, odd = 1, i = 2, window 2..2 adds 1, count = 4
  j = 3: 4 enters (even), odd = 1, window 2..3 adds 2, count = 6
  j = 4: 1 enters (odd), odd = 2, 1 leaves, odd = 1, i = 3, window 3..4 adds 2, count = 8
  j = 5: 2 enters (even), odd = 1, window 3..5 adds 3, count = 11
  at_most(1) = 11
exactly 2 = 17 - 11 = 6
```

</details>

### Cost and edge cases {#lc1248-cost}

In each pass `j` makes $n$ steps and `i` moves at most $n$ times, so one pass costs at most $2n$ steps and the two passes cost at most $4n$. The time is $O(n)$ and the space is $O(1)$. The brute force costs $O(n^2)$.

Edge cases: when `k` is larger than the number of odd values, as with `k` = 4 on our array or `k` = 1 on 2, 4, 6, the answer is 0. With `k` = 0 on 2, 4, 6 every window qualifies, and the answer is 6. With `k` = 0 on 1, 1, 1 no window qualifies, and the answer is 0. For 1, 1, 1 with `k` = 1 the answer is 3 and with `k` = 3 it is 1. A single cell gives 1 for 1 with `k` = 1 and 0 for 2. An array of all odd values, such as 7 repeated 6 times with `k` = 2, gives 5, which is $6 - 2 + 1$. An empty array gives 0. The count is at most $n(n+1)/2$, which is 1250025000 for $n$ = 50000 and fits in an `int`. A larger $n$ needs a `long`.

> [!NOTE] Interview corner
> **What to say aloud.** Exactly `k` is not monotone, so one window and a `while` loop would miss windows. At most `k` is monotone. I count the windows with at most `k` odd values in one pass, adding `j - i + 1` for each right end, and subtract the count for at most `k - 1`. Two linear passes, constant space.
>
> **Follow-ups.** Is there another way? Keep prefix counts of odd values and a table of how often each count has occurred, and for every `j` add the number of earlier prefixes equal to the current count minus `k`. That is one pass but uses $O(n)$ space, and it is the idea of [counting subarrays with sum k](/prefix-sums-and-subarray-problems#subarray-sum-k). Why does `count += j - i + 1` count each window once? Each window is counted at its right end. For even values instead of odd, flip the test.
>
> **Classic mistakes.** Subtracting `at_most(k - 2)` or `at_most(k)` gives the wrong difference. Adding `j - i` misses the one-cell window. Writing `a[j] % 2 == 1` fails for negative odd values. Forgetting the guard for `k < 0` makes the loop run with a negative limit.

<Quiz id="q4" />

<Quiz id="q5" />

## What the two problems share {#summary}

Both problems turn a condition that is awkward for a window into one that fits. Sorting makes "the values closest below a target" a block of neighbours whose cost is a window summary. Subtracting two at-most counts makes the non-monotone "exactly k" a pair of monotone passes. The window itself is the same each time: grow on the right, shrink on the left while the rule breaks, and record what the window gives.
