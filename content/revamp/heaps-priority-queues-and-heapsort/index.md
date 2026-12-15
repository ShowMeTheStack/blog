---
title: "Heaps, Priority Queues and Heapsort"
slug: "heaps-priority-queues-and-heapsort"
date: "2025-11-18T04:58:19.530Z"
updated: "2026-12-14"
description: "A binary heap keeps the largest key of a collection at the front of an array, at logarithmic cost per change. This chapter builds the heap and its priority-queue operations in C, derives why building a heap takes linear time, sorts with it, and uses heaps for top-k, k-way merging and running medians."
tags: [data-structures, heap, priority-queue, heapsort, sorting, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 34
teaches: [binary-heap, shape-property, heap-order-property, array-index-math, sift-up, sift-down, extract-max, build-heap-linear-time, priority-queue-adt, pq-implementation-comparison, decrease-increase-key, heapsort, heapsort-not-stable, top-k-with-min-heap, k-way-merge, median-with-two-heaps]
mentions: [complete-binary-tree, array-representation-index-math, height-depth-level, queue-adt, fifo, stability, in-place-sorting, adaptive-sorting, quickselect, introsort, dijkstra-with-heap, prim, huffman-coding, priority-scheduling, merge-sort, bst-property, treap, comparison-sort-lower-bound, frequency-counting, big-theta, recursion-stack-space]
prerequisites: [introduction-to-trees, introduction-to-queues, performance-of-algorithms]
merged_from: [heaps-priority-queues-and-heapsort]
---

An emergency room does not treat patients in the order they arrive. Each new patient gets an urgency score, and whenever a doctor becomes free, the most urgent patient waiting is called next. An operating system picks the next process to run in a similar way, and a route planner repeatedly expands the nearest unexplored place. All three need a collection that accepts new items at any time and hands out the most important one on request. This chapter builds that collection, the priority queue, on a binary heap: a complete binary tree stored in a plain array.

**Prerequisites:** [Trees and binary trees](/introduction-to-trees#kinds) for complete trees, height (counted in nodes in this series) and [storing a tree in an array](/introduction-to-trees#array); [queues](/introduction-to-queues) for the queue interface; [asymptotic analysis](/performance-of-algorithms) for $\Theta$ and $O$.

## The priority queue {#pq-adt}

A [queue](/introduction-to-queues) hands out items in the order they arrived. A priority queue hands them out in order of a key, the priority, which the user supplies with each item.

> [!DEFINITION] Priority queue
> A max-priority queue holds a collection of keys, often with data attached, and supports **insert** (add a key), **find-max** (return the largest key without removing it, also called peek) and **extract-max** (remove and return the largest key), together with size and is-empty. A min-priority queue does the same with the smallest key.

A priority queue is an abstract data type: it says what the operations do and leaves open how the keys are stored. An ordinary queue is a special case, a min-priority queue whose key is the arrival time.

Several familiar structures can implement the interface. Their worst-case costs for a queue of $n$ keys are:

| Implementation | insert | find-max | extract-max | build from $n$ keys |
|:--|:--|:--|:--|:--|
| Unsorted array | $\Theta(1)$ | $\Theta(n)$ | $\Theta(n)$ | $\Theta(n)$ |
| Sorted array | $\Theta(n)$ | $\Theta(1)$ | $\Theta(1)$ | $\Theta(n \log n)$ |
| Sorted linked list | $\Theta(n)$ | $\Theta(1)$ | $\Theta(1)$ | $\Theta(n \log n)$ |
| Balanced BST | $\Theta(\log n)$ | $\Theta(\log n)$ | $\Theta(\log n)$ | $\Theta(n \log n)$ |
| Binary heap | $\Theta(\log n)$ | $\Theta(1)$ | $\Theta(\log n)$ | $\Theta(n)$ |

The unsorted array appends in constant time but must scan every key to find the largest. The sorted array keeps the largest key at its end, but an insert shifts up to $n$ keys to make room, even though binary search finds the place in $\Theta(\log n)$ comparisons. A balanced [binary search tree](/binary-search-trees), such as an [AVL tree](/avl-trees) or a [red-black tree](/red-black-trees), is logarithmic everywhere, and it can do much more than a priority queue needs: search for any key, list the keys in order, find a successor.

The binary heap gives up those extra abilities. It cannot search for an arbitrary key faster than $\Theta(n)$, and it does not keep the keys sorted. In return it needs no pointers at all, keeps the maximum in the first slot of an array, and builds itself from $n$ keys in linear time.

## The binary heap {#binary-heap}

> [!DEFINITION] Binary max-heap
> A binary max-heap is a binary tree with two properties.
> - **Shape property:** the tree is complete. Every level is full except possibly the last, and the last level is filled from the left.
> - **Heap-order property:** the key of every node is greater than or equal to the keys of its children.
>
> A min-heap reverses the order: every key is less than or equal to its children's keys.

The order property links only a parent with its children, yet it reaches the whole tree. Following any path down from the root, the keys never increase, so the root holds the largest key. With distinct keys, the second largest key must be a child of the root, because every node above it holds a larger key and only the root does.

A heap is much weaker than a binary search tree. The two children of a node are in no particular order, and a key in the left subtree may be larger than a key in the right one. The smallest key of a max-heap sits at one of the leaves, and since leaves make up about half the nodes, finding it costs $\Theta(n)$.

The shape property fixes the height. A complete tree with $n$ nodes has height $\lfloor \log_2 n \rfloor + 1$, counted in nodes: a heap of 6 keys has 3 levels, and a heap of a million keys has 20. Every operation below moves along one path from the root to a leaf, so each costs at most a few steps per level.

### Stored in an array {#array}

Because the tree is complete, its nodes can be numbered level by level from the left, starting at 0, and stored in an array with no gaps. The index arithmetic from [the array representation of trees](/introduction-to-trees#array) then replaces pointers:

$$
\begin{aligned}
\text{left}(i) &= 2i + 1,\\
\text{right}(i) &= 2i + 2,\\
\text{parent}(i) &= \lfloor (i - 1)/2 \rfloor \quad (i > 0).
\end{aligned}
$$

![A max-heap with root 50. Its children are 30 at index 1 and 40 at index 2; 30 has children 10 at index 3 and 20 at index 4, and 40 has the left child 35 at index 5. Below, the same keys as an array: 50, 30, 40, 10, 20, 35, with arrows from a[1] to its children a[3] and a[4].](figures/heap-array.svg)

*Figure 1. The heap 50, 30, 40, 10, 20, 35 as a tree and as the array that stores it.*

In C, `(i - 1) / 2` rounds toward zero, which equals the floor for every $i \ge 1$. At the root it gives 0, so the root would be its own parent; the loops below test `i > 0` before they look for a parent.

Two more facts follow from the numbering. In a heap of $n$ keys, the nodes with at least one child are exactly the indices $0$ to $\lfloor n/2 \rfloor - 1$, and the leaves are the indices $\lfloor n/2 \rfloor$ to $n - 1$. In Figure 1, with $n = 6$, the last parent is index 2 and the leaves are indices 3, 4 and 5. A heap with a gap could not be stored like this; [a gap in the array](/introduction-to-trees#array-gap) wastes slots, and completeness is what removes the gaps.

> [!DEEPER] Going deeper: counting from 1
> Many textbooks store the root at index 1 and leave index 0 unused. Then the children of $i$ are $2i$ and $2i + 1$ and the parent is $\lfloor i/2 \rfloor$, which a compiler can do with shifts. The two numberings describe the same tree; shifting every index by one turns one set of formulas into the other. Mixing them, for example $2i$ and $2i + 1$ on a 0-based array, is a classic bug: the root's left child becomes the root itself.

<Quiz id="q1" />

## Insert: sift up {#sift-up}

A new key must go into the next free slot, index $n$, because that is the only place that keeps the tree complete. In the array it is simply appended. The shape is then right, but the new key may be larger than its parent. It therefore rises: while it is larger than its parent, the two swap places. The treap of the [previous chapter](/splay-trees-and-treaps#treap-insert) climbs the same way, with rotations in place of swaps.

Figure 2 inserts 45 into the heap of Figure 1. The key 45 lands at index 6, whose parent is index $(6-1)/2 = 2$, holding 40. Since $45 > 40$, they swap. Now 45 sits at index 2 with parent 50 at index 0, and $45 \le 50$, so it stops. The insert made 2 key comparisons and 1 swap, and the heap is 50, 30, 45, 10, 20, 35, 40.

![Two rows. First row: the heap 50, 30, 40, 10, 20, 35 with 45 added at index 6 under its parent 40; the edge from 40 to 45 is red because 45 is larger, so they swap. Second row: 45 at index 2 under the root 50, with a green edge: 45 is not larger than 50, so it stops.](figures/sift-up.svg)

*Figure 2. Inserting 45. The new key climbs one level, then stops below 50.*

```c id="insert"
// max-heap: the key at i rises while its parent is smaller
static void sift_up(int a[], int i)
{
    while (i > 0) {
        int p = (i - 1) / 2;
        if (a[p] >= a[i])
            break;              // the parent is at least as big: done
        swap(&a[p], &a[i]);
        i = p;
    }
}

bool heap_insert(struct heap *h, int key)
{
    if (h->size == CAP)
        return false;           // full: report it, store nothing
    h->a[h->size] = key;        // the next leaf keeps the tree complete
    sift_up(h->a, h->size);
    h->size++;
    return true;
}
```

<StruxReplay input="verify/strux/heap-insert-45.json" label="Watch 45 sift up in Strux" />

The insert returns `false` when the array is full, instead of writing past its end. A version that grows the array by doubling, as in [dynamic arrays](/dynamic-arrays-and-amortized-analysis), would make insert $O(\log n)$ amortized.

**Why it is correct.** Before the insert the array was a heap. While the new key climbs, the only edge that can break the order is the one between it and its current parent. A swap moves the larger key up, and the key that moves down was already an ancestor of everything below, so it is at least as large as all of it. When the loop stops, either at the root or below a parent that is at least as large, no edge is broken.

**Cost.** The key climbs at most one level per swap, and when the heap holds $n$ keys after the insert, the new leaf lies $\lfloor \log_2 n \rfloor$ levels below the root. An insert therefore makes at most $\lfloor \log_2 n \rfloor$ swaps and at most one comparison more than it swaps. The worst case, $\Theta(\log n)$, happens when keys arrive in increasing order: each new key is the largest so far and climbs to the root. The best case is $\Theta(1)$, a key no larger than its parent.

<Quiz id="q2" />

## Extract-max: sift down {#sift-down}

Find-max simply returns `a[0]`. Extract-max must also remove it, which leaves a hole at the root. The only slot the heap can give up without losing its shape is the last one, index $n - 1$. So the last key moves into the root, the size shrinks by one, and that key, usually small, sinks: it compares itself with the **larger** of its children and swaps with it while that child is bigger. The larger child must be the one to move up, because it becomes the parent of the other child.

Figure 3 extracts the maximum from the heap 50, 45, 20, 10, 30. The function saves 50 to return it, and the last key, 30, moves to the root. Its children are 45 and 20, the larger is 45, and $30 < 45$, so they swap. At index 1, 30 has a single child, 10, and $30 \ge 10$, so it stops. The heap is 45, 30, 20, 10, after 3 key comparisons and 1 swap.

![Three rows. (a) The heap 50, 45, 20, 10, 30, with the root and the last key 30 marked. (b) 30 has moved to the root and the last slot is empty; the edge to its larger child 45 is red, so they swap. (c) The heap 45, 30, 20, 10, where 30 sits above its only child 10 and stops.](figures/extract-max.svg)

*Figure 3. Extract-max moves the last key to the root and lets it sink past the larger child.*

```c id="extract"
// the key at i sinks below its larger child until no child is bigger;
// the heap is a[0..n-1]
static void sift_down(int a[], int n, int i)
{
    while (2 * i + 1 < n) {
        int c = 2 * i + 1;               // the left child
        if (c + 1 < n && a[c + 1] > a[c])
            c++;                         // the right child is larger
        if (a[i] >= a[c])
            break;
        swap(&a[i], &a[c]);
        i = c;
    }
}

bool heap_extract_max(struct heap *h, int *out)
{
    if (h->size == 0)
        return false;           // empty: nothing to return
    *out = h->a[0];
    h->size--;
    h->a[0] = h->a[h->size];    // the LAST key fills the hole at the root
    sift_down(h->a, h->size, 0);
    return true;
}
```

<StruxReplay input="verify/strux/heap-extract-old.json" label="Watch the maximum come out in Strux" />

An empty heap has no maximum, so `heap_extract_max` returns `false` and leaves `*out` alone. Returning a sentinel such as $-1$ would be wrong as soon as $-1$ is a real key. The test `c + 1 < n` matters as well: the last parent can have a left child and no right child, and without the test the code would read past the heap.

**Cost.** Each level costs at most 2 key comparisons, one between the children and one with the parent, and a complete tree has $\lfloor \log_2 n \rfloor$ levels below the root. Extract-max therefore makes at most $2\lfloor \log_2 n \rfloor$ comparisons, $\Theta(\log n)$ in the worst case.

<Quiz id="q3" />

## Changing a priority {#change-key}

Some algorithms change the priority of a key that is already in the queue. In a max-heap, an **increase-key** can only break the edge to the parent, so the key sifts up; a **decrease-key** can only break the edges to the children, so it sifts down. In the heap 50, 30, 45, 10, 20, 35, 40, raising the key at index 4 from 20 to 60 swaps it with 30 and then with 50, giving 60, 50, 45, 10, 30, 35, 40.

Deleting an arbitrary entry uses the same repair. The last key moves into the vacated slot and is then treated as a changed key, which may have to move **up** as well as down. In the heap 100, 50, 90, 40, 45, 80, 85, deleting the entry at index 3 (key 40) moves the last key, 85, into index 3. Its new parent is 50, so 85 must rise past it, and the heap becomes 100, 85, 90, 50, 45, 80. Code that only sifts down after a deletion leaves 85 below 50.

```c id="change-key"
// give the entry at index i a new key, then repair the heap
bool heap_change_key(struct heap *h, int i, int key)
{
    if (i < 0 || i >= h->size)
        return false;
    int old = h->a[i];
    h->a[i] = key;
    if (key > old)
        sift_up(h->a, i);               // bigger: it may rise
    else
        sift_down(h->a, h->size, i);    // smaller: it may sink
    return true;
}

// delete the entry at index i: the last key takes its place
bool heap_remove_at(struct heap *h, int i)
{
    if (i < 0 || i >= h->size)
        return false;
    h->size--;
    if (i < h->size)
        heap_change_key(h, i, h->a[h->size]);
    return true;
}
```

Both functions need the index of the entry. A heap cannot find a key quickly, so programs that change priorities keep a second array, `pos[id]`, which records where each item sits in the heap and is updated on every swap. Such an indexed priority queue changes a key in $\Theta(\log n)$. A simpler alternative, often used with [Dijkstra's algorithm](/shortest-paths#dijkstra-heap), is lazy deletion: insert the item again with its new priority and skip outdated entries when they come out.

<details><summary>Full program</summary>

```c title="heap.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 16

struct heap {
    int a[CAP];   // the keys are a[0..size-1]
    int size;
};

static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

// max-heap: the key at i rises while its parent is smaller
static void sift_up(int a[], int i)
{
    while (i > 0) {
        int p = (i - 1) / 2;
        if (a[p] >= a[i])
            break;              // the parent is at least as big: done
        swap(&a[p], &a[i]);
        i = p;
    }
}

bool heap_insert(struct heap *h, int key)
{
    if (h->size == CAP)
        return false;           // full: report it, store nothing
    h->a[h->size] = key;        // the next leaf keeps the tree complete
    sift_up(h->a, h->size);
    h->size++;
    return true;
}

// the key at i sinks below its larger child until no child is bigger;
// the heap is a[0..n-1]
static void sift_down(int a[], int n, int i)
{
    while (2 * i + 1 < n) {
        int c = 2 * i + 1;               // the left child
        if (c + 1 < n && a[c + 1] > a[c])
            c++;                         // the right child is larger
        if (a[i] >= a[c])
            break;
        swap(&a[i], &a[c]);
        i = c;
    }
}

bool heap_extract_max(struct heap *h, int *out)
{
    if (h->size == 0)
        return false;           // empty: nothing to return
    *out = h->a[0];
    h->size--;
    h->a[0] = h->a[h->size];    // the LAST key fills the hole at the root
    sift_down(h->a, h->size, 0);
    return true;
}

bool heap_peek(const struct heap *h, int *out)
{
    if (h->size == 0)
        return false;
    *out = h->a[0];
    return true;
}

// give the entry at index i a new key, then repair the heap
bool heap_change_key(struct heap *h, int i, int key)
{
    if (i < 0 || i >= h->size)
        return false;
    int old = h->a[i];
    h->a[i] = key;
    if (key > old)
        sift_up(h->a, i);               // bigger: it may rise
    else
        sift_down(h->a, h->size, i);    // smaller: it may sink
    return true;
}

// delete the entry at index i: the last key takes its place
bool heap_remove_at(struct heap *h, int i)
{
    if (i < 0 || i >= h->size)
        return false;
    h->size--;
    if (i < h->size)
        heap_change_key(h, i, h->a[h->size]);
    return true;
}

static void print_heap(const char *what, const struct heap *h)
{
    printf("%s", what);
    for (int i = 0; i < h->size; i++)
        printf(" %d", h->a[i]);
    printf("\n");
}

int main(void)
{
    struct heap h = {.size = 0};
    int start[] = {50, 30, 40, 10, 20, 35};
    for (int k = 0; k < 6; k++)
        heap_insert(&h, start[k]);
    heap_insert(&h, 45);
    print_heap("insert 45:", &h);

    struct heap g = {{50, 45, 20, 10, 30}, 5};
    int top;
    if (heap_extract_max(&g, &top))
        printf("extract-max returns %d\n", top);
    print_heap("heap now:", &g);

    heap_change_key(&h, 4, 60);
    print_heap("key at 4 becomes 60:", &h);
    struct heap r = {{100, 50, 90, 40, 45, 80, 85}, 7};
    heap_remove_at(&r, 3);
    print_heap("remove index 3:", &r);

    printf("extract until empty:");
    while (heap_extract_max(&h, &top))
        printf(" %d", top);
    printf("\n");
    printf("peek on the empty heap: %s\n", heap_peek(&h, &top) ? "a key" : "refused");
    return 0;
}
```

```text output-of="heap.c"
insert 45: 50 30 45 10 20 35 40
extract-max returns 50
heap now: 45 30 20 10
key at 4 becomes 60: 60 50 45 10 30 35 40
remove index 3: 100 85 90 50 45 80
extract until empty: 60 50 45 40 35 30 10
peek on the empty heap: refused
```

</details>

> [!STRUX] Practice in Strux
> - [Heaps and tries](strux:course/heaps-tries) is a guided sequence through insert, extract-max and build-heap, with a note on what to watch at each step.
> - [Priority queue: change a priority](strux:topic/pq-change) changes one entry of a min-heap; predict for each preset whether the entry will rise or sink before you press play.

<Quiz id="q4" />

## Building a heap in linear time {#build-heap}

To turn an array of $n$ keys into a heap, one could insert the keys one by one. With increasing keys every insert climbs to the root, so this costs $\Theta(n \log n)$ in the worst case. Floyd's bottom-up method is faster. Every leaf is already a one-key heap, so it starts at the last parent, index $\lfloor n/2 \rfloor - 1$, and sifts down every node from there back to the root. When node $i$ is processed, both of its subtrees are already heaps, so a single sift-down makes the subtree at $i$ a heap as well.

```c id="build"
// turn any array into a max-heap, from the last parent back to the root
void build_heap(int a[], int n)
{
    for (int i = n / 2 - 1; i >= 0; i--)
        sift_down(a, n, i);
}
```

Take the array 12, 35, 7, 41, 20, 9, 60, 3, 50, 28. With $n = 10$ the loop starts at index 4 and the keys at indices 5 to 9, the leaves, get no sift of their own. Key 20 swaps with its only child 28; 41 swaps with 50; 7 swaps with 60; 35 sinks two levels, past 50 and then 41; finally 12 swaps with 60 and stops above 9 and 7. The heap is 60, 50, 12, 41, 28, 9, 7, 3, 35, 20, after 6 swaps and 13 key comparisons.

<StruxReplay input="verify/strux/heap-build-mixed.json" label="Watch the bottom-up build in Strux" />

Strux's comparison counter shows 22 for this build, because it also counts the child tests where the child is missing. The swaps and the final array agree.

### Why the build is linear {#build-linear}

A key can sink at most as many levels as there are below it. Half the nodes are leaves and cannot sink at all, a quarter can sink at most one level, an eighth at most two, and so on. Figure 4 shows the count for a perfect tree of 15 keys: at most 11 swaps, fewer than the number of keys.

![A perfect binary tree of 15 nodes; each node shows how many levels its key can sink: 3 at the root, 2 at the two nodes below it, 1 at the four nodes of the next level and 0 at the eight leaves. Below: at most 8·0 + 4·1 + 2·2 + 1·3 = 11 swaps.](figures/sink-heights.svg)

*Figure 4. The many nodes near the bottom can sink only a little, and the few that can sink far are near the top.*

For $n$ keys, about $n/2^{h+1}$ nodes can sink $h$ levels, so the total number of swaps is at most

$$
\begin{aligned}
&\frac{n}{4}\cdot 1 + \frac{n}{8}\cdot 2 + \frac{n}{16}\cdot 3 + \cdots\\
&\quad= n \sum_{h \ge 1} \frac{h}{2^{h+1}} = n.
\end{aligned}
$$

A sift-down from a node with $h$ levels below it makes at most $2h$ comparisons, two for each level it examines, so the build makes fewer than $2n$ comparisons and runs in $\Theta(n)$ time. Repeated inserts are slower for the opposite reason: there the many nodes near the bottom are the ones that may travel the whole height.

The program below counts both methods on increasing keys, the worst case for inserts. For a million keys the bottom-up build makes 999,988 swaps, fewer than one per key, while a million inserts make 17,951,445.

<details><summary>Full program</summary>

```c title="build.c"
#include <stdbool.h>
#include <stdio.h>

#define BIG 1000000

static long cmps, swaps;        // key comparisons and swaps so far

static bool greater(int x, int y)
{
    cmps++;
    return x > y;
}

static void swap(int *x, int *y)
{
    swaps++;
    int t = *x;
    *x = *y;
    *y = t;
}

// the same sift_down as before, with every key comparison counted
static void sift_down(int a[], int n, int i)
{
    while (2 * i + 1 < n) {
        int c = 2 * i + 1;
        if (c + 1 < n && greater(a[c + 1], a[c]))
            c++;
        if (!greater(a[c], a[i]))      // a[i] >= a[c]
            break;
        swap(&a[i], &a[c]);
        i = c;
    }
}

// turn any array into a max-heap, from the last parent back to the root
void build_heap(int a[], int n)
{
    for (int i = n / 2 - 1; i >= 0; i--)
        sift_down(a, n, i);
}

// n inserts into an initially empty heap, for comparison
static void insert_all(int a[], int n)
{
    for (int k = 1; k < n; k++)
        for (int i = k; i > 0 && greater(a[i], a[(i - 1) / 2]); i = (i - 1) / 2)
            swap(&a[i], &a[(i - 1) / 2]);
}

static void print(const char *what, const int a[], int n)
{
    printf("%s", what);
    for (int i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

static int big[BIG];

int main(void)
{
    int a[] = {12, 35, 7, 41, 20, 9, 60, 3, 50, 28};
    print("before:", a, 10);
    build_heap(a, 10);
    print("after: ", a, 10);
    printf("%ld swaps, %ld key comparisons\n", swaps, cmps);

    int sizes[] = {1000, BIG};
    for (int s = 0; s < 2; s++) {
        int n = sizes[s];
        for (int i = 0; i < n; i++)
            big[i] = i + 1;                 // increasing keys
        cmps = swaps = 0;
        build_heap(big, n);
        printf("n = %d, build_heap: %ld swaps, %ld comparisons\n", n, swaps, cmps);
        for (int i = 0; i < n; i++)
            big[i] = i + 1;
        cmps = swaps = 0;
        insert_all(big, n);
        printf("n = %d, %d inserts: %ld swaps, %ld comparisons\n", n, n, swaps, cmps);
    }
    return 0;
}
```

```text output-of="build.c"
before: 12 35 7 41 20 9 60 3 50 28
after:  60 50 12 41 28 9 7 3 35 20
6 swaps, 13 key comparisons
n = 1000, build_heap: 992 swaps, 1982 comparisons
n = 1000, 1000 inserts: 7987 swaps, 7987 comparisons
n = 1000000, build_heap: 999988 swaps, 1999974 comparisons
n = 1000000, 1000000 inserts: 17951445 swaps, 17951445 comparisons
```

</details>

> [!DEEPER] Going deeper: the exact bound
> The sum $\sum_{h \ge 1} h x^h = x/(1-x)^2$ is the derivative of the geometric series multiplied by $x$; at $x = 1/2$ it equals 2, so $\sum_{h \ge 1} h/2^{h+1} = 1$. For a perfect tree with $n = 2^k - 1$ keys the count is exact:
>
> $$
> \begin{aligned}
> \sum_{h=0}^{k-1} h\,2^{k-1-h} &= 2^k - k - 1\\
> &= n - \log_2(n+1).
> \end{aligned}
> $$
>
> For 15 keys this is $16 - 4 - 1 = 11$, as in Figure 4. For any $n$, the sum of the distances a key can sink is $n$ minus the number of 1 bits in the binary form of $n$. For $n = 1000$, binary 1111101000, that is $1000 - 6 = 994$, and the program's increasing keys made 992 swaps.

> [!STRUX] Practice in Strux
> - [Build a heap bottom-up against insert](strux:compare/heap-build,heap-insert) runs both on the same keys; type 10, 20, 30, 40, 50, 60, 70 into both and compare the swap counters.
> - [Heap sort against merge sort](strux:compare/heap-sort,merge-sort) is useful after the next section; type 4, 10, 3, 5, 1 into both.

<Quiz id="q5" />

<Quiz id="q6" />

## Heapsort {#heapsort}

A max-heap hands out its keys from largest to smallest, and the slot it gives up at each extraction is exactly where the extracted key belongs in sorted order. Heapsort uses this to sort an array in place, in two phases:

1. Build a max-heap from the whole array, bottom-up.
2. For `end` from $n - 1$ down to 1, swap `a[0]`, the largest key left, with `a[end]`, then sift the new root down in the heap `a[0..end-1]`. Each round fixes one more key at the right-hand end.

```c id="heapsort"
void heap_sort(int a[], int n)
{
    for (int i = n / 2 - 1; i >= 0; i--)    // phase 1: build a max-heap
        sift_down(a, n, i);
    for (int end = n - 1; end > 0; end--) { // phase 2: a[end] gets the max
        swap(&a[0], &a[end]);
        sift_down(a, end, 0);               // the heap is now a[0..end-1]
    }
}
```

Figure 5 sorts 4, 10, 3, 5, 1. The build lets 4 sink past 10 and then past 5, giving the heap 10, 5, 3, 4, 1. Round 1 swaps 10 to the end; the new root 1 sinks past 5 and 4, leaving 5, 4, 3, 1 in the heap. Round 2 puts 5 in place and 1 sinks past 4. Round 3 puts 4 in place, and 3 stays above 1. Round 4 swaps 3 and 1, and the array is sorted: 1, 3, 4, 5, 10. In total the sort made 12 key comparisons and 9 swaps, 4 of them root swaps.

![Six rows of five cells. Input 4, 10, 3, 5, 1. Max-heap: 10, 5, 3, 4, 1. Round 1: 5, 4, 3, 1 and the sorted 10. Round 2: 4, 1, 3 and the sorted 5, 10. Round 3: 3, 1 and the sorted 4, 5, 10. Round 4: 1, 3, 4, 5, 10, all sorted.](figures/heapsort-trace.svg)

*Figure 5. Heapsort on 4, 10, 3, 5, 1. The shaded cells on the right are in their final places.*

<StruxReplay input="verify/strux/heapsort-old.json" label="Watch heapsort in Strux" />

Strux counts 14 comparisons here, for the same reason as in the build: it also counts the test for a right child that does not exist.

**Time.** The build takes $\Theta(n)$, and each of the $n - 1$ rounds makes at most $2\lfloor \log_2 n \rfloor$ comparisons, so heapsort's worst case is $O(n \log n)$, and with the [lower bound of the next chapter](/sorting-lower-bound-and-linear-sorts#lower-bound), $\Theta(n \log n)$. Unlike [quicksort](/quick-sort), it has no bad inputs. It is not [adaptive](/introduction-to-sorting#adaptive-online) either: for 1000 distinct keys, sorted input costs 17,583 comparisons and reversed input 15,965, both a little below $2n\log_2 n \approx 19{,}932$. Sorted input is in fact slightly worse, partly because a reversed array is already a max-heap, so its build makes about half as many comparisons. Only many equal keys make it fast: when all keys are equal, every sift stops at once, after at most two comparisons, and the sort takes linear time.

**Space.** Heapsort needs $\Theta(1)$ auxiliary space, because `sift_down` is a loop. The recursive sift-down found in many books uses one stack frame per level, $\Theta(\log n)$ in all.

**Stability.** Heapsort is not [stable](/introduction-to-sorting#stable). Sort the records $(5, a)$, $(5, b)$, $(3, c)$ by their numbers. The array is already a max-heap, because ties never swap. Round 1 swaps $(5, a)$ to the last place, past $(5, b)$; then $(5, b)$ rises to the root and round 2 places it in the middle. The result is $(3, c)$, $(5, b)$, $(5, a)$, with the two 5s reversed. The long jump from the root to the end of the array is what breaks the original order.

**In practice.** A sift-down jumps from index $i$ to $2i + 1$, far apart in memory once the heap is large, so heapsort uses the cache worse than quicksort and is usually slower. Library sorts use it as a safety net: [introsort](/quick-sort#in-practice) runs quicksort and switches to heapsort when the recursion gets too deep, which guarantees $O(n \log n)$. [Merge sort](/merge-sort) is the choice when stability matters, at the cost of $\Theta(n)$ extra memory.

<details><summary>Full program</summary>

```c title="heapsort.c"
#include <stdbool.h>
#include <stdio.h>

#define N 1000

static long cmps, swaps;        // key comparisons and swaps so far

static bool greater(int x, int y)
{
    cmps++;
    return x > y;
}

static void swap(int *x, int *y)
{
    swaps++;
    int t = *x;
    *x = *y;
    *y = t;
}

static void sift_down(int a[], int n, int i)
{
    while (2 * i + 1 < n) {
        int c = 2 * i + 1;
        if (c + 1 < n && greater(a[c + 1], a[c]))
            c++;
        if (!greater(a[c], a[i]))      // a[i] >= a[c]
            break;
        swap(&a[i], &a[c]);
        i = c;
    }
}

void heap_sort(int a[], int n)
{
    for (int i = n / 2 - 1; i >= 0; i--)    // phase 1: build a max-heap
        sift_down(a, n, i);
    for (int end = n - 1; end > 0; end--) { // phase 2: a[end] gets the max
        swap(&a[0], &a[end]);
        sift_down(a, end, 0);               // the heap is now a[0..end-1]
    }
}

int main(void)
{
    int a[] = {4, 10, 3, 5, 1};
    heap_sort(a, 5);
    printf("sorted:");
    for (int i = 0; i < 5; i++)
        printf(" %d", a[i]);
    printf("\n%ld key comparisons, %ld swaps\n", cmps, swaps);

    static int b[N];
    for (int i = 0; i < N; i++)
        b[i] = i + 1;                       // already sorted
    cmps = swaps = 0;
    heap_sort(b, N);
    printf("n = %d, sorted input:   %ld comparisons\n", N, cmps);
    for (int i = 0; i < N; i++)
        b[i] = N - i;                       // reversed
    cmps = swaps = 0;
    heap_sort(b, N);
    printf("n = %d, reversed input: %ld comparisons\n", N, cmps);
    return 0;
}
```

```text output-of="heapsort.c"
sorted: 1 3 4 5 10
12 key comparisons, 9 swaps
n = 1000, sorted input:   17583 comparisons
n = 1000, reversed input: 15965 comparisons
```

</details>

<Quiz id="q7" />

## Heaps in problems {#patterns}

Many interview problems are solved with a small heap that holds only the candidates that still matter. The three functions below use a min-heap of `struct item` entries, each a key with a source number; the full program at the end of the section has its push, pop and sift-down.

### The k largest with a min-heap of size k {#top-k}

To find the $k$ largest of $n$ values, sorting costs $\Theta(n \log n)$. A better plan keeps the $k$ largest values seen so far in a **min**-heap. Its root is the smallest of them, the one to evict. Each new value is compared with the root, and if it is larger it replaces the root and sinks.

```c id="top-k"
// keep the k largest values seen so far; the root is the smallest of them
void k_largest(const int v[], int n, int k, struct minheap *h)
{
    h->size = 0;
    for (int j = 0; j < n; j++) {
        if (h->size < k)
            mh_push(h, v[j], 0);
        else if (v[j] > h->a[0].key) {
            h->a[0].key = v[j];         // it replaces the smallest of the k
            mh_sift_down(h, 0);
        }
    }
}
```

On the stream 7, 42, 15, 3, 88, 23, 61, 9, 50 with $k = 3$, the first three values fill the heap. Of the remaining six, 88, 23, 61 and 50 are larger than the root at their turn and replace it, while 3 and 9 are rejected with one comparison each. The heap ends with 50, 61, 88, and its root, 50, is the 3rd largest value.

Each value costs at most one comparison and a sift-down in a heap of $k$ keys, so the method takes $O(n \log k)$ time and $\Theta(k)$ space, and it works on a stream too large to hold in memory. [Quickselect](/quick-sort#quickselect) finds the $k$-th largest in expected $\Theta(n)$ time, but it needs all values at once and reorders them.

### Merging k sorted lists {#k-way-merge}

To merge $k$ sorted lists, a min-heap holds the front key of each list. The smallest of all remaining keys is always at its root. Extract it, write it out, and push the next key from the same list, which is why every entry carries its list number.

```c id="k-way-merge"
// list i holds len[i] sorted keys; write all of them, in order, to out
int merge_k(const int *list[], const int len[], int k, int out[])
{
    struct minheap h = {.size = 0};
    int next[CAP] = {0};                // the next unread position of each list
    for (int i = 0; i < k; i++)
        if (len[i] > 0) {
            mh_push(&h, list[i][0], i);
            next[i] = 1;
        }
    int n = 0;
    struct item it;
    while (mh_pop(&h, &it)) {           // the smallest front key of all lists
        out[n++] = it.key;
        int s = it.src;
        if (next[s] < len[s])
            mh_push(&h, list[s][next[s]++], s);   // its successor joins
    }
    return n;
}
```

Merging 2, 9, 20 with 4, 5, 30 and 1, 12, the heap starts with 2, 4 and 1. It outputs 1 and takes 12 from the same list, outputs 2 and takes 9, and so on, producing 1, 2, 4, 5, 9, 12, 20, 30. With $N$ keys in all, the heap never holds more than $k$ entries, so the merge costs $O(N \log k)$. Merging with $k = 2$ is the merge step of [merge sort](/merge-sort); larger $k$ is the merge phase of external sorting, where sorted runs on disk are combined.

### The median of a stream {#median}

The median of a growing stream can be kept with two heaps. A max-heap `low` holds the smaller half of the values and a min-heap `high` the larger half. The sizes are kept equal, or `low` has one more. The median is then the root of `low`, or the average of the two roots. Each new value goes into `low` if it is at most the root of `low`, and into `high` otherwise; if the sizes are then out of balance, one root moves to the other heap.

```c id="median"
// low is a max-heap (it stores -x, so its root is minus the largest key);
// high is a min-heap; low holds the smaller half and at most one key more
void median_add(struct minheap *low, struct minheap *high, int x)
{
    struct item t;
    if (low->size == 0 || x <= -low->a[0].key)
        mh_push(low, -x, 0);
    else
        mh_push(high, x, 0);
    if (low->size > high->size + 1) {           // low too big: move its max
        mh_pop(low, &t);
        mh_push(high, -t.key, 0);
    } else if (high->size > low->size) {        // high too big: move its min
        mh_pop(high, &t);
        mh_push(low, -t.key, 0);
    }
}

double median(const struct minheap *low, const struct minheap *high)
{
    if (low->size > high->size)
        return -low->a[0].key;
    return ((double)-low->a[0].key + high->a[0].key) / 2.0;
}
```

The code builds the max-heap from the same min-heap by storing $-x$: the smallest of the negated keys is minus the largest key. This trick fails for the most negative `int`, whose negation overflows; a real program would add a comparison flag to the heap instead. The average converts to double before adding, because the sum of two large keys can overflow an int.

For the stream 5, 15, 1, 3, 8 the heaps evolve as follows.

| Value | `low` (max-heap) | `high` (min-heap) | Median |
|:--|:--|:--|:--|
| 5 | 5 | | 5 |
| 15 | 5 | 15 | 10 |
| 1 | 1, 5 | 15 | 5 |
| 3 | 1, 3 | 5, 15 | 4 |
| 8 | 1, 3, 5 | 8, 15 | 5 |

When 3 arrives it goes into `low`, which then holds three values against one, so the largest of them, 5, moves to `high`. Each insert costs $O(\log n)$ and the median is read in $\Theta(1)$.

<details><summary>Full program</summary>

```c title="patterns.c"
#include <stdbool.h>
#include <stdio.h>

#define CAP 64

struct item {
    int key;
    int src;      // where the key came from (a list number), if anyone cares
};

struct minheap {
    struct item a[CAP];
    int size;
};

static void swap(struct item *x, struct item *y)
{
    struct item t = *x;
    *x = *y;
    *y = t;
}

bool mh_push(struct minheap *h, int key, int src)
{
    if (h->size == CAP)
        return false;
    int i = h->size++;
    h->a[i] = (struct item){key, src};
    while (i > 0 && h->a[(i - 1) / 2].key > h->a[i].key) {
        swap(&h->a[(i - 1) / 2], &h->a[i]);
        i = (i - 1) / 2;
    }
    return true;
}

void mh_sift_down(struct minheap *h, int i)
{
    while (2 * i + 1 < h->size) {
        int c = 2 * i + 1;
        if (c + 1 < h->size && h->a[c + 1].key < h->a[c].key)
            c++;                        // the right child is smaller
        if (h->a[i].key <= h->a[c].key)
            break;
        swap(&h->a[i], &h->a[c]);
        i = c;
    }
}

bool mh_pop(struct minheap *h, struct item *out)
{
    if (h->size == 0)
        return false;
    *out = h->a[0];
    h->a[0] = h->a[--h->size];
    mh_sift_down(h, 0);
    return true;
}

// keep the k largest values seen so far; the root is the smallest of them
void k_largest(const int v[], int n, int k, struct minheap *h)
{
    h->size = 0;
    for (int j = 0; j < n; j++) {
        if (h->size < k)
            mh_push(h, v[j], 0);
        else if (v[j] > h->a[0].key) {
            h->a[0].key = v[j];         // it replaces the smallest of the k
            mh_sift_down(h, 0);
        }
    }
}

// list i holds len[i] sorted keys; write all of them, in order, to out
int merge_k(const int *list[], const int len[], int k, int out[])
{
    struct minheap h = {.size = 0};
    int next[CAP] = {0};                // the next unread position of each list
    for (int i = 0; i < k; i++)
        if (len[i] > 0) {
            mh_push(&h, list[i][0], i);
            next[i] = 1;
        }
    int n = 0;
    struct item it;
    while (mh_pop(&h, &it)) {           // the smallest front key of all lists
        out[n++] = it.key;
        int s = it.src;
        if (next[s] < len[s])
            mh_push(&h, list[s][next[s]++], s);   // its successor joins
    }
    return n;
}

// low is a max-heap (it stores -x, so its root is minus the largest key);
// high is a min-heap; low holds the smaller half and at most one key more
void median_add(struct minheap *low, struct minheap *high, int x)
{
    struct item t;
    if (low->size == 0 || x <= -low->a[0].key)
        mh_push(low, -x, 0);
    else
        mh_push(high, x, 0);
    if (low->size > high->size + 1) {           // low too big: move its max
        mh_pop(low, &t);
        mh_push(high, -t.key, 0);
    } else if (high->size > low->size) {        // high too big: move its min
        mh_pop(high, &t);
        mh_push(low, -t.key, 0);
    }
}

double median(const struct minheap *low, const struct minheap *high)
{
    if (low->size > high->size)
        return -low->a[0].key;
    return ((double)-low->a[0].key + high->a[0].key) / 2.0;
}

int main(void)
{
    int v[] = {7, 42, 15, 3, 88, 23, 61, 9, 50};
    struct minheap top = {.size = 0};
    k_largest(v, 9, 3, &top);
    printf("3 largest (heap order):");
    for (int i = 0; i < top.size; i++)
        printf(" %d", top.a[i].key);
    printf("; the 3rd largest is %d\n", top.a[0].key);

    int l0[] = {2, 9, 20}, l1[] = {4, 5, 30}, l2[] = {1, 12};
    const int *lists[] = {l0, l1, l2};
    int len[] = {3, 3, 2}, out[8];
    int n = merge_k(lists, len, 3, out);
    printf("merged:");
    for (int i = 0; i < n; i++)
        printf(" %d", out[i]);
    printf("\n");

    int stream[] = {5, 15, 1, 3, 8};
    struct minheap low = {.size = 0}, high = {.size = 0};
    printf("medians:");
    for (int i = 0; i < 5; i++) {
        median_add(&low, &high, stream[i]);
        printf(" %.1f", median(&low, &high));
    }
    printf("\n");
    return 0;
}
```

```text output-of="patterns.c"
3 largest (heap order): 50 61 88; the 3rd largest is 50
merged: 1 2 4 5 9 12 20 30
medians: 5.0 10.0 5.0 4.0 5.0
```

</details>

> [!STRUX] Practice in Strux
> - [The k largest](strux:topic/heap-kth) keeps a min-heap of size k over a stream; before each step, predict whether the new value replaces the root.
> - [Heap sort](strux:topic/heap-sort) sorts up to 12 values of your own; type a list whose largest value appears twice and watch the first round send the root to the far end, past the other copy.

<Quiz id="q8" />

## Where heaps are used {#uses}

Heaps appear wherever an algorithm repeatedly needs the best remaining candidate. [Dijkstra's shortest paths](/shortest-paths#dijkstra-heap) and [Prim's spanning trees](/minimum-spanning-trees#prim-heap) extract the nearest vertex and decrease keys as edges are relaxed. [Huffman coding](/greedy-algorithms#huffman-algorithm) repeatedly merges the two least frequent symbols. Event-driven simulations and timer queues extract the earliest event, and [priority scheduling](/priority-and-round-robin-scheduling#priority-scheduling) in an operating system picks the most urgent ready process. Randomized search trees combine the two orders: a [treap](/splay-trees-and-treaps#treaps) is a search tree by key and a heap by a random priority.

> [!DEEPER] Going deeper: heaps in libraries, and wider heaps
> **In Java's library**, `PriorityQueue` is a binary min-heap stored in an array, with the children of `queue[n]` at `queue[2*n+1]` and `queue[2*(n+1)]`, the same 0-based arithmetic as this chapter; see [collections in Java](/collections-in-java#queues). C++'s `std::priority_queue` is a max-heap by default, and Python's `heapq` module keeps a min-heap in a plain list.
>
> **d-ary heaps** give every node $d$ children, at $di + 1$ to $di + d$. The tree has about $\log_d n$ levels, so sift-up and increase-key get cheaper, while sift-down compares $d$ children per level. Graph algorithms with many key changes and few extractions benefit from them. Fibonacci heaps go further, with decrease-key in $O(1)$ amortized time, but their constants make binary heaps faster in most practical code.

## Classic interview questions {#interview}

Two of the classic questions, why building a heap is linear and whether heapsort is stable, are answered in [the build section](#build-linear) and [the heapsort section](#heapsort). The others are problems; LeetCode numbers are given for practice.

**Kth largest element in an array (LeetCode 215).** Return the $k$-th largest value of an unsorted array.

> [!SOLUTION] Show solution
> 1. Keep a min-heap of size $k$ as in [the top-k section](#top-k). After all values, its root is the answer.
> 2. The cost is $O(n \log k)$ time and $\Theta(k)$ space.
> 3. Quickselect is the alternative with expected $\Theta(n)$ time; interviewers often ask for both and for when to prefer each (a stream, or a small $k$, favours the heap).

**Kth largest element in a stream (LeetCode 703).** A class receives numbers one at a time and must report the current $k$-th largest after each.

> [!SOLUTION] Show solution
> 1. Keep the min-heap of size $k$ between calls. Each new number is pushed while the heap has fewer than $k$ entries; afterwards it replaces the root only if it is larger.
> 2. The root is the answer after every call, at $O(\log k)$ per number.

**Merge k sorted lists (LeetCode 23).** Merge $k$ sorted linked lists into one sorted list.

> [!SOLUTION] Show solution
> 1. Put the head node of every non-empty list into a min-heap ordered by value.
> 2. Repeatedly extract the smallest node, append it to the result, and push its successor if there is one.
> 3. With $N$ nodes in all this costs $O(N \log k)$ time and $\Theta(k)$ extra space. Merging the lists in pairs, as in bottom-up merge sort, has the same bound.

**Find median from data stream (LeetCode 295).** Support adding a number and reporting the median of all numbers so far.

> [!SOLUTION] Show solution
> 1. Use the two heaps of [the median section](#median): a max-heap for the smaller half and a min-heap for the larger half, with sizes equal or the max-heap one larger.
> 2. Add in $O(\log n)$; the median is one root or the average of both, in $\Theta(1)$.

**Top k frequent elements (LeetCode 347).** Return the $k$ values that occur most often.

> [!SOLUTION] Show solution
> 1. Count occurrences with a hash map, as in [counting with a map](/hashing#frequency-counting).
> 2. Run the top-k method on the (count, value) pairs: a min-heap of size $k$ ordered by count.
> 3. The total is $O(n + m \log k)$ for $m$ distinct values. Bucketing the values by count gives $O(n)$, since a count lies between 1 and $n$.

**K closest points to the origin (LeetCode 973).** Return the $k$ points nearest to $(0, 0)$.

> [!SOLUTION] Show solution
> 1. Keep a **max**-heap of size $k$ ordered by distance, so the farthest of the current candidates sits at the root and is the one to evict.
> 2. Compare squared distances $x^2 + y^2$; the square root changes no comparison.
> 3. The cost is $O(n \log k)$.

**Last stone weight (LeetCode 1046).** Repeatedly smash the two heaviest stones; equal stones vanish, otherwise the difference remains. Return the last weight, or 0.

> [!SOLUTION] Show solution
> 1. Build a max-heap from all weights in $\Theta(n)$.
> 2. While at least two stones remain, extract two and insert their difference if it is positive.
> 3. Each round removes at least one stone, so there are at most $n - 1$ rounds of $O(\log n)$ each.

Heapsort and merge sort both make $\Theta(n \log n)$ comparisons in the worst case. The next chapter, [How fast can we sort?](/sorting-lower-bound-and-linear-sorts#lower-bound), proves that no comparison sort can do better, and then sorts integers faster by not comparing them at all.

## Sources {#sources}

- J. W. J. Williams, "Algorithm 232: Heapsort", Communications of the ACM 7(6), 1964, pp. 347–348, introduced the heap and heapsort.
- R. W. Floyd, "Algorithm 245: Treesort 3", Communications of the ACM 7(12), 1964, p. 701, gave the bottom-up construction.
- T. H. Cormen, C. E. Leiserson, R. L. Rivest and C. Stein, Introduction to Algorithms, chapter "Heapsort", treats heaps, build-heap's linear bound and priority queues with 1-based indices.
