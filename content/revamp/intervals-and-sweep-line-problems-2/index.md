---
title: "Intervals and Sweep Line 2: Inserting an Interval and Overlap of Two Interval Lists"
slug: "intervals-and-sweep-line-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two interval problems on sorted lists of closed ranges: adding one new range to a list and merging what it touches, and finding the stretches that two lists have in common."
tags: [data-structures, algorithms, interview-problems, intervals-and-sweep-line, c]
series: "Data Structures and Algorithms"
series_order: 145
teaches: [lc57-insert-interval, lc986-interval-list-intersections]
mentions: [interval-overlap-test, maximum-overlap-count, difference-array-overlap-count, interval-list-intersection]
prerequisites: [intervals-and-sweep-line, intervals-and-sweep-line-problems-1]
merged_from: []
---

The chapter on [intervals and sweep line](/intervals-and-sweep-line) fixed the vocabulary of this pattern. A closed range $[lo, hi]$ contains both of its ends, two closed ranges overlap when each starts no later than the other ends, and whole-number ranges that share a point join into one, so $[1,3]$ and $[3,5]$ become $[1,5]$ (see [the two conventions](/intervals-and-sweep-line#conventions)). The [previous problem chapter](/intervals-and-sweep-line-problems-1) sorted a list of ranges by start and merged it in one pass.

Both problems here start from lists that are already sorted by start, with no two ranges of a list sharing a point. That removes the sort, and every step can look at neighbours only. The first problem adds one new range to such a list and merges whatever it touches. The second takes two such lists and reports the stretches that lie in both, with the two-pointer walk from [two sorted lists](/intervals-and-sweep-line#two-lists).

## Add a range to a sorted list {#lc57}

Practise it on LeetCode: 57. Insert Interval.

A calendar is a list of $n$ closed ranges $[lo, hi]$ of whole numbers, sorted by $lo$, with no two ranges sharing a point. A new closed range $x$ is booked. Put $x$ into the calendar: $x$ absorbs every range that it overlaps or touches, and the list stays sorted. The result has at most $n + 1$ ranges, and $n$ may be 0. Because the values are whole numbers, $[1,3]$ and $[4,5]$ do not touch, while $[1,3]$ and $[3,5]$ do.

Our calendar is $[1,2], [4,6], [8,9], [11,14], [16,18]$ with $n = 5$. The new range $x = [5,12]$ shares the points 5 and 6 with $[4,6]$, swallows $[8,9]$ and overlaps $[11,14]$. The answer is $[1,2], [4,14], [16,18]$, because $[1,2]$ and $[16,18]$ are untouched. A second example uses the same calendar and $x = [7,7]$, a single point in the gap between $[4,6]$ and $[8,9]$. Nothing joins, so the answer has 6 ranges.

### Brute force {#lc57-brute}

The first idea is to append $x$ to the list and run the sort-and-merge pass of [the previous chapter](/intervals-and-sweep-line#merge). It is correct, and sorting $n + 1$ ranges costs $O(n \log n)$. It ignores the fact that the list is already sorted.

The program below is a second brute force, written independently of the solution. It paints a number line cell by cell: a closed range $[lo, hi]$ covers the cells $2lo$ to $2hi$, and the odd cells stand for the gaps between neighbouring whole numbers, so that $[1,3]$ and $[4,5]$ stay apart. Every maximal painted run is one range of the answer. The work grows with the length of the line, which is the size of the values and not the number of ranges, so the method breaks down when the values go up to a billion. It serves here as a reference answer for small values.

<details><summary>Brute force program</summary>

```c title="insert_range_brute.c"
#include <stdio.h>

struct span {
    int lo;
    int hi;
};

#define MAXN 64
#define BASE 100            /* values are between -100 and 100 */
#define CELLS 410

/* Brute force: paint the number line with the n old ranges and with x.
   A closed range [lo, hi] covers cells 2 lo .. 2 hi, the odd cells are the
   gaps between whole numbers. Every maximal painted run is one range. */
int insert_range_brute(const struct span a[], int n, struct span x, struct span out[])
{
    int paint[CELLS] = {0}, i, c, k = 0;
    for (i = 0; i < n; i++)
        for (c = 2 * a[i].lo + 2 * BASE; c <= 2 * a[i].hi + 2 * BASE; c++)
            paint[c] = 1;
    for (c = 2 * x.lo + 2 * BASE; c <= 2 * x.hi + 2 * BASE; c++)
        paint[c] = 1;
    for (c = 0; c < CELLS; c++) {
        if (paint[c] && (c == 0 || !paint[c - 1])) {
            out[k].lo = (c - 2 * BASE) / 2;
            out[k].hi = out[k].lo;
            k++;
        }
        if (paint[c])
            out[k - 1].hi = (c - 2 * BASE) / 2;
    }
    return k;
}

int main(void)
{
    struct span a[] = {{1, 2}, {4, 6}, {8, 9}, {11, 14}, {16, 18}};
    struct span x = {5, 12}, y = {7, 7};
    struct span out[MAXN];
    int k, i;
    k = insert_range_brute(a, 5, x, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    printf("---\n");
    k = insert_range_brute(a, 5, y, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    return 0;
}
```

```text output-of="insert_range_brute.c"
[1, 2]
[4, 14]
[16, 18]
---
[1, 2]
[4, 6]
[7, 7]
[8, 9]
[11, 14]
[16, 18]
```

</details>

### The key observation {#lc57-idea}

The ranges are sorted and disjoint, so $x$ cuts the calendar into three consecutive groups.

- **Left:** the ranges that end before $x$ starts, $a[i].hi < x.lo$. They are copied unchanged.
- **Middle:** after the left group, the ranges that start at or before $x$ ends, $a[i].lo \le x.hi$. Each of them overlaps or touches $x$, and $x$ absorbs it by taking the smaller start and the larger end.
- **Right:** all remaining ranges start after $x$ ends. They are copied unchanged.

The answer is the left group, then the grown $x$, then the right group. The middle group is consecutive because the starts increase along the list: once one range starts after $x.hi$, every later range does too. A single index $i$ walks through the three groups from the front to the back, so one pass is enough.

The two tests are strict or not for a reason. A range with $a[i].hi = x.lo$ touches $x$, so the left test must be strict and let that range go to the middle group. A range with $a[i].lo = x.hi$ touches $x$ from the other side, so the middle test uses $\le$. The larger end has to be taken with a comparison, since a swallowed range such as $[8,9]$ must not pull $x.hi$ down. For half-open ranges the left test becomes $a[i].hi \le x.lo$ and the middle test becomes strict.

<Quiz id="q1" />

### The solution in C {#lc57-code}

The function has three loops that share the index $i$. The first loop copies the left group to `out`. The second loop runs while the next range starts at or before the end of $x$, and it grows `x` in place: each `if` is one minimum or maximum. Since `x` is passed by value, the caller's range stays as it was. Then `out[k++] = x` writes the grown range, and the third loop copies the right group. The function returns the number of ranges written, and `out` needs room for $n + 1$ of them. No case for $n = 0$ is needed, because all three loops simply do not run.

The full program inserts $x = [5,12]$ and then $x = [7,7]$ into our calendar and prints both answers.

```c id="lc57-core"
/* a holds n closed ranges sorted by lo; no two of them share a point.
   x is a new range (x.lo <= x.hi). Writes the sorted list with x added
   (x joins every range it overlaps or touches) to out and returns its
   length (at most n + 1). */
int insert_range(const struct span a[], int n,
                 struct span x, struct span out[])
{
    int i = 0, k = 0;
    while (i < n && a[i].hi < x.lo)
        out[k++] = a[i++];
    while (i < n && a[i].lo <= x.hi) {
        if (a[i].lo < x.lo)
            x.lo = a[i].lo;
        if (a[i].hi > x.hi)
            x.hi = a[i].hi;
        i++;
    }
    out[k++] = x;
    while (i < n)
        out[k++] = a[i++];
    return k;
}
```

<details><summary>Full program</summary>

```c title="insert_range.c"
#include <stdio.h>

struct span {
    int lo;
    int hi;
};

#define MAXN 64

/* a holds n closed ranges sorted by lo; no two of them share a point.
   x is a new range (x.lo <= x.hi). Writes the sorted list with x added
   (x joins every range it overlaps or touches) to out and returns its
   length (at most n + 1). */
int insert_range(const struct span a[], int n,
                 struct span x, struct span out[])
{
    int i = 0, k = 0;
    while (i < n && a[i].hi < x.lo)
        out[k++] = a[i++];
    while (i < n && a[i].lo <= x.hi) {
        if (a[i].lo < x.lo)
            x.lo = a[i].lo;
        if (a[i].hi > x.hi)
            x.hi = a[i].hi;
        i++;
    }
    out[k++] = x;
    while (i < n)
        out[k++] = a[i++];
    return k;
}

int main(void)
{
    struct span a[] = {{1, 2}, {4, 6}, {8, 9}, {11, 14}, {16, 18}};
    struct span x = {5, 12}, y = {7, 7};
    struct span out[MAXN];
    int k, i;
    k = insert_range(a, 5, x, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    printf("---\n");
    k = insert_range(a, 5, y, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    return 0;
}
```

</details>

```text id="lc57-out" output-of="insert_range.c"
[1, 2]
[4, 14]
[16, 18]
---
[1, 2]
[4, 6]
[7, 7]
[8, 9]
[11, 14]
[16, 18]
```

<SeeLink src="verify/see/insert_range.c" output="lc57-out" label="Step through this in See" />

### Trace on our example {#lc57-trace}

Both answers above are the output of the program. For the first insert, $x = [5,12]$, the walk goes as follows.

1. $i = 0$, the range $[1,2]$: $2 < 5$, so it ends before $x$ starts and is copied. `out` is $[1,2]$.
2. $i = 1$, the range $[4,6]$: $6 \ge 5$, so the left group is over.
3. The range $[4,6]$ has $4 \le 12$, so it overlaps $x$. The smaller start is 4 and the larger end is 12, so $x$ becomes $[4,12]$.
4. The range $[8,9]$ has $8 \le 12$. It lies inside $x$, and $x$ stays $[4,12]$.
5. The range $[11,14]$ has $11 \le 12$. Its end 14 is larger than 12, so $x$ becomes $[4,14]$.
6. The range $[16,18]$ has $16 > 14$, so the middle group is over. $x = [4,14]$ is written, and the right group is copied, which is the single range $[16,18]$.

The result is $[1,2], [4,14], [16,18]$. For the second insert, $x = [7,7]$, the first loop copies $[1,2]$ and $[4,6]$, and stops at $[8,9]$ because $9 \ge 7$. The second loop does nothing, since $8 > 7$. Then $[7,7]$ is written and the three remaining ranges are copied, giving 6 ranges. The groups are 2 on the left, none in the middle and 3 on the right.

<details><summary>Trace of the run</summary>

```text id="lc57-trace" output-of="insert_range_trace.c"
== first insert
new x = [5,12]
before: i = 0, a[i] = [1,2]: 2 < 5, ends before x starts, copy it, out = [1,2]
before: i = 1, a[i] = [4,6]: 6 >= 5, stop copying
join: i = 1, a[i] = [4,6]: 4 <= 12, overlaps x = [5,12], x becomes [4,12]
join: i = 2, a[i] = [8,9]: 8 <= 12, overlaps x = [4,12], x becomes [4,12]
join: i = 3, a[i] = [11,14]: 11 <= 12, overlaps x = [4,12], x becomes [4,14]
join: i = 4, a[i] = [16,18]: 16 > 14, stop joining
put x = [4,14], out = [1,2] [4,14]
after: i = 4, a[i] = [16,18], copy it, out = [1,2] [4,14] [16,18]
result count 3
== second insert
new x = [7,7]
before: i = 0, a[i] = [1,2]: 2 < 7, ends before x starts, copy it, out = [1,2]
before: i = 1, a[i] = [4,6]: 6 < 7, ends before x starts, copy it, out = [1,2] [4,6]
before: i = 2, a[i] = [8,9]: 9 >= 7, stop copying
join: i = 2, a[i] = [8,9]: 8 > 7, stop joining
put x = [7,7], out = [1,2] [4,6] [7,7]
after: i = 2, a[i] = [8,9], copy it, out = [1,2] [4,6] [7,7] [8,9]
after: i = 3, a[i] = [11,14], copy it, out = [1,2] [4,6] [7,7] [8,9] [11,14]
after: i = 4, a[i] = [16,18], copy it, out = [1,2] [4,6] [7,7] [8,9] [11,14] [16,18]
result count 6
```

</details>

### Cost and edge cases {#lc57-cost}

The index $i$ only moves forward, and every pass of every loop moves it by one, so the three loops together make exactly $n$ passes: each range of the calendar is looked at once. Every pass does a constant amount of work, and one more write puts $x$ into `out`. Our two runs show it: the first copied 1 range, absorbed 3 and copied 1, and the second copied 2, absorbed 0 and copied 3, which is 5 ranges in each run. The time is $O(n)$, and the extra space is $O(1)$ apart from the output array of at most $n + 1$ ranges. The sort-based idea needed $O(n \log n)$. A binary search can find where the middle group starts in $O(\log n)$ steps, yet writing the answer still copies up to $n$ ranges, so the total stays $O(n)$.

Edge cases:

- An empty calendar ($n = 0$): the answer is $[x]$ alone, for example $[3,5]$ alone.
- $x$ before everything, such as $[-5,0]$: the first two loops do nothing, and $x$ is written first. Negative values need no care, because the code only compares.
- $x$ after everything, such as $[20,25]$: the first loop copies the whole calendar and $x$ goes last.
- $x$ touching both neighbours: $[1,3], [4,6]$ with $x = [3,4]$ gives $[1,6]$. With $x = [6,9]$ the answer is $[1,3], [4,9]$, since 6 is shared.
- A gap of one whole number: $x = [3,3]$ in our calendar stays a range of its own, because $[1,2]$ and $[4,6]$ do not contain 3.
- $x$ swallowing everything, as $[-100, 100]$ does, gives one range. $x$ inside one range, as $[-2,3]$ inside $[-10,10]$, gives that range back, because the larger end is taken with a comparison.
- Overflow cannot happen, since no arithmetic is done on the values.

> [!NOTE] Interview corner
> **What to say aloud.** "I first ask whether touching ranges should merge and whether the list is sorted and disjoint. It is, so I do not sort. I copy the ranges that end before $x$ starts, absorb the ranges that start at or before the end of $x$ by taking the smaller start and the larger end, write $x$, and copy the rest. It is one pass, $O(n)$ time."
>
> **Usual follow-ups.** The list is not sorted: append $x$ and use the sort-and-merge pass in $O(n \log n)$. Many inserts into a large calendar: keep the ranges in an ordered set or a balanced search tree and find the place in $O(\log n)$ for each insert. Remove a range from the calendar, which can split one range in two. Do it in place, or count the ranges that $x$ absorbed. Half-open ranges: the left test becomes $\le$ and the middle test becomes strict.
>
> **Classic mistakes.** Writing `a[i].hi <= x.lo` or `a[i].lo < x.hi`, which leaves touching ranges apart. Assigning `x.hi = a[i].hi` instead of taking the larger end, so that a swallowed range shrinks $x$. Forgetting to copy the right group. Writing $x$ after the right group, which breaks the order. Making `out` only $n$ long. Handling $n = 0$ as a special case that is not needed.

<Quiz id="q2" />

## Common parts of two lists {#lc986}

Practise it on LeetCode: 986. Interval List Intersections.

Two people each keep a list of closed ranges $[lo, hi]$ of whole numbers when they are free. Each list is sorted by $lo$, and no two ranges of one list share a point. Report every time when both are free, as a list of closed ranges in increasing order. A range of the first list and a range of the second list contribute their common part when there is one, and a single shared point counts, so $[3,3]$ is a valid answer. Either list may be empty.

Our first person is $a = [2,4], [6,9], [11,13], [15,20]$ with $n = 4$, and the second is $b = [1,3], [4,7], [9,12], [14,16], [18,19]$ with $m = 5$. The answer has 7 ranges: $[2,3], [4,4], [6,7], [9,9], [11,12], [15,16], [18,19]$. The range $[2,4]$ meets $[1,3]$ in $[2,3]$ and meets $[4,7]$ only in the single point 4, so these are two separate answers.

### Brute force {#lc986-brute}

The direct method compares every range of $a$ with every range of $b$. The common part of two closed ranges is $[\max(lo_1, lo_2), \min(hi_1, hi_2)]$ when the larger start is at most the smaller end, and there is none otherwise. With $n$ and $m$ ranges this is $n \cdot m$ pairs, 20 in our example. Two lists of a thousand ranges each give a million pairs, although almost all of them lie far apart. Taking $a$ in the outer loop and $b$ in the inner loop already produces the answers in increasing order.

The program below is a second brute force that does not use the pair test. It paints the number line once for each list, with the same doubled cells as before, and every maximal run painted by both lists is one common part.

<details><summary>Brute force program</summary>

```c title="list_common_brute.c"
#include <stdio.h>

struct span {
    int lo;
    int hi;
};

#define MAXN 64
#define BASE 100            /* values are between -100 and 100 */
#define CELLS 410

/* Brute force: paint the number line once for each list (a closed range
   [lo, hi] covers cells 2 lo .. 2 hi, odd cells are the gaps between whole
   numbers). Every maximal run of cells painted by BOTH lists is one common part. */
int list_common_brute(const struct span a[], int n, const struct span b[], int m, struct span out[])
{
    int pa[CELLS] = {0}, pb[CELLS] = {0}, i, c, k = 0, both, before;
    for (i = 0; i < n; i++)
        for (c = 2 * a[i].lo + 2 * BASE; c <= 2 * a[i].hi + 2 * BASE; c++)
            pa[c] = 1;
    for (i = 0; i < m; i++)
        for (c = 2 * b[i].lo + 2 * BASE; c <= 2 * b[i].hi + 2 * BASE; c++)
            pb[c] = 1;
    for (c = 0; c < CELLS; c++) {
        both = pa[c] && pb[c];
        before = c > 0 && pa[c - 1] && pb[c - 1];
        if (both && !before) {
            out[k].lo = (c - 2 * BASE) / 2;
            out[k].hi = out[k].lo;
            k++;
        }
        if (both)
            out[k - 1].hi = (c - 2 * BASE) / 2;
    }
    return k;
}

int main(void)
{
    struct span a[] = {{2, 4}, {6, 9}, {11, 13}, {15, 20}};
    struct span b[] = {{1, 3}, {4, 7}, {9, 12}, {14, 16}, {18, 19}};
    struct span out[MAXN];
    int k, i;
    k = list_common_brute(a, 4, b, 5, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    return 0;
}
```

```text output-of="list_common_brute.c"
[2, 3]
[4, 4]
[6, 7]
[9, 9]
[11, 12]
[15, 16]
[18, 19]
```

</details>

### The key observation {#lc986-idea}

Both lists are sorted, so two pointers $i$ and $j$ can walk along them. The common part of $a[i]$ and $b[j]$ runs from the later start to the earlier end, provided that start is at most that end. After that one of the two ranges is finished for good: the one that ends first. Suppose $a[i]$ ends first. The next range of $b$ starts after $b[j]$ ends, which is after $a[i]$ ends, so $a[i]$ cannot meet it, and it has already been compared with every earlier range of $b$. The other range may still meet the next range of the first list, so it stays. The pointer of the range that ends first moves on.

Each step moves exactly one pointer, so the walk takes at most $n + m$ steps. When both ranges end at the same point, either pointer may move. The code moves $j$, and the next step compares $a[i]$ with a range of $b$ that starts after the shared end, finds nothing in common, and moves $i$.

<Quiz id="q3" />

### The solution in C {#lc986-code}

The loop runs while both lists still have a range. Inside it, `lo` is the larger of the two starts and `hi` is the smaller of the two ends. The test `lo <= hi` is written with $\le$ because the ranges are closed and a shared point counts. A common part is stored in `out`. The last four lines are the rule from the key observation: if `a[i]` ends before `b[j]`, move `i`, otherwise move `j`. An empty list makes the loop condition false at once, and the function returns 0. The array `out` needs room for $n + m - 1$ ranges, because each step stores at most one.

```c id="lc986-core"
/* a (n ranges) and b (m ranges) are two lists of closed ranges, each sorted
   by lo with no two ranges of one list sharing a point. Writes every common
   part of an a-range and a b-range to out, in order, and returns how many. */
int list_common(const struct span a[], int n,
                const struct span b[], int m,
                struct span out[])
{
    int i = 0, j = 0, k = 0, lo, hi;
    while (i < n && j < m) {
        lo = a[i].lo > b[j].lo ? a[i].lo : b[j].lo;
        hi = a[i].hi < b[j].hi ? a[i].hi : b[j].hi;
        if (lo <= hi) {
            out[k].lo = lo;
            out[k].hi = hi;
            k++;
        }
        if (a[i].hi < b[j].hi)
            i++;
        else
            j++;
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="list_common.c"
#include <stdio.h>

struct span {
    int lo;
    int hi;
};

#define MAXN 64

/* a (n ranges) and b (m ranges) are two lists of closed ranges, each sorted
   by lo with no two ranges of one list sharing a point. Writes every common
   part of an a-range and a b-range to out, in order, and returns how many. */
int list_common(const struct span a[], int n,
                const struct span b[], int m,
                struct span out[])
{
    int i = 0, j = 0, k = 0, lo, hi;
    while (i < n && j < m) {
        lo = a[i].lo > b[j].lo ? a[i].lo : b[j].lo;
        hi = a[i].hi < b[j].hi ? a[i].hi : b[j].hi;
        if (lo <= hi) {
            out[k].lo = lo;
            out[k].hi = hi;
            k++;
        }
        if (a[i].hi < b[j].hi)
            i++;
        else
            j++;
    }
    return k;
}

int main(void)
{
    struct span a[] = {{2, 4}, {6, 9}, {11, 13}, {15, 20}};
    struct span b[] = {{1, 3}, {4, 7}, {9, 12}, {14, 16}, {18, 19}};
    struct span out[MAXN];
    int k, i;
    k = list_common(a, 4, b, 5, out);
    for (i = 0; i < k; i++)
        printf("[%d, %d]\n", out[i].lo, out[i].hi);
    return 0;
}
```

</details>

```text id="lc986-out" output-of="list_common.c"
[2, 3]
[4, 4]
[6, 7]
[9, 9]
[11, 12]
[15, 16]
[18, 19]
```

<SeeLink src="verify/see/list_common.c" output="lc986-out" label="Step through this in See" />

### Trace on our example {#lc986-trace}

The program prints the 7 common parts. The walk on our lists takes 8 steps.

1. $a[0] = [2,4]$ and $b[0] = [1,3]$: the later start is 2 and the earlier end is 3, so $[2,3]$ is stored. $b[0]$ ends first, so $j = 1$.
2. $[2,4]$ and $[4,7]$: the later start is 4 and the earlier end is 4, so $[4,4]$ is stored. $a[0]$ ends first, so $i = 1$.
3. $[6,9]$ and $[4,7]$: the common part is $[6,7]$. $b[1]$ ends first, so $j = 2$.
4. $[6,9]$ and $[9,12]$: the common part is the point $[9,9]$. $a[1]$ ends first, so $i = 2$.
5. $[11,13]$ and $[9,12]$: the common part is $[11,12]$. $b[2]$ ends first, so $j = 3$.
6. $[11,13]$ and $[14,16]$: the later start is 14 and the earlier end is 13, and $14 > 13$, so nothing is stored. $a[2]$ ends first, so $i = 3$.
7. $[15,20]$ and $[14,16]$: the common part is $[15,16]$. $b[3]$ ends first, so $j = 4$.
8. $[15,20]$ and $[18,19]$: the common part is $[18,19]$. $b[4]$ ends first, so $j = 5$, which equals $m$, and the loop ends.

The range $[15,20]$ is never advanced past, because the second list has no range left to meet it. Seven of the eight steps stored a result, and step 6 stored nothing.

<details><summary>Trace of the run</summary>

```text id="lc986-trace" output-of="list_common_trace.c"
i = 0, j = 0, a[i] = [2,4], b[j] = [1,3]: lo = 2, hi = 3, 2 <= 3, common part [2,3], b[j] ends first (or tie), j = 1, out = [2,3]
i = 0, j = 1, a[i] = [2,4], b[j] = [4,7]: lo = 4, hi = 4, 4 <= 4, common part [4,4], a[i] ends first, i = 1, out = [2,3] [4,4]
i = 1, j = 1, a[i] = [6,9], b[j] = [4,7]: lo = 6, hi = 7, 6 <= 7, common part [6,7], b[j] ends first (or tie), j = 2, out = [2,3] [4,4] [6,7]
i = 1, j = 2, a[i] = [6,9], b[j] = [9,12]: lo = 9, hi = 9, 9 <= 9, common part [9,9], a[i] ends first, i = 2, out = [2,3] [4,4] [6,7] [9,9]
i = 2, j = 2, a[i] = [11,13], b[j] = [9,12]: lo = 11, hi = 12, 11 <= 12, common part [11,12], b[j] ends first (or tie), j = 3, out = [2,3] [4,4] [6,7] [9,9] [11,12]
i = 2, j = 3, a[i] = [11,13], b[j] = [14,16]: lo = 14, hi = 13, 14 > 13, nothing common, a[i] ends first, i = 3, out = [2,3] [4,4] [6,7] [9,9] [11,12]
i = 3, j = 3, a[i] = [15,20], b[j] = [14,16]: lo = 15, hi = 16, 15 <= 16, common part [15,16], b[j] ends first (or tie), j = 4, out = [2,3] [4,4] [6,7] [9,9] [11,12] [15,16]
i = 3, j = 4, a[i] = [15,20], b[j] = [18,19]: lo = 18, hi = 19, 18 <= 19, common part [18,19], b[j] ends first (or tie), j = 5, out = [2,3] [4,4] [6,7] [9,9] [11,12] [15,16] [18,19]
common count 7
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc986-cost}

Every step adds 1 to $i + j$, and the loop stops as soon as $i = n$ or $j = m$, which happens at the latest when $i + j = n + m - 1$ has been reached. So there are at most $n + m - 1$ steps: 8 for our lists, which is the number in the trace. Each step does a constant amount of work. The time is $O(n + m)$, against $n \cdot m$ pairs for the brute force, and 8 steps compare with 20 pairs. Each step stores at most one range, so the output has at most $n + m - 1$ ranges (7 in our example), and the extra space is $O(1)$ apart from the output.

Edge cases:

- An empty list: the loop does not start and the answer is empty.
- One shared point: $[1,3]$ and $[3,5]$ give $[3,3]$. With `lo < hi` the answer would be empty.
- No common part: $[1,3], [5,8]$ against $[4,4]$ gives an empty answer.
- One range of $a$ containing several ranges of $b$: $[-10,10]$ against $[-3,-1], [0,5]$ gives both ranges of $b$, because $a[0]$ ends last and so stays put while $j$ moves.
- Identical lists give the same list back.
- Negative values need no care, and there is no overflow, since the code only compares.

> [!NOTE] Interview corner
> **What to say aloud.** "Both lists are sorted and disjoint, so I use two pointers. The common part of the two current ranges runs from the larger start to the smaller end, and it counts when that start is at most that end. The range that ends first cannot meet anything later, so I advance its pointer. Each step moves one pointer, so the time is $O(n + m)$."
>
> **Usual follow-ups.** The lists are not sorted: sort each first. Many lists: fold them pairwise, or keep the current range of every list in a min-heap keyed by end, for $O(N \log k)$ with $N$ ranges in $k$ lists. The union of two lists: merge both and join the touching ranges. The times when exactly one person is free. Half-open ranges: use a strict comparison in the test.
>
> **Classic mistakes.** Advancing both pointers at every step, which skips a range that still meets the next one. Advancing the pointer with the smaller start instead of the smaller end. Using `lo < hi` for closed ranges, which loses the answers $[4,4]$ and $[9,9]$ of our example. Making `out` too small. Computing `hi - lo` and testing the sign after using it, instead of testing first.

<Quiz id="q5" />

## What the two problems share {#sorted-lists}

Both problems use a sorted, disjoint list to avoid a sort and to look only at the front of each list. Inserting a range cuts the list into the ranges before it, the ranges it absorbs and the ranges after it, and one index walks through all three. Intersecting two lists compares the current pair of ranges and moves past the one that ends first. In both cases the test uses $\le$ for closed ranges, so that touching ranges and single shared points are not lost, and in both cases the time is linear in the size of the input.

As a last exercise, write `remove_range(a, n, x, out)`, which deletes the points of $x$ from a calendar. A range that contains $x$ strictly inside it splits into two ranges. Check it against the painting method.
