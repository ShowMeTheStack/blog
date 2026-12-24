---
title: "DP Knapsack, Round 2, 4: Splitting into Two Near-Equal Halves"
slug: "dp-knapsack-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Split 2h numbers into two groups of h numbers so that the group sums are as close as possible, when the numbers are too large for a table of sums. The chapter teaches meet in the middle: list the subset sums of each half, sort them and match them with binary search."
tags: [data-structures, algorithms, interview-problems, dp-knapsack, c]
series: "Data Structures and Algorithms"
series_order: 335
teaches: [lc2035-partition-array-into-two-arrays-to-minimize-sum-difference]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, advanced-dynamic-programming, dp-knapsack-problems-3]
merged_from: []
---

The [knapsack chapter](/dynamic-programming-patterns#knapsack) treats every item as a take-or-skip choice and keeps a table of the sums that can be reached. The earlier problem chapters, up to [Knapsack 3](/dp-knapsack-problems-3), used that table to count coin combinations, to split a list into two equal halves and to count sign choices. In all of them the sums were small enough to give every sum its own cell.

This chapter asks the same kind of question when the numbers are too large for such a table. We have 2h numbers and must split them into two groups of h numbers each, so that the two group sums are as close as possible. The numbers can be negative and as large as ten million in absolute value, but there are at most 30 of them. The idea that works is called meet in the middle. It cuts the number of subsets to examine from $2^{30}$ to two lists of $2^{15}$.

## How to recognise this pattern {#recognise}

A take-or-skip problem shows these signs.

- The task is to choose some of the items, and the order of the items does not matter.
- The goal is a sum: exactly $T$, at most $T$, half of the total, or a difference between two groups.
- The answer is a best value, a count or a yes or no.

Then look at the size of the numbers before choosing a method.

- If the sums are small, up to about a million, use the table of sums from the earlier chapters. It costs $O(n \cdot S)$ for $n$ items and total $S$.
- If the sums are huge or negative but $n$ is small, up to about 40, split the items into two halves, list the subset sums of each half and combine the two lists with sorting and binary search. This is the subject of this chapter.
- If both $n$ and the sums are large, this pattern does not apply and a greedy rule or another formulation is needed. In an interview this is the moment to ask about the limits.

Items in a row with a rule about neighbours point to a one-dimensional DP, and a request for the best order points to a DP over sequences. Neither is a take-or-skip sum problem.

## Two equal groups with the closest sums {#lc2035}

Practise it on LeetCode: 2035. Partition Array Into Two Arrays to Minimize Sum Difference.

We are given 2h numbers, where h is at most 15, so there are at most 30 numbers. A number can be negative or zero, and its absolute value is at most 10,000,000. Each number goes into exactly one of two groups, and each group must hold exactly h numbers. The difference of a split is the absolute value of the difference of the two group sums. We want the smallest difference over all splits.

Our first example is the six numbers 4, 7, 2, 9, 3 and 6, so h is 3 and the total is 31. Because 31 is odd, the two sums cannot be equal, and the difference is at least 1. The split with the groups 4, 9, 3 (sum 16) and 7, 2, 6 (sum 15) has difference 1, so the answer is 1.

Our second example is 10, 1, 1, 1, 1, 1. The 10 sits in one group together with two of the 1s, which gives sum 12, and the other group is 1, 1, 1 with sum 3. Every split looks like this, so the answer is 9.

### Brute force {#lc2035-brute}

A split is fixed by the choice of group 1, and a choice is a bit mask over the 2h numbers: bit i is set when the number at index i goes to group 1. The brute force tries every mask, skips the masks that do not have exactly h bits set, and computes the difference as $|total - 2s|$, where $s$ is the sum of group 1. The sum of group 2 is the total minus $s$, so the difference of the two sums is the total minus $2s$ in absolute value.

For the six numbers there are 64 masks, and 20 of them have exactly three bits set. For h equal to 15 there are $2^{30}$, which is 1,073,741,824 masks, and each one is read in 30 steps. That is about 32 billion steps, which takes minutes, although the answer would be correct. The program below prints 1 and 9 for our two examples.

The table of sums from the earlier chapters does not help here. The sums reach 300,000,000 in both directions, so a table would need about 600 million cells for every count of numbers in group 1, and negative numbers make the first cell correspond to no fixed sum. Neither the $2^{30}$ choices nor the table is usable alone.

<details><summary>Brute force program</summary>

```c title="near_halves_brute.c"
#include <stdio.h>

/* Brute force: every way to choose the first group as a
   bit mask over the 2h numbers; keep the masks with
   exactly h bits set and remember the smallest
   difference. 2 to the power 2h masks, each read in 2h
   steps. */
int near_halves_brute(const int a[], int h)
{
    int n = 2 * h, m, i, cnt, s, diff;
    int total = 0, best = -1;
    for (i = 0; i < n; i++)
        total += a[i];
    for (m = 0; m < (1 << n); m++) {
        cnt = 0;
        s = 0;
        for (i = 0; i < n; i++)
            if (m & (1 << i)) {
                cnt++;
                s += a[i];
            }
        if (cnt != h)
            continue;
        /* group 2 minus group 1 */
        diff = total - 2 * s;
        if (diff < 0)
            diff = -diff;
        if (best < 0 || diff < best)
            best = diff;
    }
    return best;
}

int main(void)
{
    int a[] = {4, 7, 2, 9, 3, 6};
    int b[] = {10, 1, 1, 1, 1, 1};
    printf("4 7 2 9 3 6  -> %d\n",
           near_halves_brute(a, 3));
    printf("10 1 1 1 1 1 -> %d\n",
           near_halves_brute(b, 3));
    return 0;
}
```

```text output-of="near_halves_brute.c"
4 7 2 9 3 6  -> 1
10 1 1 1 1 1 -> 9
```

</details>

<Quiz id="q1" />

### The key observation {#lc2035-idea}

Cut the 2h numbers into a left half of h numbers and a right half of h numbers. A split of all the numbers is a split of the left half, where some c of its numbers go to group 1, together with a split of the right half, where the other h - c numbers go to group 1. Each half has only $2^h$ subsets, which is 32,768 for h equal to 15. That is small enough to list completely.

List every subset of the left half as a pair (count, sum), and do the same for the right half. Take one left subset with c numbers and sum $s$. It needs a right subset with exactly h - c numbers and some sum $t$. The two groups then have sums $s + t$ and $total - s - t$, and their difference is

$$|total - 2(s + t)| = |d - 2t|, \qquad d = total - 2s.$$

For one left subset $d$ is a fixed number, so the best right subset is the one among those with h - c numbers whose $2t$ is nearest to $d$. If the right subsets are sorted by count and then by sum, the ones with the right count form one block, and the sums in a block increase. In a sorted block the nearest value to a target is found by binary search: it is either the first entry with $2t \ge d$ or the entry just before it. The [binary search chapter](/binary-search#lower-upper) builds this lower-bound search.

So $2^{30}$ choices turn into two lists of $2^{15}$ entries, and each left entry costs one binary search. Halving the exponent is the whole point of meet in the middle.

<Quiz id="q2" />

### The solution in C {#lc2035-code}

The program has four functions. A struct `sub` stores the count and the sum of one subset, and `by_cnt_sum` orders such structs by count and then by sum. The function `all_subsets` runs over the masks of one half, adds up the numbers of each mask and sorts the result with `qsort`. The function `first_reaching` is a binary search that returns the first index in a range whose twice-the-sum is at least a wanted value. These three helpers are in the full program at the end of the section. The function `near_halves` carries the idea, and we read it in two parts.

The first part builds the two sorted lists and the index `start`. After sorting, the right subsets with count c occupy the indices from `start[c]` up to, but not including, `start[c + 1]`. The loop that fills `start` walks once through the sorted list and records where each count begins.

```c id="lc2035-core"
/* a[] holds 2h numbers (h at most 15). Split them into
   two groups of h numbers each so that the two group
   sums are as close as possible; returns that smallest
   difference. */
int near_halves(const int a[], int h)
{
    static struct sub L[MAXSUB], R[MAXSUB];
    static int start[MAXH + 2];
    int total = 0, best = -1, i, c, j, d, diff;
    for (i = 0; i < 2 * h; i++)
        total += a[i];
    all_subsets(a, h, L);
    all_subsets(a + h, h, R);
    /* start[c]: the first right subset of count c */
    j = 0;
    for (c = 0; c <= h; c++) {
        start[c] = j;
        while (j < (1 << h) && R[j].cnt == c)
            j++;
    }
    start[h + 1] = j;
```

The second part is the main loop over the left subsets. For each one, `c` is the count the right half must supply and `d` is the target from the derivation above. The call to `first_reaching` searches only the block of count c. Two candidates are then compared with the best so far. The entry at `j` is the first one with $2t \ge d$, so its difference $2t - d$ is not negative. The entry at `j - 1` is below the target, so its difference $d - 2t$ is positive. Either candidate may be missing, which the two bounds checks handle.

```c id="lc2035-core2"
    for (i = 0; i < (1 << h); i++) {
        /* the right half must give the other c numbers */
        c = h - L[i].cnt;
        /* we want 2 * t as close to d as we can get */
        d = total - 2 * L[i].sum;
        j = first_reaching(R, start[c],
                           start[c + 1], d);
        if (j < start[c + 1]) {
            diff = 2 * R[j].sum - d;
            if (best < 0 || diff < best)
                best = diff;
        }
        if (j > start[c]) {
            diff = d - 2 * R[j - 1].sum;
            if (best < 0 || diff < best)
                best = diff;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="near_halves.c"
#include <stdio.h>
#include <stdlib.h>

/* each half holds at most 15 numbers */
#define MAXH 15
#define MAXSUB (1 << MAXH)

/* one subset of a half: how many numbers it takes
   and their sum */
struct sub {
    int cnt;
    int sum;
};

static int by_cnt_sum(const void *x, const void *y)
{
    const struct sub *u = (const struct sub *)x;
    const struct sub *v = (const struct sub *)y;
    if (u->cnt != v->cnt)
        return u->cnt - v->cnt;
    return (u->sum > v->sum) - (u->sum < v->sum);
}

/* every subset of a[0..h-1] as (count, sum), sorted by
   count and then by sum */
static void all_subsets(const int a[], int h,
                        struct sub out[])
{
    int m, i;
    for (m = 0; m < (1 << h); m++) {
        out[m].cnt = 0;
        out[m].sum = 0;
        for (i = 0; i < h; i++)
            if (m & (1 << i)) {
                out[m].cnt++;
                out[m].sum += a[i];
            }
    }
    qsort(out, (size_t)(1 << h), sizeof out[0],
          by_cnt_sum);
}

/* first index in r[lo..hi) whose 2 * sum is >= want
   (the sums in that range are sorted) */
static int first_reaching(const struct sub r[],
                          int lo, int hi, int want)
{
    int mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (2 * r[mid].sum < want)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* a[] holds 2h numbers (h at most 15). Split them into
   two groups of h numbers each so that the two group
   sums are as close as possible; returns that smallest
   difference. */
int near_halves(const int a[], int h)
{
    static struct sub L[MAXSUB], R[MAXSUB];
    static int start[MAXH + 2];
    int total = 0, best = -1, i, c, j, d, diff;
    for (i = 0; i < 2 * h; i++)
        total += a[i];
    all_subsets(a, h, L);
    all_subsets(a + h, h, R);
    /* start[c]: the first right subset of count c */
    j = 0;
    for (c = 0; c <= h; c++) {
        start[c] = j;
        while (j < (1 << h) && R[j].cnt == c)
            j++;
    }
    start[h + 1] = j;
    for (i = 0; i < (1 << h); i++) {
        /* the right half must give the other c numbers */
        c = h - L[i].cnt;
        /* we want 2 * t as close to d as we can get */
        d = total - 2 * L[i].sum;
        j = first_reaching(R, start[c],
                           start[c + 1], d);
        if (j < start[c + 1]) {
            diff = 2 * R[j].sum - d;
            if (best < 0 || diff < best)
                best = diff;
        }
        if (j > start[c]) {
            diff = d - 2 * R[j - 1].sum;
            if (best < 0 || diff < best)
                best = diff;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {4, 7, 2, 9, 3, 6};
    int b[] = {10, 1, 1, 1, 1, 1};
    printf("4 7 2 9 3 6  -> %d\n", near_halves(a, 3));
    printf("10 1 1 1 1 1 -> %d\n", near_halves(b, 3));
    return 0;
}
```

</details>

```text id="lc2035-out" output-of="near_halves.c"
4 7 2 9 3 6  -> 1
10 1 1 1 1 1 -> 9
```

<SeeLink src="verify/see/near_halves.c" output="lc2035-out" label="Step through this in See" />

### Trace on our example {#lc2035-trace}

For example A the left half is 4, 7, 2 and the right half is 9, 3, 6, with total 31. The sorted lists of (count, sum) pairs are

- left: (0, 0), (1, 2), (1, 4), (1, 7), (2, 6), (2, 9), (2, 11), (3, 13)
- right: (0, 0), (1, 3), (1, 6), (1, 9), (2, 9), (2, 12), (2, 15), (3, 18)

The array `start` is 0, 1, 4, 7, 8. Count 0 starts at index 0, count 1 at index 1, count 2 at index 4 and count 3 at index 7, and index 8 marks the end. The loop takes the eight left subsets one at a time.

- The left subset (0, 0) takes nothing from the left, so the right half must give all three numbers. The block of count 3 holds only t = 18. The target is d = 31, and 36 is the first value of $2t$ at or above it, so the difference is 5 and the best is 5.
- The left subset (1, 2) has d = 27 and needs two right numbers, with sums 9, 12 and 15. The first $2t$ at or above 27 is 30 (t = 15), with difference 3. The entry before it, t = 12, gives 27 - 24 = 3 as well. The best is 3.
- The left subset (1, 4), the number 4 alone, has d = 23 and needs two right numbers. Here $2t$ takes the values 18, 24 and 30. The first one at or above 23 is 24 (t = 12), with difference 1, and the entry before it gives 5. The best becomes 1. The groups are 4 together with 9 and 3 on one side, and 7, 2, 6 on the other.
- The left subset (1, 7) has d = 17, and the first $2t$ at or above it is 18 (t = 9), with difference 1. Nothing precedes it in the block.
- The left subset (2, 6) has d = 19 and needs one right number, with sums 3, 6 and 9. The values of $2t$ are 6, 12 and 18, and none reaches 19. The search returns the end of the block, so only the entry before it counts: t = 9 gives 19 - 18 = 1.

The remaining three left subsets also give differences of at least 1, so the final answer is 1. The best value over the eight steps is 5, 3, 1, 1, 1, 1, 1, 1.

Example B has the left half 10, 1, 1 and the right half 1, 1, 1. Equal subsets repeat in the lists, such as the three (1, 1) entries on the right, and the algorithm handles them without any special case. Every step reports difference 9, so the best is 9 from the first step on.

<details><summary>Trace of the run</summary>

```text id="lc2035-trace" output-of="near_halves_trace.c"
== numbers 4 7 2 9 3 6, h = 3, total 31
left subsets sorted by (count, sum): (0, 0) (1, 2) (1, 4) (1, 7) (2, 6) (2, 9) (2, 11) (3, 13)
right subsets sorted by (count, sum): (0, 0) (1, 3) (1, 6) (1, 9) (2, 9) (2, 12) (2, 15) (3, 18)
start: 0 1 4 7 8
left (0, 0): right count 3, d = 31 - 0 = 31, first 2t >= d at j = 7; t = 18 gives diff 5; nothing before it; best 5
left (1, 2): right count 2, d = 31 - 4 = 27, first 2t >= d at j = 6; t = 15 gives diff 3; before it t = 12 gives diff 3; best 3
left (1, 4): right count 2, d = 31 - 8 = 23, first 2t >= d at j = 5; t = 12 gives diff 1; before it t = 9 gives diff 5; best 1
left (1, 7): right count 2, d = 31 - 14 = 17, first 2t >= d at j = 4; t = 9 gives diff 1; nothing before it; best 1
left (2, 6): right count 1, d = 31 - 12 = 19, first 2t >= d at j = 4; none reaches d; before it t = 9 gives diff 1; best 1
left (2, 9): right count 1, d = 31 - 18 = 13, first 2t >= d at j = 3; t = 9 gives diff 5; before it t = 6 gives diff 1; best 1
left (2, 11): right count 1, d = 31 - 22 = 9, first 2t >= d at j = 2; t = 6 gives diff 3; before it t = 3 gives diff 3; best 1
left (3, 13): right count 0, d = 31 - 26 = 5, first 2t >= d at j = 1; none reaches d; before it t = 0 gives diff 5; best 1
answer 1
== numbers 10 1 1 1 1 1, h = 3, total 15
left subsets sorted by (count, sum): (0, 0) (1, 1) (1, 1) (1, 10) (2, 2) (2, 11) (2, 11) (3, 12)
right subsets sorted by (count, sum): (0, 0) (1, 1) (1, 1) (1, 1) (2, 2) (2, 2) (2, 2) (3, 3)
start: 0 1 4 7 8
left (0, 0): right count 3, d = 15 - 0 = 15, first 2t >= d at j = 8; none reaches d; before it t = 3 gives diff 9; best 9
left (1, 1): right count 2, d = 15 - 2 = 13, first 2t >= d at j = 7; none reaches d; before it t = 2 gives diff 9; best 9
left (1, 1): right count 2, d = 15 - 2 = 13, first 2t >= d at j = 7; none reaches d; before it t = 2 gives diff 9; best 9
left (1, 10): right count 2, d = 15 - 20 = -5, first 2t >= d at j = 4; t = 2 gives diff 9; nothing before it; best 9
left (2, 2): right count 1, d = 15 - 4 = 11, first 2t >= d at j = 4; none reaches d; before it t = 1 gives diff 9; best 9
left (2, 11): right count 1, d = 15 - 22 = -7, first 2t >= d at j = 1; t = 1 gives diff 9; nothing before it; best 9
left (2, 11): right count 1, d = 15 - 22 = -7, first 2t >= d at j = 1; t = 1 gives diff 9; nothing before it; best 9
left (3, 12): right count 0, d = 15 - 24 = -9, first 2t >= d at j = 0; t = 0 gives diff 9; nothing before it; best 9
answer 9
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc2035-cost}

Each half has $2^h$ subsets, and building one subset sum reads h bits, so `all_subsets` does about $h \cdot 2^h$ additions, which is 491,520 for h equal to 15. Sorting $2^h$ structs takes about $2^h \cdot h$ comparisons, which is again 491,520. The main loop makes $2^h$ binary searches. The largest block holds $\binom{15}{7} = 6435$ entries, so a search needs at most 13 halvings, and the loop costs about 425,984 steps. Altogether the work is a few million steps, $O(2^{n/2} \cdot n)$ for $n = 2h$ numbers, compared with about 32 billion for the brute force, which is more than ten thousand times less. The two static arrays hold 32,768 structs of 8 bytes each, which is 256 KB per array and 512 KB in total, so the space is $O(2^{n/2})$.

All values fit in an `int`. A half has at most 15 numbers of absolute value at most $10^7$, so a subset sum is at most $1.5 \cdot 10^8$ and the total is at most $3 \cdot 10^8$. Then $|d|$ is at most $6 \cdot 10^8$, and the difference at most $9 \cdot 10^8$, below the limit of about $2.1 \cdot 10^9$.

Edge cases, all checked against the brute force:

- The two numbers 1 and 1 (h = 1) give 0, and 3 and 8 give 5.
- Negative numbers need no special treatment: -5 and 5 give 10, since the groups are -5 and 5.
- All numbers equal, such as 2, 2, 2, 2, give 0, and all zeros give 0.
- One dominating number, as in 100, 1, 1, 1, gives 99.
- The numbers 1, 2, 4, 8, 16, 32, 64, 128 have the odd total 255, so the difference is odd and never 0. The best split into 4 and 4 has difference 15.
- With h equal to 0 there are no numbers, and the program returns 0, the difference of two empty groups. This is outside the stated limits, and it is better to settle the input limits with the interviewer first.

> [!NOTE] Interview corner
> **What to say aloud.** The brute force tries $2^n$ masks, and for n = 30 that is more than a billion, which is too slow. The sums are too large for a table over sums, so the knapsack table is out. I split the numbers into two halves of 15 and list the subset sums of each half together with the number of elements used. For each left subset I need the right subset of the complementary size whose sum is nearest to half of what is left, and I find it by binary search in a sorted block. The time is $O(2^{n/2} \cdot n)$ and the space is $O(2^{n/2})$.
>
> **Usual follow-ups.**
> - Remove the equal-size rule. Then no counts are needed and one sorted list of right sums is enough.
> - Find a subset with sum exactly T, or the sum closest to T, for 40 numbers. The same two halves work, with two pointers or a hash map in place of the block search.
> - The numbers are small. Then use the table of sums, which costs $O(n \cdot S)$.
> - Print the two groups. Keep the mask in the struct.
> - Why does the count matter? Without it a left subset could be matched with a right subset that leaves group 1 with the wrong number of members, for instance an empty group.
>
> **Classic mistakes.** Matching a left subset of c numbers with any right subset instead of exactly h - c numbers. Looking only at the first entry at or above the target and forgetting the entry just below it, as the step (2, 6) shows. Looping over all right subsets for each left subset, which returns to $2^{30}$ work. Sorting by sum only. Overflow from adding absolute values.

<Quiz id="q4" />

## Variations to try {#variations}

A meet in the middle solution has the same skeleton each time: split the items in two, enumerate the $2^{n/2}$ subsets of each half, sort one side and answer one query per entry of the other side by binary search. Only the query changes. Here it asked for the nearest sum within a block of a given count. For the question whether some subset has sum exactly $T$, with 40 numbers up to a billion, the query becomes an exact lookup, and each half has about a million subsets, which is still small.

As a last exercise, change the program so that it also returns the group 1 numbers. Store the mask in each struct, remember the pair of masks that gave the best difference, and print the numbers of the left half and of the right half that belong to group 1.

<Quiz id="q5" />
