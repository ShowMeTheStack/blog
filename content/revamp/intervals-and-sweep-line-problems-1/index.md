---
title: "Intervals and Sweep Line 1: Can One Person Attend All Meetings and Merging Overlapping Intervals"
slug: "intervals-and-sweep-line-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two interval problems solved by sorting by start and comparing each interval with the one before it: can one person attend every meeting, and what remains after joining overlapping time ranges."
tags: [data-structures, algorithms, interview-problems, intervals-and-sweep-line, c]
series: "Data Structures and Algorithms"
series_order: 144
teaches: [lc252-meeting-rooms, lc56-merge-intervals]
mentions: [closed-and-half-open-intervals, sort-by-start-merge-pass]
prerequisites: [intervals-and-sweep-line]
merged_from: []
---

Intervals come as a start and an end: meetings, bookings, tasks, segments of a road. The chapter on [intervals and the sweep line](/intervals-and-sweep-line) fixed the vocabulary and the main tool. Sort the intervals by start, and then a new interval can only interact with the one just before it. This chapter applies that tool to two problems: deciding whether one person can attend a list of meetings, and joining a list of time ranges until no two of them overlap. The only difference between the two is a convention, which the [first section of that chapter](/intervals-and-sweep-line#conventions) explains: a meeting is half-open, so one that ends at 11 and one that starts at 11 do not clash, while a range is closed, so two ranges that share the single point 3 do overlap.

## How to recognise this pattern {#recognise}

Four signs in a problem statement point to this pattern.

- The items have a start and an end, such as meetings, bookings, tasks or segments.
- The question uses words such as overlap, clash, merge, free time, "can attend", "insert" or "common part".
- The input arrives in any order, so the first move is to sort by start.
- The answer needs one pass that remembers only the last end, or only the last merged block.

The reasoning to say aloud is short. Unsorted intervals can overlap in a quadratic number of ways. After sorting by start, an interval that does not touch the previous one cannot touch any earlier one either, so each interval is compared with its neighbour only.

The pattern does not fit every question about intervals. Counting how many intervals are open at the same time needs events and a sweep. Choosing the largest set of non-overlapping intervals is a greedy problem that sorts by end. Intervals that carry values to maximise belong to dynamic programming. Before writing any code, ask whether touching intervals count as overlapping, because that decides between `<` and `<=` in the comparison.

## Can I attend every meeting? {#lc252}

Practise it on LeetCode: 252. Meeting Rooms.

A person has $n$ meetings, each written $[s, e)$ with $s < e$. The person is present from time $s$ up to, but not including, time $e$, so a meeting that ends at 11 and one that starts at 11 do not clash. The meetings arrive in any order. The task is to report whether one person can attend all of them.

Our example has two days. On the first day the meetings are $[13,15)$, $[9,11)$, $[15,17)$ and $[11,12)$, so $n = 4$. On the second day they are $[9,11)$, $[13,15)$, $[10,12)$ and $[15,17)$. The expected answers are yes for the first day, where meetings only touch at the times 11 and 15, and no for the second day, where $[9,11)$ and $[10,12)$ share the stretch from 10 to 11.

### Brute force {#lc252-brute}

The direct method tests every pair of meetings. Two half-open meetings clash when each of them starts before the other ends, that is, when `m[i].start < m[j].end` and `m[j].start < m[i].end` both hold. With $n$ meetings there are $n(n-1)/2$ pairs. For $n = 4$ that is 6 pairs, which is nothing, but for $n = 100{,}000$ it is 4,999,950,000 pairs, far too many for one second of work. The time is $O(n^2)$ and the extra space is $O(1)$.

<details><summary>Brute force program</summary>

```c title="attend_all_brute.c"
#include <stdio.h>

struct meeting {
    int start;
    int end;
};

/* Brute force: test every pair of meetings. Two half-open meetings clash
   when each one starts before the other ends. */
int attend_all_brute(const struct meeting m[], int n)
{
    int i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (m[i].start < m[j].end && m[j].start < m[i].end)
                return 0;
    return 1;
}

int main(void)
{
    struct meeting a[] = {{13, 15}, {9, 11}, {15, 17}, {11, 12}};
    struct meeting b[] = {{9, 11}, {13, 15}, {10, 12}, {15, 17}};
    printf("first day: %s\n", attend_all_brute(a, 4) ? "yes" : "no");
    printf("second day: %s\n", attend_all_brute(b, 4) ? "yes" : "no");
    return 0;
}
```

```text output-of="attend_all_brute.c"
first day: yes
second day: no
```

</details>

### The key observation {#lc252-idea}

Sort the meetings by start time. If some pair clashes, then a pair of neighbours in the sorted order clashes too. To see why, suppose meeting $i$ starts before meeting $k$ ends, where $k$ comes earlier in the order and is not the immediate predecessor of $i$. Every meeting between $k$ and $i$ starts no earlier than $k$ and no later than $i$, so it starts before $k$ ends as well. In particular the meeting right after $k$ clashes with $k$. By repeating the argument, a clash between distant meetings always leaves a clash between two neighbours.

One pass is therefore enough. For each meeting after the first, compare its start with the end of the meeting just before it. If the start is smaller, the two overlap and the answer is no at once. The comparison uses `<` and not `<=` because the meetings are half-open, and a start equal to the previous end is allowed.

### The solution in C {#lc252-code}

The function has two parts. The first sorts the meetings by start with `qsort` and a comparator that returns $-1$, 0 or 1 after comparing the two starts. Subtracting the starts would be shorter, but the difference of two large `int` values can overflow, and the comparison form cannot. The second part is the loop. It starts at index 1, compares `m[i].start` with `m[i - 1].end` and returns 0 at the first clash. If the loop finishes, nothing clashed and the function returns 1. With $n = 0$ or $n = 1$ the loop body never runs, so both cases return 1, and `qsort` accepts a count of 0.

```c id="lc252-core"
struct meeting {
    int start;
    int end;
};

static int by_start(const void *x, const void *y)
{
    const struct meeting *p = (const struct meeting *)x;
    const struct meeting *q = (const struct meeting *)y;
    return (p->start > q->start) - (p->start < q->start);
}

/* m holds n meetings, each [start, end) with start < end: a meeting that
   ends at 11 and one that starts at 11 do not clash. Sorts m by start.
   Returns 1 if one person can attend every meeting, else 0. */
int attend_all(struct meeting m[], int n)
{
    int i;
    qsort(m, (size_t)n, sizeof m[0], by_start);
    for (i = 1; i < n; i++) {
        if (m[i].start < m[i - 1].end)
            return 0;
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="attend_all.c"
#include <stdio.h>
#include <stdlib.h>

struct meeting {
    int start;
    int end;
};

static int by_start(const void *x, const void *y)
{
    const struct meeting *p = (const struct meeting *)x;
    const struct meeting *q = (const struct meeting *)y;
    return (p->start > q->start) - (p->start < q->start);
}

/* m holds n meetings, each [start, end) with start < end: a meeting that
   ends at 11 and one that starts at 11 do not clash. Sorts m by start.
   Returns 1 if one person can attend every meeting, else 0. */
int attend_all(struct meeting m[], int n)
{
    int i;
    qsort(m, (size_t)n, sizeof m[0], by_start);
    for (i = 1; i < n; i++) {
        if (m[i].start < m[i - 1].end)
            return 0;
    }
    return 1;
}

int main(void)
{
    struct meeting a[] = {{13, 15}, {9, 11}, {15, 17}, {11, 12}};
    struct meeting b[] = {{9, 11}, {13, 15}, {10, 12}, {15, 17}};
    printf("first day: %s\n", attend_all(a, 4) ? "yes" : "no");
    printf("second day: %s\n", attend_all(b, 4) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc252-out" output-of="attend_all.c"
first day: yes
second day: no
```

<SeeLink src="verify/see/attend_all.c" output="lc252-out" label="Step through this in See" />

### Trace on our example {#lc252-trace}

On the first day the sort puts the meetings in the order $[9,11)$, $[11,12)$, $[13,15)$, $[15,17)$. The loop then makes three comparisons. At $i = 1$ the start 11 meets the previous end 11, which is allowed for half-open meetings. At $i = 2$ the start 13 is later than the previous end 12, so there is a gap. At $i = 3$ the start 15 equals the previous end 15, which is allowed again. No clash is found and the answer is yes.

On the second day the sorted order is $[9,11)$, $[10,12)$, $[13,15)$, $[15,17)$. At $i = 1$ the start 10 is smaller than the previous end 11, so the two meetings overlap and the function returns 0. The last two meetings are never looked at.

<details><summary>Trace of the run</summary>

```text id="lc252-trace" output-of="attend_all_trace.c"
== first day
before sorting: [13,15) [9,11) [15,17) [11,12)
after sorting by start: [9,11) [11,12) [13,15) [15,17)
i = 1, m[i] = [11,12), m[i-1] = [9,11): 11 >= 11, fine
i = 2, m[i] = [13,15), m[i-1] = [11,12): 13 >= 12, fine
i = 3, m[i] = [15,17), m[i-1] = [13,15): 15 >= 15, fine
no clash found, answer yes
== second day
before sorting: [9,11) [13,15) [10,12) [15,17)
after sorting by start: [9,11) [10,12) [13,15) [15,17)
i = 1, m[i] = [10,12), m[i-1] = [9,11): 10 < 11, clash, answer no
```

</details>

### Cost and edge cases {#lc252-cost}

The sort costs $O(n \log n)$ comparisons. For $n = 100{,}000$ that is about $n \log_2 n$, roughly 1.7 million, compared with the five billion pair tests of the brute force. The loop makes at most $n - 1$ comparisons, so it adds only $O(n)$ and the total is $O(n \log n)$, which the sort dominates. The function needs no extra memory beyond what `qsort` uses. If the meetings arrive already sorted, the sort can be skipped and the time drops to $O(n)$.

The edge cases agree with this analysis. An empty day and a day with one meeting have no pair to compare, so the answer is yes. The two meetings $[1,3)$ and $[3,5)$ only touch, so the answer is yes. Two identical meetings $[2,4)$ and $[2,4)$ clash, so the answer is no. A long meeting around two short ones, $[1,10)$, $[2,3)$ and $[4,5)$, is caught as soon as the pair $[1,10)$ and $[2,3)$ is compared, because $2 < 10$. Negative times such as $[-6,-3)$, $[-9,-6)$ and $[-3,0)$ need no special care, and sorted they only touch, so the answer is yes.

> [!NOTE] Interview corner
> **What to say aloud.** "First I want to know whether a meeting that ends at 11 clashes with one that starts at 11. Here it does not, so a start smaller than the previous end is a clash. I sort by start and compare each meeting with the previous one. The sort takes $O(n \log n)$ and the pass $O(n)$." Good questions to ask first: do touching meetings clash, may the input be sorted in place, and is it sorted already.
>
> **Follow-ups.** Report which two meetings clash by remembering the pair when the test fires. Decide whether one new meeting fits into a calendar that is already free of clashes: a [binary search](/binary-search) finds its place and two neighbour checks finish the job. For closed meetings, where touching counts as a clash, change `<` to `<=`. The minimum number of rooms for all meetings needs the events of the [sweep line](/intervals-and-sweep-line#sweep) or a heap of end times.
>
> **Classic mistakes.** Using `<=` reports touching meetings as clashes. Sorting by end instead of start breaks the neighbour argument. Comparing with `m[0]` instead of `m[i - 1]` misses clashes: for the sorted meetings $[1,2)$, $[2,4)$, $[3,5)$ the test $3 < 2$ is false, although $[3,5)$ overlaps $[2,4)$. Skipping the sort works only for sorted input, and a comparator that subtracts can overflow.

<Quiz id="q1" />

<Quiz id="q2" />

## Join overlapping time ranges {#lc56}

Practise it on LeetCode: 56. Merge Intervals.

You are given $n$ closed ranges $[lo, hi]$ with $hi \ge lo$, in any order. Two ranges that overlap or touch are joined into one, so $[1,3]$ and $[3,5]$ become $[1,5]$ because they share the point 3. For whole numbers, $[1,3]$ and $[4,5]$ do not touch and stay separate. The task is to return the joined ranges in increasing order. The section above used half-open meetings and the test `<`; closed ranges that touch must join, which turns the test into `<=`. The rest of the method is the same: sort by start and compare with the previous one.

Our example has $n = 6$ ranges: $[8,10]$, $[1,3]$, $[15,18]$, $[2,6]$, $[9,12]$ and $[6,7]$. The answer is $[1,7]$, $[8,12]$ and $[15,18]$. The ranges $[1,3]$, $[2,6]$ and $[6,7]$ chain together, since $[2,6]$ and $[6,7]$ touch at 6. The ranges $[8,10]$ and $[9,12]$ overlap, and $[15,18]$ stands alone.

### Brute force {#lc56-brute}

One direct method paints a number line. A closed range $[lo, hi]$ paints the cells from $2 \cdot lo$ to $2 \cdot hi$ of a line on which every odd cell is the gap between two whole numbers. Then $[1,3]$ paints the cells 2 to 6 and $[3,5]$ paints 6 to 10, so they share cell 6 and form one run. The ranges $[1,3]$ and $[4,5]$ paint 2 to 6 and 8 to 10, and the gap cell 7 stays empty, so they form two runs. Every maximal painted run is one merged range.

The cost is proportional to the number of cells painted, up to the length of the line for each range. The program uses values between $-100$ and 100, which is a small line. For values as large as a billion the line would need two billion cells, so the method is impractical. Another brute force compares every pair of ranges, joins any two that overlap and repeats until nothing changes, which costs $O(n^2)$ for each round.

<details><summary>Brute force program</summary>

```c title="merge_ranges_brute.c"
#include <stdio.h>

struct range {
    int lo;
    int hi;
};

#define BASE 100            /* values are between -100 and 100 */
#define CELLS 410

/* Brute force: paint the number line. A closed range [lo, hi] covers the
   points 2 lo .. 2 hi on a line where odd cells are the gaps between integers.
   Every maximal painted run is one merged range. Output is in increasing order. */
int merge_ranges_brute(const struct range r[], int n, struct range out[])
{
    int paint[CELLS] = {0}, i, c, m = 0;
    for (i = 0; i < n; i++)
        for (c = 2 * r[i].lo + 2 * BASE; c <= 2 * r[i].hi + 2 * BASE; c++)
            paint[c] = 1;
    for (c = 0; c < CELLS; c++) {
        if (paint[c] && (c == 0 || !paint[c - 1])) {
            out[m].lo = (c - 2 * BASE) / 2;
            out[m].hi = out[m].lo;
            m++;
        }
        if (paint[c])
            out[m - 1].hi = (c - 2 * BASE) / 2;
    }
    return m;
}

int main(void)
{
    struct range r[] = {{8, 10}, {1, 3}, {15, 18}, {2, 6}, {9, 12}, {6, 7}};
    struct range out[6];
    int m, i;
    m = merge_ranges_brute(r, 6, out);
    for (i = 0; i < m; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    return 0;
}
```

```text output-of="merge_ranges_brute.c"
[1, 7]
[8, 12]
[15, 18]
```

</details>

### The key observation {#lc56-idea}

Sort the ranges by start. Take the first range as the current one. For each next range, there are two cases. If its start is at most the end of the current range, it overlaps or touches the current range, so the current range grows to the larger of the two ends. The larger end matters, because the new range may lie completely inside the current one. If its start is greater than the current end, there is a gap. Every later range starts even later, so nothing that follows can touch the current range. It can be closed, and the new range becomes the current one.

The sort is what makes closing safe. Without it, a range far to the right of the current one in the input could still be the bridge that connects it to something else.

### The solution in C {#lc56-code}

The merge is done in place. The index `m` points at the current merged range, which lives at the front of the same array, so `r[m]` is the current range. A range that overlaps or touches only changes `r[m].hi`. A range that starts after a gap is copied to `r[m + 1]` by incrementing `m`. At the end the function returns `m + 1`, the count of merged ranges, and the first `m + 1` entries of the array hold the answer. The comparator `by_lo`, which is part of the full program below, has the same shape as `by_start` in the previous problem and avoids subtraction for the same reason. The case $n = 0$ returns before `qsort` and before the code reads `r[0]`.

```c id="lc56-core"
/* r holds n closed ranges [lo, hi]. Sorts r by lo and joins the ranges that
   overlap or touch (3 touches 3). The merged ranges are written to the front
   of r. Returns how many there are. */
int merge_ranges(struct range r[], int n)
{
    int m = 0, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_lo);
    for (i = 1; i < n; i++) {
        if (r[i].lo <= r[m].hi) {
            if (r[i].hi > r[m].hi)
                r[m].hi = r[i].hi;
        } else {
            m++;
            r[m] = r[i];
        }
    }
    return m + 1;
}
```

<details><summary>Full program</summary>

```c title="merge_ranges.c"
#include <stdio.h>
#include <stdlib.h>

struct range {
    int lo;
    int hi;
};

static int by_lo(const void *x, const void *y)
{
    const struct range *p = (const struct range *)x;
    const struct range *q = (const struct range *)y;
    return (p->lo > q->lo) - (p->lo < q->lo);
}

/* r holds n closed ranges [lo, hi]. Sorts r by lo and joins the ranges that
   overlap or touch (3 touches 3). The merged ranges are written to the front
   of r. Returns how many there are. */
int merge_ranges(struct range r[], int n)
{
    int m = 0, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_lo);
    for (i = 1; i < n; i++) {
        if (r[i].lo <= r[m].hi) {
            if (r[i].hi > r[m].hi)
                r[m].hi = r[i].hi;
        } else {
            m++;
            r[m] = r[i];
        }
    }
    return m + 1;
}

int main(void)
{
    struct range r[] = {{8, 10}, {1, 3}, {15, 18}, {2, 6}, {9, 12}, {6, 7}};
    int m, i;
    m = merge_ranges(r, 6);
    for (i = 0; i < m; i++)
        printf("[%d, %d]\n", r[i].lo, r[i].hi);
    return 0;
}
```

</details>

```text id="lc56-out" output-of="merge_ranges.c"
[1, 7]
[8, 12]
[15, 18]
```

<SeeLink src="verify/see/merge_ranges.c" output="lc56-out" label="Step through this in See" />

### Trace on our example {#lc56-trace}

After sorting by the low end, the first set reads $[1,3]$, $[2,6]$, $[6,7]$, $[8,10]$, $[9,12]$, $[15,18]$. The current range starts as $[1,3]$.

- $[2,6]$: its start 2 is at most the current end 3, so the ranges overlap and the end grows to 6. The result so far is $[1,6]$.
- $[6,7]$: the start 6 is at most the current end 6, so they touch and the end grows to 7. The result is $[1,7]$.
- $[8,10]$: the start 8 is greater than the current end 7. This is a gap, so $[1,7]$ is closed and $[8,10]$ becomes the current range.
- $[9,12]$: 9 is at most 10, so the end grows to 12 and the current range is $[8,12]$.
- $[15,18]$: 15 is greater than 12, so $[8,12]$ is closed and $[15,18]$ starts a new range. The final count is 3.

The second set, $[1,3]$, $[3,5]$, $[7,8]$, $[1,9]$, shows why the larger end is needed. Sorted it reads $[1,3]$, $[1,9]$, $[3,5]$, $[7,8]$. The range $[1,9]$ stretches the current range to 9, and the next two ranges lie inside it, so the end stays at 9. If the code had copied `r[i].hi` unconditionally, the end would have dropped to 5 and then 8, which is wrong. The result is the single range $[1,9]$.

<details><summary>Trace of the run</summary>

```text id="lc56-trace" output-of="merge_ranges_trace.c"
== first set
before sorting: [8,10] [1,3] [15,18] [2,6] [9,12] [6,7]
after sorting by lo: [1,3] [2,6] [6,7] [8,10] [9,12] [15,18]
start: m = 0, last = [1,3]
i = 1, r[i] = [2,6], last = [1,3]: 2 <= 3, overlap or touch, hi grows to 6, result so far: [1,6]
i = 2, r[i] = [6,7], last = [1,6]: 6 <= 6, overlap or touch, hi grows to 7, result so far: [1,7]
i = 3, r[i] = [8,10], last = [1,7]: 8 > last hi 7, gap, new range, m = 1, result so far: [1,7] [8,10]
i = 4, r[i] = [9,12], last = [8,10]: 9 <= 10, overlap or touch, hi grows to 12, result so far: [1,7] [8,12]
i = 5, r[i] = [15,18], last = [8,12]: 15 > last hi 12, gap, new range, m = 2, result so far: [1,7] [8,12] [15,18]
merged count 3
== second set
before sorting: [1,3] [3,5] [7,8] [1,9]
after sorting by lo: [1,3] [1,9] [3,5] [7,8]
start: m = 0, last = [1,3]
i = 1, r[i] = [1,9], last = [1,3]: 1 <= 3, overlap or touch, hi grows to 9, result so far: [1,9]
i = 2, r[i] = [3,5], last = [1,9]: 3 <= 9, overlap or touch, hi stays 9 (inside), result so far: [1,9]
i = 3, r[i] = [7,8], last = [1,9]: 7 <= 9, overlap or touch, hi stays 9 (inside), result so far: [1,9]
merged count 1
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc56-cost}

The sort costs $O(n \log n)$. For $n = 1{,}000{,}000$ ranges that is about 20 million comparisons. The loop makes $n - 1$ rounds of constant work, so it costs $O(n)$ and the total is $O(n \log n)$. Because the result overwrites the front of the input array, the extra space is $O(1)$ beyond the memory `qsort` uses. The painting brute force needs time proportional to the length of the line.

Several edge cases show up in the tests. An empty input returns 0 ranges. A single range such as $[5,5]$ stays as it is. Touching ranges $[1,3]$ and $[3,5]$ join into $[1,5]$, and adjacent whole numbers $[1,3]$ and $[4,5]$ stay two ranges. A nested pair, $[1,10]$ and $[2,3]$, gives $[1,10]$. Three equal ranges $[2,2]$ give one. Negative values work unchanged: $[-5,-4]$, $[-3,0]$ and $[0,0]$ give $[-5,-4]$ and $[-3,0]$.

> [!NOTE] Interview corner
> **What to say aloud.** "I sort by start and sweep once, keeping the current range. If the next start is at most the current end, the ranges overlap or touch, so I extend the end with the maximum. Otherwise there is a gap, so I close the current range and start a new one. The sort takes $O(n \log n)$ and the sweep $O(n)$." Good questions to ask first: do touching ranges merge, is the input sorted, and may I change it.
>
> **Follow-ups.** If the input is already sorted, skip the sort and the time is $O(n)$. To insert one new range into a list that is already merged, no sort is needed: copy the ranges that end before it, merge the ones that overlap it, and copy the rest. The gaps between the merged ranges are the free time, and the sum of their lengths is the total covered length. To test whether a point lies in the union, use a [binary search](/binary-search) on the merged list. The common parts of two lists of ranges come from [two pointers](/intervals-and-sweep-line#two-lists). The same union can also be found by sweeping $+1$ and $-1$ events, as in the [sweep line](/intervals-and-sweep-line#sweep) section.
>
> **Classic mistakes.** Not sorting. Sorting by end. Using `<` so that touching ranges stay apart. Replacing the end instead of taking the maximum, which turns $[1,10]$ and $[2,3]$ into $[1,3]$. A subtracting comparator that overflows. Reading `r[0]` when $n = 0$.

<Quiz id="q4" />

<Quiz id="q5" />

## Two conventions, one loop {#shared}

Both programs sort by start and compare each interval with its predecessor. They differ in a single operator. For half-open meetings the clash test is `m[i].start < m[i - 1].end`, and for closed ranges the join test is `r[i].lo <= r[m].hi`. Whenever an interval problem arrives, the first question is whether touching counts as overlapping, because the answer picks the operator. The difference between the two programs in what they remember also matters: the attend-all pass only needs the end of the previous meeting, while the merge pass keeps the largest end seen so far in the current block.

As a last exercise, change both programs to a new rule. Suppose time slots are whole numbers, so that $[1,3]$ and $[4,5]$ should be joined into $[1,5]$ because no whole number lies between them. Which comparison in `merge_ranges` changes, and to what? Then check your answer on the pair $[1,3]$ and $[4,5]$ and on $[1,3]$ and $[5,6]$, where the answer must stay two ranges.
