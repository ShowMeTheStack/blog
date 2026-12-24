---
title: "Binary Trees, Round 2, 13: Columns of a Tree and Columns with Row and Value Ties"
slug: "binary-trees-problems-13"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two ways to cut a binary tree into vertical columns. A level-order walk with a counting sort handles ties that keep their left-to-right order, and a sort on column, row and key handles ties decided by key value."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 269
teaches: [lc314-binary-tree-vertical-order-traversal, lc987-vertical-order-traversal-of-a-binary-tree]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-12]
merged_from: []
---

Level order with a queue visits a tree row by row, and inside a row from left to right (see [level order with a queue](/binary-tree-traversals#level-order)). A number can travel with every node through the queue, as a depth or a position does in other problems of this kind, and the recursive pattern of [solving both subtrees and combining](/binary-tree-problems#pattern) works the same way when a number is passed down instead of returned up. Here the number is a column. The root is in column 0, a left child is one column to the left of its parent, and a right child is one column to the right.

Both problems cut a tree into its columns and list the keys column by column from the leftmost column to the rightmost. In the first problem, two nodes on the same row of the same column come in left-to-right order, and a queue and a counting sort are enough. In the second, they come in key order, and the method changes to one sort with a three-part comparison. Both use the tree with level-order list 6, 3, 9, 1, 5, 7, 12, -1, -1, -1, 8, -1, -1, 2, where -1 means that there is no node at that place. It has 9 nodes. Writing each node at its row and column gives this picture, in which 5 and 7 share a cell and so do 8 and 2.

| row | column -2 | column -1 | column 0 | column 1 | column 2 |
|---|---|---|---|---|---|
| 0 | | | 6 | | |
| 1 | | 3 | | 9 | |
| 2 | 1 | | 5, 7 | | 12 |
| 3 | | | | 8, 2 | |

The key 5 is the right child of 3, so it sits one column right of column -1, in column 0. The key 7 is the left child of 9, so it sits one column left of column 1, which is also column 0. Both are on row 2. The key 8 is the right child of 5, and 2 is the left child of 12, so both land in column 1 on row 3.

## Columns of a tree, top to bottom {#lc314}

Practise it on LeetCode: 314. Binary Tree Vertical Order Traversal.

Give every node a column: the root has column 0, a left child has its parent's column minus 1, and a right child has its parent's column plus 1. List the keys column by column, starting at the leftmost column. Inside a column, the node on the higher row comes first, and two nodes on the same row come in left-to-right order. For our tree the answer is [1] [3] [6 5 7] [9 8 2] [12], one bracket per column: column -2 holds 1, column -1 holds 3, column 0 holds 6, 5 and 7, column 1 holds 9, 8 and 2, and column 2 holds 12. Columns can be negative, so the program also reports the number of the leftmost column.

### Brute force {#lc314-brute}

The direct method walks the tree once and records the row and column of every node. Then, for every column from the leftmost to the rightmost, and for every row from the top to the bottom, it scans all the nodes and picks those that sit at that place. With $W$ columns, $H$ rows and $n$ nodes this costs $W \times H \times n$ steps. For our tree that is $5 \times 4 \times 9 = 180$ steps for 9 nodes. A tree that is a single chain of 1000 nodes has 1000 columns and 1000 rows, and the method then takes $1000 \times 1000 \times 1000 = 10^9$ steps.

<details><summary>Brute force program</summary>

```c title="tree_columns_brute.c"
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

#define MAXB 256

/* Writes the row and column of every node, in
   preorder (so nodes of one row come left to
   right). Returns the count. */
static int mark_b(const struct node *t, int row,
                  int col, int rows[], int cols[],
                  int keys[], int k)
{
    if (t == NULL)
        return k;
    rows[k] = row;
    cols[k] = col;
    keys[k] = t->key;
    k = mark_b(t->left, row + 1, col - 1, rows, cols,
               keys, k + 1);
    return mark_b(t->right, row + 1, col + 1, rows,
                  cols, keys, k);
}

/* For every column and every row, scans all the
   nodes and picks those sitting there. */
int tree_columns_brute(const struct node *root,
                       int out[], int sizes[],
                       int *leftmost)
{
    static int rows[MAXB], cols[MAXB], keys[MAXB];
    int n, i, c, r, lo = 0, hi = 0, h = 0, k = 0;
    n = mark_b(root, 0, 0, rows, cols, keys, 0);
    if (n == 0)
        return 0;
    for (i = 0; i < n; i++) {
        if (cols[i] < lo) lo = cols[i];
        if (cols[i] > hi) hi = cols[i];
        if (rows[i] > h) h = rows[i];
    }
    *leftmost = lo;
    for (c = lo; c <= hi; c++) {
        sizes[c - lo] = 0;
        for (r = 0; r <= h; r++)
            for (i = 0; i < n; i++)
                if (cols[i] == c && rows[i] == r) {
                    out[k++] = keys[i];
                    sizes[c - lo]++;
                }
    }
    return hi - lo + 1;
}

int main(void)
{
    int a[] = {6, 3, 9, 1, 5, 7, 12, NIL, NIL, NIL,
               8, NIL, NIL, 2};
    struct node *t = build(a, 14, 0);
    int out[MAXB], sizes[MAXB], w, lo, c, j, k = 0;

    w = tree_columns_brute(t, out, sizes, &lo);
    for (c = 0; c < w; c++) {
        printf("column %d:", lo + c);
        for (j = 0; j < sizes[c]; j++)
            printf(" %d", out[k++]);
        printf("\n");
    }
    free_tree(t);
    return 0;
}
```

```text output-of="tree_columns_brute.c"
column -2: 1
column -1: 3
column 0: 6 5 7
column 1: 9 8 2
column 2: 12
```

</details>

### The key observation {#lc314-idea}

The order needed inside a column is exactly the order in which level order meets the nodes: higher rows first, and left to right inside a row. So no sort by row is needed. The plan is to walk the tree in level order, let every node carry its column through the queue, remember the smallest and largest column, and afterwards put the nodes into their columns in the order in which they left the queue.

Putting items into groups while keeping their relative order is a counting sort by column, which is stable ([counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort) is explained in the sorting chapters). First count how many nodes each column has. Then compute where each column starts in the output, which is the sum of the sizes of the columns before it. Then go through the nodes once more in queue order and drop each one at the next free place of its column. Because the nodes are visited in level order, each column fills in the right order.

A depth-first walk would not work directly, because it reaches deep nodes on the left before shallow nodes on the right, so it would need a sort by row afterwards. That is the method of the second problem.

<Quiz id="q1" />

### The solution in C {#lc314-code}

The function returns the number of columns $w$. It writes the keys column by column into `out`, the size of each column into `sizes`, and the number of the leftmost column into `*leftmost`. The queue `q` is an array that is never shifted: `head` moves forward on a pop and `tail` moves forward on a push, so when the walk ends `q[0..tail)` is the whole level-order list and a second pass can read it again. The array `col` holds the column of the node in the same place of the queue. The setup handles the empty tree and puts the root in the queue with column 0.

```c id="lc314-core"
int tree_columns(const struct node *root,
                 int out[], int sizes[],
                 int *leftmost)
{
    const struct node *q[MAXN];
    int col[MAXN], first[MAXN];
    int head = 0, tail = 0, lo = 0, hi = 0;
    int w, c, i;
    if (root == NULL)
        return 0;
    q[tail] = root;
    col[tail++] = 0;
```

The walk pops a node, reads its column `c`, widens the range `lo` to `hi` if needed, and pushes each child with the column of its parent minus 1 or plus 1.

```c id="lc314-core-b"
    while (head < tail) {   /* level order */
        const struct node *t = q[head];
        c = col[head++];
        if (c < lo)
            lo = c;
        if (c > hi)
            hi = c;
        if (t->left != NULL) {
            q[tail] = t->left;
            col[tail++] = c - 1;
        }
        if (t->right != NULL) {
            q[tail] = t->right;
            col[tail++] = c + 1;
        }
    }
```

The rest is a counting sort. The width of the range is `w`, and the first loop sets every size to 0. The loop `sizes[col[i] - lo]++` counts the nodes of each column, and subtracting `lo` shifts column numbers that may be negative into array positions that start at 0. The array `first` holds the start of each column in `out`: column 0 of the array starts at 0, and each later column starts where the previous one ends. The last loop places every node in queue order and moves that column's start forward by one. The constant `MAXN` limits the example program to a fixed number of nodes.

```c id="lc314-core-c"
    *leftmost = lo;
    w = hi - lo + 1;
    for (c = 0; c < w; c++)
        sizes[c] = 0;
    for (i = 0; i < tail; i++)
        sizes[col[i] - lo]++;
    first[0] = 0;
    for (c = 1; c < w; c++)
        first[c] = first[c - 1] + sizes[c - 1];
    for (i = 0; i < tail; i++)  /* same order */
        out[first[col[i] - lo]++] = q[i]->key;
    return w;
}
```

<details><summary>Full program</summary>

```c title="tree_columns.c"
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

#define MAXN 256

/* Writes the keys column by column into out[]
   (leftmost column first) and the size of each
   column into sizes[]; returns the number of
   columns, *leftmost = the number of the first
   column. The root is in column 0, a left
   child is one column left, a right child one
   column right. Inside a column: top row first,
   and left to right on the same row. */
int tree_columns(const struct node *root,
                 int out[], int sizes[],
                 int *leftmost)
{
    const struct node *q[MAXN];
    int col[MAXN], first[MAXN];
    int head = 0, tail = 0, lo = 0, hi = 0;
    int w, c, i;
    if (root == NULL)
        return 0;
    q[tail] = root;
    col[tail++] = 0;
    while (head < tail) {   /* level order */
        const struct node *t = q[head];
        c = col[head++];
        if (c < lo)
            lo = c;
        if (c > hi)
            hi = c;
        if (t->left != NULL) {
            q[tail] = t->left;
            col[tail++] = c - 1;
        }
        if (t->right != NULL) {
            q[tail] = t->right;
            col[tail++] = c + 1;
        }
    }
    *leftmost = lo;
    w = hi - lo + 1;
    for (c = 0; c < w; c++)
        sizes[c] = 0;
    for (i = 0; i < tail; i++)
        sizes[col[i] - lo]++;
    first[0] = 0;
    for (c = 1; c < w; c++)
        first[c] = first[c - 1] + sizes[c - 1];
    for (i = 0; i < tail; i++)  /* same order */
        out[first[col[i] - lo]++] = q[i]->key;
    return w;
}

void print_columns(int w, const int out[],
                   const int sizes[], int lo)
{
    int c, j, k = 0;
    for (c = 0; c < w; c++) {
        printf("column %d:", lo + c);
        for (j = 0; j < sizes[c]; j++)
            printf(" %d", out[k++]);
        printf("\n");
    }
}

int main(void)
{
    int a[] = {6, 3, 9, 1, 5, 7, 12, NIL, NIL, NIL,
               8, NIL, NIL, 2};
    struct node *t = build(a, 14, 0);
    int out[MAXN], sizes[MAXN], w, lo;

    w = tree_columns(t, out, sizes, &lo);
    print_columns(w, out, sizes, lo);
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc314-out" output-of="tree_columns.c"
column -2: 1
column -1: 3
column 0: 6 5 7
column 1: 9 8 2
column 2: 12
```

<SeeLink src="verify/see/tree_columns.c" output="lc314-out" label="Step through this in See" />

### Trace on our example {#lc314-trace}

The trace shows each pop with the column of the popped node, the children pushed with their columns, the current `lo` and `hi`, and the queue as `key@column` pairs. The root 6 has column 0, so 3 is pushed with column -1 and 9 with column 1. Popping 3 pushes 1 with column -2 and 5 with column 0, and `lo` becomes -1. Popping 9 pushes 7 with column 0 and 12 with column 2, and `hi` becomes 1. Popping 1 sets `lo` to -2. Popping 5 pushes only its right child 8 with column 1. Popping 12 sets `hi` to 2 and pushes its left child 2 with column 1. The last three pops, of 7, 8 and 2, push nothing. After the 9 pops, the columns run from -2 to 2, so $w = 5$.

The counting sort then runs. The sizes are 1, 1, 3, 3 and 1, and adding them up gives the starts 0, 1, 2, 5 and 8 in `first`. The nodes are placed in queue order. The 6 goes to place 2, the start of column 0, and 3 goes to place 1, the start of column -1. Then 9 goes to place 5 and 1 goes to place 0. Key 5 goes to place 3 and 7 to place 4, because the start of column 0 has moved on by one after 6 was placed. Key 12 goes to place 8, and 8 and 2 go to places 6 and 7. The final list 1 3 6 5 7 9 8 2 12 is cut at the sizes into the five columns.

<details><summary>Trace of the run</summary>

```text id="lc314-trace" output-of="tree_columns_trace.c"
pop 6 col 0: push left 3 col -1 push right 9 col 1 lo=0 hi=0 queue [3@-1 9@1]
pop 3 col -1: push left 1 col -2 push right 5 col 0 lo=-1 hi=0 queue [9@1 1@-2 5@0]
pop 9 col 1: push left 7 col 0 push right 12 col 2 lo=-1 hi=1 queue [1@-2 5@0 7@0 12@2]
pop 1 col -2: lo=-2 hi=1 queue [5@0 7@0 12@2]
pop 5 col 0: push right 8 col 1 lo=-2 hi=1 queue [7@0 12@2 8@1]
pop 7 col 0: lo=-2 hi=1 queue [12@2 8@1]
pop 12 col 2: push left 2 col 1 lo=-2 hi=2 queue [8@1 2@1]
pop 8 col 1: lo=-2 hi=2 queue [2@1]
pop 2 col 1: lo=-2 hi=2 queue []
columns -2..2, w=5
sizes: 1 1 3 3 1
first: 0 1 2 5 8
place 6 (col 0) at out[2]
place 3 (col -1) at out[1]
place 9 (col 1) at out[5]
place 1 (col -2) at out[0]
place 5 (col 0) at out[3]
place 7 (col 0) at out[4]
place 12 (col 2) at out[8]
place 8 (col 1) at out[6]
place 2 (col 1) at out[7]
out: 1 3 6 5 7 9 8 2 12
column -2: 1
column -1: 3
column 0: 6 5 7
column 1: 9 8 2
column 2: 12
```

</details>

### Cost and edge cases {#lc314-cost}

**Time.** Every node is pushed once and popped once, and each pop does a constant amount of work, so the walk costs $\Theta(n)$. The counting sort reads the $n$ nodes twice and the $w$ columns three times, and $w \le n$, so it costs $\Theta(n + w) = \Theta(n)$. The total is $\Theta(n)$, compared with $O(nWH)$ for the direct method, and no comparison sort is used, because the walk order already is the row order.

**Space.** The queue and the arrays `col`, `sizes`, `first` and `out` each hold at most $n$ numbers, so the space is $\Theta(n)$. There is no recursion, so a very deep tree cannot overflow the call stack.

**Edge cases.**
- An empty tree returns 0 columns and writes nothing, so the caller must look at the return value before reading `*leftmost`.
- A single node gives one column, number 0, holding that key.
- A chain that always goes left, such as 5 with left child 4 with left child 3, has 3 columns, numbered -2 to 0, each holding one key, leftmost first. A chain that always goes right has columns 0 to 2.
- Equal keys are harmless, because the program never compares keys. A tree of 5 nodes that all hold the key 5, with two children under the root and one more under each, still gives three columns of sizes 1, 3 and 1.
- Negative keys behave like any others. Negative column numbers are the case that needs the shift by `lo`.
- In a full tree of 7 nodes with level-order list 1, 2, 3, 4, 5, 6, 7, the middle column holds 1, 5 and 6, because 5 and 6 are the two inner grandchildren.

<Quiz id="q2" />

> [!NOTE] Interview corner
> **What to say aloud.** "The root has column 0, a left child has column minus 1 and a right child has column plus 1. Level order already gives me top to bottom and left to right, so I only have to group the nodes by column and keep their order. I walk the tree with a queue that carries the column of every node, record the smallest and largest column, and then do a counting sort by column: count the nodes per column, compute where each column starts, and place the nodes in the order of the walk. That is $\Theta(n)$ time and $\Theta(n)$ space."
>
> **Usual follow-ups.** Why not a depth-first walk? It meets the nodes of a row out of order, so it needs a sort by row, which is the method of the next problem. Do you need a hash map from column to list? The columns are consecutive integers from the smallest to the largest, so an array is enough. The top view of the tree is the first key of every column, and the bottom view is the last key of every column.
>
> **Classic mistakes.** Sorting the nodes by column with an unstable sort, which loses the row order. Using a depth-first walk with a map and forgetting the row order. Writing `sizes[col]` with a negative column. Removing items from the queue in a way that loses the level-order list that the second pass needs.

## Columns, ties broken by key {#lc987}

Practise it on LeetCode: 987. Vertical Order Traversal of a Binary Tree.

The columns are the same, and so is the rule that a higher row comes first. The difference is in the tie: when two nodes are on the same row of the same column, the smaller key comes first. Equal keys may come in either order, since the printed list is the same. For our tree the answer is [1] [3] [6 5 7] [9 2 8] [12]. Only one pair changes: 8 and 2 share row 3 of column 1, and 2 now comes before 8. The first problem's method puts 8 first because it never looks at the keys.

### Brute force {#lc987-brute}

The direct method marks the row and column of every node, as before. Then, for every column and every row, it repeatedly picks the smallest key at that place that has not been used yet, until nothing is left there. Each pick scans all $n$ nodes, and there are $n$ picks in total plus one failed scan for every place that gets empty. This costs $O(n^2 + nWH)$. For a chain of 1000 nodes that is about $10^6$ steps for the picks and $10^9$ for the empty places.

<details><summary>Brute force program</summary>

```c title="column_ties_brute.c"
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

#define MAXB 256

/* Writes the row and column of every node;
   returns the count. */
static int mark_tb(const struct node *t, int row,
                   int col, int rows[], int cols[],
                   int keys[], int k)
{
    if (t == NULL)
        return k;
    rows[k] = row;
    cols[k] = col;
    keys[k] = t->key;
    k = mark_tb(t->left, row + 1, col - 1, rows,
                cols, keys, k + 1);
    return mark_tb(t->right, row + 1, col + 1, rows,
                   cols, keys, k);
}

/* For every column and every row, picks the
   smallest key sitting there that is not used
   yet, again and again, until that place is
   empty. */
int column_ties_brute(const struct node *root,
                      int out[], int sizes[],
                      int *leftmost)
{
    static int rows[MAXB], cols[MAXB], keys[MAXB];
    static int used[MAXB];
    int n, i, c, r, lo = 0, hi = 0, h = 0, k = 0;
    int pick;
    n = mark_tb(root, 0, 0, rows, cols, keys, 0);
    if (n == 0)
        return 0;
    for (i = 0; i < n; i++) {
        used[i] = 0;
        if (cols[i] < lo) lo = cols[i];
        if (cols[i] > hi) hi = cols[i];
        if (rows[i] > h) h = rows[i];
    }
    *leftmost = lo;
    for (c = lo; c <= hi; c++) {
        sizes[c - lo] = 0;
        for (r = 0; r <= h; r++) {
            do {
                pick = -1;
                for (i = 0; i < n; i++)
                    if (!used[i] && cols[i] == c
                        && rows[i] == r
                        && (pick < 0
                            || keys[i] < keys[pick]))
                        pick = i;
                if (pick >= 0) {
                    used[pick] = 1;
                    out[k++] = keys[pick];
                    sizes[c - lo]++;
                }
            } while (pick >= 0);
        }
    }
    return hi - lo + 1;
}

int main(void)
{
    int a[] = {6, 3, 9, 1, 5, 7, 12, NIL, NIL, NIL,
               8, NIL, NIL, 2};
    struct node *t = build(a, 14, 0);
    int out[MAXB], sizes[MAXB], w, lo, c, j, k = 0;

    w = column_ties_brute(t, out, sizes, &lo);
    for (c = 0; c < w; c++) {
        printf("column %d:", lo + c);
        for (j = 0; j < sizes[c]; j++)
            printf(" %d", out[k++]);
        printf("\n");
    }
    free_tree(t);
    return 0;
}
```

```text output-of="column_ties_brute.c"
column -2: 1
column -1: 3
column 0: 6 5 7
column 1: 9 2 8
column 2: 12
```

</details>

### The key observation {#lc987-idea}

The required order is a sort by three values: the column first, then the row, then the key. So the plan is to compute these three numbers for every node in one walk of any kind, store them as a triple, sort the triples once with a comparison that looks at the column, then the row, then the key, and finally cut the sorted list wherever the column changes.

The tie rule on keys is the reason the queue trick no longer works. A level-order walk knows the row but never compares keys, so a real comparison sort is needed. It costs $\Theta(n \log n)$, where the first problem cost $\Theta(n)$.

<Quiz id="q3" />

### The solution in C {#lc987-code}

The program stores each node as a `struct cell` with its column, row and key. A recursive helper `mark` fills an array of cells in preorder, and a comparison function `by_col_row_key` orders two cells for the library function `qsort`, which needs a function that returns a negative number, zero or a positive number. The comparison returns at the first part that differs, so the row only matters between nodes of the same column, and the key only between nodes of the same column and row. Its last line, `(a->key > b->key) - (a->key < b->key)`, gives -1, 0 or 1 without subtracting, so it cannot overflow for keys that are far apart. The function `column_ties` below puts the pieces together; the remaining code, which builds the tree and prints the result, is in the Full program box.

The helper `mark` stores one node as a `struct cell` holding its column, row and key, and visits the tree in preorder, passing the row and column down: a left call adds 1 to the row and subtracts 1 from the column, and a right call adds 1 to both.

```c id="lc987-mark"
/* one node as the three things we sort by */
struct cell {
    int col, row, key;
};

/* Writes the column, row and key of every node
   into cells[], counting at *n. */
static void mark(const struct node *t, int row,
                 int col, struct cell cells[],
                 int *n)
{
    if (t == NULL)
        return;
    cells[*n].col = col;
    cells[*n].row = row;
    cells[*n].key = t->key;
    (*n)++;
    mark(t->left, row + 1, col - 1, cells, n);
    mark(t->right, row + 1, col + 1, cells, n);
}
```

The comparison function is the one `qsort`, the library sort, needs: it returns a negative number, zero or a positive number. It compares the column first, and moves on to the row only when the columns are equal, and to the key only when the rows are equal as well.

```c id="lc987-cmp"
/* column first, then row, then the key itself */
static int by_col_row_key(const void *x,
                          const void *y)
{
    const struct cell *a = x;
    const struct cell *b = y;
    if (a->col != b->col)
        return a->col < b->col ? -1 : 1;
    if (a->row != b->row)
        return a->row < b->row ? -1 : 1;
    return (a->key > b->key) - (a->key < b->key);
}
```

```c id="lc987-core"
int column_ties(const struct node *root,
                int out[], int sizes[],
                int *leftmost)
{
    struct cell cells[MAXN];
    int n = 0, i, w = 0;
    mark(root, 0, 0, cells, &n);
    if (n == 0)
        return 0;
    qsort(cells, (size_t)n, sizeof cells[0],
          by_col_row_key);
    *leftmost = cells[0].col;
    for (i = 0; i < n; i++) {
        if (i == 0
            || cells[i].col != cells[i - 1].col)
            sizes[w++] = 0;   /* a new column */
        sizes[w - 1]++;
        out[i] = cells[i].key;
    }
    return w;
}
```

<details><summary>Full program</summary>

```c title="column_ties.c"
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

#define MAXN 256

/* one node as the three things we sort by */
struct cell {
    int col, row, key;
};

/* Writes the column, row and key of every node
   into cells[], counting at *n. */
static void mark(const struct node *t, int row,
                 int col, struct cell cells[],
                 int *n)
{
    if (t == NULL)
        return;
    cells[*n].col = col;
    cells[*n].row = row;
    cells[*n].key = t->key;
    (*n)++;
    mark(t->left, row + 1, col - 1, cells, n);
    mark(t->right, row + 1, col + 1, cells, n);
}

/* column first, then row, then the key itself */
static int by_col_row_key(const void *x,
                          const void *y)
{
    const struct cell *a = x;
    const struct cell *b = y;
    if (a->col != b->col)
        return a->col < b->col ? -1 : 1;
    if (a->row != b->row)
        return a->row < b->row ? -1 : 1;
    return (a->key > b->key) - (a->key < b->key);
}

/* Like tree_columns, but two nodes on the same
   row of the same column come in key order. */
int column_ties(const struct node *root,
                int out[], int sizes[],
                int *leftmost)
{
    struct cell cells[MAXN];
    int n = 0, i, w = 0;
    mark(root, 0, 0, cells, &n);
    if (n == 0)
        return 0;
    qsort(cells, (size_t)n, sizeof cells[0],
          by_col_row_key);
    *leftmost = cells[0].col;
    for (i = 0; i < n; i++) {
        if (i == 0
            || cells[i].col != cells[i - 1].col)
            sizes[w++] = 0;   /* a new column */
        sizes[w - 1]++;
        out[i] = cells[i].key;
    }
    return w;
}

void print_by_column(int w, const int out[],
                   const int sizes[], int lo)
{
    int c, j, k = 0;
    for (c = 0; c < w; c++) {
        printf("column %d:", lo + c);
        for (j = 0; j < sizes[c]; j++)
            printf(" %d", out[k++]);
        printf("\n");
    }
}

int main(void)
{
    int a[] = {6, 3, 9, 1, 5, 7, 12, NIL, NIL, NIL,
               8, NIL, NIL, 2};
    struct node *t = build(a, 14, 0);
    int out[MAXN], sizes[MAXN], w, lo;

    w = column_ties(t, out, sizes, &lo);
    print_by_column(w, out, sizes, lo);
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc987-out" output-of="column_ties.c"
column -2: 1
column -1: 3
column 0: 6 5 7
column 1: 9 2 8
column 2: 12
```

<SeeLink src="verify/see/column_ties.c" output="lc987-out" label="Step through this in See" />

### Trace on our example {#lc987-trace}

The trace first lists the nine cells as `(column, row, key)` in the order that `mark` creates them: (0,0,6), (-1,1,3), (-2,2,1), (0,2,5), (1,3,8), (1,1,9), (0,2,7), (2,2,12) and (1,3,2). Preorder visits 8 before 9, because 8 is inside the left subtree, which is why the cells are not in column order yet. After `qsort` the cells are in the order (-2,2,1), (-1,1,3), (0,0,6), (0,2,5), (0,2,7), (1,1,9), (1,3,2), (1,3,8), (2,2,12). Inside column 0, the cell of 6 comes first because its row is 0, and 5 comes before 7 because their rows are equal and 5 is smaller. In column 1, 9 is on row 1 and comes first, and the cells of 2 and 8 share row 3, so the key decides and 2 comes first.

The last loop reads the sorted cells once. Whenever the column differs from the previous cell's column, a new entry of `sizes` starts at 0, and each cell increases the size of its column and copies its key to `out[i]`. The sizes come out as 1, 1, 3, 3 and 1, so `out` holds 1 3 6 5 7 9 2 8 12.

<details><summary>Trace of the run</summary>

```text id="lc987-trace" output-of="column_ties_trace.c"
mark 6: row 0 col 0 -> cells[0]
mark 3: row 1 col -1 -> cells[1]
mark 1: row 2 col -2 -> cells[2]
mark 5: row 2 col 0 -> cells[3]
mark 8: row 3 col 1 -> cells[4]
mark 9: row 1 col 1 -> cells[5]
mark 7: row 2 col 0 -> cells[6]
mark 12: row 2 col 2 -> cells[7]
mark 2: row 3 col 1 -> cells[8]
cells (col,row,key) in preorder: (0,0,6) (-1,1,3) (-2,2,1) (0,2,5) (1,3,8) (1,1,9) (0,2,7) (2,2,12) (1,3,2)
sorted by col, row, key: (-2,2,1) (-1,1,3) (0,0,6) (0,2,5) (0,2,7) (1,1,9) (1,3,2) (1,3,8) (2,2,12)
new column -2 starts at out[0]
out[0] = 1 (col -2 row 2), sizes[0] = 1
new column -1 starts at out[1]
out[1] = 3 (col -1 row 1), sizes[1] = 1
new column 0 starts at out[2]
out[2] = 6 (col 0 row 0), sizes[2] = 1
out[3] = 5 (col 0 row 2), sizes[2] = 2
out[4] = 7 (col 0 row 2), sizes[2] = 3
new column 1 starts at out[5]
out[5] = 9 (col 1 row 1), sizes[3] = 1
out[6] = 2 (col 1 row 3), sizes[3] = 2
out[7] = 8 (col 1 row 3), sizes[3] = 3
new column 2 starts at out[8]
out[8] = 12 (col 2 row 2), sizes[4] = 1
column -2: 1
column -1: 3
column 0: 6 5 7
column 1: 9 2 8
column 2: 12
```

</details>

### Cost and edge cases {#lc987-cost}

**Time.** The walk `mark` visits each node once, which is $\Theta(n)$. `qsort` makes $\Theta(n \log n)$ comparisons, each of which looks at at most three numbers. The final loop reads the cells once, $\Theta(n)$. The total is $\Theta(n \log n)$. For $n = 1000$ this is about $1000 \times 10 = 10^4$ comparisons, since $\log_2 1000$ is about 10, compared with about $10^9$ steps for the direct method.

**Space.** The array of cells holds $n$ triples, so the space is $\Theta(n)$.

**Edge cases.**
- An empty tree returns 0 before sorting, so `*leftmost` is not written.
- A tree whose nodes never share a row and column gives the same answer as the first problem. The full tree of 7 nodes from before gives [4] [2] [1 5 6] [3] [7] with both methods.
- A tie such as the one in the tree with level-order list 1, 2, 3, -1, 9, 4: nodes 9 and 4 both sit in column 0 on row 2, and the answer lists 4 before 9, where the first problem would list 9 first.
- Equal keys on a tie give the same printed output in either order.
- Negative keys sort correctly, and the comparison needs no subtraction, so keys that are far apart cannot overflow it.

<Quiz id="q4" />

> [!NOTE] Interview corner
> **What to say aloud.** "The order I need is a sort by column, then row, then key. I compute the three numbers for every node in one walk, put them in an array of triples, sort once with a comparison that checks the column, then the row, then the key, and cut the sorted array where the column changes. That is $\Theta(n \log n)$ time and $\Theta(n)$ space. The level-order trick of the previous problem cannot see key order, which is why this one needs a comparison sort."
>
> **Usual follow-ups.** Can the full sort be avoided? Yes: group the nodes with the $\Theta(n)$ method of the first problem and sort only the small groups that share a row and a column, which costs $\Theta(n)$ when those groups are tiny. Why write the comparison with `<` and `>` instead of `a - b`? A subtraction of two far-apart integers can overflow. How would a hash map change the program? The order inside a column stays the same, and a map replaces the array across columns.
>
> **Classic mistakes.** Sorting by column and key only and forgetting the row. Comparing the row before the column. Returning `a - b` from the comparison. Reusing the first problem's code and hoping that a tie never occurs, when it does.

## Two ways to order the columns {#columns-summary}

Both problems start from the same idea, a column number that is 0 at the root and changes by 1 on every step down. The first problem needed the nodes of a column in the order of a level-order walk, so a queue carrying the column and a stable counting sort did all the work in $\Theta(n)$ time. The second problem asked for an order that depends on the keys, and a walk cannot supply that, so it sorts triples of column, row and key in $\Theta(n \log n)$ time. The rule for choosing is to ask whether the tie rule can be read off the walk order or needs the values compared.

As practice, change the first program so that it prints only the top view of the tree, the first key of every column, and then work out what the bottom view needs. The next chapter leaves general binary trees for [binary search trees](/binary-search-trees), where the order of the keys is built into the shape of the tree.

<Quiz id="q5" />
