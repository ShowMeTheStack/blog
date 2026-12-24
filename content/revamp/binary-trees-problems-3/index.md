---
title: "Binary Trees 3: Listing All Root-to-Leaf Paths, Height Balance Check and More"
slug: "binary-trees-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three recursive tree problems: write every root-to-leaf path as text, test height balance in a single pass, and find the longest path between any two nodes. Each one has a brute force, a traced C solution, its cost and the points an interviewer listens for."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 82
teaches: [lc257-binary-tree-paths, lc110-balanced-binary-tree, lc543-diameter-of-binary-tree]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-2]
merged_from: []
---

Every problem on binary trees in this chapter uses the [recursive pattern](/binary-tree-problems#pattern): a call solves the left subtree, solves the right subtree and combines the two answers at the node. The problems differ in which way information travels. In [path sum](/binary-trees-problems-2#lc112) the remaining target travelled down, as an argument, and each call subtracted its own key. A height travels the other way: a leaf reports 1, an empty tree reports 0, and a parent reports 1 plus the larger of its children's heights.

This chapter uses both directions. The first problem sends text down the tree, so that each leaf holds the whole path that led to it. The second sends a height up, with a special value that means "this subtree is already out of balance". The third also sends a height up, and keeps a best answer in a variable outside the recursion. The problems are [listing every root to leaf path](#lc257), [checking whether a tree is balanced](#lc110) and [finding the longest path in a tree](#lc543).

## Every root to leaf path {#lc257}

Practise it on LeetCode: 257. Binary Tree Paths.

A **root to leaf path** starts at the root and ends at a leaf, and a leaf is a node with no children at all. The task is to write each such path as text, with an arrow between neighbouring keys, in left to right order. A node with one child is not a leaf, and an empty tree has no paths.

Our tree has the keys 4, 7, 2, 5, 9, 3 and 8. The root 4 has the children 7 and 2. The node with key 7 has only a right child, 5. The node with key 2 has only a left child, 9, and 9 has the children 3 and 8. The leaves are 5, 3 and 8, so there are 3 paths, and the program prints them in the order 4->7->5, 4->2->9->3, 4->2->9->8.

### Brute force {#lc257-brute}

The direct approach does not use recursion to carry the path. It first lists the nodes in preorder and gives each one a number, together with the number of its parent. Then, for every leaf, it climbs from the leaf to the root through the parent numbers, collecting the keys, and writes them in reverse order because the climb meets the root last.

Let $L$ be the number of leaves and $h$ the height of the tree. Each leaf climbs at most $h$ nodes, so the climbing costs at most $L \cdot h$ steps, and the two arrays of node numbers and parent numbers take extra memory proportional to $n$. The time is acceptable, but every leaf repeats the climb through the ancestors that its neighbours share. In our tree, 4, 2 and 9 are climbed twice.

<details><summary>Brute force program</summary>

```c title="tree_paths_brute.c"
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

#define MAXLEN 128
#define MAXP 64

/* Brute force: list every node in preorder with the index of its parent;
   then for each leaf climb up to the root and print the keys in reverse. */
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

int tree_paths_brute(const struct node *root, char out[][MAXLEN])
{
    const struct node *nodes[256];
    int par[256], n, i, k = 0, up, len, c;
    int chain[64];
    n = list_nodes(root, nodes, par, -1, 0);
    for (i = 0; i < n; i++) {
        if (nodes[i]->left != NULL ||
            nodes[i]->right != NULL)
            continue;
        c = 0;
        for (up = i; up != -1; up = par[up])
            chain[c++] = nodes[up]->key;
        len = 0;
        out[k][0] = '\0';
        while (c > 0) {
            c--;
            len += sprintf(out[k] + len, "%s%d", len > 0 ? "->" : "", chain[c]);
        }
        k++;
    }
    return k;
}

int main(void)
{
    int a[] = {4, 7, 2, NIL, 5, 9, NIL, NIL, NIL, NIL, NIL, 3, 8};
    struct node *t = build(a, 13, 0);
    char out[MAXP][MAXLEN];
    int k, i;

    k = tree_paths_brute(t, out);
    for (i = 0; i < k; i++)
        printf("%s\n", out[i]);
    free_tree(t);
    return 0;
}
```

```text output-of="tree_paths_brute.c"
4->7->5
4->2->9->3
4->2->9->8
```

</details>

### The key observation {#lc257-idea}

The path to a node is known when the recursion arrives there, so the call can carry it as text. Each call appends an arrow and its own key to the text it received. At a leaf the text is a complete path and is saved. Calls on the way down add to the text, and nothing is ever removed: a call remembers only the length it started with, and both of its children begin writing at the position that follows its own key. Characters left over beyond that position from an earlier path are overwritten or ignored, because a string ends at its first zero byte.

A missing child is not a leaf. The test for a leaf is that both children are missing. If a missing child counted as a leaf, the node with key 7 would save the path 4->7 and then 5 would save 4->7->5 as well.

### The solution in C {#lc257-code}

The helper `paths_go` receives the node, the shared buffer `buf`, the length `len` of the text that belongs to the parent, the output table `out` and the count `k` of paths saved so far. It returns the new count, which is how the paths found in the left subtree are passed on to the right subtree. The function `tree_paths` only supplies an empty buffer and a start length of 0.

In `paths_go`, the line `int n = len;` sets the write position. The arrow is written only when `len > 0`, so the root gets no arrow in front of it. `sprintf` returns how many characters it wrote, so `n` grows to the length of the text including this node's key, and the same `n` is handed to both children. At a leaf, `strcpy` copies the buffer into `out[k]` and the call returns `k + 1`. The sizes `MAXLEN` and `MAXP` fix how long a path and how many paths the table can hold; they are large enough for these examples, and a real program would size them from the tree.

```c id="lc257-core"
/* Writes every root to leaf path as a line of
   text, left to right. Returns how many. */
int tree_paths(const struct node *root,
               char out[][MAXLEN])
{
    char buf[MAXLEN];
    return paths_go(root, buf, 0, out, 0);
}
```

<details><summary>Full program</summary>

```c title="tree_paths.c"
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

#define MAXLEN 128
#define MAXP 64

/* buf holds the path down to t's parent (len
   characters). Appends t; at a leaf, saves the
   line in out[k]. Returns the new count k. */
static int paths_go(const struct node *t,
                    char *buf, int len,
                    char out[][MAXLEN], int k)
{
    int n = len;
    if (t == NULL)
        return k;
    if (len > 0)
        n += sprintf(buf + n, "->");
    n += sprintf(buf + n, "%d", t->key);
    if (t->left == NULL && t->right == NULL) {
        strcpy(out[k], buf);
        return k + 1;
    }
    k = paths_go(t->left, buf, n, out, k);
    return paths_go(t->right, buf, n, out, k);
}

/* Writes every root to leaf path as a line of
   text, left to right. Returns how many. */
int tree_paths(const struct node *root,
               char out[][MAXLEN])
{
    char buf[MAXLEN];
    return paths_go(root, buf, 0, out, 0);
}

int main(void)
{
    int a[] = {4, 7, 2, NIL, 5, 9, NIL, NIL, NIL, NIL, NIL, 3, 8};
    struct node *t = build(a, 13, 0);
    char out[MAXP][MAXLEN];
    int k, i;

    k = tree_paths(t, out);
    for (i = 0; i < k; i++)
        printf("%s\n", out[i]);
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc257-out" output-of="tree_paths.c"
4->7->5
4->2->9->3
4->2->9->8
```

<SeeLink src="verify/see/tree_paths.c" output="lc257-out" label="Step through this in See" />

### Trace on our example {#lc257-trace}

The trace shows the call on each node with its `len`, the buffer, the new `n` and the count `k`. The root 4 starts with `len` 0, writes no arrow, and gets `n` 1. The node with key 7 starts at position 1, writes the arrow and its key to make `4->7`, and gets `n` 4. Its left child is missing, so that call writes nothing and returns `k` unchanged. The node with key 5 starts at 4, makes `4->7->5` with `n` 7, is a leaf, and saves line 0. The count becomes 1.

Back at the root, the buffer still reads `4->7->5`, but the right call receives `n` equal to 1, so the node with key 2 writes at position 1 and turns the buffer into `4->2`. The node with key 9 gives `4->2->9` with `n` 7. Its left child 3 is a leaf that writes `->3` at position 7 and saves line 1, and its right child 8 overwrites the same positions to give `4->2->9->8` and saves line 2. The last call, the empty right child of 2, returns 3, which `tree_paths` passes back to the caller as the number of paths.

<details><summary>Trace of the run</summary>

```text id="lc257-trace" output-of="tree_paths_trace.c"
t=4 len=0 buf="4" n=1 k=0
  t=7 len=1 buf="4->7" n=4 k=0
    t=NULL len=4 k=0 -> return 0
  back at 7 after left: k=0, buf is still "4->7" but n=4 keeps the first n characters
    t=5 len=4 buf="4->7->5" n=7 k=0 LEAF: save out[0]="4->7->5"
back at 4 after left: k=1, buf is still "4->7->5" but n=1 keeps the first n characters
  t=2 len=1 buf="4->2" n=4 k=1
    t=9 len=4 buf="4->2->9" n=7 k=1
      t=3 len=7 buf="4->2->9->3" n=10 k=1 LEAF: save out[1]="4->2->9->3"
    back at 9 after left: k=2, buf is still "4->2->9->3" but n=7 keeps the first n characters
      t=8 len=7 buf="4->2->9->8" n=10 k=2 LEAF: save out[2]="4->2->9->8"
  back at 2 after left: k=3, buf is still "4->2->9->8" but n=4 keeps the first n characters
    t=NULL len=4 k=3 -> return 3
4->7->5
4->2->9->3
4->2->9->8
```

</details>

### Cost and edge cases {#lc257-cost}

Every node gets one call and every missing child gets one call, so there are at most $2n + 1$ calls, and each writes only its own key, which takes constant time. The copy at a leaf costs up to the height $h$, so all the copies together cost at most $L \cdot h$, which is never more than $n \cdot h$. The total time is $O(n + L \cdot h)$, and the output itself has that size, so no method can do better. Apart from the table that holds the answer, the space is $O(h)$ for the recursion and the buffer.

The edge cases are best read from small trees. An empty tree has no paths. A single node with the key 5 is a leaf, so it gives the one path 5. A node holding 5 with only a left child 3 gives only 5->3, because 5 itself is not a leaf. Negative keys keep their sign, so the tree with root 1, left child -2 and right child 3 whose right child is -4 gives 1->-2 and 1->3->-4.

> [!NOTE] Interview corner
> **Say aloud.** "I pass the path down the recursion and save it at a leaf. A leaf has no children at all, so a node with one child keeps going. Each call writes after its own length, so nothing has to be removed when the call returns."
>
> **Follow-ups.** To print the paths instead of storing them, call `printf` at the leaf. To keep only paths with a given sum, also pass the remaining target down, as in path sum. Using `strcat` for the arrow and key is possible, but it walks the whole buffer each time to find the end; carrying the length avoids that.
>
> **Classic mistakes.** Treating a missing child as a leaf, which prints a path twice for every node with one child. Saving only a pointer to the shared buffer instead of a copy, so that every saved path ends up showing the last path. Using one shared length that is not restored after the left call returns.

<Quiz id="q1" />

<Quiz id="q2" />

## Is the tree balanced? {#lc110}

Practise it on LeetCode: 110. Balanced Binary Tree.

A tree is **height balanced** if at every node the heights of the left and right subtrees differ by at most 1. Heights are counted in nodes here, so an empty tree has height 0 and a leaf has height 1, and an empty tree is balanced. The condition must hold at every node, including those far below the root.

Take the tree x with root 6. Its left child 2 has the children 1 and 4, and its right child 9 has the left child 8 only. At the node with key 9 the heights are 1 and 0, which is allowed, and every other node has equal heights, so x is balanced. In the tree y, the root 6 has the children 2 and 9, the node with key 2 has only a left child 1, and the node with key 1 has only a left child 0. At the node with key 2 the left subtree has height 2 and the right subtree is empty, so the heights differ by 2 and y is not balanced.

### Brute force {#lc110-brute}

The brute force has a function `height` that walks a whole subtree and counts nodes on the longest downward path, and a function `is_balanced_brute` that calls `height` on both children of the current node, compares the results, and then repeats the test on both children. Every node therefore measures the entire subtree below it from scratch.

The cost depends on the shape. A chain of $n$ nodes makes the first call measure about $n$ nodes, the next about $n - 1$, and so on, which sums to about $n^2 / 2$ steps. For a chain of 1000 nodes that is about half a million steps. A node deep in the tree is measured again by every one of its ancestors, and that repetition is what to remove.

<details><summary>Brute force program</summary>

```c title="is_balanced_brute.c"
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

static int height(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height(t->left);
    r = height(t->right);
    return 1 + (l > r ? l : r);
}

/* Brute force: at every node compute both heights from scratch. */
int is_balanced_brute(const struct node *t)
{
    int d;
    if (t == NULL)
        return 1;
    d = height(t->left) - height(t->right);
    if (d > 1 || d < -1)
        return 0;
    return is_balanced_brute(t->left) &&
           is_balanced_brute(t->right);
}

int main(void)
{
    int a[] = {6, 2, 9, 1, NIL, NIL, NIL, 0};
    struct node *y = build(a, 8, 0);

    printf("y: %s\n", is_balanced_brute(y) ? "balanced" : "not balanced");
    free_tree(y);
    return 0;
}
```

```text output-of="is_balanced_brute.c"
y: not balanced
```

</details>

### The key observation {#lc110-idea}

The height of a node is already computed when the recursion returns from its children, so the balance test can happen in the same walk. Each call returns the height of its subtree, or the value -1 when it finds that some node below it is out of balance. Heights counted in nodes are never negative, so -1 cannot be mistaken for a real height.

In y the call on the leaf 0 returns 1. The node with key 1 sees the heights 1 and 0, which differ by 1, so it returns 2. The node with key 2 sees 2 and 0, a difference of 2, and returns -1. The root receives -1 from its left call and returns -1 at once. It never makes the call on the node with key 9, because the answer is already known. This early exit saves work, and passing every -1 upward is what keeps the answer correct.

### The solution in C {#lc110-code}

The helper `height_or_bad` returns the height in nodes, or -1. After each recursive call it checks the result for -1 and passes the failure up immediately. Only when both children are fine does it compare `l` and `r`, and a difference above 1 in either direction returns -1. Otherwise it returns 1 plus the larger of the two. The function `is_balanced` is then a single comparison: the tree is balanced exactly when the answer is not -1.

```c id="lc110-core"
/* 1 if every node's two heights differ by <= 1. */
int is_balanced(const struct node *t)
{
    return height_or_bad(t) >= 0;
}
```

<details><summary>Full program</summary>

```c title="is_balanced.c"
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

/* Height of t in nodes (empty = 0), or -1 as
   soon as a node's two heights differ by 2+. */
static int height_or_bad(
    const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height_or_bad(t->left);
    if (l < 0)
        return -1;
    r = height_or_bad(t->right);
    if (r < 0)
        return -1;
    if (l - r > 1 || r - l > 1)
        return -1;
    return 1 + (l > r ? l : r);
}

/* 1 if every node's two heights differ by <= 1. */
int is_balanced(const struct node *t)
{
    return height_or_bad(t) >= 0;
}

int main(void)
{
    int a[] = {6, 2, 9, 1, 4, 8, NIL};
    int b[] = {6, 2, 9, 1, NIL, NIL, NIL, 0};
    struct node *x = build(a, 7, 0);
    struct node *y = build(b, 8, 0);

    printf("x: %s\n", is_balanced(x) ? "balanced" : "not balanced");
    printf("y: %s\n", is_balanced(y) ? "balanced" : "not balanced");
    free_tree(x);
    free_tree(y);
    return 0;
}
```

</details>

```text id="lc110-out" output-of="is_balanced.c"
x: balanced
y: not balanced
```

<SeeLink src="verify/see/is_balanced.c" output="lc110-out" label="Step through this in See" />

### Trace on our example {#lc110-trace}

The trace runs the program on x first. The walk visits 6, then 2, then the leaves 1 and 4. Each leaf has `l=0 r=0` and returns height 1. The node with key 2 sees `l=1 r=1`, which is fine, and returns 2. On the right side, the leaf 8 returns 1, and the node with key 9 sees `l=1 r=0`, which differs by 1 and is accepted, so it returns 2. The root sees `l=2 r=2` and returns 3. The result is 1, meaning balanced, and every node was visited exactly once.

On y the walk goes down the left side to the leaf 0 and returns 1, then the node with key 1 sees `l=1 r=0` and returns 2, and the node with key 2 sees `l=2 r=0`, reports that they differ by more than 1 and returns -1. The root returns -1 without visiting 9, and the result is 0.

<details><summary>Trace of the run</summary>

```text id="lc110-trace" output-of="is_balanced_trace.c"
== x
visit 6
  visit 2
    visit 1
    1: l=0 r=0 ok -> height 1
    visit 4
    4: l=0 r=0 ok -> height 1
  2: l=1 r=1 ok -> height 2
  visit 9
    visit 8
    8: l=0 r=0 ok -> height 1
  9: l=1 r=0 ok -> height 2
6: l=2 r=2 ok -> height 3
result 1
== y
visit 6
  visit 2
    visit 1
      visit 0
      0: l=0 r=0 ok -> height 1
    1: l=1 r=0 ok -> height 2
  2: l=2 r=0 differ by more than 1 -> -1
6: left is bad -> -1 (right is never visited)
result 0
```

</details>

### Cost and edge cases {#lc110-cost}

Each node is visited at most once, and the work after its children return is a comparison and an addition, so the time is $O(n)$. The space is $O(h)$ for the recursion, which is $n$ in the worst case. The brute force on a chain needs $O(n^2)$.

The edge cases are these. An empty tree is balanced. A root with one child, heights 1 and 0, is balanced. A chain of three nodes is the smallest tree that is not balanced. The tree y above is a second example. The most instructive case has the root 1, whose left subtree is the node with key 2 with a left child 4, and whose right subtree is the node with key 3 with a right child 5 that has a left child 6. At the root the heights are 2 and 3, which is allowed, but at the node with key 3 they are 0 and 2, so the tree is not balanced. A test that looks only at the root would give the wrong answer.

> [!NOTE] Interview corner
> **Say aloud.** "Checking both heights from scratch at every node is quadratic on a chain. Instead one recursion returns the height, or -1 as soon as a node is out of balance. That is one pass, linear time, and space equal to the height."
>
> **Follow-ups.** A balanced tree with $n$ nodes has height $O(\log n)$, which is why balanced trees give fast searching. Some interviewers define balance differently, so ask which definition they mean.
>
> **Classic mistakes.** Comparing the two heights at the root only. Counting height in edges, so that an empty tree has height -1 and clashes with the failure signal. Ignoring the -1 that comes back from a child and using it as a height.

<Quiz id="q3" />

<Quiz id="q4" />

## The longest path in a tree {#lc543}

Practise it on LeetCode: 543. Diameter of Binary Tree.

The **diameter** of a binary tree is the number of edges on the longest path between any two of its nodes. The path need not go through the root. For an empty tree and for a single node, the diameter is 0. Some books count nodes instead of edges, so the first thing to settle is which one is wanted.

Our tree has the root 2 with a single left child 1. The node with key 1 has the children 4 and 5. The node with key 4 has a left child 6, and the node with key 5 has a right child 7. The longest path is 6, 4, 1, 5, 7, which has 4 edges and does not touch the root. The longest path that does go through the root is 2, 1, 4, 6, with 3 edges.

### Brute force {#lc543-brute}

The brute force treats the tree as an undirected graph in which every node knows its parent and its children. It runs a breadth first search from every node. A breadth first search keeps a queue, visits the nodes in order of their distance from the start, and records for each node how many edges away it is. The largest distance found over all starting nodes is the diameter.

There are $n$ searches, and each one reaches all $n$ nodes, so the cost is $O(n^2)$ when the neighbours of a node are stored in a list. The program here finds the neighbours of a node by scanning all $n$ nodes, so each search costs $O(n^2)$ and the whole program $O(n^3)$. It is useful for testing a solution and too slow to be one.

<details><summary>Brute force program</summary>

```c title="diameter_brute.c"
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

/* Brute force: number the nodes, make the tree an undirected graph
   (each node knows its parent and children), and run a breadth first
   search from every node. The longest distance found is the answer. */
static int number(const struct node *t, const struct node *nodes[], int par[], int p, int k)
{
    if (t == NULL)
        return k;
    nodes[k] = t;
    par[k] = p;
    p = k;
    k = number(t->left, nodes, par, p, k + 1);
    return number(t->right, nodes, par, p, k);
}

int diameter_brute(const struct node *t)
{
    const struct node *nodes[256];
    int par[256], dist[256], queue[256];
    int n, s, i, j, head, tail, best = 0;
    n = number(t, nodes, par, -1, 0);
    for (s = 0; s < n; s++) {
        for (i = 0; i < n; i++)
            dist[i] = -1;
        head = 0;
        tail = 0;
        dist[s] = 0;
        queue[tail++] = s;
        while (head < tail) {
            i = queue[head++];
            if (dist[i] > best)
                best = dist[i];
            for (j = 0; j < n; j++) {
                /* j is a neighbour of i if one is the parent of the other */
                if (dist[j] == -1 && (par[j] == i || par[i] == j)) {
                    dist[j] = dist[i] + 1;
                    queue[tail++] = j;
                }
            }
        }
    }
    return best;
}

int main(void)
{
    int a[] = {2, 1, NIL, 4, 5, NIL, NIL, 6, NIL, NIL, 7};
    struct node *t = build(a, 11, 0);

    printf("diameter: %d\n", diameter_brute(t));
    free_tree(t);
    return 0;
}
```

```text output-of="diameter_brute.c"
diameter: 4
```

</details>

### The key observation {#lc543-idea}

Every path has a highest node, the one where it bends, and the path is the deepest route down the left side of that node joined to the deepest route down the right side. Let $l$ be the number of edges from the node to the deepest leaf on its left, and $r$ the same on its right. Counting heights in edges, with an empty tree at -1, a missing child gives $l = 0$ and a leaf has height 0, so $l$ is the height of the left child plus 1. The longest path that bends at this node has $l + r$ edges.

So the recursion returns the height as before, and at each node it also tries $l + r$ as a candidate answer, keeping the largest candidate in a variable that all the calls share. The bend is not always at the root. In our tree it is at the node with key 1, where $l$ and $r$ are both 2.

### The solution in C {#lc543-code}

The helper `diam_go` returns the height of the subtree in edges and receives a pointer `best` to the shared maximum. It computes `l` and `r` as the heights of the two children plus 1, updates `*best` if `l + r` is larger, and returns the larger of `l` and `r`. The parent needs the height, not the path length, so the height is what is returned. The function `diameter` creates `best` as 0, which is the right answer for an empty tree or a single node, calls the helper and returns what the helper stored.

```c id="lc543-core"
/* Edges on the longest path between two nodes. */
int diameter(const struct node *t)
{
    int best = 0;
    diam_go(t, &best);
    return best;
}
```

<details><summary>Full program</summary>

```c title="diameter.c"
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

/* Returns the height of t in edges (empty = -1).
   *best grows to the longest path seen. */
static int diam_go(const struct node *t,
                   int *best)
{
    int l, r;
    if (t == NULL)
        return -1;
    l = diam_go(t->left, best) + 1;
    r = diam_go(t->right, best) + 1;
    if (l + r > *best)
        *best = l + r;
    return l > r ? l : r;
}

/* Edges on the longest path between two nodes. */
int diameter(const struct node *t)
{
    int best = 0;
    diam_go(t, &best);
    return best;
}

int main(void)
{
    int a[] = {2, 1, NIL, 4, 5, NIL, NIL, 6, NIL, NIL, 7};
    struct node *t = build(a, 11, 0);

    printf("diameter: %d\n", diameter(t));
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc543-out" output-of="diameter.c"
diameter: 4
```

<SeeLink src="verify/see/diameter.c" output="lc543-out" label="Step through this in See" />

### Trace on our example {#lc543-trace}

The trace prints one line when each call is entered and one when it is left. At the leaf 6 both `l` and `r` are 0, so the candidate is 0 and the call returns 0. At the node with key 4, `l` is 1 and `r` is 0, because the child 6 is a leaf and the right child is missing, so the candidate 1 beats the best of 0, and 4 returns 1.

The other side is symmetric: the leaf 7 returns 0, and the node with key 5 has `l` 0 and `r` 1, so its candidate 1 only equals the best and 5 returns 1. At the node with key 1 both arms have 2 edges, since each child has height 1, so the candidate is 4 and the best rises from 1 to 4. The node with key 1 returns 2. At the root, `l` is 3 and `r` is 0, because the right child is missing. The candidate 3 is below 4, the root returns 3, nobody uses that value, and `diameter` returns 4.

<details><summary>Trace of the run</summary>

```text id="lc543-trace" output-of="diameter_trace.c"
enter 2
  enter 1
    enter 4
      enter 6
      leave 6: l=0 r=0 l+r=0 best 0 -> 0, return 0
    leave 4: l=1 r=0 l+r=1 best 0 -> 1, return 1
    enter 5
      enter 7
      leave 7: l=0 r=0 l+r=0 best 1 -> 1, return 0
    leave 5: l=0 r=1 l+r=1 best 1 -> 1, return 1
  leave 1: l=2 r=2 l+r=4 best 1 -> 4, return 2
leave 2: l=3 r=0 l+r=3 best 4 -> 4, return 3
diameter: 4
```

</details>

### Cost and edge cases {#lc543-cost}

The recursion visits each node once and does constant work after its children return, so the time is $O(n)$, and the space is $O(h)$ for the call stack. The brute force needs $O(n^2)$ even with neighbour lists.

For the edge cases, an empty tree and a single node both give 0. A chain of 4 nodes gives 3. If the root of our tree gets a right child 3, the path through the root becomes 6, 4, 1, 2, 3 with 4 edges, which equals the best path already found, so the answer stays 4. A zigzag chain of 7 nodes has diameter 6, since the chain itself is the longest path. If the problem counts nodes, add 1 to the answer.

> [!NOTE] Interview corner
> **Say aloud.** "The longest path bends at some node, and there its length is the left height plus the right height. I compute heights bottom up and update a best at every node. I return the height to the parent and keep the path length in the shared best. Time is linear."
>
> **Follow-ups.** To print the path itself, remember the node where the best was found, then walk down its deeper side on each of the two sides. For a count in nodes, add 1.
>
> **Classic mistakes.** Looking at the root only, which gives 3 on our tree. Returning $l + r$ to the parent instead of the height. Giving every call its own local best instead of sharing one through a pointer.

<Quiz id="q5" />

<Quiz id="q6" />

## Down as text, up as height {#wrap-up}

All three solutions are one recursive walk, and what they pass along decides the problem. The path listing writes into a buffer on the way down and saves a copy at each leaf, using the rule that a leaf has no children at all. The balance check returns heights on the way up and uses -1 as a failure signal, so each node is measured once instead of by all its ancestors. The diameter returns heights too and keeps a best answer outside, because the value that is wanted, the path bending at a node, is not the value the parent needs.

The three brute forces share a weakness: they repeat work for the nodes near the leaves, by climbing, by remeasuring heights or by searching from every node. Each solution removes that repetition by doing the work at the moment the recursion already has the information.

