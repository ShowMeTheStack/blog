---
title: "Segment and Fenwick Trees 1: Closest Value with an Index Gap"
slug: "segment-and-fenwick-trees-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the smallest difference between two array values whose positions are at least x apart. One scan with a Fenwick tree of counts over value ranks answers it in O(n log n) time."
tags: [data-structures, algorithms, interview-problems, segment-and-fenwick-trees, c]
series: "Data Structures and Algorithms"
series_order: 111
teaches: [lc2817-minimum-absolute-difference-between-elements-with-constraint]
mentions: [range-query-problem, segment-tree, segment-tree-build-query-update, lazy-propagation]
prerequisites: [segment-trees-and-fenwick-trees]
merged_from: []
---

A [Fenwick tree](/segment-trees-and-fenwick-trees#fenwick-tree) keeps one count per slot and answers "how many so far?" in $O(\log n)$ steps. Its update walks upward from a slot by adding the lowest set bit, `r += r & -r`, and its prefix query walks downward by removing that bit, `r -= r & -r`. The [chapter on the structure](/segment-trees-and-fenwick-trees#fenwick-update) used it to count smaller values. This chapter uses a second skill of the same tree: finding the k-th smallest of the stored values, which gives the neighbours of any value in sorted order.

There is one problem here, a medium-difficulty one: the closest pair of values under a restriction on their positions.

## How to recognise this pattern {#recognise}

The pattern appears when a question has these signs.

1. It asks about elements before or after a position, and the answer depends on their values: the closest, the number that are smaller, the number that are greater.
2. The set of candidates grows or slides as you scan from left to right.
3. The array has up to 100000 elements, so checking every pair is too slow.
4. The data changes during the scan (one element is inserted, then a query follows), or the answer needs counts grouped by value.

The method in one line: scan the positions, keep a tree indexed by value (compressed to ranks) that holds the elements already allowed, and ask the tree for a count or for a neighbour.

Two similar-looking cases need less. A fixed array with only static range sums is handled by a prefix-sum array, and a sorted array with two ends to compare is handled by two pointers. The Fenwick tree pays off when elements are inserted while the questions are being asked.

<Quiz id="q1" />

## Closest value at least x away {#lc2817}

Practise it on LeetCode: 2817. Minimum Absolute Difference Between Elements With Constraint.

An array `a` has $n$ integers, and $x \ge 0$ is a given gap. Choose two positions $i$ and $j$ whose distance $|i - j|$ is at least $x$, and look at the difference $|a[i] - a[j]|$ of the two values. Report the smallest difference over all allowed pairs, or $-1$ if no pair is allowed. When $x = 0$ a position may pair with itself, so the answer is then 0. The array may hold up to 100000 values between $-10^9$ and $10^9$.

Our example is $a = [10, 4, 17, 9, 13, 6]$ with $x = 2$. Positions 0 and 1 are too close to be paired, and so are 1 and 2, and every other neighbouring pair. The values 9 and 13 differ by 4 and sit next to each other, which is not allowed. The closest values in the whole array are 4 and 6 (difference 2), and their positions 1 and 5 are far enough apart, but 10 and 9 do better: they sit at positions 0 and 3, three places apart, and differ by 1. The answer is 1.

### Brute force {#lc2817-brute}

Try every pair of positions $i \le j$ with $j - i \ge x$ and keep the smallest difference. For $i$ the inner loop visits $n - i - x$ positions, so the number of pairs is $1 + 2 + \dots + (n - x) = (n-x)(n-x+1)/2$. For our array that is 10 pairs. For $n = 100000$ and $x = 2$ it is about 5 billion differences, which takes tens of seconds in C. The program below, the brute force, prints the same answer 1 on our example.

<details><summary>Brute force program</summary>

```c title="closest_far_brute.c"
#include <stdio.h>

/* Same question as closest_far, the slow way:
   try every pair i <= j with j - i >= x. */
int closest_far_brute(const int a[], int n, int x)
{
    int i, j, d, best = -1;
    for (i = 0; i < n; i++)
        for (j = i + x; j < n; j++) {
            d = a[i] - a[j];
            if (d < 0)
                d = -d;
            if (best < 0 || d < best)
                best = d;
        }
    return best;
}

int main(void)
{
    int a[] = {10, 4, 17, 9, 13, 6};
    printf("smallest difference %d\n",
           closest_far_brute(a, 6, 2));
    return 0;
}
```

```text output-of="closest_far_brute.c"
smallest difference 1
```

</details>

### The key observation {#lc2817-idea}

Stand at position $j$. The partners allowed for $j$ on its left are the positions $0$ to $j - x$. (Pairs are counted once with the later position as $j$, so it is enough to look left.) Among the values at those positions, the one closest to $a[j]$ is either the largest value that is at most $a[j]$ (the predecessor) or the smallest value that is above $a[j]$ (the successor). Any other allowed value is farther from $a[j]$ than one of these two, because it lies beyond them on the number line.

The set of allowed values only grows. When $j$ moves one step right, the position $j - x + 1$ becomes far enough, and nobody that was allowed becomes forbidden. So the scan starts at $j = x$ and, before it looks at $a[j]$, inserts $a[j - x]$ into the set. Then it asks the set for the predecessor and the successor of $a[j]$.

A Fenwick tree can serve as the set if it is indexed by value. Values are large and can be negative, so they are first compressed: sort the distinct values, and give each one its rank from 1 to $m$. Our array has the sorted distinct values 4, 6, 9, 10, 13, 17, so the ranks of the six elements are 4, 1, 6, 3, 5, 2. The tree holds one count per rank. Two queries give the neighbours.

1. `prefix(r)` is the number $c$ of allowed values with rank at most $r$. For the rank $r$ of $a[j]$, the predecessor exists when $c > 0$, and it is the $c$-th smallest allowed value. Equal values count as predecessors, so a repeated value gives the difference 0.
2. The successor exists when $c$ is smaller than the size of the set, and it is the $(c+1)$-th smallest.

To find the $k$-th smallest, `kth(k)` descends the tree from the largest power of two $t$ not above $m$. At each step it tries to jump forward by `step` positions. The jump is taken when the slot `bit[pos + step]` covers fewer than $k$ values, and then $k$ shrinks by the count that was skipped. Take the tree after the first two insertions of our trace, which holds ranks 1 and 4, so $m = 6$, $t = 4$, and the slots are `bit[1]` = 1, `bit[2]` = 1, `bit[3]` = 0, `bit[4]` = 2. Calling `kth(2)` goes like this. Step 4: `bit[4]` is 2, which is not below 2, so there is no jump. Step 2: `bit[2]` is 1, which is below 2, so the position becomes 2 and $k$ becomes 1. Step 1: `bit[3]` is 0, which is below 1, so the position becomes 3 and $k$ stays 1. The answer is rank $3 + 1 = 4$, the value 10, the second smallest of the set.

<Quiz id="q2" />

### The solution in C {#lc2817-code}

The full program below has four helpers and the function `closest_far`. `compress` sorts a copy of the array, removes duplicates into `s`, finds each rank by [binary search](/binary-search) into `rk`, and empties the tree. `add` goes up the tree, `prefix` goes down, and `kth` is the descent just described. The function itself is the part shown here.

The lines of the function do the following. If `x >= n` no pair exists, so it returns $-1$ at once. The loop starts at `j = x`, the first position that has a partner. The call `add(rk[j - x])` makes `a[j - x]` allowed. Then `c = prefix(rk[j])` counts the allowed values that are at most `a[j]`. If `c > 0` the predecessor is `s[kth(c) - 1]`, where the minus 1 appears because ranks start at 1 and the array `s` starts at 0. If `c` is smaller than `j - x + 1`, the number of values in the tree, the successor is `s[kth(c + 1) - 1]`. Each candidate updates `best`, which starts at $-1$ and means "no pair yet".

```c id="lc2817-core"
/* Smallest |a[i] - a[j]| over all i, j with
   |i - j| >= x (x >= 0; i = j counts when x = 0).
   Returns -1 if no such pair. |a[i]| <= 10^9. */
int closest_far(const int a[], int n, int x)
{
    int j, c, d, best = -1;
    if (x >= n)
        return -1;
    compress(a, n);
    for (j = x; j < n; j++) {
        add(rk[j - x]);
        c = prefix(rk[j]);
        if (c > 0) {
            d = a[j] - s[kth(c) - 1];
            if (best < 0 || d < best)
                best = d;
        }
        if (c < j - x + 1) {
            d = s[kth(c + 1) - 1] - a[j];
            if (best < 0 || d < best)
                best = d;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="closest_far.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 100000

static int s[MAXN], rk[MAXN], bit[MAXN + 1];
static int m, top;

static int cmp_int(const void *p, const void *q)
{
    int u = *(const int *)p, v = *(const int *)q;
    return (u > v) - (u < v);
}

/* s[0..m-1] = sorted distinct values of a,
   rk[i] = rank (1..m) of a[i], tree emptied */
static void compress(const int a[], int n)
{
    int i, lo, hi, mid;
    for (i = 0; i < n; i++)
        s[i] = a[i];
    qsort(s, (size_t)n, sizeof s[0], cmp_int);
    m = 0;
    for (i = 0; i < n; i++)
        if (m == 0 || s[m - 1] != s[i])
            s[m++] = s[i];
    for (i = 0; i < n; i++) {
        lo = 0;
        hi = m - 1;
        while (lo < hi) {
            mid = (lo + hi) / 2;
            if (s[mid] < a[i])
                lo = mid + 1;
            else
                hi = mid;
        }
        rk[i] = lo + 1;
    }
    for (i = 0; i <= m; i++)
        bit[i] = 0;
    top = 1;
    while (top * 2 <= m)
        top *= 2;
}

/* one more value of rank r */
static void add(int r)
{
    while (r <= m) {
        bit[r]++;
        r += r & -r;
    }
}

/* how many have rank <= r */
static int prefix(int r)
{
    int c = 0;
    while (r > 0) {
        c += bit[r];
        r -= r & -r;
    }
    return c;
}

/* rank of the k-th smallest */
static int kth(int k)
{
    int pos = 0, step;
    for (step = top; step > 0; step /= 2)
        if (pos + step <= m && bit[pos + step] < k) {
            pos += step;
            k -= bit[pos];
        }
    return pos + 1;
}

/* Smallest |a[i] - a[j]| over all i, j with
   |i - j| >= x (x >= 0; i = j counts when x = 0).
   Returns -1 if no such pair. |a[i]| <= 10^9. */
int closest_far(const int a[], int n, int x)
{
    int j, c, d, best = -1;
    if (x >= n)
        return -1;
    compress(a, n);
    for (j = x; j < n; j++) {
        add(rk[j - x]);
        c = prefix(rk[j]);
        if (c > 0) {
            d = a[j] - s[kth(c) - 1];
            if (best < 0 || d < best)
                best = d;
        }
        if (c < j - x + 1) {
            d = s[kth(c + 1) - 1] - a[j];
            if (best < 0 || d < best)
                best = d;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {10, 4, 17, 9, 13, 6};
    printf("smallest difference %d\n",
           closest_far(a, 6, 2));
    return 0;
}
```

</details>

```text id="lc2817-out" output-of="closest_far.c"
smallest difference 1
```

<SeeLink src="verify/see/closest_far.c" output="lc2817-out" label="Step through this in See" />

### Trace on our example {#lc2817-trace}

The trace prints the same steps with the same helpers. First the sorted distinct values and the ranks are shown, as in the observation above. Then each round $j$ inserts one value, and the line "tree counts by rank" lists the six counts.

- At $j = 2$ the value 10 (rank 4) enters. The current element is 17, and one allowed value is at most 17, so $c = 1$. The predecessor is 10 with difference 7. The set has size 1, so no successor exists. The best is 7.
- At $j = 3$ the value 4 (rank 1) enters, and the set is $\{4, 10\}$. The current element is 9, and only 4 is at most 9, so $c = 1$. The predecessor is 4 with difference 5. The successor is the second smallest value, 10, with difference 1. The best drops to 1. This is the `kth(2)` call worked out above.
- At $j = 4$ the value 17 (rank 6) enters. The current element is 13, and $c = 2$. The predecessor is 10 (difference 3) and the successor is 17 (difference 4). The best stays 1.
- At $j = 5$ the value 9 (rank 3) enters, and the set is $\{4, 9, 10, 17\}$. The current element is 6 and $c = 1$. The predecessor is 4 (difference 2) and the successor is 9 (difference 3). The best stays 1.

The final line, "answer 1", agrees with `closest_far`, and the pair behind it is (10, 9), found in the round $j = 3$.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc2817-trace" output-of="closest_far_trace.c"
sorted distinct values: 4 6 9 10 13 17
ranks: 4 1 6 3 5 2
j = 2, a[j] = 17, insert a[0] = 10 (rank 4)
   tree counts by rank: 0 0 0 1 0 0
   c = 1 values <= 17, set size 1
   below: 10 (rank 4), d = 7
   above: none
   best = 7
j = 3, a[j] = 9, insert a[1] = 4 (rank 1)
   tree counts by rank: 1 0 0 1 0 0
   c = 1 values <= 9, set size 2
   below: 4 (rank 1), d = 5
   above: 10 (rank 4), d = 1
   best = 1
j = 4, a[j] = 13, insert a[2] = 17 (rank 6)
   tree counts by rank: 1 0 0 1 0 1
   c = 2 values <= 13, set size 3
   below: 10 (rank 4), d = 3
   above: 17 (rank 6), d = 4
   best = 1
j = 5, a[j] = 6, insert a[3] = 9 (rank 3)
   tree counts by rank: 1 0 1 1 0 1
   c = 1 values <= 6, set size 4
   below: 4 (rank 1), d = 2
   above: 9 (rank 3), d = 3
   best = 1
answer 1 (closest_far says 1)
```

</details>

### Cost and edge cases {#lc2817-cost}

**Time.** `compress` sorts, which takes $O(n \log n)$, and runs $n$ binary searches of $O(\log n)$ each, so it costs $O(n \log n)$ in total. The loop runs $n - x$ times. Each round makes one `add`, one `prefix` and up to two `kth` calls, and each of these four walks at most about $\log_2 m + 1$ steps, because every step of `add` and `prefix` clears or moves past one bit of an index of at most 17 bits, and `kth` halves its step 17 times. For $m = 100000$ that is at most 17 steps. The loop therefore performs about $100000 \times 17 \times 4$, roughly 7 million steps, against 5 billion for the brute force. The total is $O(n \log n)$.

**Space.** The arrays `s`, `rk` and `bit` each hold at most $n$ entries, so the space is $O(n)$.

**Edge cases.**

- With $x = 0$ the answer is always 0, because a position pairs with itself. The loop inserts `a[j]` before querying it, so the predecessor is `a[j]` itself and the difference is 0.
- With $x \ge n$ no pair exists, and the early return gives $-1$. This includes the empty array.
- With all values equal, for example 7, 7, 7, 7 and $x = 2$, the predecessor is an equal value and the answer is 0. This is why the predecessor uses "at most" and not "below".
- Negative values are handled by compression, since only the ranks index the tree. For $[-5, 3, 9]$ and $x = 2$ the only pair is $(-5, 9)$, which gives 14.
- At the extremes of the allowed range, a difference can reach $2 \times 10^9$. That still fits in an `int`, whose largest value is 2147483647.

> [!NOTE] Interview corner
> **Say aloud.** First, the brute force checks every pair with $j - i \ge x$, which is $O(n^2)$. Second, for a fixed $j$ the allowed partners are the prefix up to $j - x$, and only the predecessor and the successor of $a[j]$ in value order can be closest. Third, the allowed values go into an ordered structure; in C I build one from a Fenwick tree over compressed ranks, with `kth` to find neighbours, which gives $O(n \log n)$. In C++ or Java a balanced tree set does the same job directly.
>
> **Follow-ups.** What if the values arrive as a stream and $n$ is not known in advance? Then compression cannot be done up front, and a balanced search tree is the natural set. Can sorting alone give $O(n)$ afterwards? Sorting costs $O(n \log n)$ already, and the position condition still has to be checked, so the tree approach is the standard answer. What if the task asked for the $k$-th closest value instead of the closest? The same tree answers it by looking at ranks around $c$. How would a segment tree do it? It stores the minimum or maximum per range of values and searches for the nearest one, and it also handles queries a Fenwick tree cannot, such as the minimum over an arbitrary range; for this problem counts are enough.
>
> **Classic mistakes.** Inserting `a[j + x]` or inserting in the wrong order. Using "below" for the predecessor, which loses the difference 0 on equal values. Mixing the 1-based ranks with the 0-based array `s`. Forgetting the answer $-1$ when $x \ge n$. Checking only the neighbours in position, since the closest value is often far away in position.

<Quiz id="q4" />

## What the scan taught {#closing}

The solution has three parts that carry over to similar problems. The scan fixes a moving boundary, here $j - x$, and the elements behind it form a set that only grows. The values are compressed to ranks so that a tree indexed by value can hold them. The tree then answers the order questions, "how many are at most this value" and "which is the $k$-th smallest", in $O(\log n)$ steps each.

Try the problem again with $x = 0$ and with $x = 5$ on our array, and predict each answer before you run it.

<Quiz id="q5" />
