---
title: "Range Queries: Segment Trees and Fenwick Trees"
slug: "segment-trees-and-fenwick-trees"
date: "2026-12-14"
updated: "2026-12-14"
description: "Two structures that answer range sums while the array keeps changing, with every operation in logarithmic time. This chapter builds the segment tree with its build, query and update, extends it with lazy propagation for range updates, derives the Fenwick tree from the lowest set bit i & -i, and compares the two."
tags: [data-structures, algorithms, segment-tree, fenwick-tree, binary-indexed-tree, range-queries, lazy-propagation, c]
series: "Data Structures and Algorithms"
series_order: 38
teaches: [range-query-problem, segment-tree, segment-tree-build-query-update, lazy-propagation, fenwick-tree, lowbit, fenwick-vs-segment-tree]
mentions: [prefix-sums, range-sum-query, difference-arrays, prefix-sums-2d, prefix-xor, binary-tree, perfect-binary-tree, leaves-equal-internal-plus-one, array-representation-index-math, binary-heap, divide-and-conquer, midpoint-overflow, recursion-stack-space, bitwise-and-or-xor-not, twos-complement, lowest-set-bit, counting-inversions, big-theta, auxiliary-vs-total-space]
prerequisites: [prefix-sums-and-subarray-problems, introduction-to-trees, are-you-logical, performance-of-algorithms]
merged_from: []
---

