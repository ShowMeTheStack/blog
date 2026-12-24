---
title: "DP Strings and Sequences, Round 2, 4: Nesting Envelopes"
slug: "dp-strings-and-sequences-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the longest chain of boxes that fit one inside the next, by sorting on width and then running the fast rising-run method on the heights."
tags: [data-structures, algorithms, interview-problems, dp-strings-and-sequences, c]
series: "Data Structures and Algorithms"
series_order: 336
teaches: [lc354-russian-doll-envelopes]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-strings-and-sequences-problems-3]
merged_from: []
---

Dynamic programming on a sequence keeps one small answer for each position, or for each pair of prefixes, and builds the larger answers from the smaller ones. The chapter on [dynamic programming patterns](/dynamic-programming-patterns#recognise) lists the signs of such a problem. [Longest common subsequence](/dynamic-programming-patterns#lcs) and [edit distance](/dynamic-programming-patterns#edit-distance) use a table with one side per string. The [first chapter of this group](/dp-strings-and-sequences-problems-1#lc300) used a table with one entry per position, the best rising run that ends exactly there, and the [dynamic programming chapter](/dynamic-programming#lis) described a faster way to get the length of that run, with a sorted array of run ends and a binary search.

This chapter has one hard problem. It is stated about boxes in two dimensions, and a sort reduces it to the rising-run problem on one dimension. The fast method is then needed, because the input may hold 100000 boxes.

## How to recognise this pattern {#recognise}

These signs in a problem statement point to dynamic programming on a sequence or on two strings.

- The input is one sequence or two strings, and the question asks for the longest, the fewest or the number of ways, usually about a subsequence, which keeps the order of the chosen elements and skips the others.
- The state is a prefix, or the last element that was chosen. A table with one or two indices holds the small answers, and each cell is computed from cells that are already filled.
- The brute force tries every subset of the positions, which is $2^n$ choices, and asks the same question about the same prefix again and again.
- A problem with two numbers per element, such as a width and a height, often hides a one-dimensional sequence: sort by one number and the other number forms the sequence.

A contiguous piece of the input points to a sliding window, and a plain scan or a greedy choice that never looks back needs no table. Choosing numbers to hit a sum with the order irrelevant is a knapsack problem.

## Boxes inside boxes {#lc354}

Practise it on LeetCode: 354. Russian Doll Envelopes.

A shop has flat boxes, and box $k$ has a width $w$ and a height $h$, written $w \times h$. One box fits inside another only when its width and its height are both strictly smaller than those of the other box. Equal is not enough, and a box may not be turned around. What is the largest number of boxes that can be placed one inside the next in a single chain?

Our example has 7 boxes: 5x4, 6x6, 6x5, 2x3, 4x5, 7x8 and 3x3. The answer is 4, for instance 2x3 inside 4x5 inside 6x6 inside 7x8. The chain 3x3, 5x4, 6x6, 7x8 also works. Two pairs in the example are traps. The boxes 2x3 and 3x3 have the same height, so 3x3 cannot hold 2x3. The boxes 6x6 and 6x5 have the same width, so neither holds the other.

The real problem allows 100000 boxes, while the program in this chapter keeps its boxes in arrays of 64 places.

### Brute force {#lc354-brute}

The direct method tries every subset of the boxes. For each subset it puts the chosen boxes in order of width and checks that the width and the height both grow strictly from each box to the next. The largest subset that passes is the answer.

There are $2^n$ subsets. Building and checking one takes about $n$ steps, and ordering it by insertion sort adds up to $n^2$ steps in the worst case, so the time is about $2^n n^2$. For $n = 20$ the number of subsets is 1048576, which a computer still handles. For $n = 100000$ the number $2^n$ has 30103 digits, so the method is hopeless long before the real limit.

<details><summary>Brute force program</summary>

```c title="envelopes_brute.c"
#include <stdio.h>

#define MAXN 64

#ifndef ENV_DEFS
#define ENV_DEFS
struct env {
    int w, h;
};
#endif

/* Insertion sort of the picked indices by width:
   up to count square steps. */
static void sort_by_width(const struct env e[], int pick[],
                          int count)
{
    int i, j, t;
    for (i = 1; i < count; i++) {
        t = pick[i];
        j = i;
        while (j > 0 && e[pick[j - 1]].w > e[t].w) {
            pick[j] = pick[j - 1];
            j--;
        }
        pick[j] = t;
    }
}

/* Brute force: try every subset of the envelopes
   (2 to the power n of them, n <= 20), put the
   chosen ones in width order and check that width
   and height both grow strictly from each to the
   next. Keep the biggest subset that nests. */
int envelopes_brute(const struct env e[], int n)
{
    unsigned long mask;
    int pick[MAXN], best = 0, count, i, k, ok;
    for (mask = 0; mask < (1UL << n); mask++) {
        count = 0;
        for (i = 0; i < n; i++)
            if (mask >> i & 1UL)
                pick[count++] = i;
        sort_by_width(e, pick, count);
        ok = 1;
        for (k = 1; k < count && ok; k++)
            if (e[pick[k - 1]].w >= e[pick[k]].w
                || e[pick[k - 1]].h >= e[pick[k]].h)
                ok = 0;
        if (ok && count > best)
            best = count;
    }
    return best;
}

int main(void)
{
    struct env e[] = {{5, 4}, {6, 6}, {6, 5}, {2, 3},
                      {4, 5}, {7, 8}, {3, 3}};
    printf("%d\n", envelopes_brute(e, 7));
    return 0;
}
```

```text output-of="envelopes_brute.c"
4
```

</details>

<Quiz id="q1" />

### The key observation {#lc354-idea}

The reasoning has four steps.

**Sort by width.** After sorting the boxes by width, a box can only be held by a box that comes later in the list. The width condition is then settled by the order, and only the heights must grow strictly. The question becomes: what is the longest strictly increasing subsequence of the heights?

**Boxes of equal width.** Two boxes of the same width never nest, but a rising run of heights could pick both of them. If the sort puts the shorter box first, the run takes both and the answer is too large. The fix is to sort boxes of one width with the taller box first. Then the heights of that width fall, and a strictly rising run can use at most one of them. On our example, sorting equal widths in rising order of height gives the order 2x3, 3x3, 4x5, 5x4, 6x5, 6x6, 7x8 with heights 3, 3, 5, 4, 5, 6, 8. The run 3, 4, 5, 6, 8 has length 5, and it uses both 6x5 and 6x6. The right answer is 4.

**The table with an inner loop.** Let `best[i]` be the length of the longest chain that ends with box $i$ in the sorted order. It equals 1 plus the largest `best[j]` over the earlier boxes whose height is smaller. On the sorted order 2x3, 3x3, 4x5, 5x4, 6x6, 6x5, 7x8 the table is 1, 1, 2, 2, 3, 3, 4, and its largest entry is the answer. This is the table of the [rising-run chapter](/dp-strings-and-sequences-problems-1#lc300). For each box it scans all earlier boxes, so it makes $1 + 2 + \dots + (n - 1) = n(n-1)/2$ comparisons. For $n = 100000$ that is about 5000000000, too slow for an interview limit.

**Dropping the inner loop.** Let `tail[m]` be the smallest height that can end a chain of $m + 1$ boxes, among the boxes seen so far. A smaller end is never worse: any box that can follow a chain ending at height 6 can also follow a chain of the same length ending at height 5. The array `tail` is always increasing, because a chain of $m + 2$ boxes contains a chain of $m + 1$ boxes with a smaller end. So for a new height $h$ we look for the first place in `tail` whose value is not below $h$. Because the array is sorted, a binary search finds that place in about $\log n$ steps instead of $n$. If a place is found, $h$ replaces the value there, which gives a chain of the same length with a smaller or equal end. If every value is below $h$, the height goes after the last one and the best chain grows by 1.

<Quiz id="q2" />

### The solution in C {#lc354-code}

The program copies the boxes into a local array `e`, sorts the copy and then makes one pass. The first block below is the setup and the sort. The comparator `by_width` is in the full program: it orders boxes by width and, for equal widths, puts the taller box first. The variable `size` counts the filled places of `tail`, and it is also the answer.

```c id="lc354-core"
/* Most envelopes that nest one inside another.
   After the sort, the answer is the longest strictly
   rising run of heights. tail[m] = the smallest
   height that can end a chain of m + 1 envelopes. */
int envelopes(const struct env in[], int n)
{
    struct env e[MAXN];
    int tail[MAXN], size = 0, i, lo, hi, mid;
    for (i = 0; i < n; i++)
        e[i] = in[i];
    qsort(e, (size_t)n, sizeof e[0], by_width);
```

The second block is the pass over the sorted boxes. For each box, the loop between `lo` and `hi` is a lower-bound [binary search](/binary-search#lower-upper) over the filled part of `tail`. It stops at the first place whose value is not below the height of the current box. The assignment puts the height there. When that place is the old `size`, the chain has grown and `size` increases by 1.

Two details of this loop are worth checking. The search is a lower bound: the test `tail[mid] < e[i].h` moves `lo` past values that are too small, and otherwise `hi` moves down to `mid`, so the loop ends at the first place whose value is at least the height. This is why an equal height replaces a value and does not extend the chain. When the height 3 arrives and `tail` already holds 3, the value 3 is not below 3, so `lo` stays at that place. The second detail is that `tail[lo]` can always be written. Before the assignment `lo` is between 0 and `size`, and `size` is at most the number of boxes handled so far, so the place exists in the array.

```c id="lc354-core-2"
    for (i = 0; i < n; i++) {
        lo = 0;
        hi = size;
        while (lo < hi) {
            mid = (lo + hi) / 2;
            if (tail[mid] < e[i].h)
                lo = mid + 1;
            else
                hi = mid;
        }
        tail[lo] = e[i].h;
        if (lo == size)
            size++;
    }
    return size;
}
```

<details><summary>Full program</summary>

```c title="envelopes.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

#ifndef ENV_DEFS
#define ENV_DEFS
struct env {
    int w, h;
};
#endif

/* Sorting rule: narrower first; of one width the
   taller first, so two of one width never nest. */
static int by_width(const void *p, const void *q)
{
    const struct env *a = p, *b = q;
    if (a->w != b->w)
        return a->w - b->w;
    return b->h - a->h;
}

/* Most envelopes that nest one inside another.
   After the sort, the answer is the longest strictly
   rising run of heights. tail[m] = the smallest
   height that can end a chain of m + 1 envelopes. */
int envelopes(const struct env in[], int n)
{
    struct env e[MAXN];
    int tail[MAXN], size = 0, i, lo, hi, mid;
    for (i = 0; i < n; i++)
        e[i] = in[i];
    qsort(e, (size_t)n, sizeof e[0], by_width);
    for (i = 0; i < n; i++) {
        lo = 0;
        hi = size;
        while (lo < hi) {
            mid = (lo + hi) / 2;
            if (tail[mid] < e[i].h)
                lo = mid + 1;
            else
                hi = mid;
        }
        tail[lo] = e[i].h;
        if (lo == size)
            size++;
    }
    return size;
}

int main(void)
{
    struct env e[] = {{5, 4}, {6, 6}, {6, 5}, {2, 3},
                      {4, 5}, {7, 8}, {3, 3}};
    printf("%d\n", envelopes(e, 7));
    return 0;
}
```

</details>

```text id="lc354-out" output-of="envelopes.c"
4
```

<SeeLink src="verify/see/envelopes.c" output="lc354-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc354-trace}

The trace below shows every search. The sorted order is 2x3, 3x3, 4x5, 5x4, 6x6, 6x5, 7x8, and the heights in that order are 3, 3, 5, 4, 6, 5, 8. This table shows what `tail` holds after each box.

| Box | Height | What happens | `tail` afterwards |
|---|---|---|---|
| 2x3 | 3 | the array is empty, so the chain grows | 3 |
| 3x3 | 3 | 3 is not below 3, so the value is replaced | 3 |
| 4x5 | 5 | 3 is below 5, so the chain grows | 3 5 |
| 5x4 | 4 | 5 is not below 4, then 3 is below 4: replace 5 | 3 4 |
| 6x6 | 6 | both values are below 6, so the chain grows | 3 4 6 |
| 6x5 | 5 | 4 is below 5, 6 is not: replace 6 | 3 4 5 |
| 7x8 | 8 | all values are below 8, so the chain grows | 3 4 5 8 |

The second box shows the first purpose of the replacement rule. The boxes 2x3 and 3x3 cannot both be in a chain, and the array still holds a single 3, so the chain length stays at 1. The fourth box 5x4 arrives when `tail` is 3, 5, and the search lands on the second place: the value 5 becomes 4, because a chain of 2 boxes can now end at height 4 instead of 5. A smaller end keeps more boxes able to follow it later. The box 6x5 comes after 6x6 in the sorted order, and the descending order inside the width 6 is what makes it replace 6 and not extend the chain.

The final array is 3, 4, 5, 8, with 4 filled places, so the answer is 4. The array lists the smallest chain end for each length, and its number of filled places is the answer. In general the array is not a chain of boxes, because its values may come from different chains. The chain 2x3, 4x5, 6x6, 7x8 found by hand has the heights 3, 5, 6, 8, which differ from the array in two places, and the array happens to match the heights of another chain, 2x3, 5x4, 6x5, 7x8. For the boxes 1x3, 2x4 and 3x1 the heights are 3, 4, 1 and the array ends as 1, 4, although the box of height 1 comes last and cannot sit inside the box of height 4.

<details><summary>Trace of the run</summary>

```text id="lc354-trace" output-of="envelopes_trace.c"
given: 5x4 6x6 6x5 2x3 4x5 7x8 3x3
sorted (width up, same width: height down): 2x3 3x3 4x5 5x4 6x6 6x5 7x8
heights: 3 3 5 4 6 5 8
i = 0, envelope 2x3, h = 3, size = 0
  lo == old size: chain grows, tail[0] = 3, size = 1, tail = 3
i = 1, envelope 3x3, h = 3, size = 1
  lo = 0, hi = 1, mid = 0, tail[mid] = 3: not below 3, hi = 0
  replace: tail[0] = 3, size = 1, tail = 3
i = 2, envelope 4x5, h = 5, size = 1
  lo = 0, hi = 1, mid = 0, tail[mid] = 3: below 5, lo = 1
  lo == old size: chain grows, tail[1] = 5, size = 2, tail = 3 5
i = 3, envelope 5x4, h = 4, size = 2
  lo = 0, hi = 2, mid = 1, tail[mid] = 5: not below 4, hi = 1
  lo = 0, hi = 1, mid = 0, tail[mid] = 3: below 4, lo = 1
  replace: tail[1] = 4, size = 2, tail = 3 4
i = 4, envelope 6x6, h = 6, size = 2
  lo = 0, hi = 2, mid = 1, tail[mid] = 4: below 6, lo = 2
  lo == old size: chain grows, tail[2] = 6, size = 3, tail = 3 4 6
i = 5, envelope 6x5, h = 5, size = 3
  lo = 0, hi = 3, mid = 1, tail[mid] = 4: below 5, lo = 2
  lo = 2, hi = 3, mid = 2, tail[mid] = 6: not below 5, hi = 2
  replace: tail[2] = 5, size = 3, tail = 3 4 5
i = 6, envelope 7x8, h = 8, size = 3
  lo = 0, hi = 3, mid = 1, tail[mid] = 4: below 8, lo = 2
  lo = 2, hi = 3, mid = 2, tail[mid] = 5: below 8, lo = 3
  lo == old size: chain grows, tail[3] = 8, size = 4, tail = 3 4 5 8
answer 4
```

</details>

### Cost and edge cases {#lc354-cost}

**Time.** Sorting takes $\Theta(n \log n)$ comparisons. In the main loop each box makes one binary search over at most $n$ places. The window between `lo` and `hi` is cut in half at every round, so a search over $s$ places takes at most $\lfloor \log_2 s \rfloor + 1$ rounds, and the whole loop takes $\Theta(n \log n)$. The total is $\Theta(n \log n)$. For $n = 100000$ the value of $\log_2 n$ is about 17, so the work is about 1700000 steps, against about 5000000000 for the table with the inner loop.

**Space.** The copy `e` and the array `tail` each hold up to $n$ items, so the extra space is $\Theta(n)$. To print the chain itself, store with each place of `tail` the index of its box, and for each box the index of the box before it, then walk back from the last place. The time stays the same.

**Edge cases.**

- An empty list gives 0, because the loop never runs and `size` stays 0.
- One box, for example 4x7, gives 1.
- Four identical boxes 5x5 give 1, since equal boxes do not nest. The tie rule and the strict test `<` both matter here.
- Boxes of one height, such as 3x3, 4x3, 5x3 and 6x3, give 1: every height equals the first one and replaces it.
- Widths that rise while heights fall, such as 9x1, 8x2, 7x3, 6x4 and 5x5, give 1.
- The boxes 1x1, 2x2 and 2x3 give 2. The last two share a width, so only one of them can follow 1x1.
- A perfect staircase 1x2, 2x3, 3x4, 4x5 and 5x6 gives 5, every box in one chain.
- More than 64 boxes would run past the arrays of this program, which hold 64 places. Code for the real limit sizes them from $n$.
- Large sizes: the comparator returns the difference of two widths or heights, which is safe for values up to 100000. If sizes can be near the largest `int`, the subtraction can overflow, so write the comparator with comparisons that return $-1$, 0 or 1.

> [!NOTE] Interview corner
> **Say aloud:** "The brute force tries every subset, $2^n$ of them. If I sort by width, the width condition is handled by the order, and only the heights must be strictly increasing, so the task is the longest increasing subsequence of the heights. Boxes of equal width must not nest, so I sort those by height in falling order, and then a strictly rising run takes at most one of them. The table with an inner loop is $\Theta(n^2)$. I keep `tail[m]`, the smallest end of a chain of $m + 1$ boxes. It is sorted, so a lower-bound binary search places each height, and the total is $\Theta(n \log n)$."
>
> **Follow-ups.** Print the chain: keep a parent index for every box and walk back from the last place of `tail`. Allow boxes to be turned: first swap each box so that its width is at most its height. Allow equal sizes to nest: sort equal widths in rising order of height and search for the first value greater than the height. Three dimensions: sort one of them, and the rest is a two-dimensional dominance question that needs a tree or a divide-and-conquer method, which is harder. Why not sort by area: a larger area does not imply a larger width and a larger height.
>
> **Classic mistakes.** Sorting equal widths with the shorter box first, which gives 5 instead of 4 on our example. Using `<=` in the search, which lets equal heights count as a nesting. Returning the last value of `tail` or the largest height instead of `size`. Treating `tail` as the chain. Testing only the height in the table version without the tie rule. Overflow in a subtracting comparator for very large sizes.

<Quiz id="q4" />

## One number, then a sequence {#closing}

The problem has two numbers per box, and a sort on one of them leaves a single sequence of heights. The only care needed is the tie rule, because boxes of equal width must not form a chain. After that the question is the longest strictly increasing subsequence, and the sorted array of smallest chain ends with a binary search lowers the time from $\Theta(n^2)$ to $\Theta(n \log n)$.

As a last exercise, take the boxes 1x3, 2x2, 2x4, 3x3, 3x5 and 4x4. Sort them, run the `tail` method on the heights, and give the answer and the final array.

> [!SOLUTION] Show solution
> 1. Sorted by width, with taller boxes first inside one width: 1x3, 2x4, 2x2, 3x5, 3x3, 4x4. The heights are 3, 4, 2, 5, 3, 4.
> 2. The array `tail` after each height is 3, then 3 4, then 2 4, then 2 4 5, then 2 3 5, then 2 3 4.
> 3. The array has 3 places, so the answer is 3. One chain is 1x3, 2x4, 3x5.

<Quiz id="q5" />
