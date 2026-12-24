---
title: "Greedy, Round 2, 8: Fewest Taps to Water a Garden"
slug: "greedy-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finding the fewest taps that water a whole garden by turning each tap into an interval and running the fewest-hops sweep over a table of furthest reaches."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 313
teaches: [lc1326-minimum-number-of-taps-to-open-to-water-a-garden]
mentions: [greedy-choice-property, greedy-correctness, exchange-argument, activity-selection]
prerequisites: [greedy-algorithms, greedy-problems-7]
merged_from: []
---

A greedy algorithm makes the choice that looks best now and never takes it back, and an exchange argument shows that the choice cannot hurt. The chapter on [greedy algorithms](/greedy-algorithms) proved this for intervals and Huffman codes, and the [chapter on the jump game](/greedy-problems-2) used one furthest-reach number to decide whether a frog can cross a row of cells and how many hops it needs. The [previous chapter](/greedy-problems-7) handed out candies with two passes over the ratings.

This chapter has one problem. It looks like a covering problem about intervals on a number line, and it turns into the fewest-hops problem once every interval is replaced by a single number.

## Fewest taps that water the whole garden {#lc1326}

Practise it on LeetCode: 1326. Minimum Number of Taps to Open to Water a Garden.

A garden is the segment of the number line from 0 to $n$. At every whole point $i$ from 0 to $n$ stands a tap. Tap $i$ has a range $r_i \ge 0$, and when it is open it waters the segment from $i - r_i$ to $i + r_i$. Water that falls outside the garden is wasted. We want the fewest taps to open so that every point of the garden is watered, and the answer $-1$ when no choice of taps does it.

Our example is a garden with $n = 7$ and ranges `range` = 1, 0, 2, 1, 0, 3, 0, 1. Tap 2 has range 2 and waters the segment from 0 to 4. Tap 5 has range 3 and waters the segment from 2 to 8, of which the part from 2 to 7 lies in the garden. These two taps together cover the whole garden, so the answer is 2. The second example has $n = 5$ and ranges 1, 0, 0, 1, 0, 1. The taps water the segments 0 to 1, 2 to 4 and 4 to 5, and nothing waters the stretch between 1 and 2, so the answer is $-1$.

Is tap 0 needed in the first example? Its range is 1, so it waters only the segment from 0 to 1, while tap 2 already waters everything from 0 to 4. The tap that stands at 0 is not special. The tap that reaches furthest to the right from the start of the garden is the one that matters.

### Brute force {#lc1326-brute}

Every tap is either open or closed, so a choice of taps is a subset of the $n + 1$ taps, and a bit mask with $n + 1$ bits describes it. The brute force tries every mask, counts its open taps, and checks that every unit piece of the garden, the piece from $p$ to $p + 1$ for $p$ from 0 to $n - 1$, lies inside the segment of some open tap. Among the masks that pass, it keeps the smallest count. On the first example, the mask that opens taps 2 and 5 passes the check, and no single tap does.

There are $2^{n+1}$ masks, and checking one costs about $n \cdot (n + 1)$ steps. For $n = 7$ there are 256 masks, for $n = 20$ there are about two million, and for the usual limit of $n = 10000$ the number of masks has more than 3000 digits. The program below uses a mask of the type `unsigned`, so it is meant for $n$ up to 20 or so.

<details><summary>Brute force program</summary>

```c title="garden_taps_brute.c"
#include <stdio.h>

/* Brute force: try every subset of the
   n + 1 taps (a bit mask: bit i set means
   tap i is open) and keep the smallest
   subset whose water covers every unit
   piece p..p + 1 of the garden. 2 to the
   power n + 1 subsets, n at most 20. */
int garden_taps_brute(int n,
                      const int range[])
{
    unsigned mask, all;
    int best = -1, count, p, i, ok, covered;
    all = (1u << (n + 1)) - 1u;
    for (mask = 0; mask <= all; mask++) {
        count = 0;
        for (i = 0; i <= n; i++)
            if (mask & (1u << i))
                count++;
        if (best >= 0 && count >= best)
            continue;
        ok = 1;
        for (p = 0; p < n && ok; p++) {
            covered = 0;
            for (i = 0; i <= n; i++)
                if ((mask & (1u << i))
                    && i - range[i] <= p
                    && p < i + range[i])
                    covered = 1;
            if (!covered)
                ok = 0;
        }
        if (ok)
            best = count;
        if (mask == all)
            break;  /* all + 1 wraps to 0 */
    }
    return best;
}

int main(void)
{
    int a[] = {1, 0, 2, 1, 0, 3, 0, 1};
    int b[] = {1, 0, 0, 1, 0, 1};
    int t;
    t = garden_taps_brute(7, a);
    printf("garden 0 to 7: minimum taps %d\n", t);
    t = garden_taps_brute(5, b);
    if (t < 0)
        printf("garden 0 to 5: not possible\n");
    else
        printf("garden 0 to 5: minimum taps %d\n", t);
    return 0;
}
```

