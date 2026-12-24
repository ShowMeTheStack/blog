---
title: "Intervals and Sweep Line, Round 2, 4: Rooms Needed at Once and Minimum Groups for Disjoint Intervals"
slug: "intervals-and-sweep-line-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two interval problems that reduce to the largest number of intervals alive at one moment: the fewest meeting rooms, and the fewest groups of closed ranges. They differ in one comparison, which depends on whether touching intervals clash."
tags: [data-structures, algorithms, interview-problems, intervals-and-sweep-line, c]
series: "Data Structures and Algorithms"
series_order: 316
teaches: [lc253-meeting-rooms-ii, lc2406-divide-intervals-into-minimum-groups]
mentions: [closed-and-half-open-intervals]
prerequisites: [intervals-and-sweep-line, intervals-and-sweep-line-problems-3]
merged_from: []
---

The [intervals and sweep line](/intervals-and-sweep-line) chapter showed how to [sort by start and merge](/intervals-and-sweep-line#merge), how to turn intervals into [events and sweep over them](/intervals-and-sweep-line#sweep), and why the [closed and half-open conventions](/intervals-and-sweep-line#conventions) decide the [tie rule](/intervals-and-sweep-line#tie-rule). The earlier problems of this series used those tools to merge, insert and intersect. The question in this chapter is a different one: at one chosen moment, how many intervals are alive, and what is the largest such count?

### How to recognise this pattern {#recognise}

The wording gives it away. Look for phrases such as "how many at the same time", "the fewest rooms, platforms, servers or groups", "the maximum overlap" or "schedule without conflicts using as few resources as possible". The sentence to say aloud is: the number of resources I need is the largest number of intervals that are running at one moment. Every start raises the count by 1, every end lowers it by 1, so only the starts and the ends in time order matter, and which start belongs to which end does not.

Two neighbouring patterns look similar and are solved differently. Choosing the most intervals that do not overlap is a greedy choice by earliest end. Merging overlapping intervals sorts by start and keeps the last block. Intervals with weights call for dynamic programming.

The chapter has two problems. The first asks for the fewest rooms when a meeting may start exactly when another ends. The second asks for the fewest groups of closed ranges, where touching ranges clash.

## How many meeting rooms? {#lc253}

Practise it on LeetCode: 253. Meeting Rooms II.

There are $n$ meetings. Meeting $k$ runs from `lo[k]` up to, but not including, `hi[k]`, with `lo[k] < hi[k]`, so a meeting may start at the very moment another one ends and can use the same room. Find the fewest rooms so that no two meetings in one room overlap. With no meetings the answer is 0.

Our example has $n = 6$ meetings: 9 to 12, 10 to 13, 11 to 14, 12 to 15, 14 to 16 and 9 to 10. At time 11 the meetings 9 to 12, 10 to 13 and 11 to 14 are all running, so at least 3 rooms are needed. The meetings 9 to 12 and 12 to 15 share only the moment 12, so they can use the same room. The answer is 3.

### Brute force {#lc253-brute}

The direct approach tries $k = 1, 2, 3, \dots$ rooms and, for each $k$, searches every way to place each meeting in a room where it clashes with nobody, backtracking when it gets stuck. A meeting has up to $k$ rooms to choose from, so the search can look at about $k^n$ assignments, which is only usable for tiny $n$. The program below does this search, and it also contains a second check that counts, for every whole time $t$ in a small range, the meetings with `lo <= t < hi`, and takes the largest count. That second version costs $O(T \cdot n)$ for a time axis of length $T$, which is hopeless when times go up to a billion, but it already hints at the answer.

<details><summary>Brute force program</summary>

```c title="min_rooms_brute.c"
#include <stdio.h>

/* Meetings are [lo, hi) (lo < hi). Exact brute force: try k = 1, 2, 3 ... rooms
   and search every way to put each meeting in a room where it does not clash
   (backtracking). n at most 12. */
static int clash_open(const int lo[], const int hi[], int a, int b)
{
    return lo[a] < hi[b] && lo[b] < hi[a];
}

static int place(const int lo[], const int hi[], int n, int k, int i, int room[], int used)
{
    int r, m, ok;
    if (i == n)
        return 1;
    for (r = 0; r < k && r <= used; r++) {
        ok = 1;
        for (m = 0; m < i; m++)
            if (room[m] == r && clash_open(lo, hi, i, m)) {
                ok = 0;
                break;
            }
        if (!ok)
            continue;
        room[i] = r;
        if (place(lo, hi, n, k, i + 1, room, r == used ? used + 1 : used))
            return 1;
    }
    return 0;
}

int min_rooms_brute(const int lo[], const int hi[], int n)
{
    int room[16], k;
    for (k = 1; k <= n; k++)
        if (place(lo, hi, n, k, 0, room, 0))
            return k;
    return 0;
}

/* Second reference for bigger n: the most meetings running at one whole time t. */
int min_rooms_points(const int lo[],
                     const int hi[], int n)
{
    int t, k, now, best = 0;
    for (t = -200; t <= 200; t++) {
        now = 0;
        for (k = 0; k < n; k++)
            if (lo[k] <= t && t < hi[k])
                now++;
        if (now > best)
            best = now;
    }
    return best;
}

int main(void)
{
    int lo[] = {9, 10, 11, 12, 14, 9};
    int hi[] = {12, 13, 14, 15, 16, 10};
    printf("rooms needed: %d\n", min_rooms_brute(lo, hi, 6));
    return 0;
}
```

```text output-of="min_rooms_brute.c"
rooms needed: 3
```

</details>

### The key observation {#lc253-idea}

Stand at one time $t$ and count the meetings that are running. Those meetings need different rooms, so the count is a lower bound on the answer. The answer is the largest such count over all $t$, and that many rooms are also enough: give each meeting that starts the room of any meeting that has finished, or open a new room when none is free. A new room is opened only when every existing room is busy, which happens exactly when the count reaches a new maximum.

The count changes only at starts (plus 1) and at ends (minus 1). At any moment it equals the number of starts so far minus the number of ends so far, so it does not matter which end belongs to which start. That allows sorting the starts and the ends separately and walking through both sorted lists like the merge step of merge sort: the next event is the smaller of `lo[i]` and `hi[j]`. A start adds 1 to `now` and may raise `best`; an end subtracts 1.

The tie rule is the heart of the problem. When a start and an end have the same time, the end goes first, because the meeting is over before the next one begins. So a new meeting is started only when `lo[i] < hi[j]` holds strictly. In every other case the smaller event is an end.

<Quiz id="q1" />

### The solution in C {#lc253-code}

The function sorts the two arrays in place with `qsort`, using a comparator that returns `(p > q) - (p < q)`. Subtracting the two numbers would be shorter but can overflow for large values. The sweep keeps `i` as the next start, `j` as the next end, `now` as the current count and `best` as the largest count seen.

```c id="lc253-core"
/* Meeting k runs from lo[k] up to, but not including, hi[k] (lo < hi), so a
   meeting may start exactly when another ends. Returns the fewest rooms.
   Sorts lo and hi separately. */
int min_rooms(int lo[], int hi[], int n)
{
    int i = 0, j = 0, now = 0, best = 0;
    qsort(lo, (size_t)n, sizeof lo[0], cmp_rooms);
    qsort(hi, (size_t)n, sizeof hi[0], cmp_rooms);
    while (i < n) {
        if (lo[i] < hi[j]) {
            now++;
            i++;
            if (now > best)
                best = now;
        } else {
            now--;
            j++;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="min_rooms.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_rooms(const void *x, const void *y)
{
    int p = *(const int *)x, q = *(const int *)y;
    return (p > q) - (p < q);
}

/* Meeting k runs from lo[k] up to, but not including, hi[k] (lo < hi), so a
   meeting may start exactly when another ends. Returns the fewest rooms.
   Sorts lo and hi separately. */
int min_rooms(int lo[], int hi[], int n)
{
    int i = 0, j = 0, now = 0, best = 0;
    qsort(lo, (size_t)n, sizeof lo[0], cmp_rooms);
    qsort(hi, (size_t)n, sizeof hi[0], cmp_rooms);
    while (i < n) {
        if (lo[i] < hi[j]) {
            now++;
            i++;
            if (now > best)
                best = now;
        } else {
            now--;
            j++;
        }
    }
    return best;
}

int main(void)
{
    int lo[] = {9, 10, 11, 12, 14, 9};
    int hi[] = {12, 13, 14, 15, 16, 10};
    int k;
    k = min_rooms(lo, hi, 6);
    printf("rooms needed: %d\n", k);
    return 0;
}
```

</details>

```text id="lc253-out" output-of="min_rooms.c"
rooms needed: 3
```

<SeeLink src="verify/see/min_rooms.c" output="lc253-out" label="Step through this in See" />

### Trace on our example {#lc253-trace}

The loop runs while `i < n` and never checks `j`. The $k$-th smallest end is larger than the $k$-th smallest start, because every meeting ends after it starts, so the pointer `j` can never overtake `i`. Once all starts have been used, `best` is final and the remaining ends need not be drained. The function sorts `lo` and `hi` separately, so the pairs are broken afterwards; copy the arrays first if the caller still needs them.

The two sorted rows are the starts 9, 9, 10, 11, 12, 14 and the ends 10, 12, 13, 14, 15, 16. Each line of the trace compares the next start with the next end.

- The first start is 9, which is before the first end 10, so a meeting begins: `now` becomes 1. The second start is also 9, so `now` becomes 2 and `best` becomes 2.
- The next start is 10 and the next end is 10. The start is not strictly before the end, so the end goes first: `now` falls to 1. Then 10 is before 12, a start, and `now` returns to 2.
- The start 11 is before the end 12, so `now` becomes 3 and `best` becomes 3. This is the moment at time 11 found above.
- The start 12 meets the end 12, the tie again, so a meeting ends and `now` is 2. Then 12 is before 13 and `now` is back at 3, which does not beat `best`.
- The start 14 is after the end 13, so `now` falls to 2. It also meets the end 14, so `now` falls to 1, and finally 14 is before 15 and `now` is 2.
- After the 6th start the loop stops, since `i` equals $n$, and the answer is 3.

The second run is a chain of touching meetings, 1 to 3, 3 to 5 and 5 to 7. At each tie the end goes first, `now` never rises above 1, and one room is enough.

<details><summary>Trace of the run</summary>

```text id="lc253-trace" output-of="min_rooms_trace.c"
== first day, 6 meetings
starts before sorting [9 10 11 12 14 9], ends [12 13 14 15 16 10]
starts sorted [9 9 10 11 12 14], ends sorted [10 12 13 14 15 16]
i = 0, j = 0, lo[i] = 9, hi[j] = 10, now = 0, best = 0: start before end, a meeting begins, now = 1, best = 1
i = 1, j = 0, lo[i] = 9, hi[j] = 10, now = 1, best = 1: start before end, a meeting begins, now = 2, best = 2
i = 2, j = 0, lo[i] = 10, hi[j] = 10, now = 2, best = 2: start not before end, a meeting ended, now = 1
i = 2, j = 1, lo[i] = 10, hi[j] = 12, now = 1, best = 2: start before end, a meeting begins, now = 2, best = 2
i = 3, j = 1, lo[i] = 11, hi[j] = 12, now = 2, best = 2: start before end, a meeting begins, now = 3, best = 3
i = 4, j = 1, lo[i] = 12, hi[j] = 12, now = 3, best = 3: start not before end, a meeting ended, now = 2
i = 4, j = 2, lo[i] = 12, hi[j] = 13, now = 2, best = 3: start before end, a meeting begins, now = 3, best = 3
i = 5, j = 2, lo[i] = 14, hi[j] = 13, now = 3, best = 3: start not before end, a meeting ended, now = 2
i = 5, j = 3, lo[i] = 14, hi[j] = 14, now = 2, best = 3: start not before end, a meeting ended, now = 1
i = 5, j = 4, lo[i] = 14, hi[j] = 15, now = 1, best = 3: start before end, a meeting begins, now = 2, best = 3
i = 6 = n, stop, answer 3
== touching chain, 3 meetings
starts before sorting [1 3 5], ends [3 5 7]
starts sorted [1 3 5], ends sorted [3 5 7]
i = 0, j = 0, lo[i] = 1, hi[j] = 3, now = 0, best = 0: start before end, a meeting begins, now = 1, best = 1
i = 1, j = 0, lo[i] = 3, hi[j] = 3, now = 1, best = 1: start not before end, a meeting ended, now = 0
i = 1, j = 1, lo[i] = 3, hi[j] = 5, now = 0, best = 1: start before end, a meeting begins, now = 1, best = 1
i = 2, j = 1, lo[i] = 5, hi[j] = 5, now = 1, best = 1: start not before end, a meeting ended, now = 0
i = 2, j = 2, lo[i] = 5, hi[j] = 7, now = 0, best = 1: start before end, a meeting begins, now = 1, best = 1
i = 3 = n, stop, answer 1
```

</details>

### Cost and edge cases {#lc253-cost}

Each loop round moves `i` forward by 1 or `j` forward by 1, and neither pointer ever moves back. The pointer `i` moves at most $n$ times and `j` also at most $n$ times, so the loop runs at most $2n$ rounds. In our example it ran 10 rounds for $n = 6$. The two sorts cost $O(n \log n)$ each and dominate, so the total time is $O(n \log n)$. The function uses $O(1)$ extra space because it sorts in place, or $O(n)$ if the caller copies the arrays first. The brute force is exponential, and the point count costs $O(T \cdot n)$.

Edge cases worth running by hand:

- No meetings: `best` stays 0 and the answer is 0 rooms.
- One meeting, 5 to 6: the answer is 1.
- Two touching meetings, 1 to 3 and 3 to 5: the end goes first at the tie, so 1 room.
- Three identical meetings, 2 to 5 each: all three run together, so 3 rooms.
- Nested meetings 1 to 10, 2 to 9 and 3 to 8: all alive at time 3, so 3 rooms.

> [!NOTE] Interview corner
> **Ask first:** does a meeting that ends at 3 conflict with one that starts at 3? The answer decides between `<` and `<=`, and it is the most important clarifying question of this problem.
>
> **Say aloud:** the rooms needed equal the maximum overlap. Sort the starts and the ends separately and sweep through them; at equal times an end goes before a start. The time is $O(n \log n)$.
>
> **Follow-ups:** (a) The heap version sorts the meetings by start and keeps a min-heap of the end times of the rooms in use. If the earliest end is at most the new start, that room is reused; otherwise a room is added. It also tells which meeting got which room, and it is $O(n \log n)$ as well; the [active set in a min-heap](/intervals-and-sweep-line#active-heap) section shows it. (b) Can one person attend all meetings? Sort by start and check that each start is at least the previous end. (c) At what time is the building busiest? Record the time whenever `best` is raised. (d) What if the times are small whole numbers? A difference array replaces the sort.
>
> **Classic mistakes:** writing `<=` instead of `<`, which counts touching meetings as overlapping, so three touching meetings would need 3 rooms instead of 1. Returning `now` at the end instead of `best`. Sorting the pairs by start and then forgetting the ends. Sorting both lists and pairing them back together. Comparing with a subtraction in the comparator. Forgetting that $n$ can be 0.

<Quiz id="q2" />

## Fewest groups of ranges {#lc2406}

Practise it on LeetCode: 2406. Divide Intervals Into Minimum Groups.

There are $n$ closed ranges $[lo, hi]$ with $hi \ge lo$, where both end points belong to the range, so $[1,3]$ and $[3,5]$ share the point 3. Every range goes into exactly one group, and the ranges inside a group must have no point in common. Find the fewest groups. With no ranges the answer is 0.

Our example has $n = 6$ ranges: [1,4], [4,6], [2,5], [6,9], [7,8] and [5,7]. The point 4 lies in [1,4], [4,6] and [2,5], so these three need different groups and the answer is at least 3. A second row, the touching chain [1,3], [3,5], [5,7], needs 2 groups, because [1,3] and [5,7] can share a group but neither can share one with [3,5].

### Brute force {#lc2406-brute}

The brute force has the same shape as before: try $k = 1, 2, 3, \dots$ groups and search every assignment in which each range goes to a group where it shares no point with the ranges already there. It does not use the overlap idea at all, so it is an independent confirmation of it. The cost is again exponential in $n$. The second version counts, for each whole point $t$ in a small range, the ranges with `lo <= t <= hi` and takes the maximum, which costs $O(T \cdot n)$.

<details><summary>Brute force program</summary>

```c title="min_groups_brute.c"
#include <stdio.h>

/* Ranges are closed [lo, hi] (lo <= hi). Exact brute force: try k = 1, 2, 3 ...
   groups and search every way to put each range in a group where it shares no
   point with the others (backtracking). n at most 12. */
static int clash_closed(const int lo[], const int hi[], int a, int b)
{
    return lo[a] <= hi[b] && lo[b] <= hi[a];
}

static int put(const int lo[], const int hi[], int n, int k, int i, int grp[], int used)
{
    int g, m, ok;
    if (i == n)
        return 1;
    for (g = 0; g < k && g <= used; g++) {
        ok = 1;
        for (m = 0; m < i; m++)
            if (grp[m] == g && clash_closed(lo, hi, i, m)) {
                ok = 0;
                break;
            }
        if (!ok)
            continue;
        grp[i] = g;
        if (put(lo, hi, n, k, i + 1, grp, g == used ? used + 1 : used))
            return 1;
    }
    return 0;
}

int min_groups_brute(const int lo[], const int hi[], int n)
{
    int grp[16], k;
    for (k = 1; k <= n; k++)
        if (put(lo, hi, n, k, 0, grp, 0))
            return k;
    return 0;
}

/* Second reference for bigger n: the most ranges holding one whole point t. */
int min_groups_points(const int lo[], const int hi[], int n)
{
    int t, k, now, best = 0;
    for (t = -200; t <= 200; t++) {
        now = 0;
        for (k = 0; k < n; k++)
            if (lo[k] <= t && t <= hi[k])
                now++;
        if (now > best)
            best = now;
    }
    return best;
}

int main(void)
{
    int lo[] = {1, 4, 2, 6, 7, 5};
    int hi[] = {4, 6, 5, 9, 8, 7};
    printf("groups needed: %d\n", min_groups_brute(lo, hi, 6));
    return 0;
}
```

```text output-of="min_groups_brute.c"
groups needed: 3
```

</details>

### The key observation {#lc2406-idea}

This is the rooms problem again. The groups needed equal the largest number of ranges that hold one common point: those ranges all need different groups, and the sweep shows that this many groups suffice.

The only difference is the convention. The ranges are closed, so a range that ends at 5 and one that starts at 5 both contain the point 5. At a tie the start must now go first, because the new range begins before the old one is over. The test therefore changes from `lo[i] < hi[j]` to `lo[i] <= hi[j]`, one character. The effect is large: the trace also prints the answers of the strict rule on the same sorted arrays, 2 for the first set and 1 for the touching chain, and both are wrong for closed ranges.

<Quiz id="q3" />

### The solution in C {#lc2406-code}

The code is the function of the first problem with its comparison changed. The comment states the convention: two ranges that share even one point must go to different groups.

```c id="lc2406-core"
/* Range k is the closed range [lo[k], hi[k]] (lo <= hi), so two ranges that
   share even one point must be in different groups. Returns the fewest groups
   so that the ranges inside each group are disjoint. Sorts lo and hi separately. */
int min_groups(int lo[], int hi[], int n)
{
    int i = 0, j = 0, now = 0, best = 0;
    qsort(lo, (size_t)n, sizeof lo[0], cmp_groups);
    qsort(hi, (size_t)n, sizeof hi[0], cmp_groups);
    while (i < n) {
        if (lo[i] <= hi[j]) {
            now++;
            i++;
            if (now > best)
                best = now;
        } else {
            now--;
            j++;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="min_groups.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_groups(const void *x, const void *y)
{
    int p = *(const int *)x, q = *(const int *)y;
    return (p > q) - (p < q);
}

/* Range k is the closed range [lo[k], hi[k]] (lo <= hi), so two ranges that
   share even one point must be in different groups. Returns the fewest groups
   so that the ranges inside each group are disjoint. Sorts lo and hi separately. */
int min_groups(int lo[], int hi[], int n)
{
    int i = 0, j = 0, now = 0, best = 0;
    qsort(lo, (size_t)n, sizeof lo[0], cmp_groups);
    qsort(hi, (size_t)n, sizeof hi[0], cmp_groups);
    while (i < n) {
        if (lo[i] <= hi[j]) {
            now++;
            i++;
            if (now > best)
                best = now;
        } else {
            now--;
            j++;
        }
    }
    return best;
}

int main(void)
{
    int lo[] = {1, 4, 2, 6, 7, 5};
    int hi[] = {4, 6, 5, 9, 8, 7};
    int lo2[] = {1, 3, 5};
    int hi2[] = {3, 5, 7};
    int k1, k2;
    k1 = min_groups(lo, hi, 6);
    k2 = min_groups(lo2, hi2, 3);
    printf("groups needed: %d\n", k1);
    printf("touching chain: %d\n", k2);
    return 0;
}
```

</details>

```text id="lc2406-out" output-of="min_groups.c"
groups needed: 3
touching chain: 2
```

<SeeLink src="verify/see/min_groups.c" output="lc2406-out" label="Step through this in See" />

### Trace on our example {#lc2406-trace}

The sorted starts are 1, 2, 4, 5, 6, 7 and the sorted ends are 4, 5, 6, 7, 8, 9.

- The starts 1, 2 and 4 are each at most the first end 4, so `now` rises to 1, 2 and then 3, and `best` becomes 3. The tie 4 against 4 goes to the start, which is the closed rule.
- The next start 5 is after the end 4, so a range is over and `now` is 2. The start 5 then meets the end 5, which is a tie, so the start goes first and `now` is 3 again.
- The same pattern repeats: start 6 is after end 5, `now` is 2, and then 6 against 6 raises it to 3. Start 7 is after end 6, and 7 against 7 raises it to 3 again.
- After the 6th start the loop stops. The answer is 3, and the strict rule would have said 2.

For the touching chain the starts are 1, 3, 5 and the ends 3, 5, 7. The tie 3 against 3 takes the start, so `now` reaches 2. Then 5 is after 3, `now` falls to 1, and 5 against 5 raises it to 2. The answer is 2, where the strict rule gives 1.

<details><summary>Trace of the run</summary>

```text id="lc2406-trace" output-of="min_groups_trace.c"
== first set, 6 ranges
starts before sorting [1 4 2 6 7 5], ends [4 6 5 9 8 7]
starts sorted [1 2 4 5 6 7], ends sorted [4 5 6 7 8 9]
i = 0, j = 0, lo[i] = 1, hi[j] = 4, now = 0, best = 0: start <= end, still sharing a point, now = 1, best = 1
i = 1, j = 0, lo[i] = 2, hi[j] = 4, now = 1, best = 1: start <= end, still sharing a point, now = 2, best = 2
i = 2, j = 0, lo[i] = 4, hi[j] = 4, now = 2, best = 2: start <= end, still sharing a point, now = 3, best = 3
i = 3, j = 0, lo[i] = 5, hi[j] = 4, now = 3, best = 3: start > end, that range is over, now = 2
i = 3, j = 1, lo[i] = 5, hi[j] = 5, now = 2, best = 3: start <= end, still sharing a point, now = 3, best = 3
i = 4, j = 1, lo[i] = 6, hi[j] = 5, now = 3, best = 3: start > end, that range is over, now = 2
i = 4, j = 2, lo[i] = 6, hi[j] = 6, now = 2, best = 3: start <= end, still sharing a point, now = 3, best = 3
i = 5, j = 2, lo[i] = 7, hi[j] = 6, now = 3, best = 3: start > end, that range is over, now = 2
i = 5, j = 3, lo[i] = 7, hi[j] = 7, now = 2, best = 3: start <= end, still sharing a point, now = 3, best = 3
i = 6 = n, stop, answer 3
with the room rule (strict <) on the same sorted arrays: 2
== touching chain, 3 ranges
starts before sorting [1 3 5], ends [3 5 7]
starts sorted [1 3 5], ends sorted [3 5 7]
i = 0, j = 0, lo[i] = 1, hi[j] = 3, now = 0, best = 0: start <= end, still sharing a point, now = 1, best = 1
i = 1, j = 0, lo[i] = 3, hi[j] = 3, now = 1, best = 1: start <= end, still sharing a point, now = 2, best = 2
i = 2, j = 0, lo[i] = 5, hi[j] = 3, now = 2, best = 2: start > end, that range is over, now = 1
i = 2, j = 1, lo[i] = 5, hi[j] = 5, now = 1, best = 2: start <= end, still sharing a point, now = 2, best = 2
i = 3 = n, stop, answer 2
with the room rule (strict <) on the same sorted arrays: 1
```

</details>

### Cost and edge cases {#lc2406-cost}

The cost is the same as for rooms. The loop runs at most $2n$ rounds, since each round moves one of two pointers that never go back, and in our example it ran 9 rounds for $n = 6$. The two sorts make the total $O(n \log n)$ time and the extra space is $O(1)$ when the arrays are sorted in place. The loop is safe without a check on `j`, because with `lo <= hi` for every range, the start branch is taken whenever `j` has caught up with `i`.

Edge cases:

- No ranges: the answer is 0.
- One range of a single point, [4,4]: the answer is 1.
- Two identical single-point ranges, [2,2] and [2,2]: they share the point 2, so 2 groups.
- Negative values, [-3,-1], [-1,0] and [-2,-2]: the first two share the point $-1$ and the third lies inside the first, so the answer is 2. The code works unchanged for negative numbers.
- The touching chain: 2 groups, as traced.

> [!NOTE] Interview corner
> **Ask first:** are the ranges closed or half-open? For closed ranges, touching ranges clash and the test is `<=`; for half-open ones it is `<`. State the choice aloud before coding.
>
> **Say aloud:** the groups needed equal the most ranges holding one point. Sort starts and ends separately, sweep, and at equal times take the start first. The time is $O(n \log n)$.
>
> **Follow-ups:** (a) Output the groups themselves: sort the ranges by start and give each one the group whose last range ended earliest, using a min-heap of group end times; for closed ranges a group can be reused only when its end is strictly less than the new start. (b) Return the point that is covered most often by recording where `best` was raised. (c) With half-open ranges, which line changes? Only the comparison. (d) If the ranges were intervals of weights, the problem changes to dynamic programming.
>
> **Classic mistakes:** copying the strict comparison from the rooms problem, which undercounts exactly when ranges touch. Pairing sorted starts with sorted ends again. Returning `now` instead of `best`. Reading the examples loosely and assuming that touching never clashes.

<Quiz id="q4" />

## One count, two tie rules {#closing}

Both problems ask for the largest number of intervals alive at one moment. Sorting the starts and the ends separately and sweeping through them with a running count answers that in $O(n \log n)$ time, because the count at any moment is the number of starts so far minus the number of ends so far. The convention decides the tie rule: for half-open meetings an end goes before a start at the same time and the test is `lo[i] < hi[j]`, for closed ranges a start goes first and the test is `lo[i] <= hi[j]`. On our examples the rule gave 3 rooms for the six meetings, 3 groups for the six ranges and 2 groups for the touching chain, where the wrong rule gave 1.

<Quiz id="q5" />
