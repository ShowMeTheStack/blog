---
title: "Binary Trees 2: Comparing Two Trees, Symmetry Check and More"
slug: "binary-trees-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four recursive tree problems solved by walking two trees in step or by carrying a target down: whether two trees are identical, whether a tree is its own mirror, whether one tree hangs inside another, and whether some root-to-leaf path adds up to a target. Each problem comes with its brute force, the key observation, a traced run, the cost and the points an interviewer listens for."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 81
teaches: [lc100-same-tree, lc101-symmetric-tree, lc572-subtree-of-another-tree, lc112-path-sum]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, identical-trees]
prerequisites: [binary-tree-problems, binary-trees-problems-1]
merged_from: []
---

A recursive tree function decides what to answer for the empty tree and for a single node, and combines the answers of the two subtrees. In [the chapter on recursive tree problems](/binary-tree-problems#pattern) the size of a tree worked like that: the empty tree has size 0, a leaf combines two empty subtrees into a size of 1, and every node adds 1 to the sizes of its two subtrees. The answer travels up through the return values. A value can also travel down as a parameter, as shown in [passing values down](/binary-tree-problems#top-down), and [the previous chapter](/binary-trees-problems-1) used both directions for depth, mirroring and listing keys.

The four problems of this chapter use the same recursion in two new ways. Three of them walk two trees at once with a pair of pointers that always stand at the same place in both trees: are two trees the same, is a tree its own mirror image, and does one tree hang inside another. The fourth carries a target down the tree and subtracts the keys on the way: does some root-to-leaf path add up to the target. In every one of them the first decision is what a NULL pointer means, because the base cases of the recursion are made of NULL pointers.

## Are two trees the same? {#lc100}

Practise it on LeetCode: 100. Same Tree.

Given the root pointers of two binary trees, decide whether they are the same: the same shape, and the same key at every position. Two empty trees count as the same.

Our example has three trees. The tree x has root 1 with left child 2 and right child 3. The node holding 2 has only a left child, 4, and the node holding 3 has two children, 5 and 6. In level order, with NIL for a missing node, it is `{1, 2, 3, 4, NIL, 5, 6}`. The tree y is a copy of x. The tree z is also a copy of x, except that its last leaf holds 7 instead of 6. So x and y are the same, and x and z are different, although they differ at a single leaf.

### Brute force {#lc100-brute}

Write each tree as a list and compare the two lists. The function `flat_same` lists a tree in preorder, which means the key first, then the left subtree, then the right subtree, and it writes a marker value for every empty place. The marker is necessary. Without it, the tree with root 7 and only a left child 3, and the tree with root 7 and only a right child 3, would both give the list 7, 3 and be called equal.

A tree with n nodes has n + 1 empty places, so its list has 2n + 1 cells. For x that is 13 cells. The two lists are compared cell by cell, so the time is proportional to n + m for trees of n and m nodes. The program also needs two extra lists of that size, and it builds both lists completely even when the two root keys already differ.

<details><summary>Brute force program</summary>

```c title="same_tree_brute.c"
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

#define MARK 2000000000

/* Writes a tree as a list: preorder, MARK for every empty place. */
static int flat_same(const struct node *t,
                     int buf[], int k)
{
    if (t == NULL) {
        buf[k] = MARK;
        return k + 1;
    }
    buf[k] = t->key;
    k = flat_same(t->left, buf, k + 1);
    return flat_same(t->right, buf, k);
}

/* Brute force: flat_same both trees, compare the two lists. */
int same_tree_brute(const struct node *p,
                    const struct node *q)
{
    int u[1024], v[1024], n, m, i;
    n = flat_same(p, u, 0);
    m = flat_same(q, v, 0);
    if (n != m)
        return 0;
    for (i = 0; i < n; i++)
        if (u[i] != v[i])
            return 0;
    return 1;
}

int main(void)
{
    int a[] = {1, 2, 3, 4, NIL, 5, 6};
    int b[] = {1, 2, 3, 4, NIL, 5, 7};
    struct node *x = build(a, 7, 0);
    struct node *z = build(b, 7, 0);

    printf("x and x: %s\n", same_tree_brute(x, x) ? "same" : "different");
    printf("x and z: %s\n", same_tree_brute(x, z) ? "same" : "different");
    free_tree(x);
    free_tree(z);
    return 0;
}
```

```text output-of="same_tree_brute.c"
x and x: same
x and z: different
```

</details>

### The key observation {#lc100-idea}

Two trees are the same exactly when they are the same at the root and the same below it. Put a pointer p in the first tree and a pointer q in the second, and keep them at the same position in both trees. At each position ask three questions, in this order.

1. If both p and q are NULL, the two trees have an empty place here, so this position agrees and the answer is 1.
2. If exactly one of them is NULL, one tree has a node where the other has none. The shapes differ, so the answer is 0.
3. If both exist and their keys differ, the answer is 0.

When all three questions pass, the trees are the same if the left subtrees are the same and the right subtrees are the same, and these are the same problem on smaller trees.

The order of the questions matters. A key is read only after both pointers are known to be non-NULL, because reading a key through a NULL pointer crashes the program. The shape is checked by the first two questions as the walk goes, so no markers and no lists are needed, and the walk stops at the first difference.

### The solution in C {#lc100-code}

The three `if` statements are the three questions. The last line uses `&&`, so the right subtrees are compared only when the left subtrees were found to be the same. The program builds x, a second copy y and the tree z, and prints the verdict for the pairs x and y, and x and z.

```c id="lc100-core"
/* 1 if the two trees have the same shape and the same keys. */
int same_tree(const struct node *p,
              const struct node *q)
{
    if (p == NULL && q == NULL)
        return 1;
    if (p == NULL || q == NULL)
        return 0;
    if (p->key != q->key)
        return 0;
    return same_tree(p->left, q->left) &&
           same_tree(p->right, q->right);
}
```

<details><summary>Full program</summary>

```c title="same_tree.c"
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

/* 1 if the two trees have the same shape and the same keys. */
int same_tree(const struct node *p,
              const struct node *q)
{
    if (p == NULL && q == NULL)
        return 1;
    if (p == NULL || q == NULL)
        return 0;
    if (p->key != q->key)
        return 0;
    return same_tree(p->left, q->left) &&
           same_tree(p->right, q->right);
}

int main(void)
{
    int a[] = {1, 2, 3, 4, NIL, 5, 6};
    int b[] = {1, 2, 3, 4, NIL, 5, 7};
    struct node *x = build(a, 7, 0);
    struct node *y = build(a, 7, 0);
    struct node *z = build(b, 7, 0);

    printf("x and y: %s\n", same_tree(x, y) ? "same" : "different");
    printf("x and z: %s\n", same_tree(x, z) ? "same" : "different");
    free_tree(x);
    free_tree(y);
    free_tree(z);
    return 0;
}
```

</details>

```text id="lc100-out" output-of="same_tree.c"
x and y: same
x and z: different
```

<SeeLink src="verify/see/same_tree.c" output="lc100-out" label="Step through this in See" />

### Trace on our example {#lc100-trace}

Follow `same_tree(x, z)`. The pointers start at the two roots. Both keys are 1, so the walk goes left, to 2 and 2, and then to 4 and 4. Below the 4 on each side the pairs are NULL and NULL, which answer 1 at once, so the call for 4 returns 1. Back at 2, the right pair is NULL and NULL again, and the call for 2 returns 1.

The left subtrees are the same, so the walk turns to the right subtrees. The keys 3 and 3 are equal. The pair 5 and 5 returns 1 after two pairs of empty places. The last pair has p at 6 and q at 7. The keys differ, so that call returns 0. The `&&` above it passes the 0 upwards, the call for 3 returns 0, and the call for the root returns 0. The two trees are different.

The trace shows 11 calls. Six of them are for pairs of nodes (the pairs 1, 2, 4, 3, 5, and the last pair 6 and 7) and five are for pairs of empty places.

<details><summary>Trace of the run</summary>

```text id="lc100-trace" output-of="same_tree_trace.c"
call p=1 q=1
keys equal (1), check left
  call p=2 q=2
  keys equal (2), check left
    call p=4 q=4
    keys equal (4), check left
      call p=NULL q=NULL
      both NULL -> return 1
    left said 1, check right
      call p=NULL q=NULL
      both NULL -> return 1
    right said 1 -> return 1
  left said 1, check right
    call p=NULL q=NULL
    both NULL -> return 1
  right said 1 -> return 1
left said 1, check right
  call p=3 q=3
  keys equal (3), check left
    call p=5 q=5
    keys equal (5), check left
      call p=NULL q=NULL
      both NULL -> return 1
    left said 1, check right
      call p=NULL q=NULL
      both NULL -> return 1
    right said 1 -> return 1
  left said 1, check right
    call p=6 q=7
    keys 6 and 7 differ -> return 0
  right said 0 -> return 0
right said 0 -> return 0
same_tree(x, z) = 0
```

</details>

### Cost and edge cases {#lc100-cost}

Each call does a constant amount of work and makes at most two more calls. A call makes further calls only when both pointers point to nodes, so the number of such calls is at most the number of positions where both trees have a node, which is at most min(n, m) for trees of n and m nodes. Each of them makes exactly two calls, and the only call that no parent made is the first one. The total is therefore at most 2 min(n, m) + 1 calls, and the time is O(min(n, m)).

The bound is reached by identical trees: x and its copy y make 2 · 6 + 1 = 13 calls, the same as the length of the list in the brute force. For x and z the walk stopped early and made 11 calls. The extra space is the call stack, which is as deep as the shorter tree is high, so it is O(h).

Edge cases:

- Two empty trees are the same, by the first question at the root.
- An empty tree and a non-empty tree are different, by the second question.
- Equal keys with different shapes are different. The tree with root 7 and a left child 3, and the tree with root 7 and a right child 3, have the same keys. Only the shape check separates them.
- Trees that differ in one key are different, even when everything else agrees.
- The function does no arithmetic, so overflow cannot occur.

> [!NOTE] Interview corner
> **What to say aloud.** I walk both trees together with two pointers. If both are NULL the answer is true, and if only one is NULL it is false. Then I compare the keys and recurse on left with left and right with right. The time is proportional to the smaller tree and the extra space to its height.
>
> **Usual follow-ups.** Without recursion, keep a stack of pairs of nodes and process one pair at a time. Comparing the trees through lists works only if the lists also record the empty places. On a chain of a million nodes the recursion is a million calls deep and may overflow the stack, and the version with an explicit stack avoids that.
>
> **Classic mistakes.** Writing `p == q` compares addresses, so it asks whether both pointers lead to the very same node in memory, which is false for two copies. Reading a key before the NULL checks crashes on an empty place. Comparing only the keys and not the shape accepts trees that merely hold the same values.

<Quiz id="q1" />

## Is the tree its own mirror? {#lc101}

Practise it on LeetCode: 101. Symmetric Tree.

A binary tree is symmetric if its left half is the mirror image of its right half, as if the tree were folded along a vertical line through the root. The empty tree is symmetric.

Our example x has root 5 and two children that both hold 3. The left 3 has children 1 and 2, and the right 3 has children 2 and 1: `{5, 3, 3, 1, 2, 2, 1}`. Folding along the line puts the outer 1 on the outer 1 and the inner 2 on the inner 2, so x is symmetric. The tree y is the same except that its last leaf holds 4. Its outer pair is now 1 and 4, so y is not symmetric.

### Brute force {#lc101-brute}

Build a mirror copy of the whole tree: the function `flip` allocates a new node for every node and swaps the left and right child. Write the tree and its copy as lists with markers, as in the previous problem, and compare the lists. The tree is symmetric exactly when the two lists are equal.

The time is proportional to n. The cost is memory: the copy needs n new nodes, with n calls to `malloc` and to `free`, and the two lists need space as well.

<details><summary>Brute force program</summary>

```c title="is_symmetric_brute.c"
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

#define MARK 2000000000

static int flat_sym(const struct node *t, int buf[], int k)
{
    if (t == NULL) {
        buf[k] = MARK;
        return k + 1;
    }
    buf[k] = t->key;
    k = flat_sym(t->left, buf, k + 1);
    return flat_sym(t->right, buf, k);
}

static struct node *flip(const struct node *t)
{
    struct node *c;
    if (t == NULL)
        return NULL;
    c = new_node(t->key);
    c->left = flip(t->right);
    c->right = flip(t->left);
    return c;
}

/* Brute force: build a whole mirror copy, flat_sym both, compare. */
int is_symmetric_brute(const struct node *root)
{
    int u[1024], v[1024], n, m, i, ok = 1;
    struct node *m2 = flip(root);
    n = flat_sym(root, u, 0);
    m = flat_sym(m2, v, 0);
    if (n != m)
        ok = 0;
    for (i = 0; ok && i < n; i++)
        if (u[i] != v[i])
            ok = 0;
    free_tree(m2);
    return ok;
}

int main(void)
{
    int a[] = {5, 3, 3, 1, 2, 2, 1};
    struct node *x = build(a, 7, 0);

    printf("x: %s\n", is_symmetric_brute(x) ? "symmetric" : "not symmetric");
    free_tree(x);
    return 0;
}
```

```text output-of="is_symmetric_brute.c"
x: symmetric
```

</details>

### The key observation {#lc101-idea}

The copy is unnecessary, because the two halves can be compared directly. This is the walk of the previous problem with the second pointer crossing over. Start p at the left child of the root and q at the right child, and ask the same three questions. Only the recursion changes. The outer pair is the left child of p with the right child of q, and the inner pair is the right child of p with the left child of q.

The helper `mirror_of(p, q)` therefore says whether the tree at p is the mirror image of the tree at q. A tree is symmetric when the two children of its root are mirror images of each other.

### The solution in C {#lc101-code}

The function shown handles the empty tree and starts the helper at the two children of the root. The helper `mirror_of` is in the full program below: it is the identical-trees test with the two recursive calls crossed.

```c id="lc101-core"
/* 1 if the tree is its own mirror image. */
int is_symmetric(const struct node *t)
{
    if (t == NULL)
        return 1;
    return mirror_of(t->left, t->right);
}
```

<details><summary>Full program</summary>

```c title="is_symmetric.c"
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

/* 1 if p is the mirror image of q. */
static int mirror_of(const struct node *p,
                     const struct node *q)
{
    if (p == NULL && q == NULL)
        return 1;
    if (p == NULL || q == NULL)
        return 0;
    if (p->key != q->key)
        return 0;
    return mirror_of(p->left, q->right) &&
           mirror_of(p->right, q->left);
}

/* 1 if the tree is its own mirror image. */
int is_symmetric(const struct node *t)
{
    if (t == NULL)
        return 1;
    return mirror_of(t->left, t->right);
}

int main(void)
{
    int a[] = {5, 3, 3, 1, 2, 2, 1};
    int b[] = {5, 3, 3, 1, 2, 2, 4};
    struct node *x = build(a, 7, 0);
    struct node *y = build(b, 7, 0);

    printf("x: %s\n", is_symmetric(x) ? "symmetric" : "not symmetric");
    printf("y: %s\n", is_symmetric(y) ? "symmetric" : "not symmetric");
    free_tree(x);
    free_tree(y);
    return 0;
}
```

</details>

```text id="lc101-out" output-of="is_symmetric.c"
x: symmetric
y: not symmetric
```

<SeeLink src="verify/see/is_symmetric.c" output="lc101-out" label="Step through this in See" />

### Trace on our example {#lc101-trace}

On x the helper starts at the two 3s, and their keys are equal. It compares the outer pair first: the left child 1 of the left 3 against the right child 1 of the right 3. The keys are equal and below them there are two pairs of empty places, so it returns 1. Then it compares the inner pair: the right child 2 of the left 3 against the left child 2 of the right 3. That also returns 1. Both halves answered 1, so x is symmetric. The run made 7 calls: three pairs of nodes (the two 3s, the two 1s and the two 2s) and four pairs of empty places.

On y the first outer pair is 1 against 4. The keys differ, so that call returns 0, and the `&&` skips the inner pair altogether. Only 2 calls were made.

<details><summary>Trace of the run</summary>

```text id="lc101-trace" output-of="is_symmetric_trace.c"
== x
mirror_of p=3 q=3
keys equal (3): p->left with q->right
  mirror_of p=1 q=1
  keys equal (1): p->left with q->right
    mirror_of p=NULL q=NULL
    both NULL -> 1
  ok, now p->right with q->left
    mirror_of p=NULL q=NULL
    both NULL -> 1
  -> 1
ok, now p->right with q->left
  mirror_of p=2 q=2
  keys equal (2): p->left with q->right
    mirror_of p=NULL q=NULL
    both NULL -> 1
  ok, now p->right with q->left
    mirror_of p=NULL q=NULL
    both NULL -> 1
  -> 1
-> 1
is_symmetric(x) = 1
== y
mirror_of p=3 q=3
keys equal (3): p->left with q->right
  mirror_of p=1 q=4
  keys 1 and 4 differ -> 0
-> 0
is_symmetric(y) = 0
```

</details>

### Cost and edge cases {#lc101-cost}

A tree of n nodes has n + 1 empty places, so below the root there are (n − 1) + (n + 1) = 2n positions. Each call looks at two positions and every position appears in exactly one call, so there are at most n calls. For x, with 7 nodes, the run made exactly 7 calls. The time is O(n), and the extra space is the call stack, O(h). The brute force has the same time and needs O(n) more memory.

Edge cases:

- The empty tree is symmetric, which the first line of `is_symmetric` returns.
- A tree with one node is symmetric: both children are NULL, and two NULL pointers are mirror images.
- A root with children 3 and 4 is not symmetric, because the keys differ.
- Two halves that are equal copies of each other are not necessarily mirror images. Take root 5 with a left child 3 and a right child 3, where each 3 has only a right child 8. The two halves are identical, so the identical-trees test would say yes. In a mirror the 8 would have to sit on the left of the right-hand 3, so the tree is not symmetric.

> [!NOTE] Interview corner
> **What to say aloud.** Symmetric means that the left subtree is the mirror image of the right subtree. I write a helper that takes two nodes and compares them crosswise: the outer children together and the inner children together. The base cases are the same as for identical trees. The time is O(n) and the space is O(h).
>
> **Usual follow-ups.** Without recursion, keep a queue of pairs: take two nodes out, compare them, and put their children back in crossed. Flipping a copy and comparing is correct, but it costs O(n) extra memory, so the helper is the better answer.
>
> **Classic mistakes.** Calling the identical-trees test on the left and the right child, which gives yes for the tree with the two 8s above. Crossing only one of the two recursive calls. Forgetting that the empty tree is symmetric.

<Quiz id="q2" />

## A tree inside a tree {#lc572}

Practise it on LeetCode: 572. Subtree of Another Tree.

Given a big tree s and a smaller tree t, decide whether some node of s has below it exactly the tree t: that node together with all its descendants down to the leaves. An empty t is always found.

Our tree s has seven nodes: root 6 with children 4 and 8, where 4 has the leaves 1 and 5, and 8 has the leaves 7 and 9. In level order it is `{6, 4, 8, 1, 5, 7, 9}`. The tree t has root 8 with children 7 and 9. This is the entire subtree below the node holding 8 of s, so the answer is yes. The tree u has root 8 with only the child 7. In s the 8 also has the child 9, so u fits the top of that subtree but is not all of it. The answer for u is no.

### Brute force {#lc572-brute}

Visit every node of s. At each node, write the whole subtree below it as a list with markers, as in the first problem, and compare it with the list of t. If the lists differ, try the nodes of the left subtree, and then those of the right subtree.

Every node writes out its entire subtree. On a chain of n nodes the subtrees have n, n − 1, ..., 1 nodes, which add up to n(n + 1) / 2 nodes written in total. The time is quadratic in the worst case, and one list needs O(n) extra memory.

<details><summary>Brute force program</summary>

```c title="has_subtree_brute.c"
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

#define MARK 2000000000

static int flat_sub(const struct node *t, int buf[], int k)
{
    if (t == NULL) {
        buf[k] = MARK;
        return k + 1;
    }
    buf[k] = t->key;
    k = flat_sub(t->left, buf, k + 1);
    return flat_sub(t->right, buf, k);
}

/* Brute force: take every node of s in turn, flat_sub the tree below it and compare with the flat_subed t. */
static int try_all(const struct node *s,
                   const int w[], int m)
{
    int u[1024], n, i;
    if (s == NULL)
        return 0;
    n = flat_sub(s, u, 0);
    if (n == m) {
        for (i = 0; i < n && u[i] == w[i]; i++)
            ;
        if (i == n)
            return 1;
    }
    return try_all(s->left, w, m) ||
           try_all(s->right, w, m);
}

int has_subtree_brute(const struct node *s, const struct node *t)
{
    int w[1024], m;
    if (t == NULL)
        return 1;
    m = flat_sub(t, w, 0);
    return try_all(s, w, m);
}

int main(void)
{
    int a[] = {6, 4, 8, 1, 5, 7, 9};
    int b[] = {8, 7, 9};
    struct node *s = build(a, 7, 0);
    struct node *t = build(b, 3, 0);

    printf("t inside s: %s\n", has_subtree_brute(s, t) ? "yes" : "no");
    free_tree(s);
    free_tree(t);
    return 0;
}
```

```text output-of="has_subtree_brute.c"
t inside s: yes
```

</details>

### The key observation {#lc572-idea}

The matcher already exists: the identical-trees test of the first problem, which the program calls `equal_at`. The tree t is inside s when it equals the tree at the root of s, or when it lies inside the left subtree of s, or when it lies inside the right subtree of s. These three cases are joined by `||`.

Two base cases come first. An empty t is found anywhere, so a NULL t returns 1. A non-empty t is not found in an empty s, so a NULL s returns 0. The test for t comes first, so that an empty t in an empty s is answered yes.

### The solution in C {#lc572-code}

The function `has_subtree` tries the matcher at the current node of s, and if that fails it searches the two subtrees. The matcher `equal_at` is the first problem again, with the key comparison moved into the last line. Both are in the full program below. The program builds s, t and u and prints the answer for t and for u.

```c id="lc572-core"
/* 1 if t is s or hangs somewhere below s. */
int has_subtree(const struct node *s,
                const struct node *t)
{
    if (t == NULL)
        return 1;
    if (s == NULL)
        return 0;
    return equal_at(s, t) ||
           has_subtree(s->left, t) ||
           has_subtree(s->right, t);
}
```

<details><summary>Full program</summary>

```c title="has_subtree.c"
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

/* 1 if p and q are the same tree. */
static int equal_at(const struct node *p,
                    const struct node *q)
{
    if (p == NULL && q == NULL)
        return 1;
    if (p == NULL || q == NULL)
        return 0;
    return p->key == q->key &&
           equal_at(p->left, q->left) &&
           equal_at(p->right, q->right);
}

/* 1 if t is s or hangs somewhere below s. */
int has_subtree(const struct node *s,
                const struct node *t)
{
    if (t == NULL)
        return 1;
    if (s == NULL)
        return 0;
    return equal_at(s, t) ||
           has_subtree(s->left, t) ||
           has_subtree(s->right, t);
}

int main(void)
{
    int a[] = {6, 4, 8, 1, 5, 7, 9};
    int b[] = {8, 7, 9};
    int c[] = {8, 7};
    struct node *s = build(a, 7, 0);
    struct node *t = build(b, 3, 0);
    struct node *u = build(c, 2, 0);

    printf("t inside s: %s\n", has_subtree(s, t) ? "yes" : "no");
    printf("u inside s: %s\n", has_subtree(s, u) ? "yes" : "no");
    free_tree(s);
    free_tree(t);
    free_tree(u);
    return 0;
}
```

</details>

```text id="lc572-out" output-of="has_subtree.c"
t inside s: yes
u inside s: no
```

<SeeLink src="verify/see/has_subtree.c" output="lc572-out" label="Step through this in See" />

### Trace on our example {#lc572-trace}

The search tries the nodes of s in preorder. At the root 6, `equal_at` compares 6 with the 8 of t and fails on the first comparison, because the keys differ. The search goes left. The 4 fails in the same way, and so do its children 1 and 5. Below each leaf the pointer into s is NULL, and a NULL in s returns 0. Nothing in the left half of s matches.

The search now tries the right child of the root, the 8. The matcher pairs 8 with 8, 7 with 7 and 9 with 9, and the pairs of empty places below them, and it returns 1. The `||` stops at once and the 1 travels up to the root. Four tries failed on their first comparison (at 6, 4, 1 and 5) and the fifth succeeded after three pairs of nodes.

<details><summary>Trace of the run</summary>

```text id="lc572-trace" output-of="has_subtree_trace.c"
try s at 6
  equal_at p=6 q=8 -> 0 (keys differ)
not at 6, go left
try s at 4
  equal_at p=4 q=8 -> 0 (keys differ)
not at 4, go left
try s at 1
  equal_at p=1 q=8 -> 0 (keys differ)
not at 1, go left
s is NULL -> 0
left of 1 had nothing, go right
s is NULL -> 0
left of 4 had nothing, go right
try s at 5
  equal_at p=5 q=8 -> 0 (keys differ)
not at 5, go left
s is NULL -> 0
left of 5 had nothing, go right
s is NULL -> 0
left of 6 had nothing, go right
try s at 8
  equal_at p=8 q=8 keys equal
    equal_at p=7 q=7 keys equal
      equal_at p=NULL q=NULL -> 1
      equal_at p=NULL q=NULL -> 1
    equal_at p=7 -> 1
    equal_at p=9 q=9 keys equal
      equal_at p=NULL q=NULL -> 1
      equal_at p=NULL q=NULL -> 1
    equal_at p=9 -> 1
  equal_at p=8 -> 1
found at 8
has_subtree(s, t) = 1
```

</details>

### Cost and edge cases {#lc572-cost}

The search visits each node of s at most once. At a node, `equal_at` stops at the first difference and looks at no more than 2m + 1 positions, where m is the number of nodes of t. The time is therefore O(n · m) in the worst case for s with n nodes. The worst case needs many near matches, for example s and t both chains of the same key, where every try runs deep before it finds a difference. On ordinary inputs most tries fail on the first comparison and the total is close to O(n). The extra space is the call stack, O(h).

Edge cases:

- Matching only the top is not enough. The tree u matches the top of the subtree at 8 and is still not found.
- An empty t is found in every tree, including the empty tree.
- A non-empty t is not found in an empty s.
- The search must continue after a failed try, even when the root key matched. Take s as 2 with a left child 2 that has a left child 2, and t as 2 with a left child 2. The root of s fails, because below it there is a third 2, but the node in the middle matches.
- A tree t with more nodes than s cannot be found.

> [!NOTE] Interview corner
> **What to say aloud.** I reuse the identical-trees test. At each node of s I check whether the tree there equals t. If it does not, I try the left child and then the right child. An empty t is always found and an empty s never contains a non-empty t. The worst case is O(n · m) time and O(h) space.
>
> **Usual follow-ups.** To make the worst case linear, write both trees as text with markers for the empty places, and search for the text of t inside the text of s with a linear-time string search. The markers are required, because without them a subtree does not end at its leaves. Interviewers also ask for the trees that give the worst case, which are the chains of equal keys.
>
> **Classic mistakes.** Accepting a match of the top part only. Calling `has_subtree` inside the matcher, which accepts a partial match. Stopping at the first node whose key equals the key of t's root without looking at the rest of the tree.

<Quiz id="q3" />

## A path with the target sum {#lc112}

Practise it on LeetCode: 112. Path Sum.

A root-to-leaf path starts at the root and ends at a leaf, a node with no children. Given a target, decide whether the keys along some such path add up to the target.

Our tree has root 7 with children 3 and 9. The node holding 3 has the leaves 2 and 5, and the node holding 9 has only a right child, the leaf 4: `{7, 3, 9, 2, 5, NIL, 4}`. There are three leaves, so there are three root-to-leaf paths. Their sums are 7 + 3 + 2 = 12, 7 + 3 + 5 = 15 and 7 + 9 + 4 = 20. For target 15 the answer is yes, and for target 20 it is also yes. For target 16 it is no. The keys 7 and 9 add up to 16, but the node holding 9 is not a leaf because it has the child 4, so the path 7, 9 does not end at a leaf.

### Brute force {#lc112-brute}

Walk the tree and keep the keys of the current path on a stack. At a leaf, add up the whole stack and compare the sum with the target. Otherwise continue into the left and the right child.

Every leaf adds up all h keys of its path again. With L leaves that is about L · h additions. The cost grows to quadratic in n for a tree that is a long path with many leaves hanging at its end.

<details><summary>Brute force program</summary>

```c title="has_path_sum_brute.c"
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

/* Brute force: write down every root to leaf path with its sum
   (a stack of keys), then look for the target. */
static int walk(const struct node *t, int stack[],
                int depth, int target)
{
    int i, s = 0;
    if (t == NULL)
        return 0;
    stack[depth] = t->key;
    if (t->left == NULL && t->right == NULL) {
        for (i = 0; i <= depth; i++)
            s += stack[i];
        return s == target;
    }
    return walk(t->left, stack, depth + 1, target) ||
           walk(t->right, stack, depth + 1, target);
}

int has_path_sum_brute(const struct node *t, int target)
{
    int stack[64];
    return walk(t, stack, 0, target);
}

int main(void)
{
    int a[] = {7, 3, 9, 2, 5, NIL, 4};
    struct node *t = build(a, 7, 0);

    printf("target 15: %s\n", has_path_sum_brute(t, 15) ? "yes" : "no");
    printf("target 16: %s\n", has_path_sum_brute(t, 16) ? "yes" : "no");
    free_tree(t);
    return 0;
}
```

```text output-of="has_path_sum_brute.c"
target 15: yes
target 16: no
```

</details>

### The key observation {#lc112-idea}

The sum does not have to be recomputed. Carry down what is still left to find. At a node with key k and a remaining target T, a path through this node reaches T exactly when the rest of the path, which continues in a child, adds up to T − k.

On our tree with target 15, the root 7 asks its children for a path of 8. The 3 asks its children for 8 − 3 = 5. This is the same question with a smaller target. At a leaf the question is only whether its key equals what is left, and the leaf 5 answers yes.

The base cases need care. A leaf is a node with two NULL children, and it answers by comparing its key with the remaining target. A NULL pointer means that there is no path here, so it answers 0, whatever the remaining target is. A node with one child is not a leaf, and the missing child is such a NULL pointer.

### The solution in C {#lc112-code}

The first test returns 0 for a NULL pointer. The second test finds a leaf and compares its key with the target. Otherwise the function computes the remaining target `rest` and asks the left child, and only if that fails the right child, because `||` stops at the first 1.

```c id="lc112-core"
/* 1 if some root to leaf path adds up to target. */
int has_path_sum(const struct node *t,
                 int target)
{
    int rest;
    if (t == NULL)
        return 0;
    if (t->left == NULL && t->right == NULL)
        return t->key == target;
    rest = target - t->key;
    return has_path_sum(t->left, rest) ||
           has_path_sum(t->right, rest);
}
```

<details><summary>Full program</summary>

```c title="has_path_sum.c"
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

/* 1 if some root to leaf path adds up to target. */
int has_path_sum(const struct node *t,
                 int target)
{
    int rest;
    if (t == NULL)
        return 0;
    if (t->left == NULL && t->right == NULL)
        return t->key == target;
    rest = target - t->key;
    return has_path_sum(t->left, rest) ||
           has_path_sum(t->right, rest);
}

int main(void)
{
    int a[] = {7, 3, 9, 2, 5, NIL, 4};
    struct node *t = build(a, 7, 0);
    int targets[] = {15, 20, 16};
    int i;

    for (i = 0; i < 3; i++)
        printf("target %d: %s\n", targets[i],
               has_path_sum(t, targets[i]) ? "yes" : "no");
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc112-out" output-of="has_path_sum.c"
target 15: yes
target 20: yes
target 16: no
```

<SeeLink src="verify/see/has_path_sum.c" output="lc112-out" label="Step through this in See" />

### Trace on our example {#lc112-trace}

Follow target 16. The root 7 is not a leaf, so the rest is 16 − 7 = 9 and the left child 3 is asked first. The node holding 3 is not a leaf either, and 9 − 3 = 6 goes down. The leaf 2 compares 2 with 6 and returns 0, and the leaf 5 compares 5 with 6 and returns 0. So the node holding 3 returns 0, and the root asks its right child 9 with the rest 9.

The node holding 9 is not a leaf and 9 − 9 = 0 goes down. Its left child is NULL, which returns 0 even though the remaining target is 0, since a NULL pointer is not a leaf. Its right child 4 is a leaf, and 4 against 0 gives 0. Every call returned 0, so the answer for 16 is no.

For target 15 the left side succeeds. The rest after 7 is 8 and after 3 is 5. The leaf 2 fails against 5, and the leaf 5 matches, so the node holding 3 returns 1 and the root returns 1 without ever visiting its right subtree.

<details><summary>Trace of the run</summary>

```text id="lc112-trace" output-of="has_path_sum_trace.c"
== target 15
t=7 target=15 not a leaf, rest = 8
  t=3 target=8 not a leaf, rest = 5
    t=2 target=5 leaf: 2 == 5 is 0
  t=3 left gave 0, now the right with rest = 5
    t=5 target=5 leaf: 5 == 5 is 1
  t=3 -> 1
t=7 -> 1 (right skipped)
answer 1
== target 16
t=7 target=16 not a leaf, rest = 9
  t=3 target=9 not a leaf, rest = 6
    t=2 target=6 leaf: 2 == 6 is 0
  t=3 left gave 0, now the right with rest = 6
    t=5 target=6 leaf: 5 == 6 is 0
  t=3 -> 0
t=7 left gave 0, now the right with rest = 9
  t=9 target=9 not a leaf, rest = 0
    t=NULL target=0 -> 0
  t=9 left gave 0, now the right with rest = 0
    t=4 target=0 leaf: 4 == 0 is 0
  t=9 -> 0
t=7 -> 0
answer 0
```

</details>

### Cost and edge cases {#lc112-cost}

Each node is visited at most once, and each visit does one subtraction and a few comparisons. The time is O(n) and the extra space is the call stack, O(h). A successful search can stop early, as it did for target 15.

Edge cases:

- The empty tree has no path, so the answer is no even for target 0.
- A tree with one node is a leaf, so the answer is yes exactly when its key equals the target.
- Negative keys are allowed. The remaining target can go below zero and come back, so the search must not stop when the rest becomes negative. The tree with root −3 and leaf children −2 and −4 reaches the target −5 through the leaf −2.
- A node that has a single child is not a leaf. For the tree with root 1 and a left child −2 that has a left leaf −3, and the target −1, the keys 1 and −2 add up to −1, but −2 is not a leaf, so the answer is no.
- When keys and the target can be close to the limits of `int`, the subtraction `target - key` can overflow. Use a wider type such as `long long` for the target.

> [!NOTE] Interview corner
> **What to say aloud.** At each node I subtract its key from the target and ask the children for the rest. At a leaf I check whether the key equals the rest. A NULL pointer means there is no path, so it returns 0. The time is O(n) and the space is O(h).
>
> **Usual follow-ups.** To print the path, keep the keys on a stack while walking down, as the brute force did. If the path may start and end anywhere, the problem changes and needs running sums, so it is a different question. Without recursion, keep a stack of pairs of a node and its remaining target.
>
> **Classic mistakes.** Taking `target == 0` at a NULL pointer as the base case, which makes the node holding 9 look like a leaf and answers yes for 16. Stopping at a node where the rest is 0 although the node is not a leaf. Stopping as soon as the rest is negative, which is wrong when negative keys are allowed.

<Quiz id="q4" />

## One skeleton, four meanings of NULL {#skeleton}

Three of the four problems have the same skeleton: two pointers at the same place, a question about NULL pointers, a comparison of keys, and two recursive calls joined by `&&` or `||`. The mirror test crosses the calls. The subtree test wraps the identical-trees test in a search over the nodes of s. The path-sum test replaces the second pointer by a number that shrinks on the way down.

What a NULL pointer answers differs from problem to problem, and a wrong choice there is the most common failure. Two NULL pointers agree in the identical-trees and the mirror tests. For the subtree test, an empty t is found and an empty s contains nothing. For the path sum, a NULL pointer is never a path. Each choice follows from the question that the problem asks, so deriving the base cases from the statement is more reliable than remembering them.

As a last exercise, change one key in each tree of this chapter and predict the answer of each of the four functions before running the program. Then change a key so that the shape stays the same and see which of the four answers move.

<Quiz id="q5" />
