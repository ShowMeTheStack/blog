---
title: "Sliding Window, Round 2, 7: Gathering Ones in a Circular Array and Best Window of Distinct Values"
slug: "sliding-window-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two sliding-window problems on fixed windows. The first gathers all the 1s of a circular array into one block with the fewest swaps by finding the circular window with the most 1s. The second finds the largest sum among the windows whose values are all different, using a count table and a counter of kinds."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 208
teaches: [lc2134-minimum-swaps-to-group-all-1s-together-ii, lc2461-maximum-sum-of-distinct-subarrays-with-length-k]
mentions: [two-sum-sorted, three-sum, sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, sliding-window-problems-6]
merged_from: []
---

A window is a run of neighbouring elements. In a fixed window of length $k$ one element enters and one leaves at every step, and whatever the window summarises is updated in constant time instead of being rebuilt. The [fixed-window section](/array-problem-patterns#fixed-window) keeps a running sum this way, the [variable-window section](/array-problem-patterns#variable-window) lets the window grow and shrink, and the [previous sliding-window chapter](/sliding-window-problems-6) kept a counter of matching letters. This chapter starts the second round of sliding-window problems, where the window hides a little: in the first problem the array is a circle and the window length is not given, and in the second the summary of the window is a sum together with a table of counts.

## How to recognise a sliding window problem {#recognise}

Three signs together point to a sliding window.

1. The question is about a contiguous piece of the array: a subarray, a substring, "in a row", "consecutive" or a "block".
2. Either a fixed length $k$ is given, or the question asks for the longest, shortest or number of pieces that satisfy a condition.
3. The condition can be kept up to date in constant time when one element enters and one leaves. A sum, a count of some kind of value, a table of counts and the number of different values are all of this kind.

For a window of variable length there is one more requirement: if a window breaks the rule, every larger window that contains it breaks the rule too, so shrinking from the left is the only repair needed. A problem about a subsequence, which may skip elements, is not contiguous and needs a different tool.

Say the test aloud in an interview: the piece is contiguous, one summary is updated per step, and shrinking repairs a broken window. If the first sign is missing the pattern does not apply, and if the third is missing the condition has to be reformulated first.

The two problems below both use a fixed window. The first one treats the array as a circle and has to discover the window length from the data. The second one keeps a sum and a count table at the same time.

## Fewest swaps to gather every 1 into one block on a circle {#lc2134}

Practise it on LeetCode: 2134. Minimum Swaps to Group All 1's Together II.

An array $a$ of $n$ values, each 0 or 1, is laid out on a circle, so $a[n-1]$ sits next to $a[0]$. One swap exchanges the values of any two positions, including positions far apart. Find the fewest swaps after which all the 1s form one block of consecutive positions on the circle. The block may run over the end of the array and continue at the start. If the array has no 1s, or only 1s, the answer is 0.

Our example is 1 0 0 1 0 0 0 1, so $n$ is 8, and the three 1s are at positions 0, 3 and 7. The 1s at positions 7 and 0 are already neighbours on the circle. Swapping the values at positions 3 and 1 gives 1 1 0 0 0 0 0 1, where the 1s occupy positions 7, 0 and 1, one block. The answer is 1. On a straight line the same array would need more: every block of 3 consecutive positions holds at most one 1, so two of the three 1s would have to move, which takes 2 swaps. The circle makes the difference.

### Brute force {#lc2134-brute}

The number of 1s, call it $k$, does not change during the swaps, so the final block has exactly $k$ positions. On a circle of $n$ positions the block can start at any of the $n$ positions. For each start we count the 1s that lie outside the block, because each swap can bring exactly one of them in. The fewest over all starts is the answer. The program below does this and prints 1 for our example.

Every start costs a walk over all $n$ positions, so the total is $n^2$ steps. For $n$ equal to 100000 that is 10000000000 steps.

<details><summary>Brute force program</summary>

```c title="circle_ones_brute.c"
#include <stdio.h>

/* Brute force: the final block is k positions long and
   can start anywhere on the circle (n starts). For each
   start count the 1s that lie outside the block; every
   swap moves exactly one of them in. Fewest wins. */
int circle_ones_brute(const int a[], int n)
{
    int k = 0, s, i, best = -1;
    for (i = 0; i < n; i++)
        k += a[i];
    if (k == 0)
        return 0;
    for (s = 0; s < n; s++) {
        int moves = 0;
        for (i = 0; i < n; i++) {
            int d = (i - s + n) % n;
            int inside = d < k;
            if (a[i] == 1 && !inside)
                moves++;
        }
        if (best < 0 || moves < best)
            best = moves;
    }
    return best;
}

int main(void)
{
    int a[] = {1, 0, 0, 1, 0, 0, 0, 1};
    printf("fewest swaps: %d\n", circle_ones_brute(a, 8));
    return 0;
}
```

```text output-of="circle_ones_brute.c"
fewest swaps: 1
```

</details>

### The key observation {#lc2134-idea}

Look at one candidate block, which is a window of $k$ consecutive positions on the circle. It contains some number of 1s and the rest of its positions are 0s. Outside the window there are as many 1s as there are 0s inside, because the whole circle holds exactly $k$ ones and the window has $k$ positions. Each swap exchanges one 0 inside with one 1 outside, so the cost of this window is the number of 0s inside it, which is $k$ minus the number of 1s inside.

So the task is to find the circular window of length $k$ that holds the most 1s, and the answer is $k$ minus that maximum. This is a fixed window, and it can be slid in constant time per step. The first window is $a[0..k-1]$. When the start moves from $i - 1$ to $i$, the element $a[i-1]$ leaves and the element that enters is the one $k - 1$ steps ahead of the new start, going round the circle. Its index is $(i + k - 1) \bmod n$. The remainder by $n$ is the only change compared with the window on a straight line, and it makes the index wrap from the end of the array back to the start.

### The solution in C {#lc2134-code}

The function counts the 1s, builds the first window, slides it once for every other start and returns the cost of the best window.

```c id="lc2134-core"
int circle_ones(const int a[], int n)
{
    int k = 0, ones = 0, most, i;
    for (i = 0; i < n; i++)
        k += a[i];      /* count the 1s */
    for (i = 0; i < k; i++)
        ones += a[i];   /* a[0..k-1] */
    most = ones;
    for (i = 1; i < n; i++) {
        ones -= a[i - 1];   /* leaves */
        ones += a[(i + k - 1) % n]; /* in */
        if (ones > most)
            most = ones;
    }
    return k - most;
}
```

<details><summary>Full program</summary>

```c title="circle_ones.c"
#include <stdio.h>

/* a[0..n-1] holds 0s and 1s placed on a circle (a[n-1]
   sits next to a[0]). A swap exchanges the values of any
   two positions. Returns the fewest swaps that gather
   every 1 into one block of the circle. */
int circle_ones(const int a[], int n)
{
    int k = 0, ones = 0, most, i;
    for (i = 0; i < n; i++)
        k += a[i];      /* count the 1s */
    for (i = 0; i < k; i++)
        ones += a[i];   /* a[0..k-1] */
    most = ones;
    for (i = 1; i < n; i++) {
        ones -= a[i - 1];   /* leaves */
        ones += a[(i + k - 1) % n]; /* in */
        if (ones > most)
            most = ones;
    }
    return k - most;
}

int main(void)
{
    int a[] = {1, 0, 0, 1, 0, 0, 0, 1};
    printf("fewest swaps: %d\n", circle_ones(a, 8));
    return 0;
}
```

</details>

```text id="lc2134-out" output-of="circle_ones.c"
fewest swaps: 1
```

<SeeLink src="verify/see/circle_ones.c" output="lc2134-out" label="Step through this in See" />

### Trace on our example {#lc2134-trace}

Start 0 is the first window, positions 0 to 2, and it holds one 1, so both `ones` and `most` are 1.

Starts 1, 2 and 3 slide the window along positions 1 to 3, 2 to 4 and 3 to 5. At start 1 the leaving $a[0]$ is a 1 and the entering $a[3]$ is a 1, so `ones` stays at 1. At starts 2 and 3 a 0 leaves and a 0 enters, so nothing changes.

At start 4 the leaving $a[3]$ is a 1 and the entering $a[6]$ is a 0, so `ones` drops to 0 and `most` stays at 1. At start 5 the entering $a[7]$ is a 1 and the leaving $a[4]$ is a 0, so `ones` returns to 1.

Start 6 is the first wrap. The window covers positions 6 and 7 and then continues at position 0. The leaving $a[5]$ is a 0, and the entering index is $(6 + 3 - 1) \bmod 8 = 0$, where $a[0]$ is a 1. So `ones` becomes 2 and `most` becomes 2. Start 7 covers positions 7, 0 and 1, a 0 leaves and a 0 enters, and `ones` stays at 2.

The best window holds 2 ones, so the answer is $3 - 2 = 1$.

<details><summary>Trace of the run</summary>

```text id="lc2134-trace" output-of="circle_ones_trace.c"
n = 8, k = 3 ones, window length k = 3
start 0: positions 0..2, ones = 1, most = 1
start 1: a[0] = 1 leaves, a[3] = 1 enters, positions 1..3, ones = 1, most = 1
start 2: a[1] = 0 leaves, a[4] = 0 enters, positions 2..4, ones = 1, most = 1
start 3: a[2] = 0 leaves, a[5] = 0 enters, positions 3..5, ones = 1, most = 1
start 4: a[3] = 1 leaves, a[6] = 0 enters, positions 4..6, ones = 0, most = 1
start 5: a[4] = 0 leaves, a[7] = 1 enters, positions 5..7, ones = 1, most = 1
start 6: a[5] = 0 leaves, a[0] = 1 enters, positions 6..7 and 0..0 (wraps), ones = 2, most = 2
start 7: a[6] = 0 leaves, a[1] = 0 enters, positions 7..7 and 0..1 (wraps), ones = 2, most = 2
fewest swaps = k - most = 3 - 2 = 1
```

</details>

### Cost and edge cases {#lc2134-cost}

The counting loop takes $n$ steps, the first window takes $k$ steps, and each of the other $n - 1$ starts does one subtraction, one addition, one remainder and one comparison. The total is at most about $6n$ steps, so the time is $\Theta(n)$ and the extra space is constant. For $n$ equal to 100000 that is at most 600000 steps, against 10000000000 for the direct method.

Edge cases:

- An array of all 0s has $k = 0$. The first window is empty, each slide subtracts and adds the same cell, and the answer is 0 without a special case.
- An array of all 1s has $k = n$, every window is the whole circle, and the answer is $k - k = 0$.
- A single cell, 1 or 0, gives 0, and an empty array gives 0 because no loop runs.
- An array that already holds a block, such as 0 1 1 1 0 0, gives 0.
- A block that wraps, such as 1 1 0 0 0 1, also gives 0. On a straight line it would need 1 swap.
- The alternating arrays 1 0 1 0 1 0 and 1 0 1 0 1 0 1 0 give 1 and 2. In the second one $k$ is 4 and every window of 4 positions holds exactly 2 ones.
- Overflow cannot occur, because all values are counts up to $n$.

> [!NOTE] Interview corner
> **What to say aloud.** "The number of 1s is fixed, so the final block has that length. The cost of a block is the number of 0s inside it. I want the circular window of that length with the most 1s, which is a fixed window with indices taken modulo $n$. The answer is the block length minus that maximum. It is linear time and constant space."
>
> **Usual follow-ups.** Why does one swap repair exactly one 0 of the block? A 0 inside trades places with a 1 outside, and there are as many of the one kind as of the other. What if the array is a line instead of a circle? Use the same loop with starts from 1 to $n - k$ and no remainder. Is there an alternative to the remainder? Append the first $k - 1$ elements to the end of the array and slide over the longer array, which costs extra memory. Could a block of another length be cheaper? No, the final block must contain all $k$ ones and nothing else.
>
> **Classic mistakes.** Forgetting the wrap loses the windows that cross the end of the array. Subtracting $a[i]$ instead of $a[i-1]$ when sliding removes the wrong cell. Returning the maximum number of 1s instead of $k$ minus it answers a different question. Counting the 0s of each window with a second loop brings back the $n^2$ cost.

<Quiz id="q1" />

<Quiz id="q2" />

## The best sum of a fixed window with no repeated value {#lc2461}

Practise it on LeetCode: 2461. Maximum Sum of Distinct Subarrays With Length K.

A row $a$ of $n$ values between 1 and 1000 and a length $k$ with $k$ at most $n$ are given. Among the windows of length $k$ whose $k$ values are all different, find the largest sum. If no window of length $k$ has all different values, the answer is 0.

Our example is 4 2 4 5 6 9 9 3, so $n$ is 8, with $k$ equal to 4. There are 5 windows. The window 4 2 4 5 has a repeated 4 and is rejected. The window 2 4 5 6 has sum 17, and 4 5 6 9 has sum 24. The window 5 6 9 9 has the largest sum of all, 29, but the 9 occurs twice, and the window 6 9 9 3 has a repeat as well. The answer is 24. The example is chosen so that the window with the largest sum is not the answer, because the condition is what the problem is about.

### Brute force {#lc2461-brute}

For every start add up the $k$ values and compare every pair of values inside the window. Keep the largest sum of a window that has no equal pair. There are $n - k + 1$ windows and each has $k(k-1)/2$ pairs. Even for $n$ equal to 1000 and $k$ equal to 500 this is 501 windows with 124750 pairs each, about 62 million comparisons. The program below returns 24 for our example.

<details><summary>Brute force program</summary>

```c title="distinct_window_brute.c"
#include <stdio.h>

/* Brute force: for every start s add up the k values and
   compare every pair inside the window; keep the largest
   sum of a window with no equal pair. */
int distinct_window_brute(const int a[],
                          int n, int k)
{
    int s, i, j, best = 0;
    if (k < 1)
        return 0;
    for (s = 0; s + k <= n; s++) {
        int ok = 1, sum = 0;
        for (i = s; i < s + k; i++) {
            sum += a[i];
            for (j = s; j < i; j++)
                if (a[j] == a[i])
                    ok = 0;
        }
        if (ok && sum > best)
            best = sum;
    }
    return best;
}

int main(void)
{
    int a[] = {4, 2, 4, 5, 6, 9, 9, 3};
    printf("best sum: %d\n", distinct_window_brute(a, 8, 4));
    return 0;
}
```

```text output-of="distinct_window_brute.c"
best sum: 24
```

</details>

### The key observation {#lc2461-idea}

A fixed-window sum is easy to update, so the question is how to know that all values in the window are different when one value enters and one leaves. We keep three things.

- `sum`, the sum of the values in the window.
- `cnt[v]`, how many times the value $v$ occurs in the window. The values are at most 1000, so a table of 1001 counters is enough.
- `kinds`, the number of values $v$ with `cnt[v]` greater than 0, which is the number of different values in the window.

When $a[i]$ enters, `sum` grows by $a[i]$ and `cnt[a[i]]` grows by 1. If that count has just become 1, the value is new to the window and `kinds` grows by 1. When $a[i-k]$ leaves, `sum` shrinks by it and its count shrinks by 1. If that count has just become 0, the value is gone and `kinds` shrinks by 1.

The window has no repeated value exactly when `kinds` equals $k$. The number of different values can never exceed the number of elements, so `kinds` equals $k$ only when all $k$ elements are different. This also means the window is full, so no separate test for a full window is needed. When `kinds` equals $k$ we compare `sum` with the best sum so far.

A count table is needed, because a set of values is not enough. A value can be inside the window twice, and when one copy leaves the other copy is still there and `kinds` must not change.

### The solution in C {#lc2461-code}

The function is shown in two parts. The first part declares the table and the three counters and rejects a length that cannot occur. The table `cnt` has 1001 entries, all set to 0 by the initialiser, one for each possible value.

```c id="lc2461-core"
/* a[0..n-1] holds values 1..MAXV. Returns the largest
   sum of a window of length k whose k values are all
   different, or 0 when no window qualifies. */
int distinct_window(const int a[],
                    int n, int k)
{
    int cnt[MAXV + 1] = {0};
    int i, sum = 0, kinds = 0, best = 0;
    if (k < 1 || k > n)
        return 0;
```

The second part is the loop. Each pass first lets $a[i]$ enter and updates `sum`, `cnt` and `kinds`. The block that lets $a[i-k]$ leave starts at $i = k$, because the first full window is $a[0..k-1]$, which is complete at $i = k - 1$ and has nothing to remove. The last line records the sum of the window when `kinds` equals $k$. The comparison uses `>`, so the earliest best window is kept, and `best` starts at 0, which is the answer when no window qualifies.

```c id="lc2461-core2"
    for (i = 0; i < n; i++) {
        sum += a[i];      /* a[i] in */
        cnt[a[i]]++;
        if (cnt[a[i]] == 1)
            kinds++;
        if (i >= k) {     /* a[i-k] out */
            sum -= a[i - k];
            cnt[a[i - k]]--;
            if (cnt[a[i - k]] == 0)
                kinds--;
        }
        if (kinds == k && sum > best)
            best = sum;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="distinct_window.c"
#include <stdio.h>
#define MAXV 1000

/* a[0..n-1] holds values 1..MAXV. Returns the largest
   sum of a window of length k whose k values are all
   different, or 0 when no window qualifies. */
int distinct_window(const int a[],
                    int n, int k)
{
    int cnt[MAXV + 1] = {0};
    int i, sum = 0, kinds = 0, best = 0;
    if (k < 1 || k > n)
        return 0;
    for (i = 0; i < n; i++) {
        sum += a[i];      /* a[i] in */
        cnt[a[i]]++;
        if (cnt[a[i]] == 1)
            kinds++;
        if (i >= k) {     /* a[i-k] out */
            sum -= a[i - k];
            cnt[a[i - k]]--;
            if (cnt[a[i - k]] == 0)
                kinds--;
        }
        if (kinds == k && sum > best)
            best = sum;
    }
    return best;
}

int main(void)
{
    int a[] = {4, 2, 4, 5, 6, 9, 9, 3};
    printf("best sum: %d\n", distinct_window(a, 8, 4));
    return 0;
}
```

</details>

```text id="lc2461-out" output-of="distinct_window.c"
best sum: 24
```

<SeeLink src="verify/see/distinct_window.c" output="lc2461-out" label="Step through this in See" />

### Trace on our example {#lc2461-trace}

The trace prints one line for every value of $i$.

- At $i = 0$, 1 and 2 the window is still filling. The values 4, 2 and 4 enter, `sum` becomes 4, 6 and 10, and at $i = 2$ the second 4 makes `cnt[4]` equal to 2 while `kinds` stays at 2.
- At $i = 3$ the first window, positions 0 to 3, is complete with `sum` equal to 15. The values are 4, 2, 4, 5, so `kinds` is 3, which is less than 4, and nothing is recorded.
- At $i = 4$ the value 6 enters and the first 4 leaves. The count of 4 drops from 2 to 1, so the 4 is still in the window and `kinds` is not reduced. Now `kinds` is 4, the window of positions 1 to 4 is all different, `sum` is 17 and `best` becomes 17.
- At $i = 5$ the 9 enters and the 2 leaves. The count of 2 reaches 0, so `kinds` drops by 1 for the 2 and rises by 1 for the 9, and stays at 4. The sum is 24 and `best` becomes 24.
- At $i = 6$ the second 9 enters, `cnt[9]` becomes 2 and `kinds` does not grow, while the 4 leaves and its count reaches 0, so `kinds` falls to 3. The sum 29 is the largest seen, but `kinds` is 3, so it is rejected.
- At $i = 7$ the 3 enters and the 5 leaves, `kinds` is 3 again, the sum 27 is rejected and `best` remains 24.

<details><summary>Trace of the run</summary>

```text id="lc2461-trace" output-of="distinct_window_trace.c"
n = 8, k = 4
i = 0: 4 enters (cnt[4] = 1), sum = 4, kinds = 1, window still filling, best = 0
i = 1: 2 enters (cnt[2] = 1), sum = 6, kinds = 2, window still filling, best = 0
i = 2: 4 enters (cnt[4] = 2), sum = 10, kinds = 2, window still filling, best = 0
i = 3: 5 enters (cnt[5] = 1), sum = 15, kinds = 3, window 0..3 has a repeat, best = 0
i = 4: 6 enters (cnt[6] = 1), 4 leaves (cnt[4] = 1), sum = 17, kinds = 4, window 1..4 distinct, best = 17
i = 5: 9 enters (cnt[9] = 1), 2 leaves (cnt[2] = 0), sum = 24, kinds = 4, window 2..5 distinct, best = 24
i = 6: 9 enters (cnt[9] = 2), 4 leaves (cnt[4] = 0), sum = 29, kinds = 3, window 3..6 has a repeat, best = 24
i = 7: 3 enters (cnt[3] = 1), 5 leaves (cnt[5] = 0), sum = 27, kinds = 3, window 4..7 has a repeat, best = 24
best sum: 24
```

</details>

### Cost and edge cases {#lc2461-cost}

The loop runs $n$ times. Each pass makes at most two table updates, two tests on counts and one comparison with `best`, all of constant cost, so the time is $\Theta(n)$. The extra memory is the table of 1001 integers and a few counters, which is $\Theta(V)$ for values up to $V$ and constant when the value range is fixed. The direct method needs about $k^2/2$ steps for every window, which is the 62 million of the earlier example for $n = 1000$.

Edge cases:

- With $k = 1$ every window is a single value, so the answer is the largest value, 9 for our example.
- With $k = n$ and a repeat inside the row, the only window is rejected and the answer is 0. For our example with $k = 8$ the answer is 0.
- If $k > n$ the guard returns 0 before the table is touched, and an empty row returns 0 as well.
- The row 1 2 3 with $k = 3$ has one window with three different values and gives 6.
- If all values are equal, as in 5 5 5 with $k = 2$, no window qualifies and the answer is 0.
- The row 1000 1 1000 with $k = 2$ gives 1001, which uses the top of the table range.
- The row 3 1 3 1 3 with $k = 2$ gives 4, because every window is 3 1 or 1 3.
- Overflow: with at most 100000 values of at most 1000 the sum is at most 100000000, which fits in an `int`, whose largest value is 2147483647. If the values could be as large as 100000, the sum could reach 10000000000, and the sum and `best` should be `long long`.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep the window's sum, a table of how often each value occurs in the window, and the number of different values. The window has no repeat exactly when the number of different values equals $k$. Each slide updates these in constant time, so the whole scan is linear, and the extra space is proportional to the range of values."
>
> **Usual follow-ups.** What if the values are large or arbitrary? Replace the table by a hash map from value to count, and use a 64-bit sum. Why does `kinds` equal to $k$ guarantee a full window? The number of different values never exceeds the number of elements in the window. Why not keep a set of the window's values? A value may be inside twice, and removing one copy must not delete it, so counts are needed. What about the longest window with no repeated value, where the length is not fixed? That is the variable-window version, where the left end moves while some count is 2. What happens with ties? The strict `>` keeps the first best window.
>
> **Classic mistakes.** Recording the sum without checking `kinds` returns 29 for our example. Starting the removal at $i > k$ instead of $i \ge k$ leaves a window one element too long. Forgetting to lower `kinds` when a count reaches 0, or lowering it when a count merely decreases, ruins the test. A table smaller than the range of values writes outside the array. Returning something other than 0 when no window qualifies contradicts the problem.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## Two kinds of hidden window {#carry-away}

In the first problem the window length was hidden in the data: the number of 1s fixes the length of the final block, and the circle turns the start positions into a loop with an index taken modulo $n$. Whenever a problem asks for a block of a known size on a ring, the same window with a remainder applies. In the second problem the length was given, and the difficulty was the condition. A running sum together with a table of counts and a counter of kinds turns the question "are all values different?" into a comparison of two numbers.

Both solutions slide a fixed window and run in linear time. The first uses constant extra space, and the second uses a table whose size is the range of values.

<Quiz id="q6" />
