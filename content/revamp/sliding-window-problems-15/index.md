---
title: "Sliding Window, Round 2, 15: Windows with Fixed Minimum and Maximum"
slug: "sliding-window-problems-15"
date: "2026-12-24"
updated: "2026-12-24"
description: "Count the subarrays whose smallest value is a given lo and whose largest value is a given hi, in one pass that remembers three positions."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 216
teaches: [lc2444-count-subarrays-with-fixed-bounds]
mentions: [sliding-window-fixed]
prerequisites: [array-problem-patterns, monotonic-stack-and-queue, sliding-window-problems-14]
merged_from: []
---

A window is a run of neighbouring elements a[l..r]. The [fixed-size window](/array-problem-patterns#fixed-window) moves one step at a time, and the [variable-size window](/array-problem-patterns#variable-window) grows on the right and shrinks on the left. The previous chapter found the largest value of every window with a [deque of indices](/sliding-window-problems-14#lc239). This chapter also cares about the smallest and the largest value of a window, but both are given in advance, as two numbers lo and hi. That changes the job from tracking the extremes to counting the windows whose extremes equal those two numbers, and for that job three remembered positions are enough.

There is one problem: counting the windows whose smallest value is lo and whose largest value is hi. The key idea is that for a fixed right end the valid left ends form one contiguous range, so the left edge is computed instead of moved.

## Counting the windows whose smallest value is lo and largest value is hi {#lc2444}

Practise it on LeetCode: 2444. Count Subarrays With Fixed Bounds.

We are given an array a of n integers and two numbers lo and hi with lo at most hi. A window is a run a[l..r] with l at most r. We want the number of windows whose smallest value is exactly lo and whose largest value is exactly hi. A window with values between lo and hi but no lo does not count, and neither does one that holds lo and hi together with a value above hi.

Our example is a = 1 2 7 1 5 1 5 3, so n = 8, with lo = 1 and hi = 5. The 7 lies above hi, so every window that contains it is ruled out. The windows that count are 3..4, 3..5, 3..6, 3..7, 4..5, 4..6, 4..7, 5..6 and 5..7. For instance 3..5 is the run 1 5 1, with smallest value 1 and largest value 5, and 5..7 is the run 1 5 3. There are 9 of them. The count can be as large as n(n+1)/2, which is why the function returns a long.

### Brute force {#lc2444-brute}

The direct method tries every left end l. For each l it extends r one step at a time and keeps the smallest value mn and the largest value mx seen so far, which costs one comparison each per step. As soon as mn drops below lo or mx rises above hi, every longer window from this l is also out, so the inner loop stops. Otherwise a window with mn equal to lo and mx equal to hi is counted.

In the worst case no value is ever out of range, and the loops visit all n(n+1)/2 windows. For our n = 8 that is 36 windows. For n = 100000 it is 5,000,050,000 windows, which is far too slow. The program below is the brute force. It prints the same 9 as the fast version.

<details><summary>Brute force program</summary>

```c title="fixed_bounds_brute.c"
#include <stdio.h>

/* The slow way: every window l..r, with its
   smallest and largest value kept as r grows. */
long fixed_bounds_brute(const int a[], int n,
                        int lo, int hi)
{
    int l, r, mn, mx;
    long total = 0;
    for (l = 0; l < n; l++) {
        mn = a[l];
        mx = a[l];
        for (r = l; r < n; r++) {
            if (a[r] < mn)
                mn = a[r];
            if (a[r] > mx)
                mx = a[r];
            if (mn < lo || mx > hi)
                break;  /* stays out */
            if (mn == lo && mx == hi)
                total++;
        }
    }
    return total;
}

int main(void)
{
    int a[] = {1, 2, 7, 1, 5, 1, 5, 3};
    long w = fixed_bounds_brute(a, 8, 1, 5);
    printf("%ld windows\n", w);
    return 0;
}
```

```text output-of="fixed_bounds_brute.c"
9 windows
```

</details>

### The key observation {#lc2444-idea}

Fix the right end r and ask which left ends l give a valid window a[l..r]. Three facts answer the question.

First, a value outside [lo, hi] ruins every window that contains it. Let bad be the position of the last such value at or before r, or -1 if there is none. Every valid window ending at r then starts at bad + 1 or later.

Second, inside a stretch where every value lies in [lo, hi], the smallest value of a window is exactly lo when the window holds a lo, and the largest is exactly hi when it holds a hi. Values in between cannot change either extreme. The window a[l..r] holds a lo exactly when l is at most last_lo, the last position of lo up to r. It holds a hi exactly when l is at most last_hi. So both conditions hold when l is at most m, the smaller of last_lo and last_hi.

Third, the valid left ends for this r are therefore bad + 1, bad + 2, up to m. That is m - bad of them when m is larger than bad, and none otherwise. We add this number for every r. With -1 standing for "before the array", the first valid start when bad is -1 is index 0.

A small array shows the three facts at work. Take a = 4 1 3 5 2 with lo = 1 and hi = 5. No value is out of range, so bad stays at -1. The 1 sits at index 1 and the 5 at index 3. When r = 3, last_lo is 1 and last_hi is 3, so m is 1 and the valid starts are 0 and 1. These give the runs 4 1 3 5 and 1 3 5. The start 2 would give 3 5, which has no 1, so it is rightly excluded. When r = 4 the new value 2 lies in between and changes nothing, so the same two starts count again, and the total for this array is 4.

It is worth asking why a window that holds both lo and hi, with every value in range, must have exactly these extremes. Every value in the window is at least lo, because none is below lo, and the window holds a lo, so its smallest value is lo. By the same argument its largest value is hi. The converse also holds: a window with smallest value lo has a lo in it and has no value below lo. This is why the whole condition reduces to "no bad value inside, and both a lo and a hi inside".

The left edge does not creep forward here. The range of valid starts can shrink to nothing when a bad value arrives and reappear later, so a pointer that only moves right would not work. The range is computed from three remembered positions at every step.

It is natural to ask whether a two-pointer window could do the same job, with the left pointer moving forward whenever the window becomes invalid. The trouble is that validity is not monotone in the left end. For a fixed r, the starts that work form a range with both a lower end, set by bad, and an upper end, set by m, and a window can fail because it is too long (it holds a bad value) or because it is too short (it lacks a lo or a hi). A single pointer that only moves right cannot represent a range with two ends, which is why the program tracks the two ends separately.


<Quiz id="q1" />

### The solution in C {#lc2444-code}

Before the code, here is the invariant that the loop maintains. After the step for r, last_lo is the position of the last lo among a[0..r], or -1 if there is none. The same holds for last_hi and for bad with their own conditions. The number added at step r equals the number of starts l for which a[l..r] is a valid window, and every valid window has exactly one right end, so summing over r counts each window once.

The function keeps last_lo, last_hi and bad, all starting at -1 for "not seen yet". The loop reads one value per step. The first test records a value outside [lo, hi] as bad. The next two tests update the last positions of lo and of hi; when lo equals hi both fire on the same value, which is correct. Then m is set to the smaller of the two last positions, and if m is greater than bad the range bad + 1 .. m contributes m - bad windows. No reset of last_lo or last_hi is needed after a bad value, because while both are at most bad the value of m is at most bad and the test adds nothing.

```c id="lc2444-core"
long fixed_bounds(const int a[], int n,
                  int lo, int hi)
{
    int last_lo = -1, last_hi = -1;
    int bad = -1, r, m;
    long total = 0;
    for (r = 0; r < n; r++) {
        if (a[r] < lo || a[r] > hi)
            bad = r;  /* ruins windows */
        if (a[r] == lo)
            last_lo = r;
        if (a[r] == hi)
            last_hi = r;
        m = last_lo;
        if (last_hi < m)
            m = last_hi;  /* earlier one */
        if (m > bad)  /* starts bad+1..m */
            total += m - bad;
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="fixed_bounds.c"
#include <stdio.h>

/* Counts the windows of a[0..n-1] whose smallest
   value is lo and whose largest value is hi. */
long fixed_bounds(const int a[], int n,
                  int lo, int hi)
{
    int last_lo = -1, last_hi = -1;
    int bad = -1, r, m;
    long total = 0;
    for (r = 0; r < n; r++) {
        if (a[r] < lo || a[r] > hi)
            bad = r;  /* ruins windows */
        if (a[r] == lo)
            last_lo = r;
        if (a[r] == hi)
            last_hi = r;
        m = last_lo;
        if (last_hi < m)
            m = last_hi;  /* earlier one */
        if (m > bad)  /* starts bad+1..m */
            total += m - bad;
    }
    return total;
}

int main(void)
{
    int a[] = {1, 2, 7, 1, 5, 1, 5, 3};
    long w = fixed_bounds(a, 8, 1, 5);
    printf("%ld windows\n", w);
    return 0;
}
```

</details>

```text id="lc2444-out" output-of="fixed_bounds.c"
9 windows
```

<SeeLink src="verify/see/fixed_bounds.c" output="lc2444-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc2444-trace}

The trace prints, for each r, the value a[r] and the four variables, followed by what the step adds. The line starting at r = 0 sees a 1, which is lo, so last_lo becomes 0. No 5 has appeared, so last_hi is still -1, m is -1 and nothing is added. At r = 1 the value 2 lies in between and changes nothing.

At r = 2 the 7 arrives and bad becomes 2. The 1 at index 0 can no longer start a valid window, even though last_lo still says 0, because any window from index 0 up to a 5 would contain the 7. At r = 3 a new 1 sets last_lo to 3, but there is still no 5 after the 7, so m remains -1.

At r = 4 the first 5 appears and last_hi becomes 4. Now m is the smaller of 3 and 4, which is 3, and bad is 2, so one start is valid: 3..4, which is the run 1 5. The total is 1. At r = 5 another 1 moves last_lo to 5, which is later than last_hi = 4, so m is 4. The starts 3 and 4 are valid and the step adds 2, giving 3. The window 5..5 is just the value 1, which holds no 5, so it is correctly left out.

At r = 6 a second 5 moves last_hi to 6, m becomes 5 and the starts 3, 4 and 5 give 3 windows, so the total is 6. Finally the 3 at r = 7 lies in between and changes nothing, so the same 3 starts count again and the total reaches 9, as the brute force found.

<details><summary>Trace of the run</summary>

```text id="lc2444-trace" output-of="fixed_bounds_trace.c"
a = 1 2 7 1 5 1 5 3 (n = 8), lo = 1, hi = 5
windows with smallest 1 and largest 5: 3..4 3..5 3..6 3..7 4..5 4..6 4..7 5..6 5..7 (9)
start: last_lo = -1, last_hi = -1, bad = -1, total = 0
 r = 0: a[r] = 1 is lo, last_lo = 0
    last_lo = 0, last_hi = -1, bad = -1, m = -1: no start, adds 0, total = 0
 r = 1: a[r] = 2 is in between, nothing changes
    last_lo = 0, last_hi = -1, bad = -1, m = -1: no start, adds 0, total = 0
 r = 2: a[r] = 7 is out of range, bad = 2
    last_lo = 0, last_hi = -1, bad = 2, m = -1: no start, adds 0, total = 0
 r = 3: a[r] = 1 is lo, last_lo = 3
    last_lo = 3, last_hi = -1, bad = 2, m = -1: no start, adds 0, total = 0
 r = 4: a[r] = 5 is hi, last_hi = 4
    last_lo = 3, last_hi = 4, bad = 2, m = 3: starts 3..3, adds 1, total = 1
 r = 5: a[r] = 1 is lo, last_lo = 5
    last_lo = 5, last_hi = 4, bad = 2, m = 4: starts 3..4, adds 2, total = 3
 r = 6: a[r] = 5 is hi, last_hi = 6
    last_lo = 5, last_hi = 6, bad = 2, m = 5: starts 3..5, adds 3, total = 6
 r = 7: a[r] = 3 is in between, nothing changes
    last_lo = 5, last_hi = 6, bad = 2, m = 5: starts 3..5, adds 3, total = 9
9 windows
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc2444-cost}

The loop runs n times, and each step does three comparisons for the tests, at most three assignments, one minimum and one subtraction. The time is therefore proportional to n, and the extra space is four ints and one long, a constant. The brute force visits up to n(n+1)/2 windows, which grows with the square of n.

The count itself can reach n(n+1)/2. For n = 100000 that is 5,000,050,000, larger than the biggest 32-bit int, 2,147,483,647, so total is a long. A 32-bit total would overflow once n is 65536 or more.

The same program reads naturally as a stream: after each value, total is the answer for the prefix read so far. If a longer array is split into stretches by the values outside [lo, hi], each stretch is handled independently and the totals add up, which is what the single variable bad achieves without any explicit splitting.

Edge cases follow from the same three positions. On our array, hi = 7 gives 16 windows, since nothing is out of range any more and every window through index 2 and some 1 counts. With lo = 2 and hi = 5 the answer is 0, because every window holding the 2 and a 5 also holds the 7 or a 1 below lo. If lo is larger than hi, every value is out of range, bad equals r at each step and the answer is 0. An empty array gives 0. The array 2 2 2 with lo = hi = 2 gives 6, every window, since both last positions move together. If hi never occurs, as in 1 1 1 1 with lo = 1 and hi = 5, last_hi stays at -1 and the answer is 0. Negative values need no special care, and neither do the extreme int values as bounds, because the code only compares values and does arithmetic on positions.

> [!NOTE] Interview corner
> **What to say aloud.** "For a fixed right end, the valid left ends form one contiguous range. It starts after the last value outside [lo, hi] and ends at the earlier of the last lo and the last hi. I keep those three positions, add the length of the range at every step, and use a 64-bit type for the total. One pass and constant memory."
>
> **Follow-up questions.** If the interviewer asks what happens when lo equals hi, the answer is that the code still works, because both last positions update on the same value and the counted windows are the runs of that value. If asked whether the method works on a stream, the answer is yes: it needs constant memory and the running total is the answer so far. If asked why the smaller of the two last positions is used, say that the start must be at or before both of them. If the bounds are not given and the task is to count windows with the largest value minus the smallest value at most a limit, the extremes move, and the two monotonic deques of the [previous chapter](/sliding-window-problems-14#lc239) are needed.
>
> **Classic mistakes.** Testing only one side of the range when deciding bad. Taking the later of the two last positions instead of the earlier. Adding 1 for every r instead of m - bad. Setting bad to r - 1, which is off by one. Summing into an int. Moving a left pointer forward step by step, which fails because the valid range can disappear and come back. Recomputing the smallest and largest value of each window, which is the brute force.

<Quiz id="q4" />

## Where the same idea applies {#variations}

A value outside the allowed range cuts the array into clean stretches. Inside one stretch, the number of valid starts for a right end r is the distance from the cut to the earlier of the two last positions. The same reasoning counts the windows that hold only lo as the smallest value: drop last_hi and use last_lo alone as m. Three remembered positions and one pass replace a search over all n(n+1)/2 windows.