A [prefix-sum array](/prefix-sums-and-subarray-problems#prefix-sums) answers the sum of any subarray with one subtraction, but only while the array stays the same. When one element changes, every prefix after it is wrong. Many problems mix the two operations: a leaderboard changes one player's score and asks for the total of a block of players, a sales table corrects one day and asks for the revenue of a week, and a counting problem inserts values one at a time and asks how many of the earlier values were smaller.

This chapter builds two structures that handle both operations in $\Theta(\log n)$ time. The **segment tree** keeps the sums of halves, quarters and eighths of the array in a binary tree, and it works for any associative operation, such as minimum or maximum. The **Fenwick tree**, also called a binary indexed tree, keeps a particular set of partial sums in a plain array and finds them with the bit trick `i & -i`. Both run on the same eight numbers throughout the chapter, so their answers can be compared.

**Prerequisites:** [Prefix sums](/prefix-sums-and-subarray-problems) for range sums on a fixed array and for difference arrays; [Trees and binary trees](/introduction-to-trees) for the array layout of a binary tree; [Truth, Logic, and Bits](/are-you-logical#bitwise-operators) for the bitwise AND; [Measuring Algorithms](/performance-of-algorithms) for $\Theta$ notation.

## Range queries with updates {#range-queries}

The problem has an array $a$ of $n$ numbers and two operations that arrive in any order:

- **update**$(i, v)$ sets $a[i]$ to $v$, or in some problems adds $v$ to it;
- **query**$(l, r)$ returns the range sum $a[l] + a[l+1] + \dots + a[r]$.

The running example is the array of $n = 8$ numbers

$$
a = [5, 3, 6, 1, 2, 7, 4, 8].
$$

Here query$(2, 6)$ returns $6 + 1 + 2 + 7 + 4 = 20$. If $a[3]$ then changes from 1 to 5, the same query returns 24.

Two simple designs sit at opposite ends. Keeping only the array makes an update cost $\Theta(1)$ and a query $\Theta(r - l + 1)$, which is $\Theta(n)$ for a long range. Keeping a prefix array $P$ makes a query cost $\Theta(1)$, but an update to $a[i]$ changes $P[i+1]$ through $P[n]$, which is $\Theta(n)$ when $i$ is near the front. With $q$ operations of both kinds, either design takes $\Theta(nq)$ time in the worst case. For $n = q = 10^5$ that is on the order of $10^{10}$ steps.

| Design | update | range query |
|---|---|---|
| the array alone | $\Theta(1)$ | $\Theta(n)$ |
| a prefix array | $\Theta(n)$ | $\Theta(1)$ |
| a segment tree or a Fenwick tree | $\Theta(\log n)$ | $\Theta(\log n)$ |

The trees sit in between. Both store the sums of well-chosen blocks of the array, chosen so that every range (for the segment tree) or every prefix (for the Fenwick tree) is a union of $O(\log n)$ blocks, and every element lies in $O(\log n)$ blocks. A query combines a few blocks, and an update repairs the few blocks that contain the changed element. With either tree, $q$ operations cost $\Theta(q \log n)$ after a build in $\Theta(n)$.

The operation matters as well. The prefix array gets a range sum as $P[r+1] - P[l]$ because subtraction undoes addition. Minimum and maximum cannot be undone in this way, as the [prefix XOR section](/prefix-sums-and-subarray-problems#prefix-xor) showed, so a range-minimum query needs a structure that combines blocks without ever subtracting one. The segment tree is such a structure, and the Fenwick tree in its usual form is not.

<Quiz id="q1" />

## The segment tree {#segment-tree}

A **segment tree** is a binary tree in which every node is responsible for a contiguous segment $a[l..r]$ and stores the sum of that segment. The root covers the whole array $a[0..n-1]$. A node with $l < r$ splits its segment at $m = \lfloor (l + r)/2 \rfloor$ and has two children, one for $a[l..m]$ and one for $a[m+1..r]$. A node with $l = r$ is a leaf and stores the single element $a[l]$. Every internal node therefore satisfies the invariant

$$
t[\text{node}] = t[\text{left child}] + t[\text{right child}].
$$

Figure 1 shows the tree for the example. The root holds 36, the sum of all eight elements. Its children hold 15 for $a[0..3]$ and 21 for $a[4..7]$, the next level holds the four pair sums 8, 7, 9 and 12, and the leaves hold the elements themselves.

![A binary tree with four levels. The root holds 36 and covers positions 0 to 7. Its children hold 15 for 0 to 3 and 21 for 4 to 7. The third level holds 8 for 0 to 1, 7 for 2 to 3, 9 for 4 to 5 and 12 for 6 to 7. The leaves hold 5, 3, 6, 1, 2, 7, 4 and 8 for positions 0 to 7. Below the tree, an array strip with indices 1 to 15 holds the same sums in level order: 36, 15, 21, 8, 7, 9, 12, 5, 3, 6, 1, 2, 7, 4, 8.](figures/segment-tree.svg)

*Figure 1. The segment tree of the example. Each node shows its sum and its segment; the strip stores the nodes level by level, with the root at index 1.*

Each level halves the segment lengths, so a tree over $n$ elements has $\lceil \log_2 n \rceil + 1$ levels, which is 4 for $n = 8$. It has exactly $2n - 1$ nodes: the $n$ leaves and $n - 1$ internal nodes, because every internal node has two children, and a binary tree of that kind [has one more leaf than it has internal nodes](/introduction-to-trees#leaves).

**Building** the tree is a [divide-and-conquer](/divide-and-conquer-and-recurrences) pass: build the two halves recursively, then store the sum of their two roots. Every node is handled once in constant time, so the build costs $\Theta(n)$.

### Storing the tree in an array {#array-layout}

The tree needs no pointers. It is stored level by level, like the [array representation of a binary tree](/introduction-to-trees#array) and a [binary heap](/heaps-priority-queues-and-heapsort#array), except that the numbering starts at 1. The root sits at index 1, and the node at index $i$ has its children at $2i$ and $2i + 1$ and its parent at $\lfloor i/2 \rfloor$, which is the same arithmetic shifted by one and slightly shorter to write. Index 0 stays unused. In Figure 1, the node for $a[2..3]$ has index 5, its children sit at 10 and 11, and its parent at 2.

For $n = 8$ the tree is perfect and fills indices 1 to 15. When $n$ is not a power of two, some leaves sit deeper than others and some indices stay empty. With $n = 6$, the root splits into $a[0..2]$ and $a[3..5]$, each of those splits into a pair and a single element, and each pair splits once more. The leaf for $a[4]$ lands at index 13, although the tree has only 11 nodes, so an array of $2n = 12$ entries is too small.

The usual allocation is $4n$ entries, and a short argument shows that it always suffices. A segment at depth $d$ (the root has depth 0) has at most $\lceil n / 2^d \rceil$ elements, so every leaf has depth at most $h = \lceil \log_2 n \rceil$, and every index is below $2^{h+1}$. Since $h < \log_2 n + 1$, we have $2^h < 2n$, and so every index is below $4n$. For $n = 6$, $h = 3$ and every index is below 16. The bound is close to tight: for $n = 4160$ the largest index is 16257, nearly $4n$. A program that wants to save memory can allocate exactly $2^{h+1}$ entries.

<Quiz id="q2" />

### Answering a range query {#query}

A query for $a[ql..qr]$ starts at the root and compares the node's segment $[l, r]$ with the query range. Three cases decide what happens.

1. **No overlap**, when $qr < l$ or $r < ql$: the node contributes nothing and returns 0.
2. **Full overlap**, when $ql \le l$ and $r \le qr$: the stored sum is exactly the part of the query that the node covers, so the node returns $t[\text{node}]$ without looking further down.
3. **Partial overlap**: the node asks its two children and adds their answers.

Take query$(2, 6)$ on the example. The root $[0, 7]$ overlaps partially and asks both children. The node $[0, 3]$ overlaps partially; its child $[0, 1]$ lies outside and returns 0, and its child $[2, 3]$ lies inside and returns 7. The node $[4, 7]$ overlaps partially; its child $[4, 5]$ returns 9, and its child $[6, 7]$ overlaps partially, so its leaves are asked: $[6, 6]$ returns 4 and $[7, 7]$ returns 0. The answer is $7 + 9 + 4 = 20$, read from three stored sums, and the query entered 9 nodes (Figure 2).

![The segment tree of Figure 1 during the query for positions 2 to 6. The nodes 0 to 7, 0 to 3, 4 to 7 and 6 to 7 are outlined in orange as partial overlaps. The nodes 2 to 3 with sum 7, 4 to 5 with sum 9 and the leaf 6 with value 4 are filled green as full overlaps. The node covering 0 to 1 and the leaf for 7 are dashed grey: they are entered but lie outside the range. The remaining leaves are faint because the query never reaches them. Below, the array cells 2 to 6 are shaded, and the text reads 7 + 9 + 4 = 20.](figures/segment-query.svg)

*Figure 2. Query(2, 6) enters 9 nodes and adds the sums of the three green ones.*

**Why a query costs $O(\log n)$.** The segments on one level of the tree are disjoint and lie side by side. A node overlaps the query only partially if its segment contains $ql$ and starts before it, or contains $qr$ and ends after it. Each end lies in one segment per level, so each level has at most two partial nodes. Only partial nodes enter their children, so every level below the root has at most $2 \cdot 2 = 4$ entered nodes. With $\lceil \log_2 n \rceil + 1$ levels, a query enters at most $4 \lceil \log_2 n \rceil + 1$ nodes, which is 13 for $n = 8$. A query that covers the whole array stops at the root, so the best case is a single node.

<Quiz id="q3" />

### Updating one element {#point-update}

Setting $a[i] = v$ changes the leaf for $a[i]$ and the sum of every segment that contains position $i$. Those segments are exactly the ancestors of the leaf, at most one on each level. The update walks down from the root, choosing at each node the child whose segment contains $i$, writes $v$ into the leaf, and on the way back up recomputes every node on the path from its two children. It touches at most $\lceil \log_2 n \rceil + 1$ nodes and at least $\lfloor \log_2 n \rfloor + 1$, so it costs $\Theta(\log n)$.

Setting $a[3] = 5$ in the example changes four nodes: the leaf $[3, 3]$ from 1 to 5, the node $[2, 3]$ from 7 to 11, the node $[0, 3]$ from 15 to 19 and the root from 36 to 40. Afterwards query$(2, 6)$ returns $11 + 9 + 4 = 24$.

The three functions below are the whole data structure. Every call carries the node's index and its segment $[l, r]$, so segments are never stored. The midpoint is written `l + (r - l) / 2`, the form from [binary search](/binary-search#midpoint) that cannot overflow, and the counter `visits` counts the nodes a query enters.

```c id="segtree-core"
long long t[4 * N];      // t[1] is the root; node i has children 2i and 2i + 1
int visits;              // nodes entered by the last query

void build(const int *a, int node, int l, int r) {
    if (l == r) { t[node] = a[l]; return; }
    int mid = l + (r - l) / 2;
    build(a, 2 * node, l, mid);
    build(a, 2 * node + 1, mid + 1, r);
    t[node] = t[2 * node] + t[2 * node + 1];
}

long long query(int node, int l, int r, int ql, int qr) {
    visits++;
    if (qr < l || r < ql) return 0;              // no overlap
    if (ql <= l && r <= qr) return t[node];      // full overlap
    int mid = l + (r - l) / 2;                   // partial overlap
    return query(2 * node, l, mid, ql, qr)
         + query(2 * node + 1, mid + 1, r, ql, qr);
}

void update(int node, int l, int r, int pos, int val) {
    if (l == r) { t[node] = val; return; }
    int mid = l + (r - l) / 2;
    if (pos <= mid) update(2 * node, l, mid, pos, val);
    else            update(2 * node + 1, mid + 1, r, pos, val);
    t[node] = t[2 * node] + t[2 * node + 1];
}
```

<details><summary>Full program</summary>

```c title="segtree.c"
#include <stdio.h>

#define N 8

long long t[4 * N];      // t[1] is the root; node i has children 2i and 2i + 1
int visits;              // nodes entered by the last query

void build(const int *a, int node, int l, int r) {
    if (l == r) { t[node] = a[l]; return; }
    int mid = l + (r - l) / 2;
    build(a, 2 * node, l, mid);
    build(a, 2 * node + 1, mid + 1, r);
    t[node] = t[2 * node] + t[2 * node + 1];
}

long long query(int node, int l, int r, int ql, int qr) {
    visits++;
    if (qr < l || r < ql) return 0;              // no overlap
    if (ql <= l && r <= qr) return t[node];      // full overlap
    int mid = l + (r - l) / 2;                   // partial overlap
    return query(2 * node, l, mid, ql, qr)
         + query(2 * node + 1, mid + 1, r, ql, qr);
}

void update(int node, int l, int r, int pos, int val) {
    if (l == r) { t[node] = val; return; }
    int mid = l + (r - l) / 2;
    if (pos <= mid) update(2 * node, l, mid, pos, val);
    else            update(2 * node + 1, mid + 1, r, pos, val);
    t[node] = t[2 * node] + t[2 * node + 1];
}

long long range_sum(int l, int r) {
    visits = 0;
    return query(1, 0, N - 1, l, r);
}

int main(void) {
    int a[N] = {5, 3, 6, 1, 2, 7, 4, 8};
    build(a, 1, 0, N - 1);
    for (int first = 1; first < 2 * N; first *= 2) {     // one level per line
        printf("level:");
        for (int i = first; i < 2 * first; i++)
            printf(" %lld", t[i]);
        printf("\n");
    }
    long long s = range_sum(2, 6);
    printf("sum of a[2..6] = %lld, %d nodes visited\n", s, visits);
    s = range_sum(0, 6);
    printf("sum of a[0..6] = %lld, %d nodes visited\n", s, visits);
    update(1, 0, N - 1, 3, 5);                            // a[3] = 5
    s = range_sum(2, 6);
    printf("after a[3] = 5: sum of a[2..6] = %lld, root %lld\n", s, t[1]);
    return 0;
}
```

</details>

```text output-of="segtree.c"
level: 36
level: 15 21
level: 8 7 9 12
level: 5 3 6 1 2 7 4 8
sum of a[2..6] = 20, 9 nodes visited
sum of a[0..6] = 28, 7 nodes visited
after a[3] = 5: sum of a[2..6] = 24, root 40
```

<SeeLink src="verify/see/segtree.c" label="Step through this in See" />

The four printed levels are the rows of Figure 1, and the counts of entered nodes match the analysis. The main program stores the sum in `s` before printing `visits`: if the call and the read of `visits` were two arguments of the same `printf`, C would leave their order unspecified. The recursion is as deep as the tree, so the call stack needs $\Theta(\log n)$ space beyond the $4n$ entries of the array.

### Other operations {#other-operations}

Only two places in the code depend on addition: the line that combines two children, and the 0 returned when there is no overlap. Change them and the same tree answers other range questions. The combining operation must be **associative**, so that grouping the blocks in a different way gives the same result, and the no-overlap case must return the operation's **identity**, a value that changes nothing when combined with another.

| Range query | combine $x$ and $y$ | identity |
|---|---|---|
| sum | $x + y$ | 0 |
| minimum | $\min(x, y)$ | `INT_MAX` |
| maximum | $\max(x, y)$ | `INT_MIN` |
| greatest common divisor | $\gcd(x, y)$ | 0 |
| product modulo $M$ | $x \cdot y \bmod M$ | 1 |

For range minimum on the example, the pair level holds 3, 1, 2 and 4, the next level 1 and 2, and the root 1. Query$(2, 6)$ enters the same nodes as before and combines the same three blocks: $\min(1, 2, 4) = 1$. The operation does not have to be commutative either, provided the code always combines the left child before the right one. A node may even store a small record instead of one number, for example the four values needed to merge the best subarray sums of two halves.

> [!DEEPER] Going deeper: a segment tree in 2n entries without recursion
> A compact iterative version, often the fastest in practice, keeps the leaves in $t[n..2n-1]$ (leaf $i$ at index $n + i$) and fills $t[i] = t[2i] + t[2i+1]$ for $i$ from $n - 1$ down to 1. An update writes the leaf and then repeats $i \leftarrow \lfloor i/2 \rfloor$, recomputing each parent, until it reaches the root. A query over the half-open range $[l, r)$ sets $l \leftarrow l + n$ and $r \leftarrow r + n$, and while $l < r$: if $l$ is odd it adds $t[l]$ and increments $l$, if $r$ is odd it decrements $r$ and adds $t[r]$, and then it halves both. An odd $l$ is a right child whose parent also covers the element to its left, outside the range, so its own value is taken instead; the right end works the same way. The array has exactly $2n$ entries for every $n$, including values that are not powers of two. For an operation that is not commutative, the left and right results must be kept apart and joined in order at the end.

## Range updates with lazy propagation {#lazy-propagation}

Some problems update a whole range at once, for example "add 3 to every element of $a[1..5]$". Doing it as one point update per element costs $\Theta((r - l + 1)\log n)$, which is $\Theta(n \log n)$ for a long range.

**Lazy propagation** handles a range update with the same three cases as a query. A node whose segment lies completely inside the update range adds $v$ times its segment length to its own sum, so its sum is correct again, and it records in a second array, the **lazy tag**, that its children still owe an add of $v$. It does not visit them. Only partially overlapping nodes recurse, so a range update enters the same $O(\log n)$ nodes as a query over that range, and every partial node is recomputed from its children on the way back. Later, when a query or another update has to pass below a tagged node, it first **pushes** the tag one level down: each child's sum grows by $v$ times the child's length, each child's tag grows by $v$, and the node's own tag is cleared. A push costs $\Theta(1)$, so range updates and range queries both cost $\Theta(\log n)$.

In the example, adding 3 to $a[1..5]$ tags three nodes, the leaf $[1, 1]$ and the nodes $[2, 3]$ and $[4, 5]$, and repairs their ancestors. A query for $a[2..6]$ then reads $[2, 3]$, now 13, $[4, 5]$, now 15, and $[6, 6]$, still 4, and returns 32 without pushing anything, because the tagged nodes are covered completely.

> [!DEEPER] Going deeper: pushing tags, and other kinds of range update
> A query for the single element $a[3]$ after the add has to go below $[2, 3]$, which still carries the tag 3. The push adds $3 \cdot 1$ to each leaf, so $[2, 2]$ becomes 9 and $[3, 3]$ becomes 4, moves the tag to both leaves, and clears it at $[2, 3]$. The query returns 4, which is $1 + 3$. The whole array now sums to $36 + 3 \cdot 5 = 51$, and the root has held 51 since the update, because the update recomputed every partial node on its way back.
>
> The order inside a partial node is always: push, recurse into the children, recompute from the children. Forgetting the push makes a child report its old sum; forgetting the recomputation leaves the parent with its old sum.
>
> Other updates follow the same plan with a different tag. For "set every element of a range to $v$", the tag is the value to assign plus a flag, and a node's sum becomes $v$ times its length. When both assignments and adds can occur, an assignment replaces any pending add, and an add on top of a pending assignment changes the assigned value. For range minimum with range add, a node's minimum simply grows by $v$. The rule is that the tag must update a node's stored value without looking at the children, and two tags must combine into one.
>
> <details><summary>Full program</summary>
>
> ```c title="lazy.c"
> #include <stdio.h>
>
> #define N 8
>
> long long t[4 * N];      // sum of the node's segment, pending adds included
> long long lz[4 * N];     // an add still owed to both children
>
> void build(const int *a, int node, int l, int r) {
>     if (l == r) { t[node] = a[l]; return; }
>     int mid = l + (r - l) / 2;
>     build(a, 2 * node, l, mid);
>     build(a, 2 * node + 1, mid + 1, r);
>     t[node] = t[2 * node] + t[2 * node + 1];
> }
>
> void apply(int node, int l, int r, long long v) {   // add v to every element
>     t[node] += v * (r - l + 1);
>     lz[node] += v;
> }
>
> void push(int node, int l, int r) {                 // hand the tag down
>     if (lz[node] == 0) return;
>     int mid = l + (r - l) / 2;
>     apply(2 * node, l, mid, lz[node]);
>     apply(2 * node + 1, mid + 1, r, lz[node]);
>     lz[node] = 0;
> }
>
> void range_add(int node, int l, int r, int ql, int qr, long long v) {
>     if (qr < l || r < ql) return;
>     if (ql <= l && r <= qr) { apply(node, l, r, v); return; }
>     push(node, l, r);
>     int mid = l + (r - l) / 2;
>     range_add(2 * node, l, mid, ql, qr, v);
>     range_add(2 * node + 1, mid + 1, r, ql, qr, v);
>     t[node] = t[2 * node] + t[2 * node + 1];
> }
>
> long long query(int node, int l, int r, int ql, int qr) {
>     if (qr < l || r < ql) return 0;
>     if (ql <= l && r <= qr) return t[node];
>     push(node, l, r);
>     int mid = l + (r - l) / 2;
>     return query(2 * node, l, mid, ql, qr)
>          + query(2 * node + 1, mid + 1, r, ql, qr);
> }
>
> int main(void) {
>     int a[N] = {5, 3, 6, 1, 2, 7, 4, 8};
>     build(a, 1, 0, N - 1);
>     range_add(1, 0, N - 1, 1, 5, 3);                // a[1..5] += 3
>     int tagged = 0;
>     for (int i = 1; i < 4 * N; i++)
>         if (lz[i] != 0) tagged++;
>     printf("nodes tagged: %d\n", tagged);
>     printf("sum of a[2..6] = %lld\n", query(1, 0, N - 1, 2, 6));
>     printf("a[3] = %lld\n", query(1, 0, N - 1, 3, 3));
>     printf("sum of a[0..7] = %lld\n", query(1, 0, N - 1, 0, 7));
>     return 0;
> }
> ```
>
> ```text output-of="lazy.c"
> nodes tagged: 3
> sum of a[2..6] = 32
> a[3] = 4
> sum of a[0..7] = 51
> ```
>
> </details>

<Quiz id="q4" />

## The Fenwick tree {#fenwick-tree}

Peter Fenwick described this structure in 1994 for the cumulative frequency tables of data compression. For sums it does what a segment tree does, a point update and a prefix sum in $\Theta(\log n)$ each, but it stores only $n$ numbers, and its two operations are loops of two lines each.

Inside the tree, positions are numbered from 1. Element $a[p]$, for $0 \le p < n$, belongs to tree index $p + 1$, so the tree uses indices 1 to $n$, and index 0 can mean "nothing left to add". The function $\text{prefix}(k) = a[0] + \dots + a[k-1]$ is then the prefix sum $P[k]$ of [the prefix-sums chapter](/prefix-sums-and-subarray-problems#prefix-sums), and a range sum uses the same formula as there:

$$
\text{sum}(l, r) = \text{prefix}(r + 1) - \text{prefix}(l).
$$

### The lowest set bit {#lowbit}

Every index $i \ge 1$ has a lowest set bit, the power of two $2^k$ where $k$ is the number of zeros at the end of $i$ in binary. Write it $\text{lowbit}(i)$. For $12 = 1100_2$ it is 4; for $6 = 110_2$ it is 2; for 8 it is 8 itself; and for every odd number it is 1.

In C, the expression `i & -i` computes it in one step on [two's-complement](/type-promotion-in-c#negation) integers. Negation flips every bit and adds 1. In eight bits, $12 = 00001100_2$ flips to $11110011_2$, and adding 1 turns the two ones at the end back into zeros and carries into the position of the lowest set bit, giving $-12 = 11110100_2$. Above that position, $-i$ holds the complement of each bit of $i$; at that position both have a 1; below it both have zeros. The AND keeps only the lowest set bit:

$$
00001100_2 \;\&\; 11110100_2 = 00000100_2 = 4.
$$

The expression is safe for every positive `int`, because only the most negative value, which is never an index, cannot be negated. The chapter on [bit manipulation](/bit-manipulation#lowest-set-bit) proves the identity for any word and uses it for other tricks.

**What a Fenwick entry stores.** Entry $i$ holds the sum of the $\text{lowbit}(i)$ elements that end at tree index $i$:

$$
\begin{aligned}
\text{tree}[i] &= a[i - \text{lowbit}(i)] + \dots + a[i-1]\\
&= P[i] - P[i - \text{lowbit}(i)].
\end{aligned}
$$

For the example, the odd indices hold one element each, $\text{tree}[2]$ and $\text{tree}[6]$ hold two, $\text{tree}[4]$ holds four and $\text{tree}[8]$ all eight, so the tree is $5, 8, 6, 15, 2, 9, 4, 36$ (Figure 3).

![Eight columns labelled with tree indices 1 to 8, with the array values 5, 3, 6, 1, 2, 7, 4, 8 in a row of cells. Below them, a bar for each tree entry spans the elements it sums: bars of length 1 at indices 1, 3, 5 and 7 holding 5, 6, 2 and 4; bars of length 2 ending at 2 and 6 holding 8 and 9; a bar of length 4 ending at 4 holding 15; a bar of length 8 ending at 8 holding 36. The bars for 7, 6 and 4 are blue: together they cover indices 1 to 7, and the text reads prefix(7) = 4 + 9 + 15 = 28.](figures/fenwick-ranges.svg)

*Figure 3. The Fenwick tree of the example. Each bar ends at its index and is lowbit(i) long; the blue bars make up prefix(7).*

<Quiz id="q5" />

### Prefix sums by clearing bits {#fenwick-query}

To compute $\text{prefix}(k)$, start at $i = k$ and add $\text{tree}[i]$, which covers the last $\text{lowbit}(i)$ elements of the prefix. The part still missing ends at index $i - \text{lowbit}(i)$, so move there and repeat until $i = 0$. For $\text{prefix}(7)$, $\text{tree}[7]$ covers $a[6]$, $\text{tree}[6]$ covers $a[4..5]$ and $\text{tree}[4]$ covers $a[0..3]$, so $\text{prefix}(7) = 4 + 9 + 15 = 28$. Then

$$
\begin{aligned}
\text{sum}(2, 6) &= \text{prefix}(7) - \text{prefix}(2)\\
&= 28 - 8 = 20,
\end{aligned}
$$

the same answer as the segment tree.

The step `i -= i & -i` clears the lowest set bit of $i$, so the loop runs once for each set bit of $k$, at most $\lfloor \log_2 k \rfloor + 1$ times. For $k = 13 = 1101_2$ it visits $13$, $12 = 1100_2$ and $8 = 1000_2$, three steps for three set bits, and the three entries cover $1 + 4 + 8 = 13$ elements.

### Updates by adding the lowest set bit {#fenwick-update}

Adding $v$ to $a[p]$ must change every entry whose range contains tree index $i = p + 1$. Those entries are found by the opposite step: start at $i$ and repeat $i \leftarrow i + \text{lowbit}(i)$ while $i \le n$. In a tree of size 16, an update at index 5 changes entries 5, 6, 8 and 16 (Figure 4).

![Sixteen columns labelled 1 to 16, with column 5 shaded. Below them, one bar for each Fenwick entry, labelled with its index and drawn over the columns it sums, in five rows: eight bars of length 1, four of length 2, two of length 4, one of length 8 and one of length 16. The bars ending at 5, 6, 8 and 16 are orange, and each of them covers column 5. The line below reads 5 = 00101, 6 = 00110, 8 = 01000, 16 = 10000.](figures/fenwick-update.svg)

*Figure 4. An update at index 5 in a Fenwick tree of size 16 changes the four entries whose bars cover column 5.*

Two facts show that the loop finds exactly the right entries. Let $j = i + \text{lowbit}(i)$.

- **The range of $j$ contains the range of $i$.** Adding $\text{lowbit}(i)$ carries into a higher bit, so $\text{lowbit}(j) \ge 2\,\text{lowbit}(i)$, and therefore $j - \text{lowbit}(j) \le i - \text{lowbit}(i)$. The range of $j$ starts no later than the range of $i$ and ends after it.
- **No index strictly between $i$ and $j$ covers $i$.** Such an index is $m = i + s$ with $1 \le s < \text{lowbit}(i)$. The low bits of $i$ are zero, so the lowest set bit of $m$ is that of $s$, and $\text{lowbit}(m) \le s$. The range of $m$ therefore starts after index $i$.

Each step at least doubles the lowest set bit, so an update changes at most $\lfloor \log_2 n \rfloor + 1$ entries. In the example, adding 4 to $a[3]$ starts at index 4 and changes $\text{tree}[4]$ from 15 to 19 and $\text{tree}[8]$ from 36 to 40, after which $\text{sum}(2, 6)$ is 24.

```c title="fenwick.c"
#include <stdio.h>

#define N 8

long long tree[N + 1];   // tree[1..N]; a[p] lives at index p + 1

void add(int p, long long v) {           // a[p] += v
    for (int i = p + 1; i <= N; i += i & -i)
        tree[i] += v;
}

long long prefix(int k) {                // a[0] + ... + a[k-1]
    long long s = 0;
    for (int i = k; i > 0; i -= i & -i)
        s += tree[i];
    return s;
}

int main(void) {
    int a[N] = {5, 3, 6, 1, 2, 7, 4, 8};
    for (int p = 0; p < N; p++)
        add(p, a[p]);
    for (int i = 1; i <= N; i++)
        printf("%lld%c", tree[i], i < N ? ' ' : '\n');
    printf("sum of a[2..6] = %lld\n", prefix(7) - prefix(2));
    add(3, 4);                           // a[3] goes from 1 to 5
    printf("after a[3] += 4: %lld\n", prefix(7) - prefix(2));
    return 0;
}
```

```text output-of="fenwick.c"
5 8 6 15 2 9 4 36
sum of a[2..6] = 20
after a[3] += 4: 24
```

<SeeLink src="verify/see/fenwick.c" label="Step through this in See" />

The tree starts as all zeros, which is the correct Fenwick tree of an all-zero array, and each `add` keeps it correct, so $n$ calls build it in $\Theta(n \log n)$. The next program prints the two index sequences in binary. The update path clears the lowest run of consecutive ones and sets the zero bit just above it, so the lowest set bit moves up each time, and the prefix path clears one set bit each time.

```c title="paths.c"
#include <stdio.h>

void print_bits(int x) {                 // x as 5 binary digits
    for (int b = 4; b >= 0; b--)
        putchar('0' + ((x >> b) & 1));
}

int main(void) {
    int n = 16;
    printf("lowbit(12) = %d\n", 12 & -12);
    printf("update from 5:");
    for (int i = 5; i <= n; i += i & -i) {
        printf(" %d=", i);
        print_bits(i);
    }
    printf("\nprefix of 13:");
    for (int i = 13; i > 0; i -= i & -i) {
        printf(" %d=", i);
        print_bits(i);
    }
    printf("\n");
    return 0;
}
```

```text output-of="paths.c"
lowbit(12) = 4
update from 5: 5=00101 6=00110 8=01000 16=10000
prefix of 13: 13=01101 12=01100 8=01000
```

<Quiz id="q6" />

### Building in linear time, and range updates {#fenwick-build}

A Fenwick tree can also be built in $\Theta(n)$. Copy $a[p]$ into $\text{tree}[p + 1]$, then for $i = 1, 2, \dots, n$ add $\text{tree}[i]$ into $\text{tree}[i + \text{lowbit}(i)]$ when that index is at most $n$. Every entry that feeds into $\text{tree}[i]$ has a smaller index, so $\text{tree}[i]$ is complete when its turn comes. Another way is to compute the prefix array once and set $\text{tree}[i] = P[i] - P[i - \text{lowbit}(i)]$.

A Fenwick tree can also hold a [difference array](/prefix-sums-and-subarray-problems#difference-arrays) $D$ instead of $a$. Adding $v$ to every element of $a[l..r]$ is then two point updates, $+v$ at position $l$ and $-v$ at position $r + 1$ (left out when $r$ is the last position), and the current value of $a[i]$ is the prefix sum of $D$ up to position $i$. This gives range updates with point queries, each in $\Theta(\log n)$, with a single tree.

> [!DEEPER] Going deeper: range updates with range sums, searching a Fenwick tree, and minimum
> With range updates and range sums both needed, two Fenwick trees suffice. Write $a[j] = D[0] + \dots + D[j]$. Then
>
> $$
> \begin{aligned}
> \text{prefix}(k) &= \sum_{j<k} \sum_{t \le j} D[t]\\
> &= \sum_{t<k} (k - t)\,D[t]\\
> &= k \sum_{t<k} D[t] - \sum_{t<k} t\,D[t].
> \end{aligned}
> $$
>
> One tree stores $D[t]$ and the other $t \cdot D[t]$; a range add changes two entries of each, and a prefix sum reads both. Every operation stays $\Theta(\log n)$, with $2(n + 1)$ numbers in total.
>
> When all elements are non-negative, the prefix sums increase, and the smallest $k$ with $\text{prefix}(k) \ge s$ can be found in $\Theta(\log n)$ by walking down the powers of two: start at position 0 and try steps of $2^{\lfloor \log_2 n \rfloor}$, then half that, and so on, taking a step whenever the entry there is still below the remaining target. With counts as the elements, this finds the $k$-th smallest value in a multiset.
>
> A Fenwick tree can keep prefix minima if values only ever decrease, since an entry can then be lowered with $\min$. It cannot answer the minimum of an arbitrary range $a[l..r]$ or allow increases, because nothing can be subtracted from a minimum. That is the job of the segment tree.

## Fenwick tree or segment tree? {#choosing}

Both structures give $\Theta(\log n)$ point updates and range sums after a $\Theta(n)$ build. They differ in what they can do and in what they cost.

| | Fenwick tree | segment tree |
|---|---|---|
| memory | $n + 1$ entries | $2n - 1$ nodes in up to $4n$ entries |
| operation | must be invertible (sum, XOR) | any associative operation (min, max, gcd) |
| range update | difference array, or two trees | lazy propagation |
| code | two short loops | three recursive functions |
| constant factor | small: a few loop steps | larger: recursion and partial nodes |

For sums and XOR with point updates, the Fenwick tree is the usual choice: it is short, uses a quarter of the memory, and is faster in practice. The segment tree is the general tool. It is needed for minimum, maximum and greatest common divisor, for range assignments, and for nodes that store a record, such as the counts and lengths needed to merge two halves. When the array never changes, neither tree is needed: a prefix array answers sums in $\Theta(1)$, and a sparse table answers range minimum in $\Theta(1)$ after $\Theta(n \log n)$ preparation.

<Quiz id="q7" />

## Worked problems {#interview}

These four problems use the two trees directly. The first is the plain data structure, the second takes it to two dimensions, the third uses a Fenwick tree as a counting device, and the fourth asks which of the two trees fits a range minimum.

**Problem 1.** Mutable range sums: build an object from an integer array that supports `update(index, val)`, which sets an element, and `sumRange(left, right)`, which returns the sum of an inclusive range.

> [!SOLUTION] Show solution
>
> 1. Keep a copy of the array and a Fenwick tree built from it in $\Theta(n)$.
> 2. For `update(index, val)`, add the difference $\text{val} - a[\text{index}]$ to the tree, then store $\text{val}$ in the copy. The tree only supports adds, which is why the copy is needed.
> 3. For `sumRange(left, right)`, return $\text{prefix}(\text{right} + 1) - \text{prefix}(\text{left})$.
> 4. Each call costs $\Theta(\log n)$. The segment tree of this chapter solves it equally well, with `update` setting the leaf directly.

**Problem 2.** Mutable range sums in two dimensions: the same with a matrix of $m$ rows and $n$ columns, updates of one cell, and sums over rectangles.

> [!SOLUTION] Show solution
>
> 1. Use a two-dimensional Fenwick tree: entry $(i, j)$ holds the sum of the rows ending at $i$ with length $\text{lowbit}(i)$ and the columns ending at $j$ with length $\text{lowbit}(j)$.
> 2. An update loops over $i \leftarrow i + \text{lowbit}(i)$ and, inside, over $j \leftarrow j + \text{lowbit}(j)$. A prefix rectangle sum loops the same way with subtraction. Both cost $\Theta(\log m \cdot \log n)$.
> 3. A rectangle sum combines four prefix rectangles by inclusion and exclusion, exactly as with [two-dimensional prefix sums](/prefix-sums-and-subarray-problems#prefix-sums-2d).

**Problem 3.** Counting smaller elements to the right: for each element of `nums`, count the elements to its right that are smaller. For `nums` = [5, 2, 6, 1] the answer is [2, 1, 1, 0].

> [!SOLUTION] Show solution
>
> 1. **Compress the values.** Sort a copy, remove duplicates, and replace each value by its rank, 1 for the smallest. Ranks are small positive indices, which a Fenwick tree needs; the values themselves may be negative or huge.
> 2. **Scan from the right** with a Fenwick tree of counts, one per rank, all zero at first. At element $x$ of rank $r$, every value already in the tree lies to the right of $x$, so $\text{prefix}(r - 1)$ counts those smaller than $x$. Then add 1 at rank $r$.
> 3. For [5, 2, 6, 1], the ranks are 3, 2, 4, 1. Scanning from the right: 1 finds nothing; 6 finds one smaller value (1); 2 finds one (1); 5 finds two (2 and 1). The answer is [2, 1, 1, 0].
> 4. Sorting costs $\Theta(n \log n)$ and each of the $n$ steps costs $\Theta(\log n)$, so the total is $\Theta(n \log n)$. The counts add up to the number of inversions of the array, which [merge sort can also count](/divide-and-conquer-and-recurrences#inversions) in the same time.
>
> ```c id="smaller-core"
> void count_smaller(const int *nums, int n, int *out) {
>     int vals[MAXN];
>     for (int i = 0; i < n; i++)
>         vals[i] = nums[i];
>     qsort(vals, n, sizeof vals[0], cmp);
>     m = 0;                               // keep one copy of each value
>     for (int i = 0; i < n; i++)
>         if (m == 0 || vals[i] != vals[m - 1])
>             vals[m++] = vals[i];
>     for (int i = 0; i <= m; i++)
>         tree[i] = 0;
>     for (int i = n - 1; i >= 0; i--) {   // right to left
>         int r = rank_of(vals, nums[i]);
>         out[i] = prefix(r - 1);          // smaller values already to the right
>         add(r);
>     }
> }
> ```
>
> <details><summary>Full program</summary>
>
> ```c title="smaller.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> #define MAXN 100
>
> int tree[MAXN + 1], m;   // a Fenwick tree of counts over the ranks 1..m
>
> void add(int i) {
>     for (; i <= m; i += i & -i)
>         tree[i]++;
> }
>
> int prefix(int i) {      // how many inserted values have rank <= i
>     int s = 0;
>     for (; i > 0; i -= i & -i)
>         s += tree[i];
>     return s;
> }
>
> int cmp(const void *x, const void *y) {
>     int a = *(const int *)x, b = *(const int *)y;
>     return (a > b) - (a < b);
> }
>
> int rank_of(const int *vals, int v) {    // 1 + position of v among vals[0..m-1]
>     int lo = 0, hi = m - 1;
>     while (lo < hi) {
>         int mid = lo + (hi - lo) / 2;
>         if (vals[mid] < v) lo = mid + 1;
>         else hi = mid;
>     }
>     return lo + 1;
> }
>
> void count_smaller(const int *nums, int n, int *out) {
>     int vals[MAXN];
>     for (int i = 0; i < n; i++)
>         vals[i] = nums[i];
>     qsort(vals, n, sizeof vals[0], cmp);
>     m = 0;                               // keep one copy of each value
>     for (int i = 0; i < n; i++)
>         if (m == 0 || vals[i] != vals[m - 1])
>             vals[m++] = vals[i];
>     for (int i = 0; i <= m; i++)
>         tree[i] = 0;
>     for (int i = n - 1; i >= 0; i--) {   // right to left
>         int r = rank_of(vals, nums[i]);
>         out[i] = prefix(r - 1);          // smaller values already to the right
>         add(r);
>     }
> }
>
> void show(const int *nums, int n) {
>     int out[MAXN];
>     long long inversions = 0;
>     count_smaller(nums, n, out);
>     for (int i = 0; i < n; i++) {
>         printf("%d%c", out[i], i < n - 1 ? ' ' : '\n');
>         inversions += out[i];
>     }
>     printf("inversions: %lld\n", inversions);
> }
>
> int main(void) {
>     int a[] = {5, 2, 6, 1};
>     int b[] = {3, -1, 3, 2, -1};
>     show(a, 4);
>     show(b, 5);
>     return 0;
> }
> ```
>
> ```text output-of="smaller.c"
> 2 1 1 0
> inversions: 4
> 3 0 2 1 0
> inversions: 6
> ```
>
> </details>
>
> The second test has a negative value and repeated values. Equal values share a rank, and $\text{prefix}(r - 1)$ stops below that rank, so equal elements are not counted as smaller.

**Problem 4.** Given a sequence of point updates and range-minimum queries on an array of $n$ integers, which structure would you use, and what does each operation cost?

> [!SOLUTION] Show solution
>
> 1. A Fenwick tree does not fit: the minimum of $a[l..r]$ cannot be obtained from two prefix minima, and an element that increases cannot be removed from a minimum.
> 2. A segment tree with $\min$ as the combining operation and `INT_MAX` as the identity answers both. A query enters at most four nodes per level and an update recomputes one node per level, so each costs $\Theta(\log n)$, after a $\Theta(n)$ build.
> 3. If the updates were range assignments or range adds, the same tree would take lazy tags, and the costs would stay $\Theta(\log n)$.

> [!DEEPER] Going deeper: counting ranges with a bounded sum
> The task is to count the ranges $a[i..j]$ with a sum between `lower` and `upper` inclusive. With prefix sums, a range sum is $P[j+1] - P[i]$, so the task is to count the pairs $i < k$ with
>
> $$
> P[k] - \text{upper} \le P[i] \le P[k] - \text{lower}.
> $$
>
> Scan $k$ from left to right with a Fenwick tree of counts over the compressed prefix values. At each $k$, binary search for the ranks of the two bounds, add the count of earlier prefixes between them (two prefix queries), then insert $P[k]$. For `nums` = [-2, 5, -1] with bounds -2 and 2, the prefix sums are 0, -2, 3, 2, and the three ranges with sums -2, -1 and 2 qualify. The total cost is $\Theta(n \log n)$; a merge sort over the prefix array that counts pairs during the merges is the other standard solution.

<Quiz id="q8" />

## Practice {#practice}

> [!NOTE] Practice
> - [Closest value at least x away](/segment-and-fenwick-trees-problems-1#lc2817)
> - [Left more than double the right](/segment-and-fenwick-trees-problems-2#lc493)
> - [Planks between posts on a road](/segment-and-fenwick-trees-problems-3#lc3161)
> - Harder: the [Round 2 chapters](/segment-and-fenwick-trees-problems-4) of this pattern.

The next chapter, [graphs](/introduction-to-graphs), leaves arrays and trees behind for structures in which any element may be linked to any other.
