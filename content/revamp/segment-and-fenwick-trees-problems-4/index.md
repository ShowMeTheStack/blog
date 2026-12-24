---
title: "Segment and Fenwick Trees, Round 2, 4: Skyline from Rectangles"
slug: "segment-and-fenwick-trees-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Computes the outline of a row of overlapping rectangular buildings in O(n log n) time. The wall coordinates are compressed, each building raises a range of a segment tree to at least its height, and one walk down the tree reads every height."
tags: [data-structures, algorithms, interview-problems, segment-and-fenwick-trees, c]
series: "Data Structures and Algorithms"
series_order: 271
teaches: [lc218-the-skyline-problem]
mentions: [range-query-problem]
prerequisites: [segment-trees-and-fenwick-trees, intervals-and-sweep-line, segment-and-fenwick-trees-problems-3]
merged_from: []
---

A [segment tree](/segment-trees-and-fenwick-trees#segment-tree) gives every node the answer for one range of an array, so a range query or a point update touches about four nodes per level and costs $O(\log n)$. A [Fenwick tree](/segment-trees-and-fenwick-trees#fenwick-tree) does the same job for sums with a single array and the lowest-set-bit trick, but it works only when the operation can be undone by subtraction. [Lazy propagation](/segment-trees-and-fenwick-trees#lazy-propagation) lets a segment tree change whole ranges at once, and the [previous chapter](/segment-and-fenwick-trees-problems-3) used a tree to answer questions about blocks placed on a line.

This chapter has one problem, the hardest of the pattern: computing the outline of a row of overlapping buildings. It needs a segment tree whose tags say "this whole range is at least this tall", and these tags are never pushed down to the children. The chapter starts with the signs that point to this family of problems, and then goes from brute force to the solution, a trace, the cost and the edge cases.

## How to recognise this pattern {#recognise}

Four signals point to a tree over ranges.

- Many questions about a range of positions, such as the sum, minimum or maximum of positions $l$ to $r$, arrive mixed with changes to the array. If the array never changes, prefix sums or a sparse table are enough.
- For every position the answer is the best value among all ranges that cover it. This is a range update followed by point reads, for example "raise everything from here to there to at least this value".
- The question asks, for each element, how many earlier elements are larger or smaller. A Fenwick tree indexed by the rank of the values counts them in $O(\log n)$ per element.
- The coordinates are huge, but only a few of them matter. Sorting the distinct interesting values and replacing each by its rank (coordinate compression) makes the tree small.

The reasoning to say aloud is short. A plain array makes the range operation cost $O(n)$. If asking and changing must both cost $O(\log n)$, keep the answer for every range in a tree where each node owns one range. A Fenwick tree does this for sums, and a segment tree accepts any rule for combining answers, including maximum, minimum and "raise to at least".

Other tools fit neighbouring questions. A sorted array with a monotone question calls for binary search or two pointers, and the $k$ largest items so far call for a heap. A sweep over sorted events with a set of active items, as in [intervals and sweep line](/intervals-and-sweep-line#active-heap), is the other classic way to solve this chapter's problem.

## The outline of a row of buildings {#lc218}

Practise it on LeetCode: 218. The Skyline Problem.

There are $n$ buildings in a row, seen from the front. Building $k$ covers the ground from $x = l_k$ up to but not including $x = r_k$, where $l_k < r_k$, and its flat roof has height $h_k \ge 1$. Buildings may overlap, touch, stand inside one another or leave gaps. The outline is the top edge of the whole picture seen as one shape. Report it as the list of points $(x, \text{height})$ where the outline changes to a new height, from left to right. The first point is the left wall of the leftmost building, a point of height 0 is where the outline falls back to the ground, two neighbouring points never have the same height, and the last point is always the rightmost wall at height 0. With no buildings the list is empty.

Our example has five buildings. Written as from, to and height they are 1 to 6 at height 4, 2 to 4 at height 7, 5 to 10 at height 5, 8 to 12 at height 9, and 14 to 17 at height 3. The outline is

(1,4) (2,7) (4,4) (5,5) (8,9) (12,0) (14,3) (17,0)

The thin tall building from 2 to 4 sticks out of the first one. At $x = 6$ the first building has ended, because its right end is excluded, but the third building already stands there at height 5. The height has been 5 since $x = 5$, so there is no point at 6. From 12 to 14 there is a gap, so the outline drops to the ground at 12 and rises again at 14, and the last building ends at 17.

### Brute force {#lc218-brute}

The direct method looks at every whole $x$ from the leftmost wall to the rightmost wall. For each $x$ it asks every building whether it covers $x$, keeps the largest height among the answers, and writes a point whenever that largest height differs from the previous one. For our picture, 16 wide with 5 buildings, this is 80 questions. In general the cost is $O(W \cdot n)$ for a picture of width $W$, which is hopeless when coordinates reach a billion.

The height can only change at a wall, the left or right end of some building. It is therefore enough to sort the walls and ask every building at each wall. Our example has 10 walls, so this is 50 questions. The cost is $O(n^2)$ after the sort. That is polynomial, but for $n = 10{,}000$ buildings it is 20,000 walls times 10,000 buildings, which makes 200 million questions. The tree solution below needs $O(n \log n)$ work. Both brute force programs are in the box and print the same outline.

<Quiz id="q1" />

<details><summary>Brute force program</summary>

```c title="skyline_brute.c"
#include <stdio.h>

#define MAXN 64   /* at most MAXN buildings */

/* Brute force 1: look at every whole x from the leftmost wall to the rightmost
   wall and ask every building how tall it is there. O(W * n) with W the width,
   so only small coordinates. */
int skyline_brute(const int l[], const int r[], const int h[], int n, int px[], int ph[])
{
    int x, k, top, cur = 0, cnt = 0, lo, hi;
    if (n == 0)
        return 0;
    lo = l[0];
    hi = r[0];
    for (k = 1; k < n; k++) {
        if (l[k] < lo)
            lo = l[k];
        if (r[k] > hi)
            hi = r[k];
    }
    for (x = lo; x < hi; x++) {
        top = 0;
        for (k = 0; k < n; k++)
            if (l[k] <= x && x < r[k] && h[k] > top)
                top = h[k];
        if (top != cur) {
            px[cnt] = x;
            ph[cnt] = top;
            cnt++;
            cur = top;
        }
    }
    px[cnt] = hi;
    ph[cnt] = 0;
    return cnt + 1;
}

/* Brute force 2, for wide coordinates: the height can only change at a wall, so
   ask every building at every wall (sorting the walls with a plain insertion
   sort). O(n^2) for the asking. */
int skyline_brute_walls(const int l[], const int r[], const int h[], int n, int px[], int ph[])
{
    int w[2 * MAXN], m = 0, i, j, k, v, top, cur = 0, cnt = 0;
    if (n == 0)
        return 0;
    for (k = 0; k < n; k++) {
        w[m++] = l[k];
        w[m++] = r[k];
    }
    for (i = 1; i < m; i++) {
        v = w[i];
        for (j = i - 1; j >= 0 && w[j] > v; j--)
            w[j + 1] = w[j];
        w[j + 1] = v;
    }
    for (i = 0; i < m; i++) {
        if (i > 0 && w[i] == w[i - 1])
            continue;
        top = 0;
        for (k = 0; k < n; k++)
            if (l[k] <= w[i] && w[i] < r[k] && h[k] > top)
                top = h[k];
        if (top != cur) {
            px[cnt] = w[i];
            ph[cnt] = top;
            cnt++;
            cur = top;
        }
    }
    return cnt;
}

int main(void)
{
    int l[] = {1, 2, 5, 8, 14};
    int r[] = {6, 4, 10, 12, 17};
    int h[] = {4, 7, 5, 9, 3};
    int px[2 * MAXN], ph[2 * MAXN], cnt, i;
    cnt = skyline_brute(l, r, h, 5, px, ph);
    printf("outline:");
    for (i = 0; i < cnt; i++)
        printf(" (%d,%d)", px[i], ph[i]);
    printf("\n");
    cnt = skyline_brute_walls(l, r, h, 5, px, ph);
    printf("by walls:");
    for (i = 0; i < cnt; i++)
        printf(" (%d,%d)", px[i], ph[i]);
    printf("\n");
    return 0;
}
```

```text output-of="skyline_brute.c"
outline: (1,4) (2,7) (4,4) (5,5) (8,9) (12,0) (14,3) (17,0)
by walls: (1,4) (2,7) (4,4) (5,5) (8,9) (12,0) (14,3) (17,0)
```

</details>

### The key observation {#lc218-idea}

The first observation is that only the walls matter. Between two neighbouring walls nothing changes, so the line breaks into flat segments. Sort the distinct walls as $xs[0] < xs[1] < \dots$, and let segment $k$ be the stretch from $xs[k]$ to $xs[k+1]$. The example has the 10 distinct walls 1, 2, 4, 5, 6, 8, 10, 12, 14 and 17, which give 9 segments numbered 0 to 8. With $n$ buildings there are at most $2n - 1$ segments, however large the coordinates are. A building from $l$ to $r$ covers the segments from the rank of $l$ to the rank of $r$ minus one, because its right wall is excluded. The building from 5 to 10 has ranks 3 and 6 (counting from 0), so it covers segments 3, 4 and 5.

The second observation is that the height of a segment is the largest height among the buildings covering it. Each building therefore gives the order "raise segments $a$ to $b - 1$ to at least $h$", and when all orders are done, the height of a segment is the largest raise it received. This is a range update that takes a maximum, followed by point reads.

A segment tree performs the range update in $O(\log n)$ without lazy propagation. Each node owns a range of segments. A range of segments splits into $O(\log n)$ nodes whose ranges fill it exactly. The raise is stored as a tag at those nodes only, the larger tag is kept if a node is raised twice, and nothing is ever pushed down. The height of a segment is the largest tag on the path from the root to its leaf. This is correct because raises of the form "at least" commute: the result of raising to 4 and then to 7 equals the result of raising to 7 and then to 4. The largest tag on the path is then exactly the largest of all raises whose range contains that leaf. To read every segment at once, one walk down the tree carries the largest tag met so far and writes it into each leaf.

A Fenwick tree does not fit. It stores sums, which can be undone by subtraction, whereas a maximum cannot be undone, and the update here is on a range. A segment tree can combine answers with any rule.

<Quiz id="q2" />

### The solution in C {#lc218-code}

Three helper functions carry the idea, and the full program with `cmp_int` and `index_of` is in the box below. The first is `raise_to`. A node covers the segments `nl` to `nr - 1`, a half-open range just like a building, and `raise_to` raises the segments `l` to `r - 1` to at least `h`. The nodes are numbered like a heap: the root has the number 1, and the children of the node numbered `node` are `2 * node` and `2 * node + 1`. Each node keeps its tag in the array slot with its number. A tag can be 0, which means that no building has raised the node yet.

```c id="lc218-raise"
/* Segment k of the line is the stretch xs[k] to xs[k+1]. The node covers
   segments nl to nr - 1. Raises every segment of l to r - 1 to at least h. */
static void raise_to(int tag[], int node, int nl,
                     int nr, int l, int r, int h)
{
    int mid;
    if (r <= nl || nr <= l)
        return;
    if (l <= nl && nr <= r) {
        if (h > tag[node])
            tag[node] = h;
        return;
    }
    mid = (nl + nr) / 2;
    raise_to(tag, 2 * node, nl, mid, l, r, h);
    raise_to(tag, 2 * node + 1, mid, nr, l, r, h);
}
```

There are three cases. When the node and the range share no segment, the first test returns at once. When the node lies completely inside the range, the second test keeps the larger of the old tag and `h`, and stops without visiting the children. Otherwise the node is partly inside, so it splits at `mid` and both children are tried.

The second helper reads all heights in one walk. The parameter `up` is the largest tag met on the way down. Each node first raises `up` to its own tag if that is larger. A node with `nr - nl == 1` is a leaf and stores `up` as the height of its segment. Every other node passes the same `up` to both children.

```c id="lc218-read"
/* Walks down carrying the biggest tag met so far; a leaf stores it. */
static void read_heights(const int tag[], int node,
                         int nl, int nr, int up,
                         int ht[])
{
    int mid;
    if (tag[node] > up)
        up = tag[node];
    if (nr - nl == 1) {
        ht[nl] = up;
        return;
    }
    mid = (nl + nr) / 2;
    read_heights(tag, 2 * node, nl, mid, up, ht);
    read_heights(tag, 2 * node + 1, mid, nr, up, ht);
}
```

The function `skyline` ties everything together. Its first half prepares the walls. The array `xs` receives the 2n walls and `ht` will hold one height per segment. The array `tag` has `8 * MAXN` slots, which is enough for the nodes of a tree over at most $2 \cdot \text{MAXN} - 1$ segments, because this numbering of nodes needs fewer than four slots per segment. After the walls are sorted with `qsort`, the loop with `i` and `k` keeps a wall only when it differs from the last kept one, and `m` becomes the number of distinct walls.

```c id="lc218-core"
/* Building k stands on l[k] to r[k] (l < r) with a flat roof of height h[k] >= 1.
   Stores the outline as points (px, ph): where it changes height, left to
   right, ending with the height 0 at the right end. Returns the number of points. */
int skyline(const int l[], const int r[],
            const int h[], int n,
            int px[], int ph[])
{
    int xs[2 * MAXN], ht[2 * MAXN];
    int tag[8 * MAXN] = {0};
    int m = 0, k, i, a, b, cnt = 0, cur = 0;
    if (n == 0)
        return 0;
    for (k = 0; k < n; k++) {
        xs[m++] = l[k];
        xs[m++] = r[k];
    }
    qsort(xs, (size_t)m, sizeof xs[0], cmp_int);
    for (i = 1, k = 1; i < m; i++)
        if (xs[i] != xs[k - 1])
            xs[k++] = xs[i];
    m = k;
```

The second half turns buildings into raises and the heights into points. The function `index_of` is a lower-bound binary search: it returns the first position whose wall is at least `x`, and since every wall is in `xs`, that position is the rank of the wall. Each building then raises the segments `a` to `b - 1`. One call of `read_heights` fills `ht`. The final loop walks over the segments from the left. The variable `cur` is the last height written, starting at 0, and a point is written only when the height of the segment differs from it. The last wall always receives height 0, and the function returns the number of points.

```c id="lc218-core-2"
    for (k = 0; k < n; k++) {
        a = index_of(xs, m, l[k]);
        b = index_of(xs, m, r[k]);
        raise_to(tag, 1, 0, m - 1, a, b, h[k]);
    }
    read_heights(tag, 1, 0, m - 1, 0, ht);
    for (i = 0; i < m - 1; i++)
        if (ht[i] != cur) {
            px[cnt] = xs[i];
            ph[cnt] = ht[i];
            cnt++;
            cur = ht[i];
        }
    px[cnt] = xs[m - 1];
    ph[cnt] = 0;
    return cnt + 1;
}
```

<details><summary>Full program</summary>

```c title="skyline.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 64   /* at most MAXN buildings */

static int cmp_int(const void *x, const void *y)
{
    int p = *(const int *)x, q = *(const int *)y;
    return (p > q) - (p < q);
}

/* Segment k of the line is the stretch xs[k] to xs[k+1]. The node covers
   segments nl to nr - 1. Raises every segment of l to r - 1 to at least h. */
static void raise_to(int tag[], int node, int nl,
                     int nr, int l, int r, int h)
{
    int mid;
    if (r <= nl || nr <= l)
        return;
    if (l <= nl && nr <= r) {
        if (h > tag[node])
            tag[node] = h;
        return;
    }
    mid = (nl + nr) / 2;
    raise_to(tag, 2 * node, nl, mid, l, r, h);
    raise_to(tag, 2 * node + 1, mid, nr, l, r, h);
}

/* Walks down carrying the biggest tag met so far; a leaf stores it. */
static void read_heights(const int tag[], int node,
                         int nl, int nr, int up,
                         int ht[])
{
    int mid;
    if (tag[node] > up)
        up = tag[node];
    if (nr - nl == 1) {
        ht[nl] = up;
        return;
    }
    mid = (nl + nr) / 2;
    read_heights(tag, 2 * node, nl, mid, up, ht);
    read_heights(tag, 2 * node + 1, mid, nr, up, ht);
}

static int index_of(const int xs[],
                    int m, int x)
{
    int lo = 0, hi = m - 1, mid;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (xs[mid] < x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* Building k stands on l[k] to r[k] (l < r) with a flat roof of height h[k] >= 1.
   Stores the outline as points (px, ph): where it changes height, left to
   right, ending with the height 0 at the right end. Returns the number of points. */
int skyline(const int l[], const int r[],
            const int h[], int n,
            int px[], int ph[])
{
    int xs[2 * MAXN], ht[2 * MAXN];
    int tag[8 * MAXN] = {0};
    int m = 0, k, i, a, b, cnt = 0, cur = 0;
    if (n == 0)
        return 0;
    for (k = 0; k < n; k++) {
        xs[m++] = l[k];
        xs[m++] = r[k];
    }
    qsort(xs, (size_t)m, sizeof xs[0], cmp_int);
    for (i = 1, k = 1; i < m; i++)
        if (xs[i] != xs[k - 1])
            xs[k++] = xs[i];
    m = k;
    for (k = 0; k < n; k++) {
        a = index_of(xs, m, l[k]);
        b = index_of(xs, m, r[k]);
        raise_to(tag, 1, 0, m - 1, a, b, h[k]);
    }
    read_heights(tag, 1, 0, m - 1, 0, ht);
    for (i = 0; i < m - 1; i++)
        if (ht[i] != cur) {
            px[cnt] = xs[i];
            ph[cnt] = ht[i];
            cnt++;
            cur = ht[i];
        }
    px[cnt] = xs[m - 1];
    ph[cnt] = 0;
    return cnt + 1;
}

int main(void)
{
    int l[] = {1, 2, 5, 8, 14};
    int r[] = {6, 4, 10, 12, 17};
    int h[] = {4, 7, 5, 9, 3};
    int px[2 * MAXN], ph[2 * MAXN], cnt, i;
    cnt = skyline(l, r, h, 5, px, ph);
    printf("outline:");
    for (i = 0; i < cnt; i++)
        printf(" (%d,%d)", px[i], ph[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc218-out" output-of="skyline.c"
outline: (1,4) (2,7) (4,4) (5,5) (8,9) (12,0) (14,3) (17,0)
```

<SeeLink src="verify/see/skyline.c" output="lc218-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc218-trace}

After sorting and removing repeats, the walls are 1, 2, 4, 5, 6, 8, 10, 12, 14 and 17, which give 9 segments. In the tag array, slot 1 belongs to the root, which covers segments 0 to 8. Its children are slot 2 for segments 0 to 3 and slot 3 for segments 4 to 8. Nine segments do not fill a perfect tree, so the leaves in slots 30 and 31 (segments 7 and 8) sit one level lower than the others.

The five buildings are applied in order, and all tags start at 0.

- Building 0 (1 to 6, height 4) covers segments 0 to 3. That is exactly the range of slot 2, so slot 2 gets tag 4 and the walk stops there.
- Building 1 (2 to 4, height 7) covers only segment 1, so slot 9, the leaf of segment 1, gets tag 7.
- Building 2 (5 to 10, height 5) covers segments 3 to 5. Slot 11 (segment 3) and slot 6 (segments 4 to 5) fit inside, so both get tag 5.
- Building 3 (8 to 12, height 9) covers segments 5 and 6, and the leaves in slots 13 and 14 get tag 9.
- Building 4 (14 to 17, height 3) covers segment 8, so slot 31 gets tag 3.

In total 7 tags are set, and none of them was pushed to a child.

The walk that reads the heights gives segment 3 the tags 0 at the root, 4 at slot 2, 0 at slot 5 and 5 at slot 11. The largest is 5, which is the height of segment 3, since building 0 and building 2 both cover it and the taller one wins. The path of segment 7 contains only tags of 0, so its height is 0. This is the gap from 12 to 14. All nine heights are 4, 7, 4, 5, 5, 9, 9, 0 and 3.

The scan then compares each height with the previous written one. Heights 4, 7, 4 and 5 differ from their predecessors and give the points at $x$ = 1, 2, 4 and 5. At $x = 6$ the height is still 5 and at $x = 10$ it is still 9, so there are no points there. Heights 9, 0 and 3 give the points at 8, 12 and 14, and the last wall adds (17,0). The box shows every step of the run.

<details><summary>Trace of the run</summary>

```text id="lc218-trace" output-of="skyline_trace.c"
walls sorted, no repeats: 1 2 4 5 6 8 10 12 14 17 (m = 10, so 9 segments, segment k is xs[k] to xs[k+1])
the tree over the 9 segments:
node 1 covers segments 0 to 8
  node 2 covers segments 0 to 3
    node 4 covers segments 0 to 1
      node 8 covers segments 0 to 0
      node 9 covers segments 1 to 1
    node 5 covers segments 2 to 3
      node 10 covers segments 2 to 2
      node 11 covers segments 3 to 3
  node 3 covers segments 4 to 8
    node 6 covers segments 4 to 5
      node 12 covers segments 4 to 4
      node 13 covers segments 5 to 5
    node 7 covers segments 6 to 8
      node 14 covers segments 6 to 6
      node 15 covers segments 7 to 8
        node 30 covers segments 7 to 7
        node 31 covers segments 8 to 8
building 0, x 1 to 6, height 4: segments 0 to 3
    node 2 covers segments 0 to 3, inside: tag 0 -> 4
building 1, x 2 to 4, height 7: segments 1 to 1
    node 9 covers segments 1 to 1, inside: tag 0 -> 7
building 2, x 5 to 10, height 5: segments 3 to 5
    node 11 covers segments 3 to 3, inside: tag 0 -> 5
    node 6 covers segments 4 to 5, inside: tag 0 -> 5
building 3, x 8 to 12, height 9: segments 5 to 6
    node 13 covers segments 5 to 5, inside: tag 0 -> 9
    node 14 covers segments 6 to 6, inside: tag 0 -> 9
building 4, x 14 to 17, height 3: segments 8 to 8
    node 31 covers segments 8 to 8, inside: tag 0 -> 3
tags that are not 0: node2=4 node6=5 node9=7 node11=5 node13=9 node14=9 node31=3
reading the tree top down:
  segment 0: height 4
  segment 1: height 7
  segment 2: height 4
  segment 3: height 5
  segment 4: height 5
  segment 5: height 9
  segment 6: height 9
  segment 7: height 0
  segment 8: height 3
  x = 1: height 4, before 0, a point (1,4)
  x = 2: height 7, before 4, a point (2,7)
  x = 4: height 4, before 7, a point (4,4)
  x = 5: height 5, before 4, a point (5,5)
  x = 6: height 5, same as before, no point
  x = 8: height 9, before 5, a point (8,9)
  x = 10: height 9, same as before, no point
  x = 12: height 0, before 9, a point (12,0)
  x = 14: height 3, before 0, a point (14,3)
  x = 17: the last wall, a point (17,0)
outline: (1,4) (2,7) (4,4) (5,5) (8,9) (12,0) (14,3) (17,0)
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc218-cost}

**Time.** Sorting the $2n$ walls costs $\Theta(n \log n)$ and removing repeats $\Theta(n)$. Each building then does two binary searches over at most $2n$ walls, which is $O(\log n)$.

For `raise_to`, note that the nodes of one level have disjoint ranges. At most two of them contain an end of the range $[a, b)$ in their inside, and only such partly covered nodes pass the call on to their children. A fully covered node stops, and a node with no overlap returns at once. So at most two nodes per level are expanded, each visits two children, and at most four nodes are visited per level. In the trace, building 2 visited 1, 2, 4 and 2 nodes on the four levels it reached. A tree over at most $2n - 1$ segments has about $\log_2 (2n) + 1$ levels, so one raise costs $O(\log n)$ and all $n$ buildings cost $O(n \log n)$.

The walk in `read_heights` visits every node once, and a tree over $s$ segments has $2s - 1$ nodes, so this is $O(n)$. The output loop is $O(n)$ as well. The total is $\Theta(n \log n)$, dominated by the sort and the raises. For 10,000 buildings the tree has 16 levels, so the raises visit at most 4 times 16 times 10,000, that is 640,000 nodes, compared with 200 million questions for the brute force over the walls.

**Space.** The arrays `xs`, `ht` and `tag` each have size $O(n)$, so the extra space is $O(n)$.

**Edge cases.** The outline of no buildings is empty, and the function returns 0 before touching any array. A single building from 4 to 5 at height 1 gives (4,1) (5,0). Two buildings that touch at x = 3 with the same height 5, from 1 to 3 and from 3 to 6, give only (1,5) and (6,0): there is no point at the join. If the second one has height 2, the join gives (3,2) and the outline is (1,5) (3,2) (6,0). A low building inside a tall one, say 2 to 5 at height 3 inside 0 to 10 at height 8, leaves no trace in the outline, which is (0,8) (10,0). Buildings that share a left wall, from 2 to 9 at height 4, from 2 to 5 at height 6 and from 2 to 7 at height 5, give (2,6) (5,5) (7,4) (9,0), because each drop happens at the nearest right wall. Two identical buildings give the same outline as one. A gap, as in 0 to 5 and 20 to 30 at height 3, shows (5,0) before (20,3). Coordinates up to a billion and heights up to two billion are fine, because the code only compares them and never adds them, so nothing can overflow an `int`.

The preconditions are $l < r$ and $h \ge 1$. A building of height 0 would break the rule that the last point has height 0.

> [!NOTE] Interview corner
> **What to say aloud.** "The height can only change at a wall of some building, so I sort the distinct walls and compress them to ranks. That leaves at most $2n - 1$ flat segments. Each building raises a range of segments to at least its height, and the final height of a segment is the largest raise covering it. I use a segment tree where a raise stores a tag at the $O(\log n)$ nodes of the range and never pushes down, and one walk down reads all leaves. Then I scan the segments from the left and output a point whenever the height changes. The time is $O(n \log n)$ and the space is $O(n)$."
>
> **Questions to ask first.** Can buildings touch or overlap? Is the right end excluded? Can a height be 0? Are the buildings already sorted by left end? Should neighbouring points with equal heights be merged?
>
> **Follow-ups.** How would you do it without a tree? Sweep over the sorted walls and keep a max-heap of the buildings seen so far, with their right ends. Before reading the top, pop every building whose right end is at most the current $x$ (lazy deletion), and write a point whenever the top height changes. At equal $x$, process starts before ends, taller first, as in the [tie rule](/intervals-and-sweep-line#tie-rule) of the sweep. A divide and conquer solution builds the outline of each half and merges the two like the merge step of merge sort, in $O(n \log n)$. Why not a Fenwick tree? A maximum cannot be undone by subtraction. If the outline is wanted as an area, add height times width over the segments.
>
> **Classic mistakes.** Treating the right wall as covered makes touching buildings overlap. Writing a point for every segment produces neighbours with equal heights. Forgetting the last point (x, 0), or the point where the outline falls to the ground before a gap. Passing an empty range down in `raise_to` with a test like `r < nl` instead of `r <= nl` recurses without end.

## Tree or sweep for the outline {#choosing}

The two solutions to this problem answer the same question in different ways. The tree solution compresses the walls, lets every building raise a range, and reads the heights once. The sweep solution orders the walls and keeps a heap of the buildings that are currently standing. Both take $O(n \log n)$ time. The tree is the one to reach for when the pattern is "many range raises, then point reads", and it extends to updates that arrive between questions. The sweep is shorter when the buildings are already sorted by their left end.

The idea of tags that are never pushed down applies whenever the update is "at least" or "at most" and the reads come after the updates. Because such updates commute, the tag at a node can stay where it was put, and a read only has to combine the tags on one root-to-leaf path.

As an exercise, compute the area under the outline of our example. Each segment is a rectangle of its height times its width. The widths of the nine segments are 1, 2, 1, 1, 2, 2, 2, 2 and 3, and the heights are given in the trace, so the area is 82 square units.

<Quiz id="q5" />
