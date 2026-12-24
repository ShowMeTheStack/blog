---
title: "Binary Trees, Round 2, 6: Collecting Paths with a Given Sum and Counting Downward Paths with a Sum"
slug: "binary-trees-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two tree problems about paths with a given sum: listing every root to leaf path with the sum, and counting downward paths that start and end anywhere using prefix sums and a hash table."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 262
teaches: [lc113-path-sum-ii, lc437-path-sum-iii]
mentions: [path-sum]
prerequisites: [binary-tree-problems, binary-trees-problems-5]
merged_from: []
---

Many tree problems get easier once a recursive call carries information downward as a parameter. The [chapter on recursive tree problems](/binary-tree-problems#top-down) used this to decide whether one root to leaf path adds up to a target: each call subtracts its own key from the target and passes the rest to its children. The call stack then holds exactly the path from the root to the current node. Earlier problems in this series used that idea for the easier questions: is there such a path, and what does every path look like as text. Today's two problems ask for more. The first collects every root to leaf path with a given sum. The second counts downward paths with a given sum, where a path may start and end at any node, and it combines the stack idea with the prefix sums of the [chapter on subarray problems](/prefix-sums-and-subarray-problems#subarray-sum-k).

All the examples use one tree with 10 nodes. In level order it is the list `6 3 7 4 5 - 2 2 - - 1 - - 1 5`, where a dash is a missing node and the children of position `i` sit at `2i+1` and `2i+2`. The root is 6. Its children are 3 and 7. Key 3 has children 4 and 5, key 4 has only a left child 2, and key 5 has only a right child 1. Key 7 has only a right child 2, and that 2 has children 1 and 5. Keys may repeat, and nothing here looks a key up.

## Every root to leaf path with the target sum {#lc113}

Practise it on LeetCode: 113. Path Sum II.

A path is a chain of nodes from the root down, and a leaf is a node with no children. A root to leaf path has to end at a leaf. Given a target, list every root to leaf path whose keys add up to it, from left to right, each path written as its keys from the root down. An empty tree has no paths.

Our tree has four root to leaf paths: `6 3 4 2` adds up to 15, `6 3 5 1` adds up to 15, `6 7 2 1` adds up to 16 and `6 7 2 5` adds up to 20. For the target 15 the answer is therefore the first two. The prefix `6 7 2` also adds up to 15, but its last node has two children, so it is not a root to leaf path and must not be reported.

### Brute force {#lc113-brute}

The direct approach works with one leaf at a time. Number the nodes in preorder and store, for every node, the index of its parent, because our nodes have no parent pointers. For each leaf, climb parent by parent up to the root, adding the keys on the way. If the sum equals the target, write the climbed keys in reverse so that the root comes first.

The cost is one climb per leaf, so it is the number of leaves times the height, plus an extra array of parents. On a tall tree with a leaf hanging off almost every node, that is quadratic in the number of nodes. The program also adds the same top keys again for every leaf below them, which is the repeated work the next section removes.

<details><summary>Brute force program</summary>

```c title="path_sum_all_brute.c"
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

#ifndef PATHS_DEFS
#define PATHS_DEFS
#define MAXD 64
#define MAXP 128

struct paths {
    int n;                 /* how many paths */
    int len[MAXP];         /* keys in path k */
    int key[MAXP][MAXD];   /* the keys of path k */
};
#endif

#define MAXN 256

/* nodes[] in preorder, par[k] = index of the parent of nodes[k] (-1 for the root) */
static int list_nodes(const struct node *t, const struct node *nodes[], int par[], int p, int k)
{
    if (t == NULL)
        return k;
    nodes[k] = t;
    par[k] = p;
    p = k;
    k = list_nodes(t->left, nodes, par, p, k + 1);
    return list_nodes(t->right, nodes, par, p, k);
}

/* Brute force: number the nodes in preorder and remember every parent.
   For every leaf climb to the root, collect the keys, add them up,
   and keep the path (reversed, root first) when the sum is target. */
void path_sum_all_brute(const struct node *root,
                        int target, struct paths *res)
{
    const struct node *nodes[MAXN];
    int par[MAXN], up[MAXD];
    int n, i, j, d, s;

    n = list_nodes(root, nodes, par, -1, 0);
    res->n = 0;
    for (i = 0; i < n; i++) {
        if (nodes[i]->left != NULL ||
            nodes[i]->right != NULL)
            continue;               /* not a leaf */
        d = 0;
        s = 0;
        for (j = i; j != -1; j = par[j]) {
            up[d++] = nodes[j]->key;
            s += nodes[j]->key;
        }
        if (s != target)
            continue;
        for (j = 0; j < d; j++)
            res->key[res->n][j] = up[d - 1 - j];
        res->len[res->n] = d;
        res->n++;
    }
}

int main(void)
{
    int a[] = {6, 3, 7, 4, 5, NIL, 2, 2, NIL, NIL, 1, NIL, NIL, 1, 5};
    struct node *t = build(a, 15, 0);
    struct paths res;
    int k, i;

    path_sum_all_brute(t, 15, &res);
    printf("brute, target 15: %d paths\n", res.n);
    for (k = 0; k < res.n; k++) {
        printf(" ");
        for (i = 0; i < res.len[k]; i++)
            printf(" %d", res.key[k][i]);
        printf("\n");
    }
    free_tree(t);
    return 0;
}
```

```text output-of="path_sum_all_brute.c"
brute, target 15: 2 paths
  6 3 4 2
  6 3 5 1
```

</details>

### The key observation {#lc113-idea}

The recursion that visits all nodes already meets every root to leaf path exactly once, and while it is inside a node, the call stack holds the path above it. Two things travel downward.

The first is `rest`, the target minus the keys above the current node. Each call subtracts its own key once, so nothing is added up again. At a leaf, the path adds up to the target exactly when `rest` is 0.

The second is one shared array `path`. The call at depth `d` writes its key into `path[d]`. A deeper call only writes cells with larger indices, and when the recursion returns to a shallower node, the next call overwrites the cells it needs. So when a leaf finds `rest == 0`, the cells from `path[0]` to `path[depth]` hold the whole path, and they can be copied out.

The test belongs at a leaf. If the code checked `rest == 0` at every node, the inner key 2 on the path `6 7 2` would be reported even though the path continues below it. That is the point an interviewer listens for.

### The solution in C {#lc113-code}

The answers go into a structure `paths` that stores how many paths were found, the length of each one and its keys. The helper `collect` does the walk, and `path_sum_all` only sets the count to zero and starts it at the root with `rest` equal to the target and depth 0.

```c id="lc113-core"
static void collect(const struct node *t, int rest,
                    int path[], int depth,
                    struct paths *res)
{
    int i, k;
    if (t == NULL)
        return;
    path[depth] = t->key;
    rest -= t->key;
    if (t->left == NULL && t->right == NULL) {
        if (rest != 0)
            return;
        k = res->n++;
        for (i = 0; i <= depth; i++)
            res->key[k][i] = path[i];
        res->len[k] = depth + 1;
        return;
    }
    collect(t->left, rest, path, depth + 1, res);
    collect(t->right, rest, path, depth + 1, res);
}
```

<details><summary>Full program</summary>

```c title="path_sum_all.c"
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

#ifndef PATHS_DEFS
#define PATHS_DEFS
#define MAXD 64
#define MAXP 128

struct paths {
    int n;                 /* how many paths */
    int len[MAXP];         /* keys in path k */
    int key[MAXP][MAXD];   /* the keys of path k */
};
#endif

/* path[0..depth] are the keys from the root down
   to t; rest is target minus the keys above t.
   At a leaf with rest == 0 the path is saved. */
static void collect(const struct node *t, int rest,
                    int path[], int depth,
                    struct paths *res)
{
    int i, k;
    if (t == NULL)
        return;
    path[depth] = t->key;
    rest -= t->key;
    if (t->left == NULL && t->right == NULL) {
        if (rest != 0)
            return;
        k = res->n++;
        for (i = 0; i <= depth; i++)
            res->key[k][i] = path[i];
        res->len[k] = depth + 1;
        return;
    }
    collect(t->left, rest, path, depth + 1, res);
    collect(t->right, rest, path, depth + 1, res);
}

/* Every root to leaf path whose keys add up to
   target, left to right, into res. */
void path_sum_all(const struct node *root,
                  int target, struct paths *res)
{
    int path[MAXD];
    res->n = 0;
    collect(root, target, path, 0, res);
}

static void show_paths(const struct paths *res, int target)
{
    int k, i;
    printf("target %d: %d paths\n", target, res->n);
    for (k = 0; k < res->n; k++) {
        printf(" ");
        for (i = 0; i < res->len[k]; i++)
            printf(" %d", res->key[k][i]);
        printf("\n");
    }
}

int main(void)
{
    int a[] = {6, 3, 7, 4, 5, NIL, 2, 2, NIL, NIL, 1, NIL, NIL, 1, 5};
    struct node *t = build(a, 15, 0);
    struct paths res;

    path_sum_all(t, 15, &res);
    show_paths(&res, 15);
    path_sum_all(t, 10, &res);
    show_paths(&res, 10);
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc113-out" output-of="path_sum_all.c"
target 15: 2 paths
  6 3 4 2
  6 3 5 1
target 10: 0 paths
```

<SeeLink src="verify/see/path_sum_all.c" output="lc113-out" label="Step through this in See" />

### Trace on our example {#lc113-trace}

The trace below runs the program on our tree with the target 15. Each line shows the node, the value of `rest` before and after subtracting its key, and the path so far. Nodes are indented by depth.

At the root, `rest` goes from 15 to 9. At key 3 it becomes 6 and at key 4 it becomes 2. The next call reaches the key 2 below 4. That node is a leaf, and `rest` becomes 0, so the path `6 3 4 2` is saved. Its right child is empty, and the call returns at once.

Back at key 3, the call for key 5 gets `rest` equal to 1 (6 minus 5), and its left link is empty. Its right child is the leaf 1, and `rest` becomes 0, so `6 3 5 1` is saved.

The right subtree starts with key 7, where `rest` is 2. The left link is empty. Key 2 brings `rest` to 0, but the line says only "go left then right", since the node has children. Nothing is saved there. Its children give `rest` equal to -1 for the leaf 1 and -5 for the leaf 5, and neither path is kept. The run ends with 2 paths saved, the same two paths the brute force found.

<details><summary>Trace of the run</summary>

```text id="lc113-trace" output-of="path_sum_all_trace.c"
== target 15
t=6 rest 15-6=9 path so far 6, go left then right
  t=3 rest 9-3=6 path so far 6 3, go left then right
    t=4 rest 6-4=2 path so far 6 3 4, go left then right
      t=2 rest 2-2=0 leaf, rest is 0 -> save path 6 3 4 2
      t=NULL -> nothing
    t=5 rest 6-5=1 path so far 6 3 5, go left then right
      t=NULL -> nothing
      t=1 rest 1-1=0 leaf, rest is 0 -> save path 6 3 5 1
  t=7 rest 9-7=2 path so far 6 7, go left then right
    t=NULL -> nothing
    t=2 rest 2-2=0 path so far 6 7 2, go left then right
      t=1 rest 0-1=-1 leaf, rest is not 0 -> no
      t=5 rest 0-5=-5 leaf, rest is not 0 -> no
2 paths saved
```

</details>

### Cost and edge cases {#lc113-cost}

Every node is entered once and the work per call is constant apart from the copying, so the walk takes time proportional to $n$, the number of nodes. Copying a saved path costs its length, which is at most the height $h$. If $L$ paths are saved, the total is $O(n + L \cdot h)$, which is about the size of the input plus the size of the output. The brute force climbs the whole way for every leaf, even for paths that fail, so it takes $O(L \cdot h)$ in all cases and needs the parent array on top.

Extra space for the search is $O(h)$: the array `path` and the recursion. The answers take as much space as they need.

Edge cases: an empty tree gives no paths. A tree of one key 5 with the target 5 gives the single path `5`, because the root is also a leaf, and the target 4 gives none. A root 1 with one left child 2 and target 1 gives no path, since the root has a child and the only root to leaf path is `1 2`. Negative keys need no change, as `rest` is only compared with 0 at leaves. Two different paths never share a leaf, so no path is reported twice.

> [!NOTE] Interview corner
> **Say aloud.** "The recursion walks each root to leaf path once. I pass the remaining target and one shared array for the path. At a leaf with remaining 0 I copy the array. Time is linear in the nodes plus the output."
>
> **Follow-ups.** Return the paths in a different order (swap the two recursive calls). Report only whether one exists (drop the array and return a boolean). Allow the path to end at any node (remove the leaf test and keep going below a hit). Use a growing vector instead of a fixed array when the height is not bounded.
>
> **Classic mistakes.** Testing `rest == 0` at an inner node or at an empty link. Forgetting that a single-child node is not a leaf, so a root with one child is not a leaf path. Saving a pointer to the shared array instead of copying it, so that every answer changes when the array is reused.

<Quiz id="q1" />

## Counting downward paths with the target sum {#lc437}

Practise it on LeetCode: 437. Path Sum III.

A downward path starts at any node, moves only from a parent to one of its children, and stops at any node on the way. A single node is a path of length one. Count the downward paths whose keys add up to the target. Keys may be negative.

On our tree with the target 9 there are 4 such paths: `6 3` from the root, `3 4 2`, `3 5 1`, and `7 2` on the right. Two of them start in the middle of the tree, and none of them has to end at a leaf. For the target 7 there are 3: the key 7 alone, `3 4`, and `2 5`. For the target 6 there are 3: the key 6 alone, `4 2`, and `5 1`.

### Brute force {#lc437-brute}

Start a downward walk at every node. A helper `from_here` takes a node and the remaining target, subtracts the key, counts 1 if the remainder is 0, and continues into both children. The main function adds up `from_here` for every node of the tree.

Each node starts a walk over its whole subtree, so the total work is the sum of all subtree sizes, which is at most the number of nodes times the height. On a balanced tree that is about $n \log n$ and on a chain it is quadratic. The program is short and correct, and it is a fine first answer to give in an interview before improving it.

<details><summary>Brute force program</summary>

```c title="count_paths_brute.c"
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

/* paths that START at t and go down, adding up to rest */
static int from_here(const struct node *t, int rest)
{
    if (t == NULL)
        return 0;
    rest -= t->key;
    return (rest == 0) + from_here(t->left, rest) +
           from_here(t->right, rest);
}

/* Brute force: start a downward walk at every node
   and count the walks that reach the target. */
int count_paths_brute(const struct node *t, int target)
{
    if (t == NULL)
        return 0;
    return from_here(t, target) +
           count_paths_brute(t->left, target) +
           count_paths_brute(t->right, target);
}

int main(void)
{
    int a[] = {6, 3, 7, 4, 5, NIL, 2, 2, NIL, NIL, 1, NIL, NIL, 1, 5};
    struct node *t = build(a, 15, 0);
    int targets[] = {9, 7, 6};
    int i;

    for (i = 0; i < 3; i++)
        printf("brute, target %d: %d paths\n", targets[i],
               count_paths_brute(t, targets[i]));
    free_tree(t);
    return 0;
}
```

```text output-of="count_paths_brute.c"
brute, target 9: 4 paths
brute, target 7: 3 paths
brute, target 6: 3 paths
```

</details>

### The key observation {#lc437-idea}

Treat the path from the root to a node as an array and take its prefix sums. Let `cur` be the sum of the keys from the root down to a node $v$. A downward path that ends at $v$ and starts just below an ancestor $a$ has the sum $cur(v) - cur(a)$. So the paths that end at $v$ and add up to the target correspond to the ancestors $a$ with $cur(a) = cur(v) - \text{target}$. The empty prefix, with sum 0, stands for the paths that start at the root.

This is the same idea as counting subarrays with a given sum, with the array replaced by the current root path. Keeping a table of how often each prefix sum occurs gives the number of matching starts in one lookup.

Two details make it correct on a tree. First, the table must hold only the prefix sums of the nodes above $v$, so a node adds its own prefix sum to the table when it is entered and removes it again when it is left. Otherwise a node in a different branch would match against ancestors it does not have. Second, the table stores counts, since presence alone would be too little, because with negative keys two ancestors can have the same prefix sum and then both give a valid start. A hash table, as in [the chapter on hashing](/hashing#in-practice), answers each lookup in constant expected time.

<Quiz id="q2" />

### The solution in C {#lc437-code}

The program has three parts. A small open addressing table maps a prefix sum to its count, the function `walk` does the recursion, and `count_paths` sets everything up. The table follows [linear probing](/open-addressing#linear-probing).

The table has 8192 cells with three parallel arrays: whether a cell is used, its key and its count.

```c id="lc437-table"
struct table {
    int used[TSIZE], key[TSIZE], count[TSIZE];
};

/* the count cell of key, made (as 0) if new */
static int *cell(struct table *h, int key)
{
    unsigned i = (unsigned)key * 2654435761u % TSIZE;
    while (h->used[i] && h->key[i] != key)
        i = (i + 1) % TSIZE;
    h->used[i] = 1;
    h->key[i] = key;
    return &h->count[i];
}
```

The function `cell` returns the address of the counter for a prefix sum. It starts at the hashed position and moves forward one cell at a time until it finds the key or an unused cell, and an unused cell is claimed as a new key with count 0. Because a lookup also creates a missing entry, a call can use up a cell even when the key never occurs. For a tree of at most 1000 nodes, each node makes at most two new entries, so at most 2001 cells are used, which is less than a quarter of the table.

The recursion follows the observation directly.

```c id="lc437-walk"
static int walk(const struct node *t, int cur,
                int target, struct table *seen)
{
    int c;
    if (t == NULL)
        return 0;
    cur += t->key;
    c = *cell(seen, cur - target);
    *cell(seen, cur) += 1;
    c += walk(t->left, cur, target, seen);
    c += walk(t->right, cur, target, seen);
    *cell(seen, cur) -= 1;
    return c;
}
```

On entry, `cur` becomes the prefix sum of this node. The line with `cur - target` reads how many ancestors, including the empty prefix, have the sum that completes a path ending here, and that count is added to the answer. Then the node's own prefix sum is added to the table, the two subtrees are searched, and the last line removes the entry again, which is the undo step. The table therefore describes only the ancestors of whichever node is current.

The entry point clears the table, records the empty prefix once and starts the walk.

```c id="lc437-core"
/* How many downward paths (start anywhere, go
   down, end anywhere) add up to target. The tree
   has at most 1000 nodes. */
int count_paths(const struct node *root, int target)
{
    static struct table seen;
    memset(&seen, 0, sizeof seen);
    *cell(&seen, 0) = 1;
    return walk(root, 0, target, &seen);
}
```

<details><summary>Full program</summary>

```c title="count_paths.c"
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

#include <string.h>

#define TSIZE 8192

/* A small hash table: prefix sum -> how often it
   occurs on the path above the current node. */
struct table {
    int used[TSIZE], key[TSIZE], count[TSIZE];
};

/* the count cell of key, made (as 0) if new */
static int *cell(struct table *h, int key)
{
    unsigned i = (unsigned)key * 2654435761u % TSIZE;
    while (h->used[i] && h->key[i] != key)
        i = (i + 1) % TSIZE;
    h->used[i] = 1;
    h->key[i] = key;
    return &h->count[i];
}

/* cur: sum of the keys from the root down to the
   parent of t. seen counts every prefix sum on
   the path above t (the empty prefix 0 included). */
static int walk(const struct node *t, int cur,
                int target, struct table *seen)
{
    int c;
    if (t == NULL)
        return 0;
    cur += t->key;
    c = *cell(seen, cur - target);
    *cell(seen, cur) += 1;
    c += walk(t->left, cur, target, seen);
    c += walk(t->right, cur, target, seen);
    *cell(seen, cur) -= 1;
    return c;
}

/* How many downward paths (start anywhere, go
   down, end anywhere) add up to target. The tree
   has at most 1000 nodes. */
int count_paths(const struct node *root, int target)
{
    static struct table seen;
    memset(&seen, 0, sizeof seen);
    *cell(&seen, 0) = 1;
    return walk(root, 0, target, &seen);
}

int main(void)
{
    int a[] = {6, 3, 7, 4, 5, NIL, 2, 2, NIL, NIL, 1, NIL, NIL, 1, 5};
    struct node *t = build(a, 15, 0);
    int targets[] = {9, 7, 6};
    int i;

    for (i = 0; i < 3; i++)
        printf("target %d: %d paths\n", targets[i],
               count_paths(t, targets[i]));
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc437-out" output-of="count_paths.c"
target 9: 4 paths
target 7: 3 paths
target 6: 3 paths
```

<SeeLink src="verify/see/count_paths.c" output="lc437-out" label="Step through this in See" />

### Trace on our example {#lc437-trace}

The trace shows the run with the target 9. Each `enter` line gives the key, `cur`, the value `need` that an ancestor must have, how many ancestors have it, and the running total. The line below it lists the prefix sums that are on the path at that moment, starting with 0 for the empty prefix.

At the root 6, `cur` is 6 and `need` is -3. No ancestor has that sum, so nothing is added. At key 3, `cur` is 9 and `need` is 0. The empty prefix has sum 0, so the path `6 3` is found and the total becomes 1.

Below 3 comes key 4, with `cur` equal to 13 and `need` equal to 4, which nobody has. Its child 2 has `cur` equal to 15 and `need` equal to 6. The prefix sum 6 belongs to the root, so the path starts just below the root and consists of `3 4 2`. The total is 2. When the call for 2 returns, it removes 15 from the table, and returning from 4 removes 13.

Key 5 has `cur` equal to 14 and finds nothing. Its child 1 has `cur` equal to 15 and `need` equal to 6 again, so `3 5 1` is counted and the total is 3. Both nodes with `cur` equal to 15 appear on different branches, and the removal after the first one keeps the second from seeing it.

After key 3 is left, its prefix sum 9 is removed. Key 7 sees only `0 6` and has `cur` equal to 13 with `need` equal to 4, so nothing is found. Its child 2 has `cur` equal to 15 and `need` equal to 6, which gives the fourth path `7 2` and the total 4. The last two nodes have `cur` equal to 16 and 20, with `need` equal to 7 and 11, and neither exists on their path. The answer is 4.

The undo step has a visible effect here. Without it, the values 9 and 13 from the left branch would still be in the table when key 7 is processed.

<details><summary>Trace of the run</summary>

```text id="lc437-trace" output-of="count_paths_trace.c"
== target 9, seen[0]=1 at the start
enter 6: cur=6, need 6-9=-3, seen[-3]=0 -> +0 (total 0)
seen[6]=1, prefix sums on the path: 0 6
  enter 3: cur=9, need 9-9=0, seen[0]=1 -> +1 (total 1)
  seen[9]=1, prefix sums on the path: 0 6 9
    enter 4: cur=13, need 13-9=4, seen[4]=0 -> +0 (total 1)
    seen[13]=1, prefix sums on the path: 0 6 9 13
      enter 2: cur=15, need 15-9=6, seen[6]=1 -> +1 (total 2)
      seen[15]=1, prefix sums on the path: 0 6 9 13 15
      leave 2: seen[15]=0
    leave 4: seen[13]=0
    enter 5: cur=14, need 14-9=5, seen[5]=0 -> +0 (total 2)
    seen[14]=1, prefix sums on the path: 0 6 9 14
      enter 1: cur=15, need 15-9=6, seen[6]=1 -> +1 (total 3)
      seen[15]=1, prefix sums on the path: 0 6 9 14 15
      leave 1: seen[15]=0
    leave 5: seen[14]=0
  leave 3: seen[9]=0
  enter 7: cur=13, need 13-9=4, seen[4]=0 -> +0 (total 3)
  seen[13]=1, prefix sums on the path: 0 6 13
    enter 2: cur=15, need 15-9=6, seen[6]=1 -> +1 (total 4)
    seen[15]=1, prefix sums on the path: 0 6 13 15
      enter 1: cur=16, need 16-9=7, seen[7]=0 -> +0 (total 4)
      seen[16]=1, prefix sums on the path: 0 6 13 15 16
      leave 1: seen[16]=0
      enter 5: cur=20, need 20-9=11, seen[11]=0 -> +0 (total 4)
      seen[20]=1, prefix sums on the path: 0 6 13 15 20
      leave 5: seen[20]=0
    leave 2: seen[15]=0
  leave 7: seen[13]=0
leave 6: seen[6]=0
answer 4
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc437-cost}

Each node is entered once and makes three table operations, each of constant expected time, so the whole count takes $O(n)$ time. The table holds only the prefix sums of the current path, so it has $O(h)$ live entries, and the recursion has depth $h$. The array of 8192 cells is a fixed size for trees of at most 1000 nodes. The brute force takes $O(n \cdot h)$ time, which is quadratic for a chain, and needs only the recursion stack. The new method trades that extra walking for a table.

Edge cases: an empty tree gives 0. One key 5 with target 5 gives 1, and with target 0 it gives 0. Negative keys are allowed and are the reason the table counts occurrences. For the tree with root 2, left child -2 and that node's left child 2, the target 2 gives 3 paths: the root alone, the bottom node alone, and the whole chain `2 -2 2`. Zero-sum stretches mean the same prefix sum can occur twice on one path, and both occurrences count. A downward path never goes up, so a path such as `3 7` is not counted even though both nodes are close together. With large keys the sums may overflow an `int`, and a 64-bit type for `cur` is safer if the limits allow it.

> [!NOTE] Interview corner
> **Say aloud.** "A first answer starts a walk at every node, which takes time proportional to the nodes times the height. To do better I use prefix sums along the root path: the number of paths ending here is the number of ancestors whose prefix sum is the current one minus the target. I keep their counts in a hash map, start it with the empty prefix, and undo my entry when I leave the node. That is linear time and O(h) extra space."
>
> **Follow-ups.** Why the table keeps counts and does not simply record presence (negative keys and zeros). What changes if a path may also go upward (it becomes a graph path problem). How to return the paths together with the count. What happens with 64-bit sums.
>
> **Classic mistakes.** Forgetting the empty prefix, which loses every path that starts at the root. Forgetting to remove the entry when leaving a node, so other branches match against it. Adding the node's own prefix sum before the lookup, which wrongly counts the empty path when the target is 0. Counting only paths that end at leaves.

<Quiz id="q4" />

## What the two problems share {#shared}

Both solutions pass information down the tree and rely on the call stack as the current path. The first carries the remaining target and a shared array, and it makes its decision at a leaf. The second carries the running prefix sum and a table of the sums above, and it makes its decision at every node. In both, the data written on the way down is cleaned up on the way back, whether that is an overwritten array cell or a decremented count.

When a tree problem mentions paths with a sum, a first decision is where the path may start and end. A fixed start and end, root to leaf, allows the subtract-and-compare scheme with one array. A free start and end asks for prefix sums, and with them a table that is updated while entering and leaving. The next chapter in this series, on the lowest common ancestor, returns to the question of how two nodes are related in the tree.

<Quiz id="q5" />
