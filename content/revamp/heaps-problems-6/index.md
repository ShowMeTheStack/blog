---
title: "Heaps, Round 2, 6: Attending the Most Events"
slug: "heaps-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to attend the largest number of events when each event is open on a range of days and only one can be attended per day. A min-heap of last days picks, day by day, the open event that closes first."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 273
teaches: [lc1353-maximum-number-of-events-that-can-be-attended]
mentions: [binary-heap, shape-property, heap-order-property, array-index-math]
prerequisites: [heaps-priority-queues-and-heapsort, intervals-and-sweep-line, heaps-problems-5]
merged_from: []
---

A min-heap keeps its smallest entry at the root, and the earlier heap problems used that in two ways. A heap of size $k$ kept the $k$ best values seen so far, with the weakest on top ready to be replaced, and [the previous chapter](/heaps-problems-5) put the smallest climb on top so that its ladder could be given back. This chapter uses the root as the most urgent item: the thing that must be dealt with first or be lost. The push and pop moves are those of [the heaps chapter](/heaps-priority-queues-and-heapsort#sift-up), here with the smaller value on top.

A sentence that signals the pattern is "each item has a deadline, and I can serve one item at a time". When the items arrive over time and the one with the nearest deadline should be served first, a min-heap keyed by the deadline is the tool. The [intervals chapter](/intervals-and-sweep-line#active-heap) uses the same heap for the set of intervals that are active at a moment.

There is one problem below, a medium one: attending the largest number of events when each event is open for a range of days.

## Attend the most events, one per day {#lc1353}

Practise it on LeetCode: 1353. Maximum Number of Events That Can Be Attended.

There are $n$ events. Event $k$ is open on the days from `first` to `last`, both included, where days are whole numbers 1, 2, 3 and so on. On a single day one event can be attended, and it must be an event that is open that day. An event is attended at most once. The task is to find the largest number of events that can be attended.

Our example has 7 events, given in no particular order, each written as (first day, last day): (3, 5), (1, 2), (2, 2), (1, 1), (4, 4), (1, 3) and (2, 2). The answer is 5. Four of the events close by day 2, namely (1, 2), (2, 2), (2, 2) and (1, 1), and the days 1 and 2 give room for only two of them. At least 2 of the 7 events are therefore lost, and the schedule below loses exactly 2: attend (1, 1) on day 1, one event that ends on day 2 on day 2, (1, 3) on day 3, (4, 4) on day 4 and (3, 5) on day 5.

### Brute force {#lc1353-brute}

The direct method decides each event in turn. Event $k$ is either skipped or attended on one of the days in its window that no earlier choice has used, and the best count over all these choices is the answer. With windows of $d$ days each event has up to $d + 1$ options, so $n$ events give up to $(d + 1)^n$ combinations. Our 7 events with windows of at most 3 days give up to 16384 combinations, which a computer handles at once. Twenty events with windows of 10 days give up to $11^{20}$, about $7 \times 10^{20}$ combinations, and no computer finishes that. The program below prints the same two lines as the solution does.

<details><summary>Brute force program</summary>

```c title="events_brute.c"
#include <stdio.h>

#define MAXDAY 64

struct event {
    int first;    /* first day it is open */
    int last;     /* last day it is open */
};

/* Brute force: for every event try every day it is
   open that is still free, or skip it, and keep the
   best count: up to (days + 1)^n ways. */
static int taken[MAXDAY];

static int go(const struct event ev[], int n, int k)
{
    int best, d, r;

    if (k == n)
        return 0;
    best = go(ev, n, k + 1);       /* skip event k */
    for (d = ev[k].first; d <= ev[k].last; d++) {
        if (taken[d])
            continue;
        taken[d] = 1;
        r = 1 + go(ev, n, k + 1);  /* attend it on day d */
        taken[d] = 0;
        if (r > best)
            best = r;
    }
    return best;
}

int most_events_brute(const struct event ev[], int n)
{
    int d;

    for (d = 0; d < MAXDAY; d++)
        taken[d] = 0;
    return go(ev, n, 0);
}

int main(void)
{
    struct event ev[] = {{3, 5}, {1, 2}, {2, 2}, {1, 1},
                         {4, 4}, {1, 3}, {2, 2}};
    int n = 7, i;

    printf("events (first day, last day):");
    for (i = 0; i < n; i++)
        printf(" (%d, %d)", ev[i].first, ev[i].last);
    printf("\n");
    printf("most events: %d of %d\n", most_events_brute(ev, n), n);
    return 0;
}
```

```text output-of="events_brute.c"
events (first day, last day): (3, 5) (1, 2) (2, 2) (1, 1) (4, 4) (1, 3) (2, 2)
most events: 5 of 7
```

</details>

### The key observation {#lc1353-idea}

Go through the days in increasing order and ask on each day which of the open events to attend. An event is open on day $d$ when its first day is at most $d$ and its last day is at least $d$. The event to attend is the open one whose last day is smallest, because it is the one that will expire first. Every other open event can still wait for a later day, so spending today on the event that is closest to expiring loses nothing.

This claim can be proved by an exchange argument. Suppose an optimal plan attends, on day $d$, an event $B$ that ends later than the open event $A$ with the smallest last day. If the plan attends $A$ on some later day $e$, swap the two: $A$ goes to day $d$, and $B$ goes to day $e$, which is no later than the last day of $A$ and therefore no later than the last day of $B$, so the plan stays valid. If the plan never attends $A$, replace $B$ by $A$ on day $d$, and the count stays the same. Either way an optimal plan exists that attends the event with the smallest last day, and the argument repeats on every following day.

To find that event quickly, keep the last days of the open events in a min-heap, so that the root is the smallest. The events must reach the heap when they open, so the events are sorted by first day, and on day $d$ every event whose first day is at most $d$ is pushed. Entries whose last day is below $d$ are already over, and they are popped and thrown away before the root is used. When the heap is empty, the next day on which anything can happen is the first day of the next unprocessed event, and the loop jumps straight to it, so empty stretches of days cost nothing.

The heap holds only last days. Two open events with the same last day are interchangeable for this purpose, so the program does not need to know which event an entry belongs to.

<Quiz id="q1" />

### The solution in C {#lc1353-code}

The program sorts the events by first day with `qsort`. Its comparison function `by_first` compares the first days and, to make the order the same on every machine, breaks ties by the last day. The heap is an array `h` that holds last days, with the smaller value on top, and it uses the same index rules as in the heaps chapter: the children of index $i$ are $2i + 1$ and $2i + 2$ and the parent is $(i - 1)/2$. The function `sift_up` moves a new value up while it is smaller than its parent. The two functions below move the root out. `drop_root` copies the last entry to the root, shrinks the heap by one and calls `sift_down`, which swaps the entry with its smaller child until the heap order holds again. The full program at the end of this section also contains `swap` and `sift_up`.

```c id="lc1353-core"
static void sift_down(int h[], int n, int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

static void drop_root(int h[], int *n)
{
    (*n)--;
    h[0] = h[*n];
    sift_down(h, *n, 0);
}
```

The main function is below. It keeps `day`, the index `i` of the next event to open, the heap size and the count. Its comment on the first line says that it sorts `ev` as a side effect.

```c id="lc1353-core2"
/* the most events one can attend, one per day;
   ev[] is sorted by first day on the way */
int most_events(struct event ev[], int n)
{
    int h[CAP], size = 0, i = 0, day = 0, count = 0;

    qsort(ev, (size_t)n, sizeof ev[0], by_first);
    while (i < n || size > 0) {
        if (size == 0)
            day = ev[i].first;  /* jump ahead */
        while (i < n && ev[i].first <= day) {
            h[size] = ev[i].last;  /* open today */
            sift_up(h, size);
            size++;
            i++;
        }
        while (size > 0 && h[0] < day)
            drop_root(h, &size);  /* over: missed */
        if (size > 0) {    /* root ends first: */
            drop_root(h, &size);  /* attend it */
            count++;
        }
        day++;
    }
    return count;
}
```

<details><summary>Full program</summary>

```c title="events.c"
#include <stdio.h>
#include <stdlib.h>

#define CAP 100   /* room for the open events */

struct event {
    int first;    /* first day it is open */
    int last;     /* last day it is open */
};

static int by_first(const void *x, const void *y)
{
    const struct event *a = (const struct event *)x;
    const struct event *b = (const struct event *)y;
    if (a->first != b->first)
        return a->first < b->first ? -1 : 1;
    return (a->last > b->last) - (a->last < b->last);
}

/* min-heap of last days: the root is the open
   event that closes first */
static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

static void sift_up(int h[], int i)
{
    int p;

    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] <= h[i])
            break;
        swap(&h[p], &h[i]);
        i = p;
    }
}

static void sift_down(int h[], int n, int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

static void drop_root(int h[], int *n)
{
    (*n)--;
    h[0] = h[*n];
    sift_down(h, *n, 0);
}

/* the most events one can attend, one per day;
   ev[] is sorted by first day on the way */
int most_events(struct event ev[], int n)
{
    int h[CAP], size = 0, i = 0, day = 0, count = 0;

    qsort(ev, (size_t)n, sizeof ev[0], by_first);
    while (i < n || size > 0) {
        if (size == 0)
            day = ev[i].first;  /* jump ahead */
        while (i < n && ev[i].first <= day) {
            h[size] = ev[i].last;  /* open today */
            sift_up(h, size);
            size++;
            i++;
        }
        while (size > 0 && h[0] < day)
            drop_root(h, &size);  /* over: missed */
        if (size > 0) {    /* root ends first: */
            drop_root(h, &size);  /* attend it */
            count++;
        }
        day++;
    }
    return count;
}

static void show(const struct event ev[], int n)
{
    int i;

    printf("events (first day, last day):");
    for (i = 0; i < n; i++)
        printf(" (%d, %d)", ev[i].first, ev[i].last);
    printf("\n");
}

int main(void)
{
    struct event ev[] = {{3, 5}, {1, 2}, {2, 2}, {1, 1},
                         {4, 4}, {1, 3}, {2, 2}};
    int n = 7;

    show(ev, n);
    printf("most events: %d of %d\n", most_events(ev, n), n);
    return 0;
}
```

</details>

```text id="lc1353-out" output-of="events.c"
events (first day, last day): (3, 5) (1, 2) (2, 2) (1, 1) (4, 4) (1, 3) (2, 2)
most events: 5 of 7
```

The loop in `most_events` runs once for each day on which something happens. These are the steps of one round.

- `if (size == 0) day = ev[i].first;` is the jump. If no event is open, the day moves to the first day of the next event. This line is safe, because the loop condition guarantees that `i < n` whenever the heap is empty.
- The inner `while (i < n && ev[i].first <= day)` pushes every event that has opened by today. It stores `ev[i].last`, places it at the end of the array and calls `sift_up`.
- `while (size > 0 && h[0] < day)` removes the events that closed before today. The test is strict. An event whose last day is today can still be attended today.
- `if (size > 0)` attends the root, which is the open event with the smallest last day, by removing it and adding 1 to the count.
- `day++` moves to the next day.

The loop condition `i < n || size > 0` keeps going while an event is waiting to open or is still in the heap.

<Quiz id="q2" />

### Trace on our example {#lc1353-trace}

Before the loop starts, the sort puts the events in the order (1, 1), (1, 2), (1, 3), (2, 2), (2, 2), (3, 5), (4, 4). The trace prints one line for each day. The heap is shown in array order, so the root is the first entry.

- **Day 1.** The heap is empty, so the day is set to the first day of the first event, which is 1. The three events with first day 1 are pushed, with last days 1, 2 and 3. No entry is below day 1. The root is 1, so the event (1, 1) is attended and removed. The count is 1 and the heap holds 2 and 3.
- **Day 2.** The two events (2, 2) open and push the last day 2 twice, so the heap holds 2, 3, 2 and 2. The root 2 is not below day 2, so nothing expires. The root is attended, which is any one of the three events that end on day 2, and the last entry moves to the root. The count is 2 and the heap holds 2, 3 and 2.
- **Day 3.** The event (3, 5) opens and pushes 5. Now the two entries equal to 2 are below day 3, and they are dropped one after the other: two events were not attended and are lost. The root is then 3, so the event (1, 3) is attended. The count is 3 and the heap holds only 5.
- **Day 4.** The event (4, 4) pushes 4 and becomes the root. It is attended and the count is 4. The heap holds 5.
- **Day 5.** No event opens. The root 5 is not below day 5, so it is attended and the count is 5. The heap is empty.

All 7 events have been pushed and the heap is empty, so the loop ends with 5 events attended. The 2 lost events are the two that ended on day 2 and found day 1 and day 2 already taken.

Entries are dropped before the root is attended. If the order were the other way round, an expired event could be attended on a day when it is already closed.

<details><summary>Trace of the run</summary>

```text id="lc1353-trace" output-of="events_trace.c"
sorted by first day: (1, 1) (1, 2) (1, 3) (2, 2) (2, 2) (3, 5) (4, 4)
heap empty: jump to day 1
day 1: push last 1; push last 2; push last 3; attend the one with last 1; count 1, heap [2 3]
day 2: push last 2; push last 2; attend the one with last 2; count 2, heap [2 3 2]
day 3: push last 5; drop last 2 (closed); drop last 2 (closed); attend the one with last 3; count 3, heap [5]
day 4: push last 4; attend the one with last 4; count 4, heap [5]
day 5: attend the one with last 5; count 5, heap []
no event left: 5 attended
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc1353-cost}

Sorting costs $O(n \log n)$. Every event is pushed once, and afterwards it leaves the heap once, either by being attended or by being dropped as expired. A push or a pop costs $O(\log n)$ because the heap never holds more than $n$ entries, so all heap work is $O(n \log n)$. The number of rounds of the outer loop is at most $n$: each round starts with a non-empty heap, since an empty heap is refilled by the jump, and each round removes at least one entry from it, by dropping an expired entry or by attending the root. The total time is $O(n \log n)$ and the heap takes $O(n)$ memory, which is the array `h` of `CAP` entries in the program. For 100000 events, $\log_2 n$ is about 17, so the heap work is in the order of 3.4 million steps. The brute force is exponential.

The number of days does not enter the cost, because of the jump. Days up to a billion are fine, while a loop over every day would take a billion rounds for two events far apart.

The edge cases below come from the test runs of the solution. Each line lists the events and the answer:

- No events at all: the loop never starts and the answer is 0.
- One event, (5, 5): the answer is 1.
- Three events (2, 2) on a single day: only one fits, so the answer is 1 of 3.
- Four identical events (1, 2): two days, so the answer is 2 of 4.
- Nested windows (1, 4), (2, 3), (2, 2) and (3, 3): the event (2, 3) has to give way, so the answer is 3 of 4.
- Far-apart events (1, 1) and (60, 60): the heap is empty after day 1 and the day jumps to 60, so both are attended.
- Single-day events (4, 4), (1, 1), (3, 3) and (2, 2) given in reverse order: the sort puts them right, and the answer is 4 of 4.
- Twelve events (1, 10): one per day, so the answer is 10 of 12.

> [!NOTE] Interview corner
> **What to say aloud.** I go through the days in order. Among the events open today I attend the one that ends first, because the others can still wait. I sort the events by first day and keep the last days of the open events in a min-heap. On each day I push the events that have opened, pop the entries that are already over, and pop the root to attend it. Each event enters and leaves the heap once, so the time is $O(n \log n)$. When the heap is empty I jump to the next first day, so the number of days does not matter.
>
> **Usual follow-ups.**
> - Why the earliest end first: the exchange argument above.
> - Every event has to be attended on all of its days: that is classic interval scheduling. Sort by last day and take every event that starts after the previously taken one ends. No heap is needed.
> - Each event has a value and the goal is the best total value: the greedy rule no longer works, and the problem needs dynamic programming.
> - Which events were attended, not only how many: store the event index beside the last day in each heap entry, for example as a small struct.
> - Days up to a billion: the jump handles it.
>
> **Classic mistakes.**
> - Dropping events that end today by testing `<=` instead of `<`. On the single event (5, 5) the answer would be 0.
> - Looping over every day without the jump.
> - Attending the root before dropping the expired entries.
> - Choosing the open event with the earliest first day, or keying the heap on first days, instead of last days.
> - Forgetting to sort first, so that the push loop misses events.
> - Ending the loop when `i == n`, which loses the events still waiting in the heap.

<Quiz id="q4" />

## The earliest end first {#reuse}

The solution is a greedy rule with a heap to carry it out. The rule is to spend each day on the open event that will expire first, and the exchange argument shows that nothing is lost by it. The sort by first day feeds the events to the heap as they open, the heap root gives the most urgent event, and the jump skips empty days. Each event enters the heap once and leaves it once, so the time is $O(n \log n)$.

As a last exercise, change the program so that it also prints which events were attended. The heap then has to store a pair of the last day and the event number, and the comparisons in `sift_up` and `sift_down` look at the last day only.

<Quiz id="q5" />
