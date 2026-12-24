---
title: "Binary Trees, Round 2, 8: Rebuilding from Two Traversals and Walking the Boundary"
slug: "binary-trees-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two classic tree tasks. Rebuild a binary tree from its preorder and inorder lists, then list the outside of a tree by walking around it. The first uses a table of positions to split a range in constant time, and the second glues three simple walks into one answer."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 264
teaches: [lc105-construct-binary-tree-from-preorder-and-inorder-traversal, lc545-boundary-of-binary-tree]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-7]
merged_from: []
---

Tree recursion has a standard shape: decide what a call receives, let it solve the smaller subtrees, and combine the results ([the recursive pattern](/binary-tree-problems#pattern)). This chapter uses two refinements of that shape. The first problem rebuilds a tree from two of its traversals. The orders themselves come from [the traversals chapter](/binary-tree-traversals#depth-first): preorder reads the root, then the left subtree, then the right subtree, and inorder reads the left subtree, then the root, then the right subtree. Because the root sits in a known place in each list, it splits the inorder list into the left keys and the right keys. The second problem splits a walk instead of a tree: a long walk is cut into several simple walks, one down an edge, one across the leaves and one up the other edge, and their outputs are glued together.

The chapter has two problems. The first rebuilds a tree from preorder and inorder. The second lists the boundary of a tree anticlockwise.

## Rebuild a tree from two orders {#lc105}

Practise it on LeetCode: 105. Construct Binary Tree from Preorder and Inorder Traversal.

Two lists describe one binary tree whose keys are all different: its preorder list and its inorder list. We must rebuild the tree and return its root.

Our example has nine keys: the preorder list is `[4, 9, 7, 1, 3, 5, 2, 8, 6]` and the inorder list is `[7, 9, 3, 1, 5, 4, 8, 2, 6]`.

The tree that produced them has root 4. Its left child is 9, which has the leaf 7 on the left and the key 1 on the right, and 1 has the leaves 3 and 5. Its right child is 2 with the leaves 8 and 6. In the bracket notation used below, a node is written key(left,right) and a dot marks a missing child, so this tree is `4(9(7,1(3,5)),2(8,6))`. A program can check its answer by printing the rebuilt tree in postorder, and the expected postorder here is 7 3 5 1 9 8 6 2 4.

### Brute force {#lc105-brute}

The direct way follows from two facts. The first key of the preorder list is the root of the tree. Find that key in the inorder list: everything to its left belongs to the left subtree and everything to its right belongs to the right subtree. Then do the same for each side, using the next unused preorder key as the root of the left part and the one after the whole left part as the root of the right part.

The search for the root in the inorder list is a plain loop from the start of the current range. A range of $k$ keys costs up to $k$ steps, and the search happens once for each of the $n$ nodes. When the tree is a chain, every range is one key shorter than the one before it, so the searches cost about $n + (n-1) + \dots + 1 = n(n+1)/2$ steps. For 1000 nodes that is 500500 steps, which is far more work than the problem needs, because each search repeats a lookup whose answer is fixed for a given key.

<details><summary>Brute force program</summary>

```c title="build_tree_brute.c"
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

/* Brute force: to find the root's place in the inorder list, search for it
   from lo to hi every time. */
static struct node *brute_go(const int pre[],
    int *next, const int in[], int lo, int hi)
{
    struct node *t;
    int m;
    if (lo > hi)
        return NULL;
    t = new_node(pre[*next]);
    *next += 1;
    for (m = lo; in[m] != t->key; m++)
        ;
    t->left = brute_go(pre, next, in, lo, m - 1);
    t->right = brute_go(pre, next, in, m + 1, hi);
    return t;
}

struct node *build_tree_brute(const int pre[],
                              const int in[], int n)
{
    int next = 0;
    return brute_go(pre, &next, in, 0, n - 1);
}

static void postorder_b(const struct node *t)
{
    if (t == NULL)
        return;
    postorder_b(t->left);
    postorder_b(t->right);
    printf(" %d", t->key);
}

int main(void)
{
    int pre[] = {4, 9, 7, 1, 3, 5, 2, 8, 6};
    int in[] = {7, 9, 3, 1, 5, 4, 8, 2, 6};
    struct node *t = build_tree_brute(pre, in, 9);

    printf("postorder_b:");
    postorder_b(t);
    printf("\n");
    free_tree(t);
    return 0;
}
```

```text output-of="build_tree_brute.c"
postorder_b: 7 3 5 1 9 8 6 2 4
```

</details>

### The key observation {#lc105-idea}

Two facts do all the work. First, preorder always starts with the root. Second, the place $m$ of that root in the inorder list splits the keys: the $m - lo$ keys before it form the left subtree and the keys after it form the right subtree, where $lo$ is the start of the current range.

Preorder lists the whole left subtree before the right subtree, so a single moving index into the preorder list is enough. Each call takes the key at that index as its root, moves the index one step on, builds the left subtree first (which consumes exactly the keys of the left subtree from preorder) and then builds the right subtree with whatever follows. Nothing else has to be cut or copied. A call only needs the range of inorder positions it must fill.

The one slow step is finding $m$. Each key occurs once, so we can write down its inorder position for every key in a single pass over the inorder list. A table indexed by the key then answers "where is this root?" in constant time. This is the part to say aloud in an interview: the table turns a repeated search into one lookup.

<Quiz id="q1" />

### The solution in C {#lc105-code}

The function `build_go` builds the subtree for the inorder range `lo..hi`. It takes the next preorder key as the root, looks up its position `m` in the table `pos`, and builds the two sides on the ranges `lo..m-1` and `m+1..hi`. An empty range (`lo > hi`) gives `NULL`, which stops the recursion.

```c id="lc105-core"
#define MAXKEY 1000

/* Builds the subtree for in[lo..hi]. Its root is
   the next preorder key, pre[*next]. pos[key] is
   the place of key in the inorder list. */
static struct node *build_go(const int pre[],
                             int *next, int lo,
                             int hi, const int pos[])
{
    struct node *t;
    int m;
    if (lo > hi)
        return NULL;
    t = new_node(pre[*next]);
    *next += 1;
    m = pos[t->key];
    t->left = build_go(pre, next, lo, m - 1,
                       pos);
    t->right = build_go(pre, next, m + 1, hi,
                        pos);
    return t;
}
```

The shared index `next` is passed by address so that every call, at every depth, advances the same counter. The left call must come first in the code, because preorder lists the left keys first. Swapping the two recursive calls would give the right subtree the keys of the left one.

The outer function fills the table and starts the recursion on the whole range.

```c id="lc105-core2"
/* pre and in: the preorder and inorder lists of
   one tree, n keys, all different, 0 to 999. */
struct node *build_tree(const int pre[],
                        const int in[], int n)
{
    int pos[MAXKEY];
    int i, next = 0;
    for (i = 0; i < n; i++)
        pos[in[i]] = i;
    return build_go(pre, &next, 0, n - 1,
                    pos);
}
```

The program in the box below also prints the rebuilt tree in postorder, which is how we can compare it with the expected answer.

<details><summary>Full program</summary>

```c title="build_tree.c"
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

#define MAXKEY 1000

/* Builds the subtree for in[lo..hi]. Its root is
   the next preorder key, pre[*next]. pos[key] is
   the place of key in the inorder list. */
static struct node *build_go(const int pre[],
                             int *next, int lo,
                             int hi, const int pos[])
{
    struct node *t;
    int m;
    if (lo > hi)
        return NULL;
    t = new_node(pre[*next]);
    *next += 1;
    m = pos[t->key];
    t->left = build_go(pre, next, lo, m - 1,
                       pos);
    t->right = build_go(pre, next, m + 1, hi,
                        pos);
    return t;
}

/* pre and in: the preorder and inorder lists of
   one tree, n keys, all different, 0 to 999. */
struct node *build_tree(const int pre[],
                        const int in[], int n)
{
    int pos[MAXKEY];
    int i, next = 0;
    for (i = 0; i < n; i++)
        pos[in[i]] = i;
    return build_go(pre, &next, 0, n - 1,
                    pos);
}

static void postorder(const struct node *t)
{
    if (t == NULL)
        return;
    postorder(t->left);
    postorder(t->right);
    printf(" %d", t->key);
}

int main(void)
{
    int pre[] = {4, 9, 7, 1, 3, 5, 2, 8, 6};
    int in[] = {7, 9, 3, 1, 5, 4, 8, 2, 6};
    struct node *t = build_tree(pre, in, 9);

    printf("postorder:");
    postorder(t);
    printf("\n");
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc105-out" output-of="build_tree.c"
postorder: 7 3 5 1 9 8 6 2 4
```

<SeeLink src="verify/see/build_tree.c" output="lc105-out" label="Step through this in See" />

### Trace on our example {#lc105-trace}

The first line of the trace lists the table: the key 7 is at position 0, 9 at position 1, 3 at 2, 1 at 3, 5 at 4, 4 at 5, 8 at 6, 2 at 7 and 6 at 8. Each following line is one call with the value of `next`, the range, the root taken from preorder and its position $m$.

The first call has `next=0` and the range 0 to 8. The root is 4, and the table says it sits at position 5. So positions 0 to 4 (five keys) form the left subtree and positions 6 to 8 (three keys) form the right subtree.

The left call has `next=1` and the range 0 to 4. The root is 9, at position 1, so its left part is the single position 0 and its right part is positions 2 to 4. The call for position 0 has `next=2`, takes the key 7, finds $m=0$ and has two empty ranges below it, both returning `NULL`. The right part of 9 gets `next=3` and the root 1 at position 3. The leaves 3 and 5 follow with `next=4` and `next=5`, each with two empty ranges.

That finishes the whole left subtree of 4 after exactly five keys, and `next` is now 6, which is the position of the root of the right subtree in preorder. The call with `next=6` has the range 6 to 8 and the root 2, at position 7. Its left part is the leaf 8 (`next=7`) and its right part the leaf 6 (`next=8`). All nine keys of preorder are used and the recursion ends.

Notice that the count of keys in the left subtree never had to be computed: the index `next` arrives at the right place by itself after the left recursion returns.

<details><summary>Trace of the run</summary>

```text id="lc105-trace" output-of="build_tree_trace.c"
pos: 7 at 0, 9 at 1, 3 at 2, 1 at 3, 5 at 4, 4 at 5, 8 at 6, 2 at 7, 6 at 8
next=0 lo=0 hi=8 root=4 m=5 left 0..4 right 6..8
  next=1 lo=0 hi=4 root=9 m=1 left 0..0 right 2..4
    next=2 lo=0 hi=0 root=7 m=0 left 0..-1 right 1..0
      lo=0 hi=-1 empty -> NULL
      lo=1 hi=0 empty -> NULL
    next=3 lo=2 hi=4 root=1 m=3 left 2..2 right 4..4
      next=4 lo=2 hi=2 root=3 m=2 left 2..1 right 3..2
        lo=2 hi=1 empty -> NULL
        lo=3 hi=2 empty -> NULL
      next=5 lo=4 hi=4 root=5 m=4 left 4..3 right 5..4
        lo=4 hi=3 empty -> NULL
        lo=5 hi=4 empty -> NULL
  next=6 lo=6 hi=8 root=2 m=7 left 6..6 right 8..8
    next=7 lo=6 hi=6 root=8 m=6 left 6..5 right 7..6
      lo=6 hi=5 empty -> NULL
      lo=7 hi=6 empty -> NULL
    next=8 lo=8 hi=8 root=6 m=8 left 8..7 right 9..8
      lo=8 hi=7 empty -> NULL
      lo=9 hi=8 empty -> NULL
```

</details>

### Cost and edge cases {#lc105-cost}

Each of the $n$ keys is the root of exactly one call that creates a node, and each of those calls does constant work: one lookup in the table, one allocation and two recursive calls. Every node has two child slots, and each slot is filled by a real call or an empty call, so the empty calls number $n + 1$ and also cost constant time. The table is filled in one pass of $n$ steps. The total time is $O(n)$. The extra space is the table plus the recursion stack. The stack is as deep as the tree, so it is $O(n)$ for a chain and $O(\log n)$ for a balanced tree. Our table has room for keys from 0 to 999. For other keys, a hash map would play the same role.

The edge cases follow from the ranges.

- A single key, pre = [7] and in = [7], gives one node with two empty calls below it.
- A chain going left, pre = [1, 2, 3, 4] with in = [4, 3, 2, 1], gives `1(2(3(4,.),.),.)`, and a chain going right, pre = [1, 2, 3, 4] with in = [1, 2, 3, 4], gives `1(.,2(.,3(.,4)))`. These two trees have the same preorder list, so preorder alone cannot identify a tree. The inorder list is what tells the shapes apart.
- A mixed shape, pre = [5, 3, 4, 6] with in = [3, 4, 5, 6], gives `5(3(.,4),6)`.
- The keys must all be different. With a repeated key the table cannot say which place is meant.

> [!NOTE] Interview corner
> **What to say aloud.** The first element of preorder is the root. Its position in inorder splits the left and the right part. I recurse on the left part first, because preorder lists the left subtree first, and I share one index into preorder across the calls. To find the root's position quickly I keep a table of positions in inorder, so the whole thing is linear.
>
> **Usual follow-ups.** Why does preorder alone not work? (The two chains above have the same preorder.) How would you build from postorder and inorder? (The root is the last key of postorder, so walk postorder backwards and build the right subtree first.) Can you rebuild from preorder and postorder? (Not uniquely in general: a node with one child can hang that child on either side.) What if keys repeat? (The position is ambiguous, so the problem needs another rule.) What if you do not want a table? (The brute force, quadratic in the worst case, or a hash map for keys of any type.)
>
> **Classic mistakes.** Building the right subtree before the left one, so the shared index hands out the wrong keys. Off-by-one ranges: the left range ends at `m - 1` and the right one starts at `m + 1`. Copying sub-arrays for each call, which makes the solution quadratic again. Forgetting the empty-range case `lo > hi`. Using the inorder position of a key as its position in preorder.

<Quiz id="q2" />

## Walking the boundary of a tree {#lc545}

Practise it on LeetCode: 545. Boundary of Binary Tree.

A binary tree is given. Its boundary is the list of nodes you pass when you walk around the outside of the tree anticlockwise, starting at the root, with every node listed once. The list has four parts: the root, then the left edge going down, then all the leaves from left to right, then the right edge going up.

The left edge starts at the root's left child. At each step it goes to the left child if there is one, and otherwise to the right child. It stops before a leaf, because the leaves are listed in their own part. The right edge is the mirror image, taking the right child first, and it is written from the bottom up. If the root is a leaf, the answer is the root alone.

Our example is the tree `5(2(.,7(1,3)),9(4,6(.,8)))`. Its root is 5. The key 2 has only a right child 7, and 7 has the leaves 1 and 3. The key 9 has the leaf 4 and a key 6 whose only child is the leaf 8. The tree has nine nodes. The left edge is 2 and then 7, bending to the right at 2 because 2 has no left child. The leaves, from left to right, are 1, 3, 4 and 8. The right edge, from the top, is 9 and then 6, and it is written bottom up as 6, 9. The boundary is therefore 5 2 7 1 3 4 8 6 9.

### Brute force {#lc545-brute}

The brute force follows the definition and tests each node on its own. While walking the tree it keeps the path from the root to the current node. A node is on the left edge when it is not the root and not a leaf, its path starts with the root's left child, and each later step goes to the left child, or to the right child of a node that has no left child. The right edge is the mirror test. A leaf is a node without children, and the root is excluded. The three lists are collected during the walk and then glued: root, left edge, leaves, right edge reversed.

Testing one node walks its whole path, which costs up to the depth $h$ of the tree. The total is $O(nh)$, which is $O(n^2)$ on a chain, and the three lists need extra space. It is correct, and it is a good second implementation to test against, but it repeats the same path checks that a single downward walk does for free.

<details><summary>Brute force program</summary>

```c title="boundary_brute.c"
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

#define MAXN 1000
#define MAXD 64

/* Brute force, straight from the definition: path[0..depth]
   are the nodes from the root down. A node is on the LEFT edge
   when it is not the root, not a leaf, its path starts with the
   root's LEFT child, and every later step goes to the left child,
   or to the right child of a node without a left child. Mirror
   image for the right edge. One node costs O(depth); the lists
   are then glued together in the anticlockwise order. */
/* Is path[depth] on the left edge (left = 1)
   or on the right edge (left = 0)? Straight
   from the definition, step by step. */
static int on_edge(const struct node *path[],
                   int depth, int left)
{
    const struct node *u, *first, *second;
    int i;
    u = path[depth];
    if (depth == 0 || (u->left == NULL &&
                       u->right == NULL))
        return 0;
    for (i = 1; i <= depth; i++) {
        u = path[i - 1];
        first = left ? u->left : u->right;
        second = left ? u->right : u->left;
        /* the first step: the root's own child */
        if (i == 1 && path[i] != first)
            return 0;
        if (path[i] != first &&
            (first != NULL || path[i] != second))
            return 0;
    }
    return 1;
}

struct lists {
    int lft[MAXD], nl;   /* left edge, top down */
    int leaf[MAXN], nf;  /* leaves, left to right */
    int rgt[MAXD], nr;   /* right edge, top down */
};

static void classify(const struct node *t,
                     const struct node *path[],
                     int depth, struct lists *L)
{
    if (t == NULL)
        return;
    path[depth] = t;
    if (on_edge(path, depth, 1))
        L->lft[L->nl++] = t->key;
    if (t->left == NULL && t->right == NULL && depth > 0)
        L->leaf[L->nf++] = t->key;
    if (on_edge(path, depth, 0))
        L->rgt[L->nr++] = t->key;
    classify(t->left, path, depth + 1, L);
    classify(t->right, path, depth + 1, L);
}

int boundary_brute(const struct node *root, int out[])
{
    const struct node *path[MAXD];
    struct lists L;
    int k = 0, i;
    if (root == NULL)
        return 0;
    L.nl = L.nf = L.nr = 0;
    classify(root, path, 0, &L);
    out[k++] = root->key;
    for (i = 0; i < L.nl; i++)
        out[k++] = L.lft[i];
    for (i = 0; i < L.nf; i++)
        out[k++] = L.leaf[i];
    for (i = L.nr - 1; i >= 0; i--)
        out[k++] = L.rgt[i];
    return k;
}

int main(void)
{
    int a[] = {5, 2, 9, NIL, 7, 4, 6, NIL, NIL, 1, 3, NIL, NIL, NIL, 8};
    struct node *t = build(a, 15, 0);
    int out[MAXN], n, i;

    n = boundary_brute(t, out);
    printf("boundary_brute:");
    for (i = 0; i < n; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
```

```text output-of="boundary_brute.c"
boundary_brute: 5 2 7 1 3 4 8 6 9
```

</details>

### The key observation {#lc545-idea}

The boundary is three simple walks glued together, and the only danger is listing a node twice. The root could be listed again as an edge node, a leaf at the end of an edge could be listed again by the leaves pass, and a node could appear on both edges when the root has one child. Instead of filtering duplicates afterwards, we make them impossible by construction.

- The root is written first on its own, and if it is a leaf we return at once.
- The left edge starts at the root's left child and stops before a leaf.
- The leaves pass writes every leaf, and it is called only when the root is not a leaf.
- The right edge starts at the root's right child and also stops before a leaf. It writes each node after the recursive call below it, so the deepest node comes out first and the bottom-up order comes for free, without a reversal.

Each part excludes whatever another part lists, so no visited set is needed.

<Quiz id="q3" />

### The solution in C {#lc545-code}

The helper `is_leaf` tests for a node without children. The function `left_edge` writes the keys while it moves down. It follows the left child when one exists, and the right child otherwise, and the loop stops at a leaf or at the end of the tree. The variable `k` is the fill index of the output array, and every helper returns its new value.

```c id="lc545-left"
static int is_leaf(const struct node *t)
{
    return t->left == NULL && t->right == NULL;
}

/* Down the left edge: the left child when there
   is one, else the right child. Stops before a
   leaf (the leaves come in their own pass). */
static int left_edge(const struct node *t,
                     int out[], int k)
{
    while (t != NULL && !is_leaf(t)) {
        out[k++] = t->key;
        t = t->left != NULL ? t->left : t->right;
    }
    return k;
}
```

The leaves pass is an ordinary recursion that visits the left subtree before the right one, so the leaves come out from left to right.

```c id="lc545-leaves"
/* every leaf, left to right */
static int leaves(const struct node *t,
                  int out[], int k)
{
    if (t == NULL)
        return k;
    if (is_leaf(t)) {
        out[k] = t->key;
        return k + 1;
    }
    k = leaves(t->left, out, k);
    return leaves(t->right, out, k);
}
```

The right edge picks the right child when there is one, and the left child otherwise. The write happens after the recursive call, so the keys come out from the bottom up.

```c id="lc545-right"
/* Up the right edge: the node is written AFTER
   the call below it, so the deepest comes first. */
static int right_edge(const struct node *t,
                      int out[], int k)
{
    if (t == NULL || is_leaf(t))
        return k;
    k = right_edge(t->right != NULL ? t->right
                                    : t->left,
                   out, k);
    out[k] = t->key;
    return k + 1;
}
```

The main function writes the root and glues the three passes in order. The root is handled by itself, and the left edge and the right edge start from its two children.

```c id="lc545-core"
/* The boundary, anticlockwise: root, left edge
   down, leaves left to right, right edge up.
   Every node once. Returns the count. */
int boundary(const struct node *root, int out[])
{
    int k = 0;
    if (root == NULL)
        return 0;
    out[k++] = root->key;
    if (is_leaf(root))
        return k;
    k = left_edge(root->left, out, k);
    k = leaves(root, out, k);
    return right_edge(root->right, out, k);
```

<details><summary>Full program</summary>

```c title="boundary.c"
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

#define MAXN 1000

static int is_leaf(const struct node *t)
{
    return t->left == NULL && t->right == NULL;
}

/* Down the left edge: the left child when there
   is one, else the right child. Stops before a
   leaf (the leaves come in their own pass). */
static int left_edge(const struct node *t,
                     int out[], int k)
{
    while (t != NULL && !is_leaf(t)) {
        out[k++] = t->key;
        t = t->left != NULL ? t->left : t->right;
    }
    return k;
}

/* every leaf, left to right */
static int leaves(const struct node *t,
                  int out[], int k)
{
    if (t == NULL)
        return k;
    if (is_leaf(t)) {
        out[k] = t->key;
        return k + 1;
    }
    k = leaves(t->left, out, k);
    return leaves(t->right, out, k);
}

/* Up the right edge: the node is written AFTER
   the call below it, so the deepest comes first. */
static int right_edge(const struct node *t,
                      int out[], int k)
{
    if (t == NULL || is_leaf(t))
        return k;
    k = right_edge(t->right != NULL ? t->right
                                    : t->left,
                   out, k);
    out[k] = t->key;
    return k + 1;
}

/* The boundary, anticlockwise: root, left edge
   down, leaves left to right, right edge up.
   Every node once. Returns the count. */
int boundary(const struct node *root, int out[])
{
    int k = 0;
    if (root == NULL)
        return 0;
    out[k++] = root->key;
    if (is_leaf(root))
        return k;
    k = left_edge(root->left, out, k);
    k = leaves(root, out, k);
    return right_edge(root->right, out, k);
}

int main(void)
{
    int a[] = {5, 2, 9, NIL, 7, 4, 6, NIL, NIL, 1, 3, NIL, NIL, NIL, 8};
    struct node *t = build(a, 15, 0);
    int out[MAXN], n, i;

    n = boundary(t, out);
    printf("boundary:");
    for (i = 0; i < n; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc545-out" output-of="boundary.c"
boundary: 5 2 7 1 3 4 8 6 9
```

<SeeLink src="verify/see/boundary.c" output="lc545-out" label="Step through this in See" />

### Trace on our example {#lc545-trace}

Each line of the trace is one node looked at, with the output cell written. The root goes into `out[0]` and is 5.

The left edge starts at 2. The key 2 is not a leaf, so it goes into `out[1]`. It has no left child, so the walk goes right to 7. The key 7 is not a leaf, so it goes into `out[2]`, and its left child is 1, so the walk goes there. The key 1 is a leaf, so the walk stops, and the leaves pass will take it.

The leaves pass writes 1 into `out[3]`, 3 into `out[4]`, 4 into `out[5]` and 8 into `out[6]`, in that order.

The right edge starts at 9, which is not a leaf. The recursion first goes down to its right child 6, and then to 6's right child 8. The key 8 is a leaf, so that call returns at once, since it is already listed. Now the calls return upward: 6 is written into `out[7]` and then 9 into `out[8]`. This returning order is the bottom-up order, and all nine cells are filled.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc545-trace" output-of="boundary_trace.c"
root: out[0]=5
left edge: 2 is not a leaf -> out[1]=2, go right (no left child) to 7
left edge: 7 is not a leaf -> out[2]=7, go left to 1
left edge: 1 is a leaf -> stop, the leaves pass takes it
leaves: 1 -> out[3]=1
leaves: 3 -> out[4]=3
leaves: 4 -> out[5]=4
leaves: 8 -> out[6]=8
right edge: 9 is not a leaf, first go right to 6
right edge: 6 is not a leaf, first go right to 8
right edge: 8 is a leaf -> stop, already listed
right edge: back at 6 -> out[7]=6
right edge: back at 9 -> out[8]=9
boundary: 5 2 7 1 3 4 8 6 9
```

</details>

### Cost and edge cases {#lc545-cost}

The left edge takes at most one step per level, so it costs at most $h$ steps. The right edge likewise. The leaves pass visits every node once, which is $O(n)$. The three passes together take $O(n)$ time. The extra space is the recursion of the leaves pass and the right edge, which is $O(h)$, plus the output array of at most $n$ keys. The brute force needs $O(nh)$ time.

The edge cases are mostly about who lists what.

- A single node, `7`, gives 7 and nothing else, because the function returns after writing the root.
- A root with one leaf child, `1(2,.)` or `1(.,2)`, gives 1 2 in both cases. The leaf comes from the leaves pass, and neither edge lists it.
- A left chain `1(2(3,.),.)` gives 1 2 3, and a right chain `1(.,2(.,3))` gives 1 3 2: the leaf comes first, and then 2 is listed on the way up the right edge.
- A leaf child of the root next to a subtree, `1(2,3(4,5))`, gives 1 2 4 5 3. The key 2 is a leaf and is listed once, as a leaf.
- Repeated keys cause no trouble, because the keys are only written, never compared. The tree `1(1(1,.),1)` gives 1 1 1 1.

> [!NOTE] Interview corner
> **What to say aloud.** Three walks: down the left edge skipping leaves, all leaves from left to right, and up the right edge skipping leaves, written after the recursive call so that it comes out bottom up. The root goes first on its own, and if the root is a leaf that is the whole answer. Every walk excludes what another walk lists, so no node repeats and I need no visited set.
>
> **Usual follow-ups.** List the boundary clockwise instead. (Mirror the roles of left and right, or reverse the three parts and swap the two edge walks.) What if the tree has a million nodes in a chain? (The recursion of the leaves pass is as deep as the tree, so an explicit stack or an iterative walk is needed.) Print the boundary without an output array. (Print directly and keep the right edge for the return path.)
>
> **Classic mistakes.** Listing the root twice, by starting an edge at the root instead of at its child. Listing a leaf twice, because an edge walk did not stop before it. Taking only left children on the left edge, so that an edge like 2 then 7 in our example is missed. Writing the right edge on the way down, which gives it top down instead of bottom up. Forgetting that a root with a single child still has two edge walks, and one of them starts at nothing.

<Quiz id="q5" />

## Choosing between the two ideas {#choosing}

Both problems split a larger task into pieces that do not overlap. The rebuild splits a range of inorder positions into a left range and a right range around the root. The boundary splits the outline into the root, the two edges and the leaves. In both, correctness comes from the pieces being disjoint and from each piece being simple. When you meet a new tree question, ask which cut makes the pieces independent, and which small table or index lets each piece find its place in constant time.

As a last exercise, rebuild the tree from the postorder list [1, 3, 2, 5, 4] and the inorder list [1, 2, 3, 4, 5]. Decide first which end of the postorder list holds the root and which subtree has to be built first.
