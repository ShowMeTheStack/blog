---
title: "Binary Trees 4: Level by Level and Zigzag Levels"
slug: "binary-trees-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems that read a binary tree row by row with a queue: the keys level by level, and the same rows with every second row written right to left."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 83
teaches: [lc102-binary-tree-level-order-traversal, lc103-binary-tree-zigzag-level-order-traversal]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-3]
merged_from: []
---

The earlier chapters in this group ([listing all root-to-leaf paths, the height-balance check and the diameter](/binary-trees-problems-3)) all follow the recursive pattern from [Binary Tree Problems](/binary-tree-problems#pattern): solve the two subtrees, then combine their answers. Recursion goes deep first, so it meets the nodes in the order of a pre-order walk. A question that asks for the nodes by their distance from the root needs another order, the one from [level order with a queue](/binary-tree-traversals#level-order): take the node that has waited longest, and put its children at the back of the line.

This chapter has two problems that run on that queue. The first lists the keys of a tree level by level. The second lists them in zigzag order, where every second level is written backwards.

## Read the tree level by level {#lc102}

Practise it on LeetCode: 102. Binary Tree Level Order Traversal.

Given a binary tree, list its keys level by level. The root comes first, then the children of the root from left to right, then the grandchildren, and so on, and each level forms its own row. An empty tree has no rows.

The example tree has the root 10 with the children 4 and 15. The key 4 has only a left child, 2, and 2 has only a right child, 3. The key 15 has the children 12 and 18. The programs store a tree as a list in which the children of entry `i` are the entries `2i+1` and `2i+2`, and the value `NIL`, which is -1, marks a place with no node. The list for this tree is `{10, 4, 15, 2, NIL, 12, 18, NIL, 3}`, and `build` turns it into linked nodes. The expected answer has four rows: 10, then 4 and 15, then 2, 12 and 18, then 3.

The function returns the number of levels and fills two arrays. The array `vals` holds all keys in the order they are found, and `sizes[i]` says how many of them belong to level `i`. The caller can then cut `vals` into rows.

### Brute force {#lc102-brute}

The direct approach asks for one level at a time. For a depth `d`, a recursive function walks the tree and collects the nodes that sit exactly `d` steps below the root, visiting the left child before the right child so that the keys come out from left to right. Calling it for every depth from 0 up to the height minus one gives all the rows.

Each call walks the tree from the root, so the cost is the number of levels times the work of one walk, which is $O(n \cdot h)$ for $n$ nodes and height $h$. A balanced tree has a small $h$ and this is acceptable. A chain, in which every node has one child, has $h = n$. A chain of 1000 nodes then costs about 500000 node visits, because the walk for depth $d$ goes down $d$ steps before it finds anything, although a single pass over 1000 nodes ought to be enough.

<details><summary>Brute force program</summary>

```c title="level_order_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
#define NIL (-1)

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* Builds a tree from a list in level order:
   the children of a[i] are a[2i+1] and a[2i+2],
   and NIL means there is no node at that place. */
struct node *build(const int a[], int n, int i)
{
    struct node *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}
#endif

#define MAXQ 64

static int height_lo(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height_lo(t->left);
    r = height_lo(t->right);
    return 1 + (l > r ? l : r);
}

/* Appends to vals[] every key that sits exactly `depth` steps below t,
   left to right. Returns the new fill count k. */
static int at_depth(const struct node *t, int depth,
                    int vals[], int k)
{
    if (t == NULL)
        return k;
    if (depth == 0) {
        vals[k] = t->key;
        return k + 1;
    }
    k = at_depth(t->left, depth - 1, vals, k);
    return at_depth(t->right, depth - 1, vals, k);
}

/* Brute force: for each depth d from 0 to height_lo - 1, walk the whole tree
   and pick up the nodes at depth d. */
int level_order_brute(const struct node *root,
                      int vals[], int sizes[])
{
    int h = height_lo(root), d, k = 0, k2;
    for (d = 0; d < h; d++) {
        k2 = at_depth(root, d, vals, k);
        sizes[d] = k2 - k;
        k = k2;
    }
    return h;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, NIL, 12, 18, NIL, 3};
    struct node *t = build(a, 9, 0);
    int vals[MAXQ], sizes[MAXQ];
    int levels, i, j, k = 0;

    levels = level_order_brute(t, vals, sizes);
    for (i = 0; i < levels; i++) {
        printf("level %d:", i);
        for (j = 0; j < sizes[i]; j++)
            printf(" %d", vals[k++]);
        printf("\n");
    }
    free_tree(t);
    return 0;
}
```

```text output-of="level_order_brute.c"
level 0: 10
level 1: 4 15
level 2: 2 12 18
level 3: 3
```

</details>

### The key observation {#lc102-idea}

The recursion is the cause of the waste: it forgets which nodes it has already seen. Level order wants the nodes in the order they were found, oldest first, and a queue does exactly that. Put the root in the queue. Then repeat: take the node at the front, write down its key, and put its left and right children, when they exist, at the back. A child is always added after every node that was already waiting, so the queue hands out the nodes level by level.

One more piece of information is needed to cut the output into rows. At the moment a level starts, the queue holds exactly the nodes of that level and nothing else, because all nodes of the previous level have been taken and their children, which form this level, are already in. So the number of waiting nodes at that moment is the size of the level. The code records `count = tail - head` once, takes exactly `count` nodes, and whatever was added meanwhile belongs to the next level.

An ordinary array with two indices serves as the queue. The index `head` marks the next node to take and `tail` marks the next free cell. Every node is added once, so neither index ever moves backwards and the array never needs to wrap around. Its size has to cover all nodes of the tree, and the programs here use 64 cells for trees much smaller than that.

### The solution in C {#lc102-code}

The function below is the whole solution. The test `root == NULL` handles the empty tree before the queue is touched. After that, the outer loop runs once per level and the inner loop once per node of that level.

<details open><summary>The function</summary>

```c id="lc102-core"
/* Writes the keys level by level into vals[],
   the size of each level into sizes[].
   Returns the number of levels. */
int level_order(const struct node *root,
                int vals[], int sizes[])
{
    const struct node *queue[MAXQ];
    int head = 0, tail = 0;
    int levels = 0, k = 0;
    if (root == NULL)
        return 0;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i;
        sizes[levels++] = count;
        for (i = 0; i < count; i++) {
            const struct node *t = queue[head++];
            vals[k++] = t->key;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
    }
    return levels;
}
```

</details>

<details><summary>Full program</summary>

```c title="level_order.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
#define NIL (-1)

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* Builds a tree from a list in level order:
   the children of a[i] are a[2i+1] and a[2i+2],
   and NIL means there is no node at that place. */
struct node *build(const int a[], int n, int i)
{
    struct node *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}
#endif

#define MAXQ 64

/* Writes the keys level by level into vals[],
   the size of each level into sizes[].
   Returns the number of levels. */
int level_order(const struct node *root,
                int vals[], int sizes[])
{
    const struct node *queue[MAXQ];
    int head = 0, tail = 0;
    int levels = 0, k = 0;
    if (root == NULL)
        return 0;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i;
        sizes[levels++] = count;
        for (i = 0; i < count; i++) {
            const struct node *t = queue[head++];
            vals[k++] = t->key;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
    }
    return levels;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, NIL, 12, 18, NIL, 3};
    struct node *t = build(a, 9, 0);
    int vals[MAXQ], sizes[MAXQ];
    int levels, i, j, k = 0;

    levels = level_order(t, vals, sizes);
    for (i = 0; i < levels; i++) {
        printf("level %d:", i);
        for (j = 0; j < sizes[i]; j++)
            printf(" %d", vals[k++]);
        printf("\n");
    }
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc102-out" output-of="level_order.c"
level 0: 10
level 1: 4 15
level 2: 2 12 18
level 3: 3
```

<SeeLink src="verify/see/level_order.c" output="lc102-out" label="Step through this in See" />

### Trace on our example {#lc102-trace}

The trace below belongs to the example tree. Each line shows `head`, `tail` and the queue contents after one node was taken and its children were added.

At the start the queue holds only the root, so `head=0` and `tail=1`. Level 0 begins with `count = tail - head = 1`. The key 10 is taken, `head` becomes 1, and both of its children are added, which moves `tail` to 3. The queue now reads `[4 15]`, and these two nodes are the whole of level 1.

Level 1 begins with `count = 2`. The key 4 is taken. It has a left child, 2, but no right child, so only one node is added and `tail` becomes 4. Then 15 is taken and adds 12 and 18, so `tail` becomes 6 and the queue reads `[2 12 18]`. Those are the three nodes of level 2.

Level 2 begins with `count = 3`, computed before any of these three nodes is taken. This is the line that matters most in the trace. While the loop runs, the key 2 adds its right child 3, so `tail` grows from 6 to 7, but the loop still runs three times, because `count` was fixed when the level began. The nodes 12 and 18 have no children and add nothing. The queue then holds only `[3]`, and level 3 begins with `count = 1`. After 3 is taken the queue is empty, `head` equals `tail`, and the outer loop stops. The function returns 4 levels with the sizes 1, 2, 3 and 1, which matches the output of the program.

<Quiz id="q1" />

<details><summary>Trace of the run</summary>

```text id="lc102-trace" output-of="level_order_trace.c"
start: head=0 tail=1 queue [10]
-- level 0 begins: count = tail - head = 1
i=0 take 10 (head=1) push left and right: tail=3 queue [4 15]
-- level 1 begins: count = tail - head = 2
i=0 take 4 (head=2) push left: tail=4 queue [15 2]
i=1 take 15 (head=3) push left and right: tail=6 queue [2 12 18]
-- level 2 begins: count = tail - head = 3
i=0 take 2 (head=4) push right: tail=7 queue [12 18 3]
i=1 take 12 (head=5) push nothing: tail=7 queue [18 3]
i=2 take 18 (head=6) push nothing: tail=7 queue [3]
-- level 3 begins: count = tail - head = 1
i=0 take 3 (head=7) push nothing: tail=7 queue []
levels = 4, sizes: 1 2 3 1
```

</details>

### Cost and edge cases {#lc102-cost}

Every node is added to the queue once and taken from it once, and each of those two steps costs a constant amount of work. The time is therefore $O(n)$, and the work per level is the size of that level, so the levels add up to $n$. The brute force needed $n$ steps for each of $h$ levels; the queue removes the factor $h$.

For space, the part of the array that is in use at one moment is at most the widest level plus the children already added for the next level. The example peaks at 3 waiting nodes. A chain never holds more than one. In the worst case, a bushy tree, about half of all nodes sit on the last level, so the queue can hold about $n/2$ nodes. The array as written keeps every node until the function ends, so it has $n$ cells; the in-use part is what a circular queue would need.

Edge cases follow from the same code.

- An empty tree returns 0 levels and writes nothing, since the function leaves before it touches the queue.
- A tree with a single node returns one level of size 1.
- A chain gives one row per node, each with one key, and the number of levels equals the number of nodes. The number of levels is always the height of the tree counted in nodes.
- Negative or repeated keys cause no difficulty, because the code never compares keys. Only the `NIL` marker of the test builder is -1, which is why the example uses non-negative keys.

> [!NOTE] Interview corner
> **What to say aloud.** "Level order is breadth-first search, so I use a queue. At the start of each level I note how many nodes the queue holds, process exactly that many, and push their children. That gives one row per level in $O(n)$ time."
>
> **Usual follow-ups.** The levels from the bottom up: reverse the list of rows at the end. The average or the maximum of each level: compute it inside the inner loop, where all nodes of one level are in hand. The same result recursively: pass the depth down, append the key to the row of that depth, and visit the left child first. Connecting each node to its right neighbour on the same level: link the node taken in step `i` to the one taken in step `i + 1`. Why no circular queue: every node is added once, so the indices only grow.
>
> **Classic mistakes.** Reading `tail - head` in the condition of the inner loop. The value changes while children are added, and the rows run together. Pushing `NULL` children and then dereferencing them. Using the queue size of the wrong moment, after the level has been processed. Allocating a queue that is smaller than the number of nodes.

<Quiz id="q2" />

<Quiz id="q3" />

## Levels in zigzag order {#lc103}

Practise it on LeetCode: 103. Binary Tree Zigzag Level Order Traversal.

Now list the keys level by level again, but change direction at every level. Level 0 is written from left to right, level 1 from right to left, level 2 from left to right again, and so on. Each level is its own row, and an empty tree has no rows.

The example tree is a little larger this time, with 9 keys. The root 10 has the children 4 and 15. The key 4 has the children 2 and 7, and 2 has only a right child, 3. The key 15 has the children 12 and 18, and 18 has only a left child, 16. The plain levels are 10, then 4 and 15, then 2, 7, 12 and 18, then 3 and 16. In zigzag order the rows are 10, then 15 and 4, then 2, 7, 12 and 18, then 16 and 3.

The last row deserves a look. The key 16 hangs below 15, on the right half of the tree, and 3 hangs below 4, on the left half. A zigzag row is the whole level reversed. Swapping the children of each parent would give 3 and 16 instead, which is wrong.

### Brute force {#lc103-brute}

The brute force of the previous problem carries over directly. For each depth, walk the whole tree and collect the nodes at that depth. When the depth is odd, visit the right child before the left child, so that the keys come out from right to left. The cost is again $O(n \cdot h)$, which is about half a million steps on a chain of 1000 nodes. Because it is built on a different idea from the queue, it also makes a good reference to test the faster solution against.

<details><summary>Brute force program</summary>

```c title="zigzag_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
#define NIL (-1)

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* Builds a tree from a list in level order:
   the children of a[i] are a[2i+1] and a[2i+2],
   and NIL means there is no node at that place. */
struct node *build(const int a[], int n, int i)
{
    struct node *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}
#endif

#define MAXQ 64

static int height_zz(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height_zz(t->left);
    r = height_zz(t->right);
    return 1 + (l > r ? l : r);
}

/* Appends to vals[] every key that sits exactly
   `depth` steps below t: left to right when rev
   is 0, right to left when rev is 1. Returns the
   new fill count k. */
static int at_depth_zz(const struct node *t,
                       int depth, int rev,
                       int vals[], int k)
{
    const struct node *first, *second;
    if (t == NULL)
        return k;
    if (depth == 0) {
        vals[k] = t->key;
        return k + 1;
    }
    first = rev ? t->right : t->left;
    second = rev ? t->left : t->right;
    k = at_depth_zz(first, depth - 1, rev, vals, k);
    return at_depth_zz(second, depth - 1, rev,
                       vals, k);
}

/* Brute force: for each depth d walk the whole
   tree and pick up the nodes at depth d, from
   the right when d is odd. */
int zigzag_brute(const struct node *root,
                 int vals[], int sizes[])
{
    int h = height_zz(root), d, k = 0, k2;
    for (d = 0; d < h; d++) {
        k2 = at_depth_zz(root, d, d % 2, vals, k);
        sizes[d] = k2 - k;
        k = k2;
    }
    return h;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, 18, NIL, 3,
               NIL, NIL, NIL, NIL, 16, NIL};
    struct node *t = build(a, 15, 0);
    int vals[MAXQ], sizes[MAXQ];
    int levels, i, j, k = 0;

    levels = zigzag_brute(t, vals, sizes);
    for (i = 0; i < levels; i++) {
        printf("level %d:", i);
        for (j = 0; j < sizes[i]; j++)
            printf(" %d", vals[k++]);
        printf("\n");
    }
    free_tree(t);
    return 0;
}
```

```text output-of="zigzag_brute.c"
level 0: 10
level 1: 15 4
level 2: 2 7 12 18
level 3: 16 3
```

</details>

### The key observation {#lc103-idea}

The queue walk of the first problem already produces one row per level, and a zigzag row is that row written backwards. The row of a level fills the cells `vals[k]` to `vals[k + count - 1]`, where `k` is the number of keys written so far and `count` is known when the level starts. The `i`-th node taken from the queue on an even level goes into cell `k + i`. On an odd level the first node taken must end up last in the row, so the `i`-th node goes into cell `k + count - 1 - i`. Nothing is reversed afterwards, and no second data structure is needed: one extra decision picks the cell.

It is tempting to change the order in which children are pushed on odd levels. That does not work, because the queue is also the input of the next level. Pushing in the opposite order would reverse the next level as well, and every level would have to undo the damage of the one before.

### The solution in C {#lc103-code}

The code is the previous function with three changes. The variable `k` keeps the start of the current row in `vals`, the variable `pos` holds the cell for the current node, and the parity of `levels` selects between the two formulas. The array `sizes` is filled at the start of each level.

<details open><summary>The function</summary>

```c id="lc103-core"
/* Writes the keys level by level into vals[],
   even levels left to right and odd levels
   right to left; the size of each level goes
   into sizes[]. Returns the number of levels. */
int zigzag(const struct node *root,
           int vals[], int sizes[])
{
    const struct node *queue[MAXQ];
    int head = 0, tail = 0;
    int levels = 0, k = 0;
    if (root == NULL)
        return 0;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i, pos;
        sizes[levels] = count;
        for (i = 0; i < count; i++) {
            const struct node *t = queue[head++];
            if (levels % 2 == 0)
                pos = k + i;
            else
                pos = k + count - 1 - i;
            vals[pos] = t->key;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
        k += count;
        levels++;
    }
    return levels;
}
```

</details>

<details><summary>Full program</summary>

```c title="zigzag.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
#define NIL (-1)

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* Builds a tree from a list in level order:
   the children of a[i] are a[2i+1] and a[2i+2],
   and NIL means there is no node at that place. */
struct node *build(const int a[], int n, int i)
{
    struct node *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}
#endif

#define MAXQ 64

/* Writes the keys level by level into vals[],
   even levels left to right and odd levels
   right to left; the size of each level goes
   into sizes[]. Returns the number of levels. */
int zigzag(const struct node *root,
           int vals[], int sizes[])
{
    const struct node *queue[MAXQ];
    int head = 0, tail = 0;
    int levels = 0, k = 0;
    if (root == NULL)
        return 0;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i, pos;
        sizes[levels] = count;
        for (i = 0; i < count; i++) {
            const struct node *t = queue[head++];
            if (levels % 2 == 0)
                pos = k + i;
            else
                pos = k + count - 1 - i;
            vals[pos] = t->key;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
        k += count;
        levels++;
    }
    return levels;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, 18, NIL, 3,
               NIL, NIL, NIL, NIL, 16, NIL};
    struct node *t = build(a, 15, 0);
    int vals[MAXQ], sizes[MAXQ];
    int levels, i, j, k = 0;

    levels = zigzag(t, vals, sizes);
    for (i = 0; i < levels; i++) {
        printf("level %d:", i);
        for (j = 0; j < sizes[i]; j++)
            printf(" %d", vals[k++]);
        printf("\n");
    }
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc103-out" output-of="zigzag.c"
level 0: 10
level 1: 15 4
level 2: 2 7 12 18
level 3: 16 3
```

<SeeLink src="verify/see/zigzag.c" output="lc103-out" label="Step through this in See" />

### Trace on our example {#lc103-trace}

This trace also shows the array `vals`, with `_` for a cell not yet written.

Level 0 has `count = 1`, direction left to right, cells 0 to 0, so 10 goes into `vals[0]`. Its children enter the queue, which reads `[4 15]`.

Level 1 has `count = 2`, direction right to left, cells 1 to 2. The key 4 is taken first, and the line says it goes to `vals[2]`, since $\text{pos} = k + \text{count} - 1 - i = 1 + 2 - 1 - 0 = 2$. Then 15 is taken with `i = 1` and lands in `vals[1]`. The array reads `[10 15 4 ...]`. The queue meanwhile holds `[2 7 12 18]`, in the plain left to right order, because the pushes were not changed.

Level 2 has `count = 4`, direction left to right, cells 3 to 6. The keys 2, 7, 12 and 18 go to cells 3, 4, 5 and 6 in that order. The key 2 pushes its right child 3, and 18 pushes its left child 16, so the queue becomes `[3 16]`.

Level 3 has `count = 2`, direction right to left, cells 7 to 8. The key 3 is taken first and goes to `vals[8]`, then 16 goes to `vals[7]`. The final array is 10, 15, 4, 2, 7, 12, 18, 16, 3, and the sizes are 1, 2, 4 and 2.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc103-trace" output-of="zigzag_trace.c"
start: head=0 tail=1 queue [10]
-- level 0 begins: count = tail - head = 1, left to right, cells 0..0
i=0 take 10 -> vals[0] (head=1) push left and right: tail=3 queue [4 15] vals [10 _ _ _ _ _ _ _ _]
-- level 1 begins: count = tail - head = 2, right to left, cells 1..2
i=0 take 4 -> vals[2] (head=2) push left and right: tail=5 queue [15 2 7] vals [10 _ 4 _ _ _ _ _ _]
i=1 take 15 -> vals[1] (head=3) push left and right: tail=7 queue [2 7 12 18] vals [10 15 4 _ _ _ _ _ _]
-- level 2 begins: count = tail - head = 4, left to right, cells 3..6
i=0 take 2 -> vals[3] (head=4) push right: tail=8 queue [7 12 18 3] vals [10 15 4 2 _ _ _ _ _]
i=1 take 7 -> vals[4] (head=5) push nothing: tail=8 queue [12 18 3] vals [10 15 4 2 7 _ _ _ _]
i=2 take 12 -> vals[5] (head=6) push nothing: tail=8 queue [18 3] vals [10 15 4 2 7 12 _ _ _]
i=3 take 18 -> vals[6] (head=7) push left: tail=9 queue [3 16] vals [10 15 4 2 7 12 18 _ _]
-- level 3 begins: count = tail - head = 2, right to left, cells 7..8
i=0 take 3 -> vals[8] (head=8) push nothing: tail=9 queue [16] vals [10 15 4 2 7 12 18 _ 3]
i=1 take 16 -> vals[7] (head=9) push nothing: tail=9 queue [] vals [10 15 4 2 7 12 18 16 3]
levels = 4, sizes: 1 2 4 2
vals: 10 15 4 2 7 12 18 16 3
```

</details>

### Cost and edge cases {#lc103-cost}

The only addition to the previous solution is one comparison and one subtraction per node, so the time is still $O(n)$: each node is added and taken once. The queue holds at most one level and the start of the next, so the space is $O(w)$ for the widest level, which is 4 nodes in the example, and the array version keeps $n$ cells as before.

Reversing each odd row after the walk gives the same total cost, since every key is moved at most once, but it needs a second pass over the row. Choosing the cell directly avoids that pass.

The edge cases need some care.

- An empty tree and a single node behave as in the first problem.
- A tree with a root and two children, 1 with the children 2 and 3, gives the rows 1 and then 3 and 2. This is the smallest tree that shows the zigzag.
- A chain is unchanged, because every row has one key.
- In a perfect tree with the root 1, the children 2 and 3, and the grandchildren 4, 5, 6 and 7, the rows are 1, then 3 and 2, then 4, 5, 6 and 7. Level 2 is even and is written from left to right, a place where it is easy to reverse too much.
- Equal keys change nothing, since positions are chosen by level and place and never by comparing keys.

> [!NOTE] Interview corner
> **What to say aloud.** "Zigzag is level order with every second row reversed. I run the queue walk with `count = tail - head` per level, and on an odd level I write the `i`-th key into cell `k + count - 1 - i` instead of `k + i`. No reversal pass is needed. The time is $O(n)$ and the space is $O(w)$."
>
> **Usual follow-ups.** Reverse each odd row afterwards with two indices: the same cost. Use two stacks, one for each direction: the children of the current level are pushed onto the other stack, left child first when the current row is read left to right and right child first otherwise. The bottom-up version: reverse the list of rows at the end. A recursive version: pass the depth, append to the row of that depth, and reverse the odd rows at the end.
>
> **Classic mistakes.** Reversing the whole `vals` array instead of one row. Testing the parity after `levels` has been incremented, which reverses the wrong levels. Writing `k + count - i`, which is one cell past the row. Swapping the push order of the children, as described above. Computing `count` inside the loop.

<Quiz id="q5" />

## Where the two walks agree {#shared}

Both problems use one loop shape. The queue holds the nodes in the order they were found, `count = tail - head` fixed at the start of a level separates one level from the next, and a few lines inside the inner loop decide what happens to each node. For plain level order that decision is to write the key into the next free cell. For zigzag order it is to choose the cell from the position inside the row and the parity of the level. The same frame handles the average of a level, the maximum of a level, the last node of each level and the bottom-up order, each with a different small action in the inner loop.

Every such walk costs $O(n)$ time, against $O(n \cdot h)$ for collecting one depth at a time.
