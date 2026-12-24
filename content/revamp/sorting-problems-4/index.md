---
title: "Sorting, Round 2, 4: Smallest Gap Between Clock Times"
slug: "sorting-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the smallest gap between any two clock times on a 24 hour clock by converting to minutes, sorting, and checking neighbours plus the pair across midnight."
tags: [data-structures, algorithms, interview-problems, sorting, c]
series: "Data Structures and Algorithms"
series_order: 191
teaches: [lc539-minimum-time-difference]
mentions: [decision-tree-model, comparison-sort-lower-bound, log-factorial-stirling, counting-sort]
prerequisites: [sorting-lower-bound-and-linear-sorts, sorting-problems-3]
merged_from: []
---

Sorting is useful far beyond putting a list in order. Earlier chapters showed that a sort which only compares values needs about $n \log n$ comparisons in the worst case (see [the comparison lower bound](/sorting-lower-bound-and-linear-sorts#lower-bound)), that the library call `qsort` delivers that cost in one line, and that keys from a small known range can be sorted faster by [counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort). The first round of sorting problems used these tools on easier tasks, such as moving even numbers before odd ones, finding closest pairs after a sort, and ordering numbers by a comparison rule (see [the previous sorting chapter](/sorting-problems-3)). This chapter starts the second round with one problem that combines three of those ideas.

## How to recognise this pattern {#recognise}

Reach for a sort when the problem has one of these signals.

1. The question asks for a smallest difference, a closest pair or a nearest neighbour. After a sort, only values that sit next to each other can be the answer.
2. The values live on a circle, such as clock times, angles or days of the week. After a sort there is one more pair to check, the last value and the first value going round the circle.
3. The keys come from a small fixed range, such as the 1440 minutes of a day or the 26 letters. A counting sort or an array of flags then costs $O(n + \text{range})$, and having more items than the range means two items are equal.
4. The items must be ordered by a derived key, such as minutes computed from a string. Convert each item to the key first and sort the keys.

The pattern does not fit an exact pair sum in an unsorted array, which suits a hash map. It also does not fit a request for only the $k$ smallest values, which suits a heap.

The one problem below asks for the smallest gap between clock times. It uses the first two signals directly, and its last section applies the third.

## The closest two clock times {#lc539}

Practise it on LeetCode: 539. Minimum Time Difference.

A clock shows times as text such as "13:00" on a 24 hour clock, from "00:00" to "23:59". You are given $n \ge 2$ such times, in any order. The gap between two times is the shorter way round the clock, so "23:50" and "00:05" are 15 minutes apart, and the long way round, 1425 minutes, does not count. Two equal times have gap 0. The task is to return the smallest gap, in minutes, between any two of the given times.

Our example has $n = 5$ times: 13:00, 23:45, 08:30, 00:15 and 09:15. The times 08:30 and 09:15 are 45 minutes apart. The times 23:45 and 00:15 are only 30 minutes apart, because the shorter way goes past midnight. The answer is 30.

### Brute force {#lc539-brute}

The direct method looks at every pair of times. For each pair it converts both times to minutes after midnight, takes the difference $d$ as a positive number, and replaces it by $1440 - d$ when that is smaller, because a day has 1440 minutes and the other way round the clock is $1440 - d$. The smallest value over all pairs is the answer.

The helper `to_minutes` reads the text "HH:MM". Characters 0 and 1 are the hour digits, character 2 is the colon, and characters 3 and 4 are the minute digits. A digit character minus `'0'` is the digit's value, so "13:00" becomes $13 \times 60 + 0 = 780$.

The number of pairs is $\frac{n(n-1)}{2}$. For our 5 times that is 10 pairs. For $n = 20000$, a typical size limit, it is 199,990,000 pairs, about 200 million, which is too slow when a better method exists.

<details><summary>Brute force program</summary>

```c title="time_gap_brute.c"
#include <stdio.h>

#define DAY 1440

static int to_minutes(const char *t)
{
    int h = (t[0] - '0') * 10 + (t[1] - '0');
    int min = (t[3] - '0') * 10 + (t[4] - '0');
    return h * 60 + min;
}

/* Brute force: every pair i < j. The gap of a pair
   is the shorter way round the clock: d, or 1440 - d
   when that is shorter. */
int time_gap_brute(const char *t[], int n)
{
    int i, j, best = DAY;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            int d = to_minutes(t[i]);
            d -= to_minutes(t[j]);
            if (d < 0)
                d = -d;
            if (DAY - d < d)
                d = DAY - d;
            if (d < best)
                best = d;
        }
    return best;
}

int main(void)
{
    const char *t[] = {"13:00", "23:45", "08:30", "00:15", "09:15"};
    printf("smallest gap = %d minutes\n", time_gap_brute(t, 5));
    return 0;
}
```

```text output-of="time_gap_brute.c"
smallest gap = 30 minutes
```

</details>

### The key observation {#lc539-idea}

Convert every time to minutes after midnight, so that each time becomes a number from 0 to 1439, and sort the numbers. Now only neighbours need to be compared. Suppose two values $a < c$ are not neighbours, so some value $b$ lies between them. Then $b - a$ and $c - b$ are both smaller than $c - a$, so the pair $(a, c)$ cannot be the closest pair. A closest pair is therefore always a pair of neighbours, and the $\frac{n(n-1)}{2}$ pairs reduce to $n - 1$ gaps.

One more pair needs a look. The clock is a circle, so the last time of the day and the first time are also neighbours, and the gap between them goes past midnight. With the sorted minutes in `m[0]` to `m[n-1]`, that gap is `m[0] + 1440 - m[n-1]`. The answer is the smallest of the $n - 1$ neighbour gaps and this one.

For our example the sorted minutes are 15, 510, 555, 780 and 1425. The neighbour gaps are 495, 45, 225 and 645, and the gap across midnight is $15 + 1440 - 1425 = 30$. The smallest is 30.

It helps to picture the minutes as marks on a straight line from 0 to 1440 with the five times placed on it. Between neighbouring marks the line shows the gap directly. The circle closes the line, so the right end at 1440 is the same place as the left end at 0, and the gap from the last mark at 1425 round to the first mark at 15 + 1440 is the extra pair. Everything else about the problem is the same as finding the closest two numbers on a line.

<Quiz id="q1" />

### The solution in C {#lc539-code}

The function below follows the observation. The caller provides the work array `m`, so the function allocates no memory of its own. The helper `to_minutes` and the comparator `cmp_int` are in the full program. The comparator returns `(u > v) - (u < v)`, which is negative, zero or positive without risking the overflow that `u - v` can cause for large values.

The function has four steps. The first loop converts every string to minutes. The call to `qsort` sorts the minutes. The second loop compares each neighbour gap `m[i] - m[i - 1]` with `best`. The last `if` handles the pair across midnight. Reading the code once more in order: the comparator is only a helper for `qsort`, and `sizeof m[0]` is the size of one element, so the call sorts exactly the first `n` integers of `m`. The loop over neighbours starts at `i = 1` because gap number `i` needs both `m[i]` and `m[i - 1]`. The last `if` uses `m[n - 1]`, the largest value, and `m[0]`, the smallest, so it measures the distance from the last time of the day forward to the first time of the next day. Because a sorted array has `m[i] >= m[i - 1]`, no absolute value is needed anywhere.

The variable `best` starts at 1440, which is safe because with $n \ge 2$ the shorter way round between two times is at most 720 minutes, so a real gap always replaces it.

```c id="lc539-core"
/* n >= 2 clock times. m is a work array of n ints.
   Returns the smallest gap in minutes between any
   two of the times, going round the clock. */
int time_gap(const char *t[], int n, int m[])
{
    int i, best = DAY;
    for (i = 0; i < n; i++)
        m[i] = to_minutes(t[i]);
    qsort(m, n, sizeof m[0], cmp_int);
    for (i = 1; i < n; i++)
        if (m[i] - m[i - 1] < best)
            best = m[i] - m[i - 1];
    /* the pair that goes past midnight */
    if (m[0] + DAY - m[n - 1] < best)
        best = m[0] + DAY - m[n - 1];
    return best;
}
```

<details><summary>Full program</summary>

```c title="time_gap.c"
#include <stdio.h>
#include <stdlib.h>

#define DAY 1440

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* "HH:MM" (24 hour clock) -> minutes since 00:00 */
static int to_minutes(const char *t)
{
    int h = (t[0] - '0') * 10 + (t[1] - '0');
    int min = (t[3] - '0') * 10 + (t[4] - '0');
    return h * 60 + min;
}

/* n >= 2 clock times. m is a work array of n ints.
   Returns the smallest gap in minutes between any
   two of the times, going round the clock. */
int time_gap(const char *t[], int n, int m[])
{
    int i, best = DAY;
    for (i = 0; i < n; i++)
        m[i] = to_minutes(t[i]);
    qsort(m, n, sizeof m[0], cmp_int);
    for (i = 1; i < n; i++)
        if (m[i] - m[i - 1] < best)
            best = m[i] - m[i - 1];
    /* the pair that goes past midnight */
    if (m[0] + DAY - m[n - 1] < best)
        best = m[0] + DAY - m[n - 1];
    return best;
}

int main(void)
{
    const char *t[] = {"13:00", "23:45", "08:30", "00:15", "09:15"};
    int m[5];
    printf("smallest gap = %d minutes\n", time_gap(t, 5, m));
    return 0;
}
```

</details>

```text id="lc539-out" output-of="time_gap.c"
smallest gap = 30 minutes
```

<SeeLink src="verify/see/time_gap.c" output="lc539-out" label="Step through this in See" />

### Trace on our example {#lc539-trace}

The trace prints the conversion first. Each time becomes minutes: 13:00 is $13 \times 60 + 0 = 780$, 23:45 is 1425, 08:30 is 510, 00:15 is 15 and 09:15 is 555. After the sort the array is 15, 510, 555, 780, 1425.

The variable `best` starts at 1440. At `i = 1` the gap is $510 - 15 = 495$, which is smaller than `best`, so `best` becomes 495. At `i = 2` the gap is $555 - 510 = 45$, so `best` becomes 45. At `i = 3` the gap is $780 - 555 = 225$ and at `i = 4` it is $1425 - 780 = 645$. Neither is smaller than 45, so `best` stays 45.

The last step checks the pair across midnight: $15 + 1440 - 1425 = 30$. This is smaller than 45, so `best` becomes 30, the same answer that the brute force gave.

<details><summary>Trace of the run</summary>

```text id="lc539-trace" output-of="trace_time_gap.c"
13:00 -> 13 * 60 + 0 = 780
23:45 -> 23 * 60 + 45 = 1425
08:30 -> 8 * 60 + 30 = 510
00:15 -> 0 * 60 + 15 = 15
09:15 -> 9 * 60 + 15 = 555
sorted: 15 510 555 780 1425
start: best = 1440
i = 1: m[1] - m[0] = 510 - 15 = 495 < best, best = 495
i = 2: m[2] - m[1] = 555 - 510 = 45 < best, best = 45
i = 3: m[3] - m[2] = 780 - 555 = 225, not smaller, best stays 45
i = 4: m[4] - m[3] = 1425 - 780 = 645, not smaller, best stays 45
past midnight: m[0] + 1440 - m[4] = 15 + 1440 - 1425 = 30 < best, best = 30
answer 30
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc539-cost}

**Time.** Converting the strings takes $n$ steps of constant work. The sort takes $O(n \log n)$. The neighbour loop does $n - 1$ subtractions and the midnight pair adds one more. The total is $O(n \log n)$. For $n = 20000$ the sort uses roughly $20000 \times 15 = 300000$ comparisons, against 199,990,000 pairs for the brute force.

**Space.** The array `m` holds $n$ integers, so the extra space is $O(n)$. If the caller allows the input to be reordered and already holds integers, the sort can be done in place.

**Why the sort dominates.** Every other step is a single pass, so the work grows like $n$. A comparison sort cannot do better than about $n \log n$ comparisons in the worst case, which is why the next idea replaces the sort itself.

**A linear-time version.** The keys are whole minutes from 0 to 1439, so a counting sort applies. Keep an array of 1440 flags, set the flag of each time's minute, and scan the flags in increasing order, remembering the previous set minute. This costs $O(n + 1440)$. It also gives a shortcut: a day has only 1440 different minutes, so a list of more than 1440 times must repeat one, and the answer is 0 without any scanning. A repeat found while setting the flags also ends the work with the answer 0.

**Edge cases.**
- Two equal times, such as "05:30" twice, give 0. The sorted neighbours are equal and their difference is 0.
- "00:00" and "23:59" give 1. The sorted neighbour gap is 1439, and only the pair across midnight shows the true gap.
- "12:00" and "00:00" give 720, the largest gap that two times can have. This is why `best = 1440` is a safe start.
- Three evenly spread times, "06:00", "14:00" and "22:00", give 480. Two neighbour gaps are 480 and the pair across midnight is also 480.
- A list of 1441 times always contains a repeat, so the answer is 0.
- Seconds or a 12 hour clock with am and pm are different problems. Convert everything to one circle first.

> [!NOTE] Interview corner
> **What to say aloud.** I convert each time to minutes after midnight, which gives numbers from 0 to 1439. After sorting, the smallest gap is between two neighbours, because a value that lies between two others is closer to each of them. I also compare the last and the first value across midnight, since the clock is a circle. The cost is $O(n \log n)$ for the sort. Since the keys are only 1440 different values, a counting sort gives $O(n + 1440)$, and more than 1440 times means a repeat, so the answer is 0.
>
> **Follow-ups.** Why only neighbours? A value between two others is closer to both, so a pair with a value between them is never the minimum. What if the times have seconds? There are 86400 seconds in a day, so use that many flags, or simply sort. Can you also print the two times? Keep each time's original index next to its minutes, sort the pairs, and remember where the best gap occurred. Can you use constant extra space? Sort the input array of minutes in place, if you may reorder the input.
>
> **Classic mistakes.** Leaving out the pair across midnight, which fails on inputs like "00:00" and "23:59". Starting the neighbour loop at `i = 2` and missing the first gap. Taking $1440 - d$ always, instead of the smaller of $d$ and $1440 - d$. Parsing "13:00" with `atoi`, which stops at the colon and returns 13. Not clearing the array of flags when the counting version is called twice.


<Quiz id="q3" />
<Quiz id="q4" />

## Sort, look at neighbours, close the circle {#closing}

The problem reduces a search over all pairs to a search over neighbours by sorting first. The conversion to minutes turns text into numbers that can be compared. The circular shape of the clock adds exactly one pair, the last value with the first, and the shorter way round is at most 720 minutes. The sort-based solution costs $O(n \log n)$, and because the keys come from only 1440 values a counting sort lowers the cost to $O(n + 1440)$.

When a problem asks for a smallest difference, there are three things to check. The items must be convertible to numbers on a line or a circle. The neighbours in sorted order must contain the best pair. The range of keys decides whether buckets can replace the sort. The next chapter moves to number theory, with a sieve for counting primes and a puzzle about toggled lamps.

<Quiz id="q5" />
