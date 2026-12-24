---
title: "Intervals and Sweep Line 3: Common Free Slot and Fewest Removals for No Overlap"
slug: "intervals-and-sweep-line-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two interval problems solved with sorting and one pass: the earliest time two people are both free for a meeting, and the fewest ranges to remove so that the rest do not overlap."
tags: [data-structures, algorithms, interview-problems, intervals-and-sweep-line, c]
series: "Data Structures and Algorithms"
series_order: 146
teaches: [lc1229-meeting-scheduler, lc435-non-overlapping-intervals]
mentions: [closed-and-half-open-intervals, interval-overlap-test, maximum-overlap-count, difference-array-overlap-count]
prerequisites: [intervals-and-sweep-line, intervals-and-sweep-line-problems-2]
merged_from: []
---

Two earlier chapters set up the tools used here. [Two sorted lists and two pointers](/intervals-and-sweep-line#two-lists) showed that the common parts of two sorted lists come from one pass in which the pointer of the interval that ends first moves on, and [the previous problem chapter](/intervals-and-sweep-line-problems-2#lc986) used that walk to list every common part. The [greedy chapter](/greedy-algorithms#activity-selection) showed that to keep as many non-overlapping intervals as possible, one sorts by finishing time and takes whatever fits. This chapter uses one tool from each. The first problem asks for the earliest time two people are both free for a meeting of a given length, and the second asks for the fewest ranges to delete so that the rest do not clash.

## Earliest common free slot {#lc1229}

Practise it on LeetCode: 1229. Meeting Scheduler.

Two people each give a list of free slots, written `[start, end]` in minutes with `start < end`. The slots come in any order, and the slots of one person never overlap. A meeting needs `d` minutes in a row, with `d >= 1`. We want the earliest start time `s` such that both people are free during the whole of `[s, s + d]`. A slot that ends exactly when the meeting ends is fine. If no such time exists, the answer is "none".

Our example uses the slots `[35, 65]`, `[5, 20]`, `[75, 99]` for the first person and `[18, 25]`, `[60, 85]`, `[1, 6]` for the second. Where both are free at once, the slots overlap in four places: `[5, 6]`, `[18, 20]`, `[60, 65]` and `[75, 85]`. A meeting of 8 minutes fits only into the last one, which is 10 minutes long, so the answer is `[75, 83]`. A meeting of 12 minutes fits nowhere. A meeting of 3 minutes would already fit into `[60, 65]`, and the earliest start is then 60.

### Brute force {#lc1229-brute}

The direct method tries every start time `t = 0, 1, 2, ...` and asks each person whether some slot contains `[t, t + d]`. Answering that question for one person scans the person's slots, so a single candidate costs about `n + m` comparisons for `n` and `m` slots. With times between 0 and 250, as in the program below, there are at most 250 candidates, which is fine. The number of candidates grows with the length of the time range, though, so with times counted in seconds or milliseconds the loop becomes slow even for two short lists. The program is in the box below, together with its output on our example.

<details><summary>Brute force program</summary>

```c title="common_slot_brute.c"
#include <stdio.h>

struct slot {
    int start;
    int end;
};

#define LAST 250            /* every time is between 0 and 250 */

/* 1 if the person with the n slots in a is free during the whole of [t, t + d] */
static int free_for(const struct slot a[], int n, int t, int d)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i].start <= t && t + d <= a[i].end)
            return 1;
    return 0;
}

/* Brute force: try every start time t = 0, 1, 2 ... and ask both people.
   Returns 1 and sets *from = the first t that works, or 0. */
int common_slot_brute(const struct slot a[], int n, const struct slot b[], int m, int d, int *from)
{
    int t;
    for (t = 0; t + d <= LAST; t++)
        if (free_for(a, n, t, d) && free_for(b, m, t, d)) {
            *from = t;
            return 1;
        }
    return 0;
}

int main(void)
{
    struct slot a[] = {{35, 65}, {5, 20}, {75, 99}};
    struct slot b[] = {{18, 25}, {60, 85}, {1, 6}};
    int s;
    if (common_slot_brute(a, 3, b, 3, 8, &s))
        printf("8 minutes: [%d, %d]\n", s, s + 8);
    else
        printf("8 minutes: no common slot\n");
    if (common_slot_brute(a, 3, b, 3, 12, &s))
        printf("12 minutes: [%d, %d]\n", s, s + 12);
    else
        printf("12 minutes: no common slot\n");
    return 0;
}
```

```text output-of="common_slot_brute.c"
8 minutes: [75, 83]
12 minutes: no common slot
```

</details>

### The key observation {#lc1229-idea}

Any common free time lies inside one slot of the first person and inside one slot of the second, so it lies in the overlap of two slots. That overlap runs from the larger of the two starts, which we call `lo`, to the smaller of the two ends, which we call `hi`. It is long enough when `hi - lo >= d`, and then the earliest meeting starts at `lo` itself, because nothing earlier in this overlap is free for both people. When the two slots do not overlap at all, `hi - lo` is zero or negative and the test fails by itself, so no separate check for an empty overlap is needed.

The remaining question is which pairs of slots to look at. Sort both lists by start time and keep one pointer in each list, exactly as in the walk over two sorted lists. Look at the pair `a[i]` and `b[j]`. If their overlap is long enough, the answer is `lo`. Otherwise move the pointer of the slot that ends first. That slot cannot give a longer overlap with any later slot of the other person, because the later slots start after the current one has ended, so the slot is finished. The overlaps found this way appear from left to right on the time line, so the first one that is long enough also has the earliest start.

### The solution in C {#lc1229-code}

Both lists are sorted in place with `qsort` and a comparator on the start time. The comparator returns the difference of two comparisons, one asking whether `p` starts later than `q` and the other whether it starts earlier. The result is negative, zero or positive without subtracting the two starts, so it cannot overflow.

```c id="lc1229-setup"
/* a (n slots) and b (m slots) are the free times of two people, in any order;
   the slots of one person never overlap. Both arrays get sorted by start.
   Looks for the earliest time s with both people free during [s, s + d]
   (d >= 1). Returns 1 and sets *from = s, or returns 0 if there is none. */
int common_slot(struct slot a[], int n,
                struct slot b[], int m,
                int d, int *from)
{
    int i = 0, j = 0, lo, hi;
    qsort(a, (size_t)n, sizeof a[0], by_start);
    qsort(b, (size_t)m, sizeof b[0], by_start);
```

The sorts come first, and then the walk begins.

```c id="lc1229-core"
    while (i < n && j < m) {
        lo = a[i].start;
        if (b[j].start > lo)
            lo = b[j].start;
        hi = a[i].end;
        if (b[j].end < hi)
            hi = b[j].end;
        if (hi - lo >= d) {
            *from = lo;
            return 1;
        }
        if (a[i].end < b[j].end)
            i++;
        else
            j++;
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="common_slot.c"
#include <stdio.h>
#include <stdlib.h>

struct slot {
    int start;
    int end;
};

static int by_start(const void *x, const void *y)
{
    const struct slot *p = (const struct slot *)x;
    const struct slot *q = (const struct slot *)y;
    return (p->start > q->start) - (p->start < q->start);
}

/* a (n slots) and b (m slots) are the free times of two people, in any order;
   the slots of one person never overlap. Both arrays get sorted by start.
   Looks for the earliest time s with both people free during [s, s + d]
   (d >= 1). Returns 1 and sets *from = s, or returns 0 if there is none. */
int common_slot(struct slot a[], int n,
                struct slot b[], int m,
                int d, int *from)
{
    int i = 0, j = 0, lo, hi;
    qsort(a, (size_t)n, sizeof a[0], by_start);
    qsort(b, (size_t)m, sizeof b[0], by_start);
    while (i < n && j < m) {
        lo = a[i].start;
        if (b[j].start > lo)
            lo = b[j].start;
        hi = a[i].end;
        if (b[j].end < hi)
            hi = b[j].end;
        if (hi - lo >= d) {
            *from = lo;
            return 1;
        }
        if (a[i].end < b[j].end)
            i++;
        else
            j++;
    }
    return 0;
}

int main(void)
{
    struct slot a[] = {{35, 65}, {5, 20}, {75, 99}};
    struct slot b[] = {{18, 25}, {60, 85}, {1, 6}};
    int s;
    if (common_slot(a, 3, b, 3, 8, &s))
        printf("8 minutes: [%d, %d]\n", s, s + 8);
    else
        printf("8 minutes: no common slot\n");
    if (common_slot(a, 3, b, 3, 12, &s))
        printf("12 minutes: [%d, %d]\n", s, s + 12);
    else
        printf("12 minutes: no common slot\n");
    return 0;
}
```

</details>

```text id="lc1229-out" output-of="common_slot.c"
8 minutes: [75, 83]
12 minutes: no common slot
```

<SeeLink src="verify/see/common_slot.c" output="lc1229-out" label="Step through this in See" />

### Trace on our example {#lc1229-trace}

In the first question, `d` is 8. After sorting, the first person has `[5, 20]`, `[35, 65]`, `[75, 99]` and the second has `[1, 6]`, `[18, 25]`, `[60, 85]`. The walk takes five rounds.

1. `[5, 20]` and `[1, 6]` give `lo = 5` and `hi = 6`, a length of 1, which is below 8. The slot `[1, 6]` ends first, so `j` moves on.
2. `[5, 20]` and `[18, 25]` give `lo = 18` and `hi = 20`, a length of 2. The slot `[5, 20]` ends first, so `i` moves on.
3. `[35, 65]` and `[18, 25]` give `lo = 35` and `hi = 25`. The length is -10, so there is no overlap, and `j` moves on because `[18, 25]` ends first.
4. `[35, 65]` and `[60, 85]` give `lo = 60` and `hi = 65`, a length of 5, which is still below 8. The slot `[35, 65]` ends first, so `i` moves on.
5. `[75, 99]` and `[60, 85]` give `lo = 75` and `hi = 85`, a length of 10. Since 10 is at least 8, the function returns 75, and the meeting occupies `[75, 83]`.

In the second question, `d` is 12, and the first four rounds are identical. The fifth round finds the length 10, which is below 12, and the slot `[60, 85]` ends first, so `j` moves past the end of its list. The loop stops and the function reports that there is no common slot. The full trace of both questions is in the box below.

<details><summary>Trace of the run</summary>

```text id="lc1229-trace" output-of="common_slot_trace.c"
== first question
d = 8
a before sorting: [35,65] [5,20] [75,99]
b before sorting: [18,25] [60,85] [1,6]
a after sorting: [5,20] [35,65] [75,99]
b after sorting: [1,6] [18,25] [60,85]
i = 0, j = 0, a[i] = [5,20], b[j] = [1,6]: lo = 5, hi = 6, hi - lo = 1, 1 < 8, too short, b[j] ends first (or tie), j = 1
i = 0, j = 1, a[i] = [5,20], b[j] = [18,25]: lo = 18, hi = 20, hi - lo = 2, 2 < 8, too short, a[i] ends first, i = 1
i = 1, j = 1, a[i] = [35,65], b[j] = [18,25]: lo = 35, hi = 25, hi - lo = -10, -10 < 8, too short, b[j] ends first (or tie), j = 2
i = 1, j = 2, a[i] = [35,65], b[j] = [60,85]: lo = 60, hi = 65, hi - lo = 5, 5 < 8, too short, a[i] ends first, i = 2
i = 2, j = 2, a[i] = [75,99], b[j] = [60,85]: lo = 75, hi = 85, hi - lo = 10, 10 >= 8, found, slot [75,83]
== second question
d = 12
a before sorting: [35,65] [5,20] [75,99]
b before sorting: [18,25] [60,85] [1,6]
a after sorting: [5,20] [35,65] [75,99]
b after sorting: [1,6] [18,25] [60,85]
i = 0, j = 0, a[i] = [5,20], b[j] = [1,6]: lo = 5, hi = 6, hi - lo = 1, 1 < 12, too short, b[j] ends first (or tie), j = 1
i = 0, j = 1, a[i] = [5,20], b[j] = [18,25]: lo = 18, hi = 20, hi - lo = 2, 2 < 12, too short, a[i] ends first, i = 1
i = 1, j = 1, a[i] = [35,65], b[j] = [18,25]: lo = 35, hi = 25, hi - lo = -10, -10 < 12, too short, b[j] ends first (or tie), j = 2
i = 1, j = 2, a[i] = [35,65], b[j] = [60,85]: lo = 60, hi = 65, hi - lo = 5, 5 < 12, too short, a[i] ends first, i = 2
i = 2, j = 2, a[i] = [75,99], b[j] = [60,85]: lo = 75, hi = 85, hi - lo = 10, 10 < 12, too short, b[j] ends first (or tie), j = 3
one list is used up (i = 2, j = 3), no common slot
```

</details>

### Cost and edge cases {#lc1229-cost}

**Time.** The two sorts cost $O(n \log n + m \log m)$. The walk does one round per step and every round advances `i` or `j` and never moves either back, so it makes at most $n + m$ rounds, and each round does a constant amount of work. The total is $O(n \log n + m \log m)$. If the lists arrive sorted, the sorts can be skipped and the whole algorithm is $O(n + m)$. The brute force costs about the number of candidate times multiplied by $n + m$. **Space.** The function uses a few integers, so the extra space is $O(1)$ apart from what `qsort` needs.

**Edge cases.**

- A person with no slots: the loop condition fails at once and the answer is "none".
- Slots that only touch: `[0, 10]` and `[10, 20]` overlap in the single point 10, so `hi - lo` is 0, and since `d >= 1` there is no common slot.
- A meeting that fills an overlap exactly: with `[5, 15]` for both people and `d = 10`, the length is 10 and the test `hi - lo >= d` must accept it. Writing `>` here is a classic bug.
- Overflow: times are non-negative, so `hi - lo` stays within `int`. The alternative test `lo + d <= hi` can overflow when the times are close to the largest `int`.
- Two overlaps that are both long enough: the code returns at the first one, which is the earliest.

> [!NOTE] Interview corner
> **Say aloud.** "A common free time lies inside the overlap of one slot from each person. I sort both lists by start and walk them with two pointers. The overlap runs from the larger start to the smaller end. If it is at least `d` long, I return its start. Otherwise I advance the pointer whose slot ends first. That costs $O(n \log n)$ for the sorts and $O(n + m)$ for the walk."
>
> **Questions to ask.** Are the slots of one person disjoint? Does a meeting that ends exactly when a slot ends count as inside it? What should be returned when there is no slot?
>
> **Follow-ups.** The longest common slot: remember the largest `hi - lo` instead of returning early. All common slots of at least `d` minutes: collect instead of returning. Slots given as a start and a length: convert them first. One person's slots overlap each other: [merge them first](/intervals-and-sweep-line-problems-1#lc56). Many people: sweep over events and count how many people are free, or fold the lists in pairs.
>
> **Classic mistakes.** Forgetting to sort, since the lists come in any order. Using `>` where `>=` is needed. Moving the pointer with the smaller start, or both pointers. Returning `hi - d` or the end of the overlap instead of `lo`. Returning the first overlap instead of the first overlap that is long enough.

<Quiz id="q1" />

<Quiz id="q2" />

## Fewest ranges to remove {#lc435}

Practise it on LeetCode: 435. Non-overlapping Intervals.

You get `n` ranges `[lo, hi]` with `lo < hi`. Two ranges clash when they share more than one point, so `[1, 3]` and `[3, 5]` do not clash, because they only touch. Remove as few ranges as possible so that no two of the remaining ones clash, and report how many you removed.

Our example has six ranges: `[1, 5]`, `[2, 4]`, `[3, 7]`, `[6, 9]`, `[4, 6]` and `[8, 10]`. The best choice keeps `[2, 4]`, `[4, 6]` and `[6, 9]`, which touch at 4 and at 6 and are allowed to. The other three ranges have to go, so the answer is 3. No choice keeps four ranges, as the brute force below confirms.

### Brute force {#lc435-brute}

The direct method looks at every subset of the ranges. A set of `n` ranges has $2^n$ subsets, which is 64 for our six ranges. For each subset it checks every pair of chosen ranges for a clash, which costs up to $n^2$ steps, and it remembers the largest subset with no clash. The answer is `n` minus the size of that subset. For six ranges this is instant, but with 30 ranges there are more than a billion subsets, so the method is far too slow. The program and its output are in the box below.

<details><summary>Brute force program</summary>

```c title="min_removals_brute.c"
#include <stdio.h>

struct range {
    int lo;
    int hi;
};

/* Brute force: look at every subset of the ranges (2 to the n of them),
   keep the largest subset with no clashing pair. n at most 20. */
int min_removals_brute(const struct range r[], int n)
{
    unsigned long mask;
    int best = 0, i, j, size, ok;
    for (mask = 0; mask < (1UL << n); mask++) {
        size = 0;
        ok = 1;
        for (i = 0; i < n && ok; i++) {
            if (!(mask >> i & 1UL))
                continue;
            size++;
            for (j = i + 1; j < n; j++)
                if ((mask >> j & 1UL) && r[i].lo < r[j].hi && r[j].lo < r[i].hi) {
                    ok = 0;
                    break;
                }
        }
        if (ok && size > best)
            best = size;
    }
    return n - best;
}

int main(void)
{
    struct range r[] = {{1, 5}, {2, 4}, {3, 7}, {6, 9}, {4, 6}, {8, 10}};
    printf("remove %d\n", min_removals_brute(r, 6));
    return 0;
}
```

```text output-of="min_removals_brute.c"
remove 3
```

</details>

### The key observation {#lc435-idea}

Removing the fewest ranges is the same as keeping the most, so think of choosing the ranges to keep. Among all ranges, the one that ends first is the safest to keep. Take any best answer and look at its range that ends earliest. Replace that range by the range that ends first overall. The replacement ends no later, so it clashes with nothing that the original did not clash with, and the answer stays just as large. This exchange argument shows that some best answer contains the range with the earliest end.

After that choice the same reasoning applies to the ranges that start at or after the end of the chosen one. So the method is to sort by end, and to keep a range whenever its start is at least the end of the last range kept. Touching is allowed, which is why the test is `>=`. A range that starts earlier clashes with the last kept range and is removed. The answer is `n` minus the number kept.

Sorting by start time looks just as natural but gives wrong answers. Take the ranges `[1, 10]`, `[2, 3]`, `[4, 5]` and `[6, 7]`. Sorted by start, the greedy keeps `[1, 10]` first and then has to remove the other three. Sorted by end, it keeps the three short ranges and removes only the long one.

### The solution in C {#lc435-code}

The code keeps two variables: `kept`, the number of ranges chosen so far, and `last_hi`, the end of the most recent chosen range. The condition `kept == 0 ||` accepts the first range without looking at `last_hi`, which has no meaning yet. Starting `last_hi` at some very small number instead would depend on the smallest possible start, so the explicit test is safer. The comparator sorts by the end `hi`, using the same subtraction-free idiom as before.

```c id="lc435-core"
struct range {
    int lo;
    int hi;
};

static int by_hi(const void *x, const void *y)
{
    const struct range *p = (const struct range *)x;
    const struct range *q = (const struct range *)y;
    return (p->hi > q->hi) - (p->hi < q->hi);
}

/* r holds n ranges [lo, hi] with lo < hi; two ranges clash only if they share more than a
   single end point (touching is fine). Returns the fewest ranges to remove
   so that no two remaining ranges clash. Sorts r by hi. */
int min_removals(struct range r[], int n)
{
    int kept = 0, last_hi = 0, i;
    qsort(r, (size_t)n, sizeof r[0], by_hi);
    for (i = 0; i < n; i++) {
        if (kept == 0 || r[i].lo >= last_hi) {
            kept++;
            last_hi = r[i].hi;
        }
    }
    return n - kept;
}
```

<details><summary>Full program</summary>

```c title="min_removals.c"
#include <stdio.h>
#include <stdlib.h>

struct range {
    int lo;
    int hi;
};

static int by_hi(const void *x, const void *y)
{
    const struct range *p = (const struct range *)x;
    const struct range *q = (const struct range *)y;
    return (p->hi > q->hi) - (p->hi < q->hi);
}

/* r holds n ranges [lo, hi] with lo < hi; two ranges clash only if they share more than a
   single end point (touching is fine). Returns the fewest ranges to remove
   so that no two remaining ranges clash. Sorts r by hi. */
int min_removals(struct range r[], int n)
{
    int kept = 0, last_hi = 0, i;
    qsort(r, (size_t)n, sizeof r[0], by_hi);
    for (i = 0; i < n; i++) {
        if (kept == 0 || r[i].lo >= last_hi) {
            kept++;
            last_hi = r[i].hi;
        }
    }
    return n - kept;
}

int main(void)
{
    struct range r[] = {{1, 5}, {2, 4}, {3, 7}, {6, 9}, {4, 6}, {8, 10}};
    int k;
    k = min_removals(r, 6);
    printf("remove %d\n", k);
    return 0;
}
```

</details>

```text id="lc435-out" output-of="min_removals.c"
remove 3
```

<SeeLink src="verify/see/min_removals.c" output="lc435-out" label="Step through this in See" />

### Trace on our example {#lc435-trace}

After sorting by end, the ranges are `[2, 4]`, `[1, 5]`, `[4, 6]`, `[3, 7]`, `[6, 9]`, `[8, 10]`.

1. `[2, 4]` is the first range, so it is kept. Now `kept` is 1 and `last_hi` is 4.
2. `[1, 5]` starts at 1, which is less than 4, so it clashes with `[2, 4]` and is removed.
3. `[4, 6]` starts at 4, which equals `last_hi`. The two ranges only touch, so it is kept. Now `kept` is 2 and `last_hi` is 6.
4. `[3, 7]` starts at 3, below 6, so it is removed.
5. `[6, 9]` starts at 6, so it is kept. Now `kept` is 3 and `last_hi` is 9.
6. `[8, 10]` starts at 8, below 9, so it is removed.

The function returns $6 - 3 = 3$, matching the output above. The trace in the box below shows the same six steps as printed by the program.

<details><summary>Trace of the run</summary>

```text id="lc435-trace" output-of="min_removals_trace.c"
sorted by hi: [2,4] [1,5] [4,6] [3,7] [6,9] [8,10]
i = 0, r[i] = [2,4], kept = 0, last_hi = 0: fits, keep it, kept = 1, last_hi = 4
i = 1, r[i] = [1,5], kept = 1, last_hi = 4: 1 < 4, clash, remove it
i = 2, r[i] = [4,6], kept = 1, last_hi = 4: fits, keep it, kept = 2, last_hi = 6
i = 3, r[i] = [3,7], kept = 2, last_hi = 6: 3 < 6, clash, remove it
i = 4, r[i] = [6,9], kept = 2, last_hi = 6: fits, keep it, kept = 3, last_hi = 9
i = 5, r[i] = [8,10], kept = 3, last_hi = 9: 8 < 9, clash, remove it
n - kept = 6 - 3 = 3
```

</details>

### Cost and edge cases {#lc435-cost}

**Time.** The sort takes $O(n \log n)$ and the loop is a single pass of $O(n)$ steps, so the total is $O(n \log n)$. The brute force takes about $2^n \cdot n^2$ steps. **Space.** The function uses three integers, so the extra space is $O(1)$ apart from `qsort`.

**Edge cases.**

- No ranges: nothing is kept and the function returns 0.
- One range: it is kept, so the answer is 0.
- Two ranges that only touch, `[1, 3]` and `[3, 5]`: the test `>=` keeps both, so the answer is 0. Using `>` would remove one by mistake.
- Identical ranges: three copies of `[1, 2]` keep one and remove two.
- A long range around several short ones: only the long range is removed.
- A negative start: the test `kept == 0` handles the first range, so no initial value of `last_hi` can go wrong.

> [!NOTE] Interview corner
> **Say aloud.** "This is activity selection: keep as many non-overlapping ranges as possible and remove the rest. I sort by end, keep each range that starts at or after the last kept end, and return `n` minus `kept`. I sort by end and avoid sorting by start, because one long range around several short ones breaks that order." Say whether touching counts as a clash. Here it does not, so the test uses `>=`.
>
> **Follow-ups.** Print which ranges are removed: mark the rejected ones in the loop. The fewest arrows that hit every balloon, which is the same greedy applied to points. Ranges with a value each: the greedy fails, and the standard answer is a DP over the ranges sorted by end with a binary search for the last compatible range. The most meetings one person can attend equals `n` minus the removals. The fewest rooms for all meetings is a different problem, solved with [a heap or a sweep](/intervals-and-sweep-line#active-heap).
>
> **Classic mistakes.** Sorting by start or by length. Using `>` instead of `>=`. Returning `kept` instead of `n - kept`. Starting `last_hi` at 0 so that a negative start is mishandled. Writing the comparator as a subtraction that can overflow.

<Quiz id="q3" />

<Quiz id="q4" />

## Choosing the sort key {#choose-sort}

The two problems use the same two-line recipe, sort and then make one pass, with a different sort key each time. When the answer is a position found by matching two lists, as with the free slot, the lists are sorted by start so that overlaps appear from left to right. When the answer is a count of ranges to keep, the ranges are sorted by end, so that each choice leaves as much room as possible for the next. Before writing the sort, ask whether the question needs the earliest place where something fits, which points to sorting by start and walking, or the largest set of ranges that fit together, which points to sorting by end and choosing greedily. The closed and half-open conventions from the [theory chapter](/intervals-and-sweep-line#conventions) decide the `>=` in both programs, and the [recognition table](/intervals-and-sweep-line#recognise) lists the other interval problems with their methods.

<Quiz id="q5" />
