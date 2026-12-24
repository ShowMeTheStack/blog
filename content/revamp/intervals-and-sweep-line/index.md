---
title: "Intervals and Sweep Lines: Merging, Events and Overlap Counts"
slug: "intervals-and-sweep-line"
date: "2026-12-24"
updated: "2026-12-24"
description: "Meetings, bookings and ranges on a line are intervals, and a handful of methods answer almost every question about them. This chapter fixes the closed and half-open conventions, merges intervals after one sort, sweeps over start and end events to count overlaps, counts on a difference array when times are small, keeps the active intervals in a min-heap to assign rooms, and shows how to tell which method a problem needs."
tags: [data-structures, algorithms, intervals, sweep-line, difference-array, heap, c]
series: "Data Structures and Algorithms"
series_order: 143
teaches: [closed-and-half-open-intervals, interval-overlap-test, sort-by-start-merge-pass, event-point-sweep, sweep-tie-rule, maximum-overlap-count, difference-array-overlap-count, active-set-min-heap, room-assignment-with-heap, interval-list-intersection, interval-pattern-recognition]
mentions: [merge-intervals, activity-selection, difference-arrays, prefix-sums, binary-heap, two-pointers, coordinate-compression, qsort-comparator-overflow, covered-length-sweep]
prerequisites: [greedy-algorithms, heaps-priority-queues-and-heapsort, prefix-sums-and-subarray-problems]
merged_from: []
---

A calendar has to decide whether a new meeting clashes with the ones already booked. A video service wants the largest number of viewers who were watching at the same moment. A genome browser joins overlapping read ranges into the regions they cover. Each of these is a question about intervals on a line, and each is answered by one of a few methods: sort the intervals and make one pass, turn them into start and end events and sweep across them, count on an array when the coordinates are small whole numbers, or keep the intervals that are currently active in a heap.

