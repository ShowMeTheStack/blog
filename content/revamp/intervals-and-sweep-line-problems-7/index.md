---
title: "Intervals and Sweep Line, Round 2, 7: Free Time Shared by Everyone"
slug: "intervals-and-sweep-line-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds every stretch of time when no employee is busy. All busy ranges go into one list, the list is sorted by start, and one sweep that remembers the furthest end seen so far reports each hole."
tags: [data-structures, algorithms, interview-problems, intervals-and-sweep-line, c]
series: "Data Structures and Algorithms"
series_order: 319
teaches: [lc759-employee-free-time]
mentions: [sort-by-start-merge-pass]
prerequisites: [intervals-and-sweep-line, intervals-and-sweep-line-problems-6]
merged_from: []
---

Two earlier ideas of this pattern meet in this chapter. [Sorting by start and merging](/intervals-and-sweep-line#merge) turns a pile of overlapping ranges into blocks of continuous busy time, and a pass over the sorted ranges needs to remember only how far the current block reaches. The [sweep over events](/intervals-and-sweep-line#sweep) answers questions about what is happening at a given moment. Here the question is the reverse of a merge: when is nobody busy at all?

The chapter has one hard problem, the free time shared by all the employees of a company. It is solved by merging everything and then reading the holes between the merged blocks.

## Gaps when nobody is busy {#lc759}

Practise it on LeetCode: 759. Employee Free Time.

Several employees each have a list of busy ranges. A range $[lo, hi]$ with $lo < hi$ means the employee is busy from time $lo$ until time $hi$. Within one employee the ranges are sorted and do not overlap, but the ranges of different employees may overlap in any way. The task is to report every stretch of time in which nobody is busy, as $[from, to]$ pairs in increasing order.

Only stretches strictly between busy time count. The time before the earliest range and the time after the latest range are not reported, because they have no end on one side. Two ranges that only touch, such as $[1, 3]$ and $[3, 5]$, leave a gap of length zero, and that is not a gap.

Our example has three employees. Employee 1 is busy during $[1, 3]$ and $[8, 9]$, employee 2 during $[2, 5]$ and $[6, 11]$, and employee 3 during $[3, 4]$ and $[13, 15]$. Time 5 to 6 is free for all three, and so is time 11 to 13, so the answer is the two gaps $[5, 6]$ and $[11, 13]$. The function receives the six ranges in one array, in the order 1, 3, then 8, 9, then 2, 5, and so on. Which employee owns a range does not matter for this question, and that fact is the heart of the solution.

### Brute force {#lc759-brute}

Treat time as whole minutes and keep one cell per minute. Paint every cell covered by a busy range, which marks the busy minutes. Then walk along the cells and report each run of unpainted cells that has painted cells on both sides. The program below does this for times from -100 to 100, which is 200 cells.

Painting a range of length $\ell$ costs $\ell$ steps, so painting all of them costs up to $n \cdot L$ steps for $n$ ranges on a time axis of length $L$, and the walk costs $L$ more. That is $O(nL)$ time and $O(L)$ memory. The method also needs a known bound on the times. With times that run into the billions, one cell per minute cannot even be allocated, and every extra range adds a full pass over the axis.

<details><summary>Brute force program</summary>

```c title="free_gaps_brute.c"
#include <stdio.h>

struct range {
    int lo;
    int hi;
};

#define BASE 100   /* times are -100 to 100 */
#define CELLS 200

/* Brute force: cell c is the minute from c - BASE
   to c - BASE + 1. Paint every busy minute, then
   report each run of free minutes that has busy
   minutes on both sides. */
int free_gaps_brute(const struct range r[], int n,
                    struct range out[])
{
    int busy[CELLS] = {0}, i, c, e, m = 0;
    for (i = 0; i < n; i++)
        for (c = r[i].lo; c < r[i].hi; c++)
            busy[c + BASE] = 1;
    for (c = 1; c < CELLS; c++)
        if (busy[c - 1] && !busy[c]) {
            for (e = c; e < CELLS && !busy[e]; e++)
                ;
            if (e < CELLS) {
                out[m].lo = c - BASE;
                out[m].hi = e - BASE;
                m++;
            }
        }
    return m;
}

int main(void)
{
    struct range r[] = {{1, 3}, {8, 9}, {2, 5},
                        {6, 11}, {3, 4}, {13, 15}};
    struct range out[6];
    int m, i;
    m = free_gaps_brute(r, 6, out);
    for (i = 0; i < m; i++)
        printf("free from %d to %d\n", out[i].lo, out[i].hi);
    return 0;
}
```

```text output-of="free_gaps_brute.c"
free from 5 to 6
free from 11 to 13
```

</details>

### The key observation {#lc759-idea}

Free for everyone means busy for nobody, so the answer is made of the holes in the union of all busy ranges. Who owns a range plays no part, so the three lists can be thrown into one pile. Sort the pile by start. Then sweep from left to right and keep one number, `reach`, the furthest end among all ranges seen so far. Everything before `reach` is covered by some range, or lies inside a stretch already covered.

When the next range starts at $lo > reach$, every earlier range has already ended, and this one has not started. The time from `reach` to $lo$ is therefore free, and it is a gap. When $lo \le reach$, the new range touches or overlaps the covered stretch and no gap exists. In both cases `reach` becomes the larger of its old value and the new range's end $hi$. This is the merge pass of [sorting by start](/intervals-and-sweep-line#merge) with the holes reported in place of the merged blocks.

The word larger carries weight. A short range lying inside a long one has a smaller end than `reach`, and it must leave `reach` alone. Take the ranges $[1, 10]$, $[2, 4]$, $[6, 7]$ and $[12, 14]$. After $[1, 10]$ the reach is 10. If the code set `reach` to the end of $[2, 4]$, it would drop to 4, and the range $[6, 7]$ would then look like it starts after a gap, so the code would report $[4, 6]$ and later $[7, 12]$. Both are wrong, since $[1, 10]$ covers all of that time. With the maximum, the reach stays 10 and the only gap is $[10, 12]$.

<Quiz id="q1" />

### The solution in C {#lc759-code}

The function sorts the array in place by start with `qsort`. Its comparator returns `(p->lo > q->lo) - (p->lo < q->lo)`, which gives -1, 0 or 1 by comparing the two values. It avoids the subtraction `p->lo - q->lo`, which can overflow when the times are near the limits of `int`. The caller's array comes back reordered, and the gaps are written to `out[]`. The function returns how many it wrote.

The code below is the function itself. It starts `reach` at the end of the first range, then examines each later range once. The test `r[i].lo > reach` is strict, so touching ranges produce no gap. The second `if` is the maximum from the key observation, written out so that `reach` never decreases. The gaps are produced while moving left to right, so they are already in increasing order, and they never overlap.

```c id="lc759-core"
int free_gaps(struct range r[], int n,
              struct range out[])
{
    int m = 0, reach, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_lo);
    reach = r[0].hi;
    for (i = 1; i < n; i++) {
        if (r[i].lo > reach) {
            out[m].lo = reach;
            out[m].hi = r[i].lo;
            m++;
        }
        if (r[i].hi > reach)
            reach = r[i].hi;
    }
    return m;
}
```

<details><summary>Full program</summary>

```c title="free_gaps.c"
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

/* r holds the n busy ranges of all employees
   together, lo < hi in each. Sorts r by lo and
   writes every gap where nobody is busy to
   out[] as [from, to], in increasing order.
   Returns how many gaps there are. */
int free_gaps(struct range r[], int n,
              struct range out[])
{
    int m = 0, reach, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_lo);
    reach = r[0].hi;
    for (i = 1; i < n; i++) {
        if (r[i].lo > reach) {
            out[m].lo = reach;
            out[m].hi = r[i].lo;
            m++;
        }
        if (r[i].hi > reach)
            reach = r[i].hi;
    }
    return m;
}

int main(void)
{
    struct range r[] = {{1, 3}, {8, 9}, {2, 5},
                        {6, 11}, {3, 4}, {13, 15}};
    struct range out[6];
    int m, i;
    m = free_gaps(r, 6, out);
    for (i = 0; i < m; i++)
        printf("free from %d to %d\n", out[i].lo, out[i].hi);
    return 0;
}
```

</details>

```text id="lc759-out" output-of="free_gaps.c"
free from 5 to 6
free from 11 to 13
```

<SeeLink src="verify/see/free_gaps.c" output="lc759-out" label="Step through this in See" />

### Trace on our example {#lc759-trace}

The sorted order is $[1, 3]$, $[2, 5]$, $[3, 4]$, $[6, 11]$, $[8, 9]$, $[13, 15]$, and the loop starts with `reach` equal to 3, the end of the first range. The trace box shows each pass.

1. $[2, 5]$: its start 2 is not beyond the reach 3, so there is no gap. Its end 5 is further, so `reach` becomes 5.
2. $[3, 4]$: its start 3 is at most 5, so no gap. Its end 4 is not further than 5, and `reach` stays 5. This is the situation where the maximum matters.
3. $[6, 11]$: its start 6 is beyond the reach 5, so the gap $[5, 6]$ is saved and the count of gaps becomes 1. The end 11 is further, so `reach` becomes 11.
4. $[8, 9]$: its start 8 is at most 11, so no gap, and `reach` stays 11.
5. $[13, 15]$: its start 13 is beyond the reach 11, so the gap $[11, 13]$ is saved and the count becomes 2. `reach` becomes 15.

The loop ends and the function returns 2. The program prints the two gaps, which are exactly the stretches that all three employees have free. The time before 1 and after 15 is never examined as a gap.

<details><summary>Trace of the run</summary>

```text id="lc759-trace" output-of="free_gaps_trace.c"
before sorting: [1,3] [8,9] [2,5] [6,11] [3,4] [13,15]
after sorting by lo: [1,3] [2,5] [3,4] [6,11] [8,9] [13,15]
start: reach = hi of first = 3, m = 0
i = 1, r[i] = [2,5], reach = 3: lo 2 <= reach 3, no gap, hi 5 is further, reach = 5
i = 2, r[i] = [3,4], reach = 5: lo 3 <= reach 5, no gap, hi 4 is not further, reach stays 5
i = 3, r[i] = [6,11], reach = 5: lo 6 > reach 5, gap [5,6] saved, m = 1, hi 11 is further, reach = 11
i = 4, r[i] = [8,9], reach = 11: lo 8 <= reach 11, no gap, hi 9 is not further, reach stays 11
i = 5, r[i] = [13,15], reach = 11: lo 13 > reach 11, gap [11,13] saved, m = 2, hi 15 is further, reach = 15
free from 5 to 6
free from 11 to 13
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc759-cost}

Let $N$ be the total number of ranges over all employees. The sort costs $O(N \log N)$. The loop makes $N - 1$ passes, and each pass does a comparison, possibly a copy of two values and a second comparison, which is constant work. The loop therefore costs $O(N)$, and the sort dominates: the total is $O(N \log N)$, whatever the length of the time axis. For the six ranges of our example the loop makes 5 passes. Between two consecutive ranges in sorted order there is room for at most one gap, so there are at most $N - 1$ gaps, and `out[]` needs $N$ slots. Apart from that output, the extra memory is a few integers, plus whatever the sort uses internally.

Each employee's list is already sorted, and that can save work. Put the first unused range of every employee in a [min-heap](/intervals-and-sweep-line#active-heap) keyed by start. Repeatedly remove the smallest, run the same `reach` test on it, and push the next range of that employee. With $k$ employees the heap holds at most $k$ ranges, each of the $N$ removals costs $O(\log k)$, and the total is $O(N \log k)$, which is better when $k$ is small.

Edge cases follow from the code and the examples:

- An empty list gives no gaps, because the first test returns 0 before `r[0]` is read. One range gives no gap either, since nothing surrounds it.
- Touching ranges $[1, 3]$ and $[3, 5]$ give no gap, because $3 > 3$ is false. The ranges $[1, 2]$ and $[3, 4]$ give the gap $[2, 3]$.
- Three equal ranges $[2, 6]$ give no gap, and duplicates cost nothing extra.
- A range that swallows several others, such as $[1, 10]$ with the three that follow it above, gives only $[10, 12]$.
- Negative times work in the same way: $[-9, -7]$, $[-5, -2]$ and $[0, 3]$ give the gaps $[-7, -5]$ and $[-2, 0]$.
- Times near the smallest and largest `int` are safe, because the code only compares values. It never computes `lo - hi`, so nothing can overflow. The comparator avoids subtraction for the same reason.
- If a range with $lo = hi$ were allowed, two gaps could meet at a point. The problem promises $lo < hi$.

> [!NOTE] Interview corner
> **What to say aloud.** Free time for everyone is the complement of the union of all busy ranges, so I merge first. The owner of a range does not matter, so I put all schedules in one list and sort it by start. I keep `reach`, the furthest end so far. A range that starts after `reach` opens a gap from `reach` to its start. `reach` is a maximum and never the end of the previous range. The cost is $O(N \log N)$, and the time before the first start and after the last end is not reported.
>
> **Follow-ups.** Each list is already sorted, so a heap that merges the $k$ lists gives $O(N \log k)$. To report only gaps of length at least $d$, test `r[i].lo - reach >= d`, using a wider type if the values can be large. If touching ranges should leave a gap of length zero, change the strict `>` to `>=`. To count how many people are free at each moment, use the event sweep with +1 at every start and -1 at every end.
>
> **Classic mistakes.** Setting `reach` to the end of the current range without the maximum, which gives wrong gaps on $[1, 10]$ and $[2, 4]$. Reporting the unbounded time before the first range or after the last. Looking for gaps before sorting by start, because the test depends on the order. Using `>=` and producing gaps of length zero. Sorting each employee separately and then merging by hand, which easily loses ranges.

<Quiz id="q3" />

## Holes in a merged pile {#holes}

The free time of a whole company is found by forgetting who owns which range. All busy ranges go into one list sorted by start, and a single number, the furthest end seen so far, tells whether the next range leaves a hole behind it. The test is a strict comparison of the next start with that number, the update takes the larger of two ends, and the cost is one sort. The brute force that paints every minute is simple, but it depends on the length of the time axis, which the sorted sweep ignores.

When the lists are already sorted, a heap that merges them lowers the sort to $O(N \log k)$. The same sweep with a reach also solves the other questions of this pattern: [merging](/intervals-and-sweep-line#merge) reports the blocks, and this problem reports what lies between them.

<Quiz id="q4" />