```text output-of="garden_taps_brute.c"
garden 0 to 7: minimum taps 2
garden 0 to 5: not possible
```

</details>

<Quiz id="q4" />

### The key observation {#lc1326-idea}

First, a tap is an interval. Tap $i$ waters the part of the garden from $\max(0, i - r_i)$ to $\min(n, i + r_i)$, so the question becomes the fewest intervals whose union is the whole segment from 0 to $n$. Two intervals that only touch, such as 0 to 1 and 1 to 2, still cover everything between 0 and 2.

Second, picture the watered part growing from the left end. Once the water reaches some point, the only things that matter about a tap are where it starts and how far to the right it reaches. For every starting point `lo` we therefore keep one number, `reach[lo]`, the furthest right end among all taps that start at `lo`. A tap that starts at the same point but reaches less is never better. In any solution we can replace it by the longer tap, and the union only grows. This is a small exchange argument. On the first example the table is `reach` = 4, 1, 7, 0, 4, 0, 7, 0, where an entry 0 means that no tap starts at that point or that the tap there reaches nothing new.

Third, walk along the garden from left to right with two numbers. The number `far` is the furthest point that any tap seen so far can water, and `end` is the point where the taps opened so far stop watering. At every point $i$ we first set `far` to the larger of `far` and `reach[i]`. When $i$ arrives at `end`, the water stops here, so one more tap must be opened, and the best choice is the tap that reaches `far`. We then count one more tap and move `end` to `far`. If `far` has not moved past $i$ at that moment, no tap can continue the water and the answer is $-1$.

