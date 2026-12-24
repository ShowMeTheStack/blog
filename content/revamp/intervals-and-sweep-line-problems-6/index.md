---
title: "Intervals and Sweep Line, Round 2, 6: Fewest Arrows for Overlapping Balloons"
slug: "intervals-and-sweep-line-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the fewest arrows needed to burst every balloon in a row of overlapping ranges, by sorting on the right end and shooting greedily."
tags: [data-structures, algorithms, interview-problems, intervals-and-sweep-line, c]
series: "Data Structures and Algorithms"
series_order: 318
teaches: [lc452-minimum-number-of-arrows-to-burst-balloons]
mentions: [closed-and-half-open-intervals, interval-overlap-test, sort-by-start-merge-pass, event-point-sweep]
prerequisites: [intervals-and-sweep-line, intervals-and-sweep-line-problems-5]
merged_from: []
---

The [sort-and-sweep pattern](/intervals-and-sweep-line#merge) turns a pile of ranges into an ordered list and then walks through it once, keeping a little state about the ranges seen so far. Earlier chapters used that walk to merge ranges, to count how many overlap at a moment, and to choose which ranges to drop so that the rest do not clash (for example in [fewest ranges to remove](/intervals-and-sweep-line-problems-3#lc435)). This chapter asks a related question from the other side: how few points are needed so that every range contains at least one of them. There is one problem, a balloon-and-arrow puzzle.

## Fewest arrows for all balloons {#lc452}

Practise it on LeetCode: 452. Minimum Number of Arrows to Burst Balloons.

Balloons float in a row along a wall. Balloon k covers the x positions from `lo` to `hi`, both ends included, so it is a horizontal bar on the x axis. An arrow shot straight up at position x bursts every balloon whose bar contains x, that is every balloon with `lo <= x <= hi`. We want the fewest arrows that burst all the balloons, and one set of positions that achieves it. The balloons come in any order, and there may be none at all.

Our example has six balloons, given in this order: [3,9], [12,16], [0,6], [15,19], [6,10] and [11,13]. Three arrows are enough, at x = 6, 13 and 19. The arrow at 6 bursts [0,6], [3,9] and [6,10]. The arrow at 13 bursts [11,13] and [12,16]. The arrow at 19 bursts [15,19]. Notice that [6,10] touches [0,6] only at the single point 6. Since both ends are included, that point still lies inside both bars, and one arrow handles them together. Two arrows cannot do the job, because [0,6], [11,13] and [15,19] share no point pairwise, so any set of arrows needs a separate arrow for each of these three.

### Brute force {#lc452-brute}

Some arrow has to burst the first balloon that is still whole. So the search tries every candidate position inside that balloon, shoots there, and recurses on whatever is still whole, keeping the smallest total. It is enough to try the ends of the balloons as candidate positions, because an arrow can always slide to the right until it reaches the smallest `hi` among the balloons it bursts, without losing any of them.

Each level of the recursion tries up to 2n positions (two ends for each of n balloons), and the recursion goes as deep as the answer k. That is up to about (2n) to the power k calls, and each call scans the balloons to find the first one still whole. The cost grows exponentially, so even a few dozen balloons are out of reach, and real inputs can have 100000 of them. The program is below for reference.

<details><summary>Brute force program</summary>

```c title="min_arrows_brute.c"
#include <stdio.h>

struct range {
    int lo;
    int hi;
};

/* Index of the first balloon that no arrow in
   pos[0..k-1] bursts, or n when all are burst. */
static int first_whole(const struct range r[], int n,
                       const int pos[], int k)
{
    int i, t, hit;
    for (i = 0; i < n; i++) {
        hit = 0;
        for (t = 0; t < k; t++)
            if (r[i].lo <= pos[t] && pos[t] <= r[i].hi)
                hit = 1;
        if (!hit)
            return i;
    }
    return n;
}

/* Brute force. Some arrow must burst the first
   balloon still whole, so try every candidate
   position inside it (the balloon ends are
   enough) and recurse. pos[0..k-1] are the arrows
   so far, best the smallest total found. */
static int search(const struct range r[], int n,
                  int pos[], int k, int best)
{
    int i = first_whole(r, n, pos, k), j, t, x, got;
    if (i == n)
        return k;
    if (k + 1 >= best)
        return best;
    for (j = 0; j < n; j++)
        for (t = 0; t < 2; t++) {
            x = t ? r[j].hi : r[j].lo;
            if (x < r[i].lo || x > r[i].hi)
                continue;
            pos[k] = x;
            got = search(r, n, pos, k + 1, best);
            if (got < best)
                best = got;
        }
    return best;
}

/* Returns the fewest arrows that burst all n. */
int min_arrows_brute(const struct range r[], int n)
{
    int pos[64];
    return search(r, n, pos, 0, n + 1);
}

int main(void)
{
    struct range r[] = {{3, 9}, {12, 16}, {0, 6},
                        {15, 19}, {6, 10}, {11, 13}};
    printf("%d arrows\n", min_arrows_brute(r, 6));
    return 0;
}
```

```text output-of="min_arrows_brute.c"
3 arrows
```

</details>

### The key observation {#lc452-idea}

Look at the balloon that ends first. Any arrow that bursts it must sit at some x at or before its right end. Shooting exactly at that right end is never worse, and the reasoning has three steps.

1. Sort the balloons by `hi`. The first balloon B has the smallest `hi`, and every arrow that bursts B sits at some x with x <= B.hi.
2. Every other balloon C has C.hi >= B.hi. If C contains such an x, then C.lo <= x <= B.hi <= C.hi, so C also contains B.hi. Sliding the arrow right to B.hi therefore keeps every burst it had, and it is never worse.
3. So shoot at B.hi. That arrow bursts exactly the balloons with `lo <= B.hi`, since their `hi` is at least B.hi. Remove them and repeat on what is left: the next balloon in the sorted order that starts after the arrow needs a new arrow, and by the same argument that arrow goes at its own `hi`.

The sort key is the right end. A sort by the left end looks natural, because the [merge pass](/intervals-and-sweep-line#merge) sorts by start, but it breaks this argument. Take [0,20], [3,5] and [8,10]. Sorting by `lo` puts the long balloon first, and shooting at its `hi` of 20 hits only that balloon, so a loop that trusts it would report one arrow, which is wrong. Sorting by `hi` gives [3,5], [8,10], [0,20] and arrows at 5 and 10, and the long balloon is already burst by the arrow at 5.

<Quiz id="q1" />

### The solution in C {#lc452-code}

The function sorts the balloons in place by `hi` with `qsort`, using the comparator `by_hi` from the full program, and then makes one pass. The first arrow goes at the `hi` of the first balloon. For each later balloon the code compares its `lo` with the position of the most recent arrow, which is `arrows[cnt - 1]`. If `lo` is larger, the balloon starts to the right of the arrow and was missed, so a new arrow goes at this balloon's `hi`. Otherwise the arrow already bursts it and nothing changes. The empty input returns early, which keeps the read of `r[0]` safe.

```c id="lc452-core"
/* r holds n balloons: balloon k covers the x values
   r[k].lo to r[k].hi, both ends included. An arrow
   at x bursts every balloon with lo <= x <= hi.
   Sorts r by hi, writes the arrow positions to
   arrows[] and returns how many arrows. */
int min_arrows(struct range r[], int n,
               int arrows[])
{
    int cnt = 0, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_hi);
    arrows[0] = r[0].hi;
    cnt = 1;
    for (i = 1; i < n; i++) {
        if (r[i].lo > arrows[cnt - 1]) {
            arrows[cnt] = r[i].hi;
            cnt++;
        }
    }
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="min_arrows.c"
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

/* r holds n balloons: balloon k covers the x values
   r[k].lo to r[k].hi, both ends included. An arrow
   at x bursts every balloon with lo <= x <= hi.
   Sorts r by hi, writes the arrow positions to
   arrows[] and returns how many arrows. */
int min_arrows(struct range r[], int n,
               int arrows[])
{
    int cnt = 0, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_hi);
    arrows[0] = r[0].hi;
    cnt = 1;
    for (i = 1; i < n; i++) {
        if (r[i].lo > arrows[cnt - 1]) {
            arrows[cnt] = r[i].hi;
            cnt++;
        }
    }
    return cnt;
}

int main(void)
{
    struct range r[] = {{3, 9}, {12, 16}, {0, 6},
                        {15, 19}, {6, 10}, {11, 13}};
    int arrows[6], cnt, i;
    cnt = min_arrows(r, 6, arrows);
    printf("%d arrows at x =", cnt);
    for (i = 0; i < cnt; i++)
        printf(" %d", arrows[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc452-out" output-of="min_arrows.c"
3 arrows at x = 6 13 19
```

<SeeLink src="verify/see/min_arrows.c" output="lc452-out" label="Step through this in See" />

### Trace on our example {#lc452-trace}

After sorting by `hi` the order is [0,6], [3,9], [6,10], [11,13], [12,16], [15,19]. The first arrow goes at 6, the `hi` of [0,6], and the count is 1.

- [3,9]: its `lo` of 3 is at most 6, so the arrow at 6 bursts it. The count stays 1.
- [6,10]: its `lo` of 6 is at most 6, so it is burst too, even though it only touches the arrow's position at its left end. The count stays 1. This is why the test uses `>` and not `>=`.
- [11,13]: its `lo` of 11 is greater than 6, so it was missed. A new arrow goes at its `hi` of 13 and the count becomes 2.
- [12,16]: its `lo` of 12 is at most 13, so the arrow at 13 bursts it. The count stays 2.
- [15,19]: its `lo` of 15 is greater than 13, so it was missed. A new arrow goes at 19 and the count becomes 3.

The answer is 3 arrows at x = 6, 13 and 19, the same set we found by hand.

<details><summary>Trace of the run</summary>

```text id="lc452-trace" output-of="min_arrows_trace.c"
before sorting: [3,9] [12,16] [0,6] [15,19] [6,10] [11,13]
after sorting by hi: [0,6] [3,9] [6,10] [11,13] [12,16] [15,19]
start: arrow 1 at hi of first = 6, cnt = 1
i = 1, r[i] = [3,9], last arrow = 6: lo 3 <= 6, burst by the last arrow, cnt = 1
i = 2, r[i] = [6,10], last arrow = 6: lo 6 <= 6, burst by the last arrow, cnt = 1
i = 3, r[i] = [11,13], last arrow = 6: lo 11 > 6, missed, new arrow at hi = 13, cnt = 2
i = 4, r[i] = [12,16], last arrow = 13: lo 12 <= 13, burst by the last arrow, cnt = 2
i = 5, r[i] = [15,19], last arrow = 13: lo 15 > 13, missed, new arrow at hi = 19, cnt = 3
3 arrows at x = 6 13 19
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc452-cost}

The `qsort` call makes about n log n comparisons. The loop runs n - 1 times, and each pass does one comparison and at most one store, so it costs O(n). The total is O(n log n), dominated by the sort. For n = 100000 the sort does roughly 100000 times 16.6, about 1.7 million comparisons, which is instant, compared with the exponential search of the brute force. The `arrows` array holds at most n positions, which happens when all balloons are disjoint, so the extra space is O(n). If only the count is wanted, one variable holding the last arrow position is enough and the extra space is O(1).

Edge cases, with the lines our tester printed for them:

```text
[]: 0 arrow(s), brute: 0
[[5,5]]: 1 arrow(s) 5, brute: 1
[[4,7] [4,7] [4,7]]: 1 arrow(s) 7, brute: 1
[[1,2] [2,3]]: 1 arrow(s) 2, brute: 1
[[1,2] [3,4] [5,6]]: 3 arrow(s) 2 4 6, brute: 3
[[0,20] [3,5] [8,10]]: 2 arrow(s) 5 10, brute: 2
[[-9,-4] [-6,-1] [-3,2]]: 2 arrow(s) -4 2, brute: 2
```

- No balloons gives 0 arrows. The early return matters, since otherwise the code would read `r[0]` of an empty array.
- One balloon, or several equal balloons, needs a single arrow at their common `hi`.
- Balloons that only touch, such as [1,2] and [2,3], share the point 2 and need one arrow. Using `>=` in the test would shoot a second, wasted arrow.
- Disjoint balloons each need their own arrow.
- Negative coordinates behave like any others. A balloon may even span the whole range of `int`, from the smallest to the largest value. That is the reason the comparator returns `(p->hi > q->hi) - (p->hi < q->hi)`. Subtracting the two `hi` values could overflow for such inputs and sort wrongly.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** This is interval stabbing: the fewest points that touch every interval. I sort by the right end. The first balloon to end has to be burst by an arrow at or before its end, and shooting exactly at its end is never worse. Then I skip every balloon that starts at or before that arrow and repeat. The sort costs n log n and the scan costs n. Touching ends count as hit, so my test is `lo` greater than the last arrow, strictly.
>
> **Usual follow-ups.**
> - What if touching does not count, as with open ranges? The test becomes `lo >= last arrow`, so a balloon that only touches the arrow's position is missed.
> - Can you sort by start instead? Yes. Keep the running overlap, the smallest `hi` of the current group. When a balloon starts after that overlap, count a new group and reset the overlap to its `hi`. The count is the same.
> - Is there a dual view? The largest set of pairwise disjoint balloons has the same size as the fewest arrows. The same sort appears in [fewest ranges to remove](/intervals-and-sweep-line-problems-3#lc435), where the answer is n minus the size of that set.
> - What if only the count is needed? Drop the array and keep one variable for the last arrow.
>
> **Classic mistakes.** Sorting by `lo` and shooting at the first `hi`, which gives one arrow for [0,20], [3,5], [8,10] where two are needed. Writing the comparator as a subtraction. Using `>=` and wasting an arrow on touching balloons. Forgetting n = 0. Placing a new arrow at the balloon's `lo` instead of its `hi`.

## What to remember {#closing}

To burst every balloon with the fewest arrows, sort the balloons by their right end and shoot at the right end of the first one. That arrow bursts every balloon that starts at or before it. The next balloon that starts after it needs a new arrow, again at its own right end. The exchange argument shows that sliding an arrow right to the earliest right end never loses a balloon. The cost is O(n log n) for the sort and O(n) for the scan, and the details that decide correctness are the sort key, the strict `>` in the test, the empty input and an overflow-safe comparator.

<Quiz id="q4" />