The [greedy chapter](/greedy-algorithms#intervals) merged intervals and counted meeting rooms. This chapter builds the general tool behind both, the sweep line, and goes further: the convention that decides every comparison, events and their tie rule, difference arrays, room assignment with a heap, the common parts of two sorted lists, and how to recognise which method a problem needs.

**Prerequisites:** [Greedy algorithms](/greedy-algorithms#activity-selection) for activity selection by earliest finish, [heaps](/heaps-priority-queues-and-heapsort#sift-up) for a min-heap with sift up and sift down, and [prefix sums](/prefix-sums-and-subarray-problems#difference-arrays) for difference arrays.

## Intervals and the two conventions {#conventions}

An interval is a stretch of a line given by a start and an end: the hours of a meeting, the positions of a gene on a chromosome, the pages of a print job. Before two intervals can be compared, you have to decide whether an interval contains its end point.

> [!DEFINITION] Closed and half-open intervals
> A **closed** interval $[a, b]$ contains every point $x$ with $a \le x \le b$, so both ends belong to it. A **half-open** interval $[a, b)$ contains every $x$ with $a \le x < b$: the start belongs to it and the end does not.

Meetings are naturally half-open. A meeting from 4 to 6 frees its room at the moment 6, so another meeting can start at 6 in the same room. Ranges of positions, such as pages 3 to 7 of a document, are naturally closed. C itself uses the half-open convention for arrays: the indices of an array of $n$ elements form $[0, n)$.

**The overlap test.** Two intervals have no point in common exactly when one of them ends before the other starts. For closed intervals $A$ and $B$ that means $A.\text{end} < B.\text{start}$ or $B.\text{end} < A.\text{start}$. Negating both parts gives the test for an overlap:

$$
A.\text{start} \le B.\text{end} \ \text{ and } \ B.\text{start} \le A.\text{end}.
$$

A half-open interval that ends at 6 shares no point with one that starts at 6, so for half-open intervals both comparisons become strict:

$$
A.\text{start} < B.\text{end} \ \text{ and } \ B.\text{start} < A.\text{end}.
$$

When the intervals overlap, their common part runs from the later start to the earlier end, $[\max(A.\text{start}, B.\text{start}),\ \min(A.\text{end}, B.\text{end})]$, and the test says precisely that this range is not empty. One test covers every arrangement: the two intervals can lie apart, overlap partly, or one can sit inside the other, which is called **nested**.

![Five pairs of intervals on a line from 0 to 6, with a verdict beside each pair. Apart: 0 to 2 and 4 to 6 have no common point. Partly overlapping: 1 to 4 and 3 to 6 have the common part 3 to 4. Nested: 2 to 4 lies inside 1 to 6, and the common part is 2 to 4. Touching and closed: 1 to 3 and 3 to 5, drawn with filled dots at both ends, share the point 3 and overlap. Touching and half-open: the same pair, drawn with a hollow dot at each end point, has no common point.](figures/conventions.svg)

*Figure 1. The arrangements of two intervals. Filled dots mark ends that belong to the interval and hollow dots mark ends that do not.*

The touching case decides many answers. The closed intervals $[1,3]$ and $[3,5]$ share the point 3, so they overlap and merge into $[1,5]$. The half-open meetings $[1,3)$ and $[3,5)$ share nothing, and one person can attend both. Interview questions often leave the convention unstated, so say in your first sentence which one you assume, and then use $\le$ in the overlap test for closed intervals and $<$ for half-open ones. The opposite test, whether a room or a person is free again, flips with it: a half-open meeting that ends at $e$ frees its room for any start $s$ with $e \le s$, a closed one only for $e < s$.

> [!DEEPER] Going deeper
> A closed interval of whole numbers converts to a half-open one by adding 1 to the end: the hours 1 to 3, counted as whole slots, are the stretch $[1, 4)$. Half-open intervals are convenient for three reasons. The length of $[a, b)$ is $b - a$ with no correction, neighbouring pieces $[a, b)$ and $[b, c)$ join into $[a, c)$ with neither a gap nor a shared point, and the empty interval is simply $[a, a)$. Closed intervals of whole numbers hide one trap. As stretches of the real line, $[1,3]$ and $[4,6]$ do not overlap, since nothing lies in both. If they stand for the days 1 to 3 and 4 to 6, though, together they cover the days 1 to 6 without a gap. A problem that wants such neighbouring blocks joined is really about $[1,4)$ and $[4,7)$, which touch.

<Quiz id="q1" />

## Sort by start, then merge {#merge}

Merging replaces every group of overlapping intervals by one interval that covers the group. The [greedy chapter](/greedy-algorithms#merge-intervals) merged with one sort and one pass. This section shows why one pass is enough and what the pass depends on, using six closed intervals:

$$
[5,8],\ [1,4],\ [9,12],\ [2,3],\ [7,10],\ [13,14].
$$

**Why sorting by start helps.** After sorting by start, the pass builds the result as a list of blocks, and the last block in the list is the current one. The next interval can overlap only the current block. Every earlier block ended before the current block started, and the next interval starts no earlier than the current block did, so it cannot reach back to an earlier block. One comparison therefore decides each interval. If it starts no later than the current block ends, it overlaps, and the block's end becomes the larger of the two ends. Otherwise there is a gap: the current block is final, and the interval opens a new block.

The trace on the sorted list $[1,4], [2,3], [5,8], [7,10], [9,12], [13,14]$:

1. $[1,4]$ becomes the first block.
2. $[2,3]$: $2 \le 4$, so it overlaps. Its end 3 is less than 4, so the block stays $[1,4]$.
3. $[5,8]$: $5 > 4$, a gap. $[1,4]$ is final, and $[5,8]$ opens a new block.
4. $[7,10]$: $7 \le 8$, so the block grows to $[5,10]$.
5. $[9,12]$: $9 \le 10$, so the block grows to $[5,12]$.
6. $[13,14]$: $13 > 12$, a gap. $[5,12]$ is final, and $[13,14]$ opens the last block.

The result is $[1,4], [5,12], [13,14]$. Step 2 shows why the new end must be the larger of the two ends. Copying the end of the newcomer, `a[m].end = a[i].end`, would shrink the block to $[1,3]$ and lose the point 4 from the answer.

![The six intervals 1 to 4, 2 to 3, 5 to 8, 7 to 10, 9 to 12 and 13 to 14, one per row in start order, over a line from 0 to 14. The interval 2 to 3 is dashed and labelled as lying inside 1 to 4. Below the axis, the merged blocks 1 to 4, 5 to 12 and 13 to 14 are drawn dark.](figures/merge.svg)

*Figure 2. Sorted by start, each interval either extends the last block or opens a new one after a gap.*

The function merges in place. The entries `a[0]` to `a[m]` hold the finished blocks and the current one, so no second array is needed:

```c id="merge-fn"
/* Merges overlapping closed intervals in place
   and returns how many remain. [1,3] and [3,5]
   touch, so they merge into [1,5]. */
int merge_intervals(Interval a[], int n)
{
    int m = 0, i;
    if (n == 0)
        return 0;
    qsort(a, n, sizeof a[0], by_start);
    for (i = 1; i < n; i++) {
        /* a[0..m] are the merged blocks */
        if (a[i].start <= a[m].end) {
            if (a[i].end > a[m].end)
                a[m].end = a[i].end; /* extend */
        } else {
            a[++m] = a[i];      /* gap: new block */
        }
    }
    return m + 1;
}
```

The test `n == 0` comes first because the first block is `a[0]`, which an empty list does not have. The comparator `by_start` returns `(x > y) - (x < y)` instead of the shorter `x - y`. The subtraction overflows when the two starts are far apart, for example a large positive and a large negative time, and signed overflow is undefined behaviour in C. The program sorts a copy to show the order, then merges:

```text id="merge-out"
sorted: [1,4] [2,3] [5,8] [7,10] [9,12] [13,14]
merged: [1,4] [5,12] [13,14]
```

<details><summary>Full program</summary>

```c title="merge.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

typedef struct {
    int start, end;
} Interval;

static int by_start(const void *p, const void *q)
{
    const Interval *a = (const Interval *)p;
    const Interval *b = (const Interval *)q;
    return (a->start > b->start)
         - (a->start < b->start);
}

/* Merges overlapping closed intervals in place
   and returns how many remain. [1,3] and [3,5]
   touch, so they merge into [1,5]. */
int merge_intervals(Interval a[], int n)
{
    int m = 0, i;
    if (n == 0)
        return 0;
    qsort(a, n, sizeof a[0], by_start);
    for (i = 1; i < n; i++) {
        /* a[0..m] are the merged blocks */
        if (a[i].start <= a[m].end) {
            if (a[i].end > a[m].end)
                a[m].end = a[i].end; /* extend */
        } else {
            a[++m] = a[i];      /* gap: new block */
        }
    }
    return m + 1;
}

static void show(const char *what, const Interval a[], int n)
{
    int i;
    printf("%s", what);
    for (i = 0; i < n; i++)
        printf(" [%d,%d]", a[i].start, a[i].end);
    printf("\n");
}

int main(void)
{
    Interval a[] = {{5, 8}, {1, 4}, {9, 12}, {2, 3}, {7, 10}, {13, 14}};
    Interval s[6];
    int k, i;
    for (i = 0; i < 6; i++)
        s[i] = a[i];
    qsort(s, 6, sizeof s[0], by_start);
    show("sorted:", s, 6);
    k = merge_intervals(a, 6);
    show("merged:", a, k);
    return 0;
}
```

</details>

The sort costs $\Theta(n \log n)$ and the pass $\Theta(n)$, so merging costs $\Theta(n \log n)$. When the list already arrives sorted, the sort can be skipped and the pass alone costs $\Theta(n)$. The edge cases follow from the same comparison. An empty list gives an empty result and one interval gives itself. Three copies of the single point $[2,2]$ merge into one $[2,2]$. Negative coordinates need no special care: $[-5,-1]$ and $[-2,4]$ merge into $[-5,4]$.

> [!DEEPER] Going deeper
> Sorting by end instead of start breaks the pass. The closed intervals $[1,10], [2,3], [4,5]$ sorted by end are $[2,3], [4,5], [1,10]$. The pass opens $[2,3]$, opens $[4,5]$ after a gap, and then extends $[4,5]$ by $[1,10]$ to $[4,10]$. The output $[2,3], [4,10]$ is wrong, since all three intervals form the one block $[1,10]$. The argument for one pass needed every later interval to start no earlier than the current block, and sorting by end does not give that. The sort does not need to be stable: intervals with equal starts share their start point, so they end up in the same block in either order. The free stretches need no extra work either: after merging they are the gaps between neighbouring blocks. In the six-interval example the blocks $[1,4], [5,12], [13,14]$ leave free the stretches from 4 to 5 and from 12 to 13.

### Attending every meeting {#attend-all}

A yes-or-no relative of merging asks whether one person can attend every meeting in a list, which is the question whether any two of the half-open meetings overlap. After sorting by start, it is enough to compare each meeting with the one before it: the answer is no exactly when some meeting starts before its predecessor ends. To see why, suppose meetings $i$ and $j$ overlap with $i < j$ in the sorted order. Meeting $i + 1$ starts no earlier than meeting $i$ and no later than meeting $j$, which starts before meeting $i$ ends, so meetings $i$ and $i + 1$ overlap as well.

The meetings $[6,8)$, $[1,4)$, $[4,6)$ sort to $[1,4)$, $[4,6)$, $[6,8)$. The tests $4 < 4$ and $6 < 6$ both fail, so one person can attend all three. For $[1,4)$, $[3,6)$, $[6,8)$ the test $3 < 4$ holds, so the answer is no. The strict $<$ is the half-open convention; with $\le$ the touching meetings would wrongly count as a clash.

<details><summary>Full program</summary>

```c title="attend.c"
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int start, end;
} Interval;

static int by_start(const void *p, const void *q)
{
    const Interval *a = (const Interval *)p;
    const Interval *b = (const Interval *)q;
    return (a->start > b->start)
         - (a->start < b->start);
}

/* Meetings are half-open [start, end): one that
   ends at 4 and one that starts at 4 do not
   clash. 1 if one person can attend them all. */
int can_attend_all(Interval a[], int n)
{
    int i;
    qsort(a, n, sizeof a[0], by_start);
    for (i = 1; i < n; i++)
        if (a[i].start < a[i - 1].end)
            return 0;   /* starts too early */
    return 1;
}

int main(void)
{
    Interval a[] = {{6, 8}, {1, 4}, {4, 6}};
    Interval b[] = {{1, 4}, {3, 6}, {6, 8}};
    printf("[6,8) [1,4) [4,6): %s\n", can_attend_all(a, 3) ? "yes" : "no");
    printf("[1,4) [3,6) [6,8): %s\n", can_attend_all(b, 3) ? "yes" : "no");
    return 0;
}
```

```text output-of="attend"
[6,8) [1,4) [4,6): yes
[1,4) [3,6) [6,8): no
```

</details>

Merging, this yes-or-no test and inserting one new interval into a sorted list of separate intervals are all one sort followed by one pass in start order. The question of the fewest intervals to delete so that the rest do not overlap is a different kind: it is [activity selection](/greedy-algorithms#activity-selection) in disguise, solved by sorting on the finish time. In these problems the sort key is the design decision.

<Quiz id="q2" />

## Event points and the sweep line {#sweep}

Merging tells which stretches are covered. Many questions ask instead how many intervals cover a moment: the rooms needed for a day of meetings, the most users logged in at once, the peak number of jobs on a server. A **sweep line** answers them. Imagine a vertical line moving from left to right across the intervals and stopping only where something changes.

The count changes only at a start or an end. So each interval becomes two **events**, a start with change $+1$ and an end with change $-1$, and the $2n$ events are sorted by time. A counter `active` walks through them, adding each event's change. After the last event at each time, the counter equals the number of intervals that contain the moment just after that time. Between events that share a time it is only a step on the way. Its largest value is the largest overlap.

The running example is five half-open meetings:

$$
[1,5),\ [2,6),\ [4,8),\ [6,9),\ [8,10).
$$

Sorted, the events come at the times 1, 2, 4, 5, 6, 6, 8, 8, 9 and 10, and the counter after them reads 1, 2, 3, 2, 1, 2, 1, 2, 1, 0. At times 6 and 8 an end and a start fall together, and the end is handled first; the next subsection explains why. It reaches 3 at time 4, when $[1,5)$, $[2,6)$ and $[4,8)$ are all running, and that is the largest overlap. It ends at 0, as it must, because every interval adds 1 once and takes it away once.

![Five half-open meetings, 1 to 5, 2 to 6, 4 to 8, 6 to 9 and 8 to 10, drawn as bars over a line from 0 to 10. Dashed lines below the bars mark the event times 1, 2, 4, 5, 6, 8, 9 and 10, and a strip between them gives the number of meetings running in each stretch: 1, 2, 3, 2, 2, 2, 1, with the 3 between times 4 and 5 drawn dark. Under the axis, a table lists the ten sorted events: the times 1, 2, 4, 5, 6, 6, 8, 8, 9, 10, the changes +1, +1, +1, −1, −1, +1, −1, +1, −1, −1, and the counter after each event, 1, 2, 3, 2, 1, 2, 1, 2, 1, 0, with the 3 marked.](figures/sweep.svg)

*Figure 3. The sweep stops at every start and end. Between two event times the count stays the same, and the largest count is the largest overlap.*

### The tie rule {#tie-rule}

At time 6 the meeting $[2,6)$ ends and $[6,9)$ starts. For half-open meetings the end must be handled first, because the room freed at 6 is free for the meeting that starts at 6. The counter then goes from 2 to 1 and back to 2. Handling the start first would make it go from 2 to 3 and back, and report an overlap of 3 that never happens. Here the true peak is also 3, at time 4, so the largest value still comes out right, and only the readings of 3 at times 6 and 8 are false. When meetings only touch, the wrong rule changes the answer itself: on the two meetings $[1,3)$ and $[3,5)$ alone it reports 2 where one room is enough, and the quiz below gives another case. For closed intervals the rule is reversed: $[1,3]$ and $[3,5]$ both contain the point 3, so at equal times starts come before ends. This tie rule is the only place where the convention enters the sweep.

In the program the rule is one line of the comparator. When two events have the same time, `return a->delta - b->delta;` puts the change $-1$ before the change $+1$. A subtraction is safe here because the changes are only $+1$ and $-1$.

```c id="events-fn"
/* Meetings are half-open [start, end). Returns the
   largest number running at the same moment. */
int max_overlap(const Interval a[], int n)
{
    Event e[2 * MAXN];
    int i, active = 0, best = 0;
    for (i = 0; i < n; i++) {
        e[2 * i].time = a[i].start;
        e[2 * i].delta = 1;
        e[2 * i + 1].time = a[i].end;
        e[2 * i + 1].delta = -1;
    }
    qsort(e, 2 * n, sizeof e[0], by_time);
    for (i = 0; i < 2 * n; i++) {
        active += e[i].delta;
        if (active > best)
            best = active;
    }
    return best;
}
```

On the five meetings the program prints 3. The array `e` has room for the events of 64 meetings; a program for an unknown number of intervals would allocate the $2n$ events with `malloc`. Sorting the events costs $\Theta(n \log n)$ and the walk $\Theta(n)$. The sweep only compares times, so it works for any coordinates: huge, negative or fractional. To report when the largest overlap happens, remember the time of the event that raised the counter to a new maximum, here 4.

<SeeLink src="verify/see/events.c" label="Step through the sweep in See" />

<details><summary>Full program</summary>

```c title="events.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

typedef struct {
    int start, end;
} Interval;

/* delta is +1 when a meeting starts, -1 at an end */
typedef struct {
    int time, delta;
} Event;

static int by_time(const void *p, const void *q)
{
    const Event *a = (const Event *)p;
    const Event *b = (const Event *)q;
    if (a->time != b->time)
        return (a->time > b->time)
             - (a->time < b->time);
    return a->delta - b->delta; /* tie: -1 first */
}

/* Meetings are half-open [start, end). Returns the
   largest number running at the same moment. */
int max_overlap(const Interval a[], int n)
{
    Event e[2 * MAXN];
    int i, active = 0, best = 0;
    for (i = 0; i < n; i++) {
        e[2 * i].time = a[i].start;
        e[2 * i].delta = 1;
        e[2 * i + 1].time = a[i].end;
        e[2 * i + 1].delta = -1;
    }
    qsort(e, 2 * n, sizeof e[0], by_time);
    for (i = 0; i < 2 * n; i++) {
        active += e[i].delta;
        if (active > best)
            best = active;
    }
    return best;
}

int main(void)
{
    Interval a[] = {{1, 5}, {2, 6}, {4, 8}, {6, 9}, {8, 10}};
    printf("most at once: %d\n", max_overlap(a, 5));
    return 0;
}
```

</details>

> [!DEEPER] Going deeper
> **Why the counter is right.** After every event up to time $t$ has been handled, ends at $t$ included, the counter equals the number of starts at or before $t$ minus the number of ends at or before $t$. Every interval that has ended has also started, so the difference counts the intervals that have started and not yet ended, which are exactly the half-open intervals that contain $t$. For closed intervals the same argument works with the ends at $t$ left for later.
>
> **Two sorted arrays.** The events need not be built as structs. Sort the starts into one array and the ends into another and merge them with two pointers: take the next start if it is smaller than the next end, otherwise take the next end. Taking the end on equal times is the half-open tie rule.
>
> **Weights and lengths.** A start can add any amount: a trip that carries 3 passengers adds 3 at pick-up and subtracts 3 at drop-off, and the largest sum is the peak load. The sweep can also measure lengths. Between two consecutive event times the count is constant, so adding the gap to a total whenever the count is at least 1 gives the length covered by the intervals, and the exercise at the end of the chapter uses the same loop with a different threshold. The skyline of a city of rectangular buildings is a sweep of the same kind, with a heap of the heights of the buildings the line is crossing.

<Quiz id="q3" />

<Quiz id="q4" />

## Difference arrays for small integer times {#difference-array}

When the times are small whole numbers, such as the minutes of a day, the sort can be skipped. The chapter on [prefix sums](/prefix-sums-and-subarray-problems#difference-arrays) introduced the difference array: to add a value to a whole range, write it at the first index, take it away one index past the range, and let one prefix-sum pass spread it. For a half-open meeting $[s, e)$ the $+1$ goes into $D[s]$ and the $-1$ into $D[e]$. The prefix sum of $D$ up to index $h$ then counts the meetings running during the hour from $h$ to $h + 1$.

For the five meetings, the starts write $+1$ into $D[1]$, $D[2]$, $D[4]$, $D[6]$ and $D[8]$, and the ends write $-1$ into $D[5]$, $D[6]$, $D[8]$, $D[9]$ and $D[10]$. $D[6]$ and $D[8]$ receive one of each and stay 0. The running sums of $D$ give the number of meetings in each hour from 0 to 9.

![The writes +1 at 1, 2, 4, 6 and 8 and −1 at 5, 6, 8, 9 and 10 at the top. Below, the difference array D over the indices 0 to 10 holds 0, 1, 1, 0, 1, −1, 0, 0, 0, −1, −1. Its running sums, left to right, give the active counts for the hours 0 to 9: 0, 1, 2, 2, 3, 2, 2, 2, 2, 1, with the largest, 3 in hour 4, drawn dark.](figures/difference-array.svg)

*Figure 4. Each meeting writes two cells of D. One pass of running sums gives the count for every hour.*

```c id="diff-fn"
/* Meetings are half-open [start, end) with
   0 <= start < end <= T. Fills active[h] with the
   meetings running during hour h = 0..T-1 and
   returns the largest of them. */
int count_active(const Interval a[], int n, int T,
                 int active[])
{
    int D[MAXT + 1], i, h, run = 0, best = 0;
    for (h = 0; h <= T; h++)
        D[h] = 0;
    for (i = 0; i < n; i++) {
        D[a[i].start] += 1; /* one more from start */
        D[a[i].end] -= 1;   /* one fewer from end */
    }
    for (h = 0; h < T; h++) {
        run += D[h];        /* prefix sum of D */
        active[h] = run;
        if (run > best)
            best = run;
    }
    return best;
}
```

```text id="diff-out"
hour:   0 1 2 3 4 5 6 7 8 9
active: 0 1 2 2 3 2 2 2 2 1
most at once: 3
```

<details><summary>Full program</summary>

```c title="diffcount.c"
#include <stdio.h>

#define MAXT 100

typedef struct {
    int start, end;
} Interval;

/* Meetings are half-open [start, end) with
   0 <= start < end <= T. Fills active[h] with the
   meetings running during hour h = 0..T-1 and
   returns the largest of them. */
int count_active(const Interval a[], int n, int T,
                 int active[])
{
    int D[MAXT + 1], i, h, run = 0, best = 0;
    for (h = 0; h <= T; h++)
        D[h] = 0;
    for (i = 0; i < n; i++) {
        D[a[i].start] += 1; /* one more from start */
        D[a[i].end] -= 1;   /* one fewer from end */
    }
    for (h = 0; h < T; h++) {
        run += D[h];        /* prefix sum of D */
        active[h] = run;
        if (run > best)
            best = run;
    }
    return best;
}

int main(void)
{
    Interval a[] = {{1, 5}, {2, 6}, {4, 8}, {6, 9}, {8, 10}};
    int active[MAXT], h, best;
    best = count_active(a, 5, 10, active);
    printf("hour:  ");
    for (h = 0; h < 10; h++)
        printf(" %d", h);
    printf("\nactive:");
    for (h = 0; h < 10; h++)
        printf(" %d", active[h]);
    printf("\nmost at once: %d\n", best);
    return 0;
}
```

</details>

The largest count is 3 again, in hour 4. The two methods visit the same changes in different orders: the sweep visits the event times in sorted order, and the difference array visits every hour in index order.

The array needs $T + 1$ cells for times from 0 to $T$, because a meeting that ends at $T$ writes into $D[T]$, and every time must lie in that range. The cost is $\Theta(n)$ for the writes plus $\Theta(T)$ for the running sums, so $\Theta(n + T)$ time and $\Theta(T)$ space, with no sort. That is a good trade when $T$ is small or when the count for every hour is wanted. It is hopeless for timestamps that run up to $10^9$, where the array alone would be gigabytes. For closed intervals of whole numbers $[s, e]$, the $-1$ goes into $D[e + 1]$, one past the last covered slot.

> [!DEEPER] Going deeper
> Large coordinates can be squeezed by **coordinate compression**: sort the distinct times, replace each time by its position in that sorted list, and run the difference array over the positions. With $n$ intervals there are at most $2n$ distinct times, so the array stays small. The sort is back, though, and the method becomes the event sweep in another form. Compression pays off when the same coordinates serve many updates and queries, which is where the [Fenwick tree](/segment-trees-and-fenwick-trees) takes over from the plain difference array: it keeps the same differences and lets updates and queries arrive in any order.

<Quiz id="q5" />

## The active set in a min-heap {#active-heap}

The counter tells how many intervals are active. Some problems also need to know which ones: a booking system must tell each meeting its room, and other problems ask which of the running intervals ends first. The tool is a min-heap of the active intervals keyed by end time, so that the interval that ends first is always on top.

The [greedy chapter](/greedy-algorithms#meeting-rooms) kept a heap of end times to count the rooms. Storing a room number beside each end turns the count into an assignment. Walk through the meetings in start order. Before placing a meeting, look at the top of the heap, the busy room that frees up first. If its end is at or before the meeting's start ($\le$, because the meetings are half-open), that room is free: pop it and give its number to the meeting. Otherwise every busy room ends later than this start, and the meeting opens a new room. Either way, push the pair (end, room) for the meeting.

For the five meetings, the middle column compares the end on top of the heap with the meeting's start and names the room the meeting gets, and heap entries are written as (end, room):

| Meeting | Check: room | Heap after |
|:--|:--|:--|
| [1,5) | empty: new 1 | (5,1) |
| [2,6) | 5 > 2: new 2 | (5,1) (6,2) |
| [4,8) | 5 > 4: new 3 | (5,1) (6,2) (8,3) |
| [6,9) | 5 ≤ 6: reuse 1 | (6,2) (8,3) (9,1) |
| [8,10) | 6 ≤ 8: reuse 2 | (8,3) (9,1) (10,2) |

![Three rows, one per room, over a line from 0 to 10. Room 1 holds the meeting from 1 to 5 and then the one from 6 to 9. Room 2 holds 2 to 6 and then 8 to 10. Room 3 holds 4 to 8.](figures/rooms.svg)

*Figure 5. The rooms given out by the heap. A room is reused as soon as its meeting has ended.*

**Why three rooms is the fewest.** Suppose the algorithm opens a new room for a meeting that starts at time $s$. Every room in the heap then ends after $s$, and each of those meetings started no later than $s$, because the meetings arrive in start order. So all of them, together with the new meeting, are running just after $s$. The number of rooms therefore never exceeds the largest overlap, and no schedule can use fewer rooms than the largest overlap. Here the heap opens 3 rooms, and the sweep found 3 meetings running at time 4.

The function walks the meetings exactly as the table does. Its `heap_push` and `heap_pop` are the sift up and sift down of the [heap chapter](/heaps-priority-queues-and-heapsort#sift-down), comparing ends:

```c id="rooms-fn"
int assign_rooms(Interval a[], int n, int room[])
{
    int i, rooms = 0;
    Busy b;
    qsort(a, n, sizeof a[0], by_start);
    heap_size = 0;
    for (i = 0; i < n; i++) {
        if (heap_size > 0
            && heap[0].end <= a[i].start) {
            b.room = heap[0].room;  /* reuse it */
            heap_pop();
        } else {
            b.room = ++rooms;   /* all busy: open */
        }
        b.end = a[i].end;
        room[i] = b.room;
        heap_push(b);
    }
    return rooms;
}
```

```text id="rooms-out"
[1,5) room 1
[2,6) room 2
[4,8) room 3
[6,9) room 1
[8,10) room 2
rooms needed: 3
```

<SeeLink src="verify/see/rooms.c" label="Watch the heap of busy rooms in See" />

<details><summary>Full program</summary>

```c title="rooms.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

typedef struct {
    int start, end;
} Interval;

/* a busy room and the time it frees */
typedef struct {
    int end, room;
} Busy;

static int by_start(const void *p, const void *q)
{
    const Interval *a = (const Interval *)p;
    const Interval *b = (const Interval *)q;
    return (a->start > b->start)
         - (a->start < b->start);
}

/* a min-heap of busy rooms, smallest end on top */
static Busy heap[MAXN];
static int heap_size = 0;

static void heap_push(Busy b)
{
    int i = heap_size++, p;
    while (i > 0) {             /* sift up */
        p = (i - 1) / 2;
        if (heap[p].end <= b.end)
            break;
        heap[i] = heap[p];
        i = p;
    }
    heap[i] = b;
}

static void heap_pop(void)
{
    Busy b = heap[--heap_size];
    int i = 0, c;
    for (;;) {                  /* sift down */
        c = 2 * i + 1;
        if (c >= heap_size)
            break;
        if (c + 1 < heap_size
            && heap[c + 1].end < heap[c].end)
            c++;
        if (heap[c].end >= b.end)
            break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = b;
}

/* Meetings are half-open [start, end). Gives each
   meeting a room, reusing the room that frees
   first; room[i] belongs to a[i] after the sort.
   Returns how many rooms were opened. */
int assign_rooms(Interval a[], int n, int room[])
{
    int i, rooms = 0;
    Busy b;
    qsort(a, n, sizeof a[0], by_start);
    heap_size = 0;
    for (i = 0; i < n; i++) {
        if (heap_size > 0
            && heap[0].end <= a[i].start) {
            b.room = heap[0].room;  /* reuse it */
            heap_pop();
        } else {
            b.room = ++rooms;   /* all busy: open */
        }
        b.end = a[i].end;
        room[i] = b.room;
        heap_push(b);
    }
    return rooms;
}

int main(void)
{
    Interval a[] = {{1, 5}, {2, 6}, {4, 8}, {6, 9}, {8, 10}};
    int room[MAXN], i, k;
    k = assign_rooms(a, 5, room);
    for (i = 0; i < 5; i++)
        printf("[%d,%d) room %d\n", a[i].start, a[i].end, room[i]);
    printf("rooms needed: %d\n", k);
    return 0;
}
```

</details>

Each meeting costs one push and at most one pop, each $O(\log n)$, so the assignment takes $\Theta(n \log n)$ time with the sort, and the heap uses $O(n)$ space. Two variants change what the heap holds. When the problem wants the lowest-numbered free room instead of the one that freed first, pop every room whose end is at or before the start into a second min-heap keyed by room number, and take the top of that one. When the problem asks which running interval ends first, store the whole interval in the heap. Planning the most events one person can attend, one per day, is a sweep over the days with a heap of the end days of the events that are open.

> [!STRUX] Practice in Strux
> - [Priority queue: change a priority](strux:topic/pq-change) runs a min-heap like the heap of busy rooms; make an entry more urgent and watch it rise to the top.
> - [The k largest](strux:topic/heap-kth) keeps a min-heap whose root is the weakest value, the one to beat, just as the top of the room heap is the room to reuse; try the preset with an increasing stream.

<Quiz id="q6" />

## Two sorted lists and two pointers {#two-lists}

Sometimes the intervals arrive as two lists, each sorted and with no overlaps inside a list, such as the busy times of two people, and the question is where the lists overlap. Merging both lists and sweeping would work, but [two pointers](/array-problem-patterns#two-sum-sorted) do it in one linear pass.

Compare $a[i]$ with $b[j]$. Their common part runs from the later start to the earlier end, and it exists when that start is at most that end. Then move the pointer whose interval ends first. If $a[i]$ ends before $b[j]$, it cannot meet $b[j + 1]$ or anything later in $b$, because those start after $b[j]$ ends, so $a[i]$ is finished.

The trace for $a = [1,3], [5,9], [12,15]$ and $b = [2,6], [8,10], [14,18]$, all closed:

1. $[1,3]$ and $[2,6]$ have the common part $[2,3]$. $a$ ends first, so $i$ moves.
2. $[5,9]$ and $[2,6]$ have the common part $[5,6]$. $b$ ends first, so $j$ moves.
3. $[5,9]$ and $[8,10]$ have the common part $[8,9]$. $a$ ends first.
4. $[12,15]$ and $[8,10]$: the later start 12 is past the earlier end 10, so there is no common part. $b$ ends first.
5. $[12,15]$ and $[14,18]$ have the common part $[14,15]$. $a$ ends first and is used up, so the walk stops.

![Row a holds 1 to 3, 5 to 9 and 12 to 15; row b holds 2 to 6, 8 to 10 and 14 to 18, over a line from 0 to 18. A third row shows the common parts dark: 2 to 3, 5 to 6, 8 to 9 and 14 to 15.](figures/two-lists.svg)

*Figure 6. Each common part runs from the later start to the earlier end of one pair.*

```c id="lists-fn"
int intersections(const Interval a[], int n,
                  const Interval b[], int m,
                  Interval out[])
{
    int i = 0, j = 0, k = 0, lo, hi;
    while (i < n && j < m) {
        lo = a[i].start;        /* the later start */
        if (b[j].start > lo)
            lo = b[j].start;
        hi = a[i].end;          /* the earlier end */
        if (b[j].end < hi)
            hi = b[j].end;
        if (lo <= hi) {         /* they overlap */
            out[k].start = lo;
            out[k].end = hi;
            k++;
        }
        if (a[i].end < b[j].end)
            i++;                /* a[i] ends first */
        else
            j++;                /* b[j] ends first */
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="two_lists.c"
#include <stdio.h>

#define MAXN 64

typedef struct {
    int start, end;
} Interval;

/* a and b are each sorted and pairwise disjoint
   closed intervals. Writes every common part
   into out[] in order and returns how many. */
int intersections(const Interval a[], int n,
                  const Interval b[], int m,
                  Interval out[])
{
    int i = 0, j = 0, k = 0, lo, hi;
    while (i < n && j < m) {
        lo = a[i].start;        /* the later start */
        if (b[j].start > lo)
            lo = b[j].start;
        hi = a[i].end;          /* the earlier end */
        if (b[j].end < hi)
            hi = b[j].end;
        if (lo <= hi) {         /* they overlap */
            out[k].start = lo;
            out[k].end = hi;
            k++;
        }
        if (a[i].end < b[j].end)
            i++;                /* a[i] ends first */
        else
            j++;                /* b[j] ends first */
    }
    return k;
}

int main(void)
{
    Interval a[] = {{1, 3}, {5, 9}, {12, 15}};
    Interval b[] = {{2, 6}, {8, 10}, {14, 18}};
    Interval out[MAXN];
    int k, i;
    k = intersections(a, 3, b, 3, out);
    printf("common:");
    for (i = 0; i < k; i++)
        printf(" [%d,%d]", out[i].start, out[i].end);
    printf("\n");
    return 0;
}
```

</details>

The program prints the 4 common parts $[2,3], [5,6], [8,9], [14,15]$. Each step moves $i$ or $j$, so a list of $n$ and a list of $m$ intervals need at most $n + m$ steps, $\Theta(n + m)$ in all. With closed intervals a single point of contact counts: $[1,3], [5,9]$ against $[3,5]$ gives the points $[3,3]$ and $[5,5]$. When the two ends are equal, either pointer may move; the code moves $j$, and the next comparison finds that $a[i]$ ends first.

## Recognising the pattern {#recognise}

The input is a list of pairs: start and end times, first and last positions, booking dates. The question uses words such as overlap, conflict, merge, at the same time, rooms, busy, free slot or covered. The table lists which method fits which question.

| The question | The method | Cost |
|:--|:--|:--|
| merge, insert one, can one person attend all | sort by start, one pass | $\Theta(n \log n)$ |
| how many at once, at any coordinates | events and a sweep | $\Theta(n \log n)$ |
| the count at every whole time up to $T$ | difference array | $\Theta(n + T)$ |
| which room, which interval ends first | min-heap keyed by end | $\Theta(n \log n)$ |
| common parts of two sorted lists | two pointers | $\Theta(n + m)$ |
| most kept, fewest removed | sort by finish, greedy | $\Theta(n \log n)$ |

Three questions settle the details before any code is written. Are the intervals closed or half-open? That fixes $\le$ or $<$ in every comparison and the tie rule of the sweep. Are the coordinates small whole numbers? Then a difference array avoids the sort. Does the answer need to know which intervals are active, or only how many? When identities are needed, use the heap; for counts the counter is enough.

Interviewers like to change one detail and ask what happens. If the intervals arrive one at a time and the merged blocks must stay current after each arrival, keep the blocks in a balanced search tree ordered by start. A new interval finds its neighbours in $O(\log n)$ time and absorbs every block it overlaps, and since each block is absorbed at most once, the total work stays $O(n \log n)$. If the meetings become closed, every comparison of a start with an end switches between $<$ and $\le$: the clash test of the attend-all pass becomes start $\le$ previous end, the reuse test of the room heap becomes end $<$ start, so a room that frees at 6 can no longer host a meeting that starts at 6, and the tie rule of the sweep flips. If the coordinates are real numbers, the sort, the sweep and the heap work unchanged, and only the difference array is ruled out.

<Quiz id="q7" />

## Exercise: time with two meetings running {#exercise}

**Problem.** Four half-open meetings are booked: $[0,4)$, $[2,7)$, $[3,5)$ and $[6,9)$. For how long in total are at least two meetings running at once? Solve it with a sweep that adds up lengths.

> [!SOLUTION] Show solution
>
> 1. The events, sorted with ends before starts at equal times, are the starts at 0, 2, 3 and 6 and the ends at 4, 5, 7 and 9: in time order 0, 2, 3, 4, 5, 6, 7, 9.
> 2. Between two consecutive event times the count does not change. Walking the events, the count in each stretch is
>
>    $$
>    \begin{aligned}
>    [0,2)&: 1, & [2,3)&: 2, & [3,4)&: 3,\\
>    [4,5)&: 2, & [5,6)&: 1, & [6,7)&: 2,\\
>    [7,9)&: 1.
>    \end{aligned}
>    $$
>
> 3. Add the length of every stretch whose count is at least 2:
>
>    $$
>    \begin{aligned}
>    &(3 - 2) + (4 - 3)\\
>    &\quad + (5 - 4) + (7 - 6) = 4.
>    \end{aligned}
>    $$
>
> 4. At least two meetings are running for 4 hours in total, from 2 to 5 and from 6 to 7.
> 5. With the threshold 1 instead of 2, the same loop gives the covered length, 9, the whole stretch from 0 to 9. That is also the total length of the merged intervals, since merging these four meetings gives the single block $[0,9)$.

## Practice {#practice}

> [!NOTE] Practice
> - [Can I attend every meeting?](/intervals-and-sweep-line-problems-1#lc252); [Join overlapping time ranges](/intervals-and-sweep-line-problems-1#lc56)
> - [Add a range to a sorted list](/intervals-and-sweep-line-problems-2#lc57); [Common parts of two lists](/intervals-and-sweep-line-problems-2#lc986)
> - [Earliest common free slot](/intervals-and-sweep-line-problems-3#lc1229); [Fewest ranges to remove](/intervals-and-sweep-line-problems-3#lc435)
> - Harder: [The outline of a row of buildings](/segment-and-fenwick-trees-problems-4#lc218); [Attend the most events, one per day](/heaps-problems-6#lc1353); [Which room holds the most meetings](/heaps-problems-11#lc2402); [How many meeting rooms?](/intervals-and-sweep-line-problems-4#lc253); [Does the shuttle ever overflow?](/intervals-and-sweep-line-problems-5#lc1094); [Fewest arrows for all balloons](/intervals-and-sweep-line-problems-6#lc452); [Gaps when nobody is busy](/intervals-and-sweep-line-problems-7#lc759)