This is the fewest-hops problem of the [jump game chapter](/greedy-problems-2#lc45), with `reach[]` playing the part of the hop lengths. The order of the two steps matters: `far` must be updated before the test for `end`, because a tap that starts exactly where the water stops can continue it.

### The solution in C {#lc1326-code}

The function takes the number of the last point `n`, the array `range` with $n + 1$ entries, and a scratch array `reach` of $n + 1$ integers supplied by the caller. The first part clears `reach` and then fills it from the taps.

```c id="lc1326-core"
int garden_taps(int n, const int range[],
                int reach[])
{
    int i, lo, hi;
    int taps = 0, end = 0, far = 0;
    for (i = 0; i <= n; i++)
        reach[i] = 0;
    /* reach[lo]: furthest water from lo */
    for (i = 0; i <= n; i++) {
        lo = i - range[i];
        if (lo < 0)
            lo = 0;
        hi = i + range[i];
        if (hi > n)
            hi = n;
        if (hi > reach[lo])
            reach[lo] = hi;
    }
```

Each tap clamps its interval to the garden. The clamp of `lo` to 0 matters twice: a negative index would write outside `reach`, and a tap that reaches left of the garden starts at 0 for our purposes. The clamp of `hi` to `n` keeps the comparisons tidy. The test `hi > reach[lo]` keeps only the furthest right end for each starting point. A tap with range 0 gives `lo` equal to `hi` and never helps.

The second part is the sweep of the fewest-hops problem.

```c id="lc1326-core2"
    /* fewest jumps along the garden */
    for (i = 0; i < n; i++) {
        if (reach[i] > far)
            far = reach[i];
        if (i == end) {
            if (far <= i)
                return -1;
            taps++;
            end = far;
        }
    }
    return taps;
}
```

The loop stops before $i = n$. At $i = n$ the garden is already complete, and opening a tap there would count one tap too many. The test `far <= i` inside the branch for `i == end` detects the gap and returns $-1$. The program output on both examples follows the full program.


<details><summary>Full program</summary>

```c title="garden_taps.c"
#include <stdio.h>

/* The garden is the segment from 0 to n.
   Tap i stands at point i and waters from
   i - range[i] to i + range[i]. reach[] is
   scratch space for n + 1 ints. Returns the
   fewest taps that water the whole garden,
   or -1 if that is impossible. */
int garden_taps(int n, const int range[],
                int reach[])
{
    int i, lo, hi;
    int taps = 0, end = 0, far = 0;
    for (i = 0; i <= n; i++)
        reach[i] = 0;
    /* reach[lo]: furthest water from lo */
    for (i = 0; i <= n; i++) {
        lo = i - range[i];
        if (lo < 0)
            lo = 0;
        hi = i + range[i];
        if (hi > n)
            hi = n;
        if (hi > reach[lo])
            reach[lo] = hi;
    }
    /* fewest jumps along the garden */
    for (i = 0; i < n; i++) {
        if (reach[i] > far)
            far = reach[i];
        if (i == end) {
            if (far <= i)
                return -1;
            taps++;
            end = far;
        }
    }
    return taps;
}

int main(void)
{
    int a[] = {1, 0, 2, 1, 0, 3, 0, 1};
    int b[] = {1, 0, 0, 1, 0, 1};
    int reach[8], t;
    t = garden_taps(7, a, reach);
    printf("garden 0 to 7: minimum taps %d\n", t);
    t = garden_taps(5, b, reach);
    if (t < 0)
        printf("garden 0 to 5: not possible\n");
    else
        printf("garden 0 to 5: minimum taps %d\n", t);
    return 0;
}
```

</details>

```text id="lc1326-out" output-of="garden_taps.c"
garden 0 to 7: minimum taps 2
garden 0 to 5: not possible
```

<SeeLink src="verify/see/garden_taps.c" output="lc1326-out" label="Step through this in See" />

### Trace on our example {#lc1326-trace}

The trace has two phases. In phase 1 the program reads every tap and fills `reach`. Tap 0 has range 1, so its raw interval is from $-1$ to 1, which is clamped to 0 to 1, and `reach[0]` becomes 1. Tap 1 has range 0 and sets `reach[1]` to 1. Tap 2 has range 2 and waters 0 to 4, so `reach[0]` grows from 1 to 4. Tap 3 starts at 2 and reaches 4. Tap 4 sets `reach[4]` to 4. Tap 5 has range 3 and starts at 2, so its right end 8 is clamped to 7 and `reach[2]` grows from 4 to 7. Tap 6 sets `reach[6]` to 6, and tap 7 starts at 6 and reaches 7, so `reach[6]` grows to 7. The final table is 4, 1, 7, 0, 4, 0, 7, 0.

In phase 2 everything starts at 0. At $i = 0$ the value `reach[0]` is 4, so `far` becomes 4. Since $i$ equals `end`, which is 0, the program opens a tap: the count becomes 1 and `end` becomes 4. This is the tap with the longest reach among those that start at 0, which is tap 2. At $i = 1$ nothing improves and nothing needs deciding, because $i$ is below `end`. At $i = 2$ the value `reach[2]` is 7, so `far` jumps to 7. At $i = 3$ nothing changes. At $i = 4$ we meet `end` again, so the program opens a second tap, which is tap 5, the count becomes 2, and `end` becomes 7. The loop runs only up to $i = 6$, and the answer is 2.

On the second example the table is 1, 1, 4, 0, 5, 0. At $i = 0$ the sweep opens one tap and `end` becomes 1. At $i = 1$ the value `far` is still 1 and $i$ equals `end`, so the test `far <= i` succeeds. No tap starts at or before point 1 and reaches beyond it, so the program reports the gap and returns $-1$. The tap that starts at 2 is too far to the right to be of any use.

<details><summary>Trace of the run</summary>

```text id="lc1326-trace" output-of="garden_taps_trace.c"
== garden 0 to 7, range [1 0 2 1 0 3 0 1]
== phase 1: reach[lo] = furthest right end of a tap starting at lo
tap i = 0, range = 1: waters -1 to 1, lo = 0, hi = 1, reach[0] becomes 1
tap i = 1, range = 0: waters 1 to 1, lo = 1, hi = 1, reach[1] becomes 1
tap i = 2, range = 2: waters 0 to 4, lo = 0, hi = 4, reach[0] becomes 4
tap i = 3, range = 1: waters 2 to 4, lo = 2, hi = 4, reach[2] becomes 4
tap i = 4, range = 0: waters 4 to 4, lo = 4, hi = 4, reach[4] becomes 4
tap i = 5, range = 3: waters 2 to 8, lo = 2, hi = 7, reach[2] becomes 7
tap i = 6, range = 0: waters 6 to 6, lo = 6, hi = 6, reach[6] becomes 6
tap i = 7, range = 1: waters 6 to 8, lo = 6, hi = 7, reach[6] becomes 7
reach = [4 1 7 0 4 0 7 0]
== phase 2: jump along the garden, taps = 0, end = 0, far = 0
i = 0, reach[i] = 4: far becomes 4, i == end: open a tap, taps = 1, end = 4
i = 1, reach[i] = 1: far stays 4, i < end, nothing to decide
i = 2, reach[i] = 7: far becomes 7, i < end, nothing to decide
i = 3, reach[i] = 0: far stays 7, i < end, nothing to decide
i = 4, reach[i] = 4: far stays 7, i == end: open a tap, taps = 2, end = 7
i = 5, reach[i] = 0: far stays 7, i < end, nothing to decide
i = 6, reach[i] = 7: far stays 7, i < end, nothing to decide
loop done, answer taps = 2
== garden 0 to 5, range [1 0 0 1 0 1]
== phase 1: reach[lo] = furthest right end of a tap starting at lo
tap i = 0, range = 1: waters -1 to 1, lo = 0, hi = 1, reach[0] becomes 1
tap i = 1, range = 0: waters 1 to 1, lo = 1, hi = 1, reach[1] becomes 1
tap i = 2, range = 0: waters 2 to 2, lo = 2, hi = 2, reach[2] becomes 2
tap i = 3, range = 1: waters 2 to 4, lo = 2, hi = 4, reach[2] becomes 4
tap i = 4, range = 0: waters 4 to 4, lo = 4, hi = 4, reach[4] becomes 4
tap i = 5, range = 1: waters 4 to 6, lo = 4, hi = 5, reach[4] becomes 5
reach = [1 1 4 0 5 0]
== phase 2: jump along the garden, taps = 0, end = 0, far = 0
i = 0, reach[i] = 1: far becomes 1, i == end: open a tap, taps = 1, end = 1
i = 1, reach[i] = 1: far stays 1, i == end and far <= i: gap after 1, answer -1
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc1326-cost}

Phase 1 handles $n + 1$ taps with a constant amount of work each: two clamps and one comparison. Phase 2 visits $n$ points with a constant amount of work each. The time is therefore $O(n)$, and the table `reach` needs $n + 1$ integers, so the space is $O(n)$. Compare this with the $2^{n+1}$ masks of the brute force. A version that sorts the intervals by their left end instead of filling `reach` runs in $O(n \log n)$ and works when the coordinates are not small whole numbers.

Edge cases:

- $n = 0$: the garden is a single point. The second loop does not run and the answer is 0.
- All ranges 0: nothing is watered, and with $n \ge 1$ the answer is $-1$. For $n = 1$ and ranges 0, 0 the sweep reports a gap at $i = 0$.
- One tap with a huge range, such as 5 at point 0 in a garden with $n = 4$: its interval is clamped to 0 to 4 and the answer is 1.
- A tap in the middle that covers everything, such as range 2 at point 2 for $n = 4$: the answer is 1, and the taps at the ends are never opened.
- Touching intervals: for $n = 2$ and ranges 1, 0, 1 the taps 0 and 2 water 0 to 1 and 1 to 2. They share the point 1, which is enough, and the answer is 2.
- Overflow: $i + r_i$ can overflow an `int` when the range is close to the largest `int`. If the limits allow that, compare `range[i]` with `n - i` first and set `hi` to `n` without adding.

> [!NOTE] Interview corner
> **What to say aloud.** "Each tap is an interval clamped to the garden, so I need the fewest intervals that cover 0 to $n$. For every starting point I keep only the furthest right end in `reach`, because a shorter interval with the same start is never better. Then I sweep from 0 with `far`, the furthest point any tap seen so far reaches, and `end`, where the opened taps stop. At `end` I must open one more tap, and the best one reaches `far`. If `far` has not passed $i$ there is a gap and the answer is $-1$. This is the jump game with `reach` as the hop lengths, in $O(n)$ time and $O(n)$ space."
>
> **Usual follow-ups.** The intervals are arbitrary and the coordinates are large: sort by left end and run the same sweep in $O(n \log n)$. Print which taps are opened: remember the tap that gave each `reach[lo]` and record it when `end` moves. Each tap has a price and we minimise the total price: the greedy rule no longer applies, and a table over positions, where entry $p$ is the cheapest way to cover the garden up to $p$, solves it. Open intervals leave a gap when two intervals only touch, so the comparison changes. To justify the greedy step, argue that after $k$ taps the greedy `end` is at least as far right as the `end` of any plan with $k$ taps.
>
> **Classic mistakes.** Choosing the tap with the largest range instead of the tap that reaches furthest. Indexing `reach` by the tap number instead of its left end. Forgetting to clamp `lo` at 0, which writes before the array. Running the sweep up to $i = n$ and counting one tap too many. Missing the gap test. Updating `far` after the test for `end`, which misses a tap that starts exactly at `end`. Rescanning all taps at every step, which gives $O(n^2)$.

<Quiz id="q2" />

<Quiz id="q3" />

## Intervals as hops {#summary}

A tap is an interval, and the problem asks for the fewest intervals covering a segment. For every starting point only the furthest right end can matter, so one table, `reach`, captures all the taps. A sweep from left to right with `far` and `end` then opens a tap exactly when the watered part stops, and it opens the tap that reaches furthest. The sweep returns $-1$ when `far` has not moved past the point where the water stops. The work is two passes of about $n$ steps each, so the time is $O(n)$.

To practise, run the function on a garden with $n = 6$ and ranges 1, 0, 1, 0, 1, 0, 1 and write down `reach`, `far`, `end` and the count at every point before you run it. Then change the program so that it also prints which taps it opens.

<Quiz id="q5" />
