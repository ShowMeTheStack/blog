---
title: "Sliding Window, Round 2, 14: Window Maximum with a Monotonic Deque"
slug: "sliding-window-problems-14"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the largest value in every window of k consecutive elements in one pass, using a deque of indices whose values decrease from front to back. The chapter derives why each index enters and leaves the deque once, traces an example and lists the edge cases."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 215
teaches: [lc239-sliding-window-maximum]
mentions: [sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, monotonic-stack-and-queue, sliding-window-problems-13]
merged_from: []
---

A [fixed-size window](/array-problem-patterns#fixed-window) slides over an array one position at a time. For a sum or an average the update is cheap: add the value that enters and subtract the value that leaves. Round 1 solved the easier window problems this way.

The maximum of a window has no such update. When the value that leaves is the current maximum, the new maximum depends on every other value left in the window, and the running total gives no hint about them. This chapter solves that with a deque that keeps only the candidates that can still become a maximum, the same idea as a [monotonic stack](/monotonic-stack-and-queue#invariant) applied at the back of a [deque](/dsa-queues#deque-adt). The chapter has one problem, and the theory behind it is in the section on [window maxima](/monotonic-stack-and-queue#window-max).

## The largest value in every window {#lc239}

Practise it on LeetCode: 239. Sliding Window Maximum.

Given an array $a$ of $n$ integers and a window length $k$, report the largest value in each window of $k$ consecutive elements, from the leftmost window to the rightmost. There are $n - k + 1$ windows, so the answer has that many numbers.

Our example is the array 4 7 3 2 1 5 3 3 8 with $k = 3$. It has 9 values and therefore 7 windows. Reading them from left to right gives these maxima.

| Window | Values | Maximum |
|---|---|---|
| 0 to 2 | 4 7 3 | 7 |
| 1 to 3 | 7 3 2 | 7 |
| 2 to 4 | 3 2 1 | 3 |
| 3 to 5 | 2 1 5 | 5 |
| 4 to 6 | 1 5 3 | 5 |
| 5 to 7 | 5 3 3 | 5 |
| 6 to 8 | 3 3 8 | 8 |

The answer is 7 7 3 5 5 5 8. Two simple inputs show what a solution has to handle. On 1 2 3 4 5 every new value is the largest in its window, so the maxima are 3 4 5. On 5 4 3 2 1 the largest value is always the oldest one in the window, so the maxima are 5 4 3 and each maximum leaves the window right after it is reported.

### Brute force {#lc239-brute}

The direct method scans every window and keeps the largest value it sees. For our example that is 7 windows of 3 values each, which is 21 reads. In general there are $n - k + 1$ windows and each costs $k$ reads, so the time is about $n \cdot k$. For $n = 100000$ and $k = 1000$ this is 99 001 000 reads, close to a hundred million, although the array has only a hundred thousand values. When $k$ is about half of $n$ the cost grows like $n^2$.

The waste is easy to see. The first window (0 to 2) and the second (1 to 3) share two values, yet the second scan starts from nothing and reads them again.

<details><summary>Brute force program</summary>

```c title="window_max_brute.c"
#include <stdio.h>

/* The same answer the slow way: scan every
   window. */
int window_max_brute(const int a[], int n, int k,
                     int out[])
{
    int w, j, best;
    if (k < 1 || k > n)
        return 0;
    for (w = 0; w + k <= n; w++) {
        best = a[w];
        for (j = w + 1; j < w + k; j++)
            if (a[j] > best)
                best = a[j];
        out[w] = best;
    }
    return n - k + 1;
}

int main(void)
{
    int a[9] = {4, 7, 3, 2, 1, 5, 3, 3, 8};
    int out[9];
    int n = 9, k = 3, w, i;
    w = window_max_brute(a, n, k, out);
    for (i = 0; i < w; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="window_max_brute.c"
7 7 3 5 5 5 8 
```

</details>

### The key observation {#lc239-idea}

Look at the window 4 7 3 and ask which of its values could ever be the answer to a window that contains it. The 4 comes before the 7 and is smaller. Every window that contains the 4 and the 7 gives the 7 at least as good a claim, and since the 4 is older, it leaves the window first. So the 4 can never be the maximum of any window, and it can be forgotten at once.

The general rule is this. If an older value is not larger than a newer value, the older value can never be the maximum of any window from now on. It leaves no later than the newer value does, and while both are present the newer one is at least as large. This is the same rule that a monotonic stack applies when it pops smaller values.

Apply the rule every time a value arrives and the candidates that remain are in strictly decreasing order of value as we read from the oldest to the newest. The first candidate is the largest one, so it is the maximum of the window. Two jobs remain:

- A new value removes candidates from the back as long as they are not larger than it, and then joins at the back.
- The front candidate can be too old. When its index falls out of the window, it is removed from the front.

Removal at both ends and insertion at the back is exactly what a deque offers. The deque stores indices instead of values, because an index tells us both the value (look it up in $a$) and the age of the candidate (compare it with the start of the window).

<Quiz id="q1" />

### The solution in C {#lc239-code}

The function receives the array, its length, the window length, a work array `dq` with room for $n$ indices and the output array. The deque lives in `dq[front .. back - 1]`, so the front is `dq[front]` and the back is `dq[back - 1]`. Each pass of the loop handles the value $a[i]$ in three steps.

1. The `while` loop pops from the back every candidate whose value is at most $a[i]$. Using `<=` removes equal values as well. An older copy of the same value can never be needed, because the newer copy lasts longer.
2. The index $i$ is pushed at the back.
3. If the front index is `i - k` or smaller, it lies before the window that ends at $i$, so `front++` drops it. One such drop is enough per step, since at most one index leaves the window when it slides by one position.

The answer for the window ending at $i$ exists once $i \ge k - 1$, because only then a full window has been seen, and it is `a[dq[front]]`. The deque is never empty at that point, since step 2 has just pushed $i$, and $i$ is inside the window. A call with `k < 1` or `k > n` returns 0 windows and touches nothing.

```c id="lc239-core"
int window_max(const int a[], int n, int k,
               int dq[], int out[])
{
    /* the deque is dq[front .. back - 1] */
    int front = 0, back = 0;
    int i, w = 0;
    if (k < 1 || k > n)
        return 0;
    for (i = 0; i < n; i++) {
        while (back > front &&
               a[dq[back - 1]] <= a[i])
            /* smaller, older: never wins */
            back--;
        dq[back++] = i;
        if (dq[front] <= i - k)
            /* the front left the window */
            front++;
        if (i >= k - 1)
            /* the front is the maximum */
            out[w++] = a[dq[front]];
    }
    return w;
}
```

<details><summary>Full program</summary>

```c title="window_max.c"
#include <stdio.h>

/* out[w] = the largest of a[w] .. a[w + k - 1],
   for every window w. dq is room for n indices.
   Returns the number of windows, n - k + 1, or 0
   if k < 1 or k > n. */
int window_max(const int a[], int n, int k,
               int dq[], int out[])
{
    /* the deque is dq[front .. back - 1] */
    int front = 0, back = 0;
    int i, w = 0;
    if (k < 1 || k > n)
        return 0;
    for (i = 0; i < n; i++) {
        while (back > front &&
               a[dq[back - 1]] <= a[i])
            /* smaller, older: never wins */
            back--;
        dq[back++] = i;
        if (dq[front] <= i - k)
            /* the front left the window */
            front++;
        if (i >= k - 1)
            /* the front is the maximum */
            out[w++] = a[dq[front]];
    }
    return w;
}

int main(void)
{
    int a[9] = {4, 7, 3, 2, 1, 5, 3, 3, 8};
    int dq[9], out[9];
    int n = 9, k = 3, w, i;
    w = window_max(a, n, k, dq, out);
    for (i = 0; i < w; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc239-out" output-of="window_max.c"
7 7 3 5 5 5 8 
```

<SeeLink src="verify/see/window_max.c" output="lc239-out" label="Step through this in See" />

### Trace on our example {#lc239-trace}

The trace prints the deque as index:value pairs after every step. Reading it for the example gives the whole story.

- $i = 0$ and $i = 1$. The 4 enters. The 7 arrives, removes the 4 because 4 is at most 7, and becomes the only candidate. No window is complete yet.
- $i = 2$. The 3 is smaller than the 7, so nothing is popped and the deque holds 1:7 and 2:3. The first window 0 to 2 is complete, and the front gives its maximum, 7.
- $i = 3$. The 2 joins behind the 3. The window 1 to 3 still contains index 1, so the maximum is 7 again.
- $i = 4$. The 1 joins the back. Now the window is 2 to 4, and the front index 1 is outside it. It is dropped, and the new front is 2:3, so the maximum is 3.
- $i = 5$. The 5 is larger than 1, 2 and 3, so three pops empty the deque and 5:5 is the only candidate. The window 3 to 5 has maximum 5.
- $i = 6$. The 3 is smaller than the 5 and simply joins. The window 4 to 6 still has maximum 5.
- $i = 7$. The new 3 equals the 3 at the back, which is popped by the `<=` test. The deque holds 5:5 and 7:3, and the maximum is still 5.
- $i = 8$. The 8 removes the 3 and then the 5, and stands alone. The window 6 to 8 has maximum 8.

The collected maxima are 7 7 3 5 5 5 8, equal to the table above and to the brute force.

<details><summary>Trace of the run</summary>

```text id="lc239-trace" output-of="window_max_trace.c"
i = 0, a[i] = 4
   push back 0:4
   deque (index:value)  0:4
i = 1, a[i] = 7
   pop back 0:4 (4 <= 7)
   push back 1:7
   deque (index:value)  1:7
i = 2, a[i] = 3
   push back 2:3
   deque (index:value)  1:7 2:3
   window 0..2: maximum 7
i = 3, a[i] = 2
   push back 3:2
   deque (index:value)  1:7 2:3 3:2
   window 1..3: maximum 7
i = 4, a[i] = 1
   push back 4:1
   front 1 left the window 2..4, drop it
   deque (index:value)  2:3 3:2 4:1
   window 2..4: maximum 3
i = 5, a[i] = 5
   pop back 4:1 (1 <= 5)
   pop back 3:2 (2 <= 5)
   pop back 2:3 (3 <= 5)
   push back 5:5
   deque (index:value)  5:5
   window 3..5: maximum 5
i = 6, a[i] = 3
   push back 6:3
   deque (index:value)  5:5 6:3
   window 4..6: maximum 5
i = 7, a[i] = 3
   pop back 6:3 (3 <= 3)
   push back 7:3
   deque (index:value)  5:5 7:3
   window 5..7: maximum 5
i = 8, a[i] = 8
   pop back 7:3 (3 <= 8)
   pop back 5:5 (5 <= 8)
   push back 8:8
   deque (index:value)  8:8
   window 6..8: maximum 8
answer: 7 7 3 5 5 5 8
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc239-cost}

**Time.** The loop body contains an inner `while`, so it is tempting to multiply, but the pops can be counted over the whole run. Every index is pushed exactly once, which is $n$ pushes. An index leaves the deque at most once, either popped from the back or dropped from the front, so there are at most $n$ removals. The comparisons made by the `while` condition are at most one per removal plus one per step that stops the loop. The total work is therefore at most about $2n$ pushes and removals, and the time is $O(n)$, whatever $k$ is. In our example there are 9 pushes, 7 pops and 1 drop, 8 removals in all.

**Space.** The deque holds at most $k$ indices at a time, because indices older than the window are dropped. The code reserves $n$ slots for it, which is simple and enough. Besides the output the extra space is $O(k)$ at most, or $O(n)$ for the reserved array.

**Edge cases.**

- $k = 1$: each window is a single value, the deque never holds more than one index, and the answer is the array itself.
- $k = n$: there is one window and the answer is the largest value of the array.
- $k > n$, $k = 0$ or an empty array: there is no window. The function returns 0, and the caller must not read the output.
- All values equal: each new value pops its equal predecessor, so the deque has one index and the answer repeats that value. With `<` in the pop test the deque would fill up with equal values and the answer would still be correct, only the deque would be longer.
- Negative values and extreme values such as the smallest and largest `int`: the code only compares values and never adds them, so nothing overflows. Index arithmetic such as `i - k` uses small numbers.
- A strictly increasing array empties the deque at every step, and a strictly decreasing array keeps all $k$ candidates and drops one from the front at each step. Both cost $O(n)$.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** Start with the scan of every window and its cost of about $n \cdot k$. Then explain that an older value which is not larger than a newer one can never be a maximum, so the candidates form a decreasing sequence, and that a deque of indices keeps them: pop from the back while the new value is at least as large, push the new index, drop the front when it leaves the window, and read the front as the answer. Finish with the argument that each index enters and leaves once, so the time is $O(n)$.
>
> **Usual follow-ups.** The smallest value in every window needs one comparison changed, `>=` instead of `<=`. Reporting the position of the maximum needs no change, since the deque already holds indices. The blocks method described below is a second linear answer, and interviewers like to hear both. Asked for the largest value of a window that grows instead of sliding, a plain running maximum is enough.
>
> **Classic mistakes.** Storing values in the deque, so that the age of the front cannot be checked. Testing `dq[front] < i - k` instead of `<=`, which keeps an index that is one position outside the window. Writing the answer for $i < k - 1$, before the first window is complete. Using a heap that never removes expired entries, or removes them lazily without checking their index. Forgetting that the output has $n - k + 1$ entries.


### A second linear method: blocks of k {#lc239-blocks}

The deque is not the only way to reach $O(n)$. Cut the array into consecutive blocks of $k$ elements, here 4 7 3, then 2 1 5, then 3 3 8. Every window of length $k$ either is exactly one block or covers a tail of one block and a head of the next block. Two helper arrays make both cases a single comparison.

- The left array holds, for each position, the largest value from the start of its block up to that position.
- The right array holds, for each position, the largest value from that position to the end of its block.

For the example they are as follows.

```text
left maxima:  4 7 7 2 2 5 3 3 8
right maxima: 7 7 3 5 5 5 8 8 8
```

The window that starts at position $w$ ends at position $w + k - 1$. Its tail in the first block is covered by the right array at $w$, and its head in the second block by the left array at $w + k - 1$. So the answer is the larger of those two entries. For $w = 3$ the right array gives 5 and the left array at position 5 gives 5, so the maximum is 5. For $w = 6$ the right array gives 8 and the left array at position 8 gives 8. When the window is exactly one block, both entries are in that block, and the maximum of the two is still correct. Building the two arrays and answering all windows takes three passes, so the time is $O(n)$ and the extra space is $O(n)$.

## Where to practise next {#practice}

The idea of this chapter is a deque that keeps only the values that can still win. It cuts the cost of window maxima from about $n \cdot k$ to $n$, and the same loop gives window minima with one comparison reversed. To make it your own, rewrite the function from memory and test it against the brute force on random arrays. Then try the variants listed in the interview box: the smallest value in every window, the position of the largest value, and the blocks method.

<Quiz id="q4" />
