---
title: "Recursive Tree Problems: Height, Diameter, LCA, Building and Serializing"
slug: "binary-tree-problems"
date: "2026-12-14"
updated: "2026-12-14"
description: "Most binary tree problems are solved by one recursive pattern: answer the question for both subtrees, then combine the answers at the node. This chapter applies it to the diameter, mirrored and balanced trees, path sums, the lowest common ancestor, and to rebuilding and serializing a tree."
tags: [data-structures, trees, binary-tree, recursion, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 28
teaches: [tree-recursion-pattern, tree-diameter, mirror-tree, identical-trees, symmetric-tree, height-balanced-check, lowest-common-ancestor, path-sum, right-side-view, reconstruct-from-inorder-preorder, reconstruct-from-inorder-postorder, serialize-deserialize]
mentions: [binary-tree, height-depth-level, preorder, inorder, postorder, level-order, recursion-stack-space, stack-overflow, base-case, queue-adt, hash-set-hash-map-applications, bst-property, avl-invariant, n-minus-1-edges, dp-on-trees, string-matching-problem]
prerequisites: [introduction-to-trees, binary-tree-traversals, recursion-in-c]
merged_from: []
---

A binary tree is either empty or a node with two smaller binary trees below it. Almost every question about a tree can therefore be answered by asking the same question about the two subtrees and combining the two answers at the node. This chapter applies that one pattern to the problems that come up again and again in courses and interviews: the height and the diameter, mirrored, identical and symmetric trees, balance, path sums, the view from the right, the lowest common ancestor, and rebuilding and saving a tree.

**Prerequisites:** [Trees and binary trees](/introduction-to-trees) for the [linked node](/introduction-to-trees#linked) and for [height](/introduction-to-trees#height-depth), which this series counts in nodes (an empty tree has height 0, a single node height 1), [binary tree traversals](/binary-tree-traversals) for [pre-order, in-order, post-order](/binary-tree-traversals#depth-first) and [level order](/binary-tree-traversals#level-order) (this chapter writes the first three as one word, preorder, inorder and postorder, as LeetCode does), and [recursion in C](/recursion-in-c) for [base cases](/recursion-in-c#base-and-recursive-case) and [call frames](/recursion-in-c#frames).

Every program in this chapter builds its trees from a list of keys in level order, the format LeetCode uses: the root first, then the children of each node from left to right, with -1 for an empty place where LeetCode writes null. Empty places get no children of their own in the list, which is where this format differs from the [array representation](/introduction-to-trees#array) that the traversals chapter builds its trees from. The keys are non-negative, so -1 cannot be confused with a key.

## Solve both subtrees, then combine {#pattern}

A recursive function on a binary tree has two parts. The **base case** answers the question for the empty tree directly. The **recursive case** calls itself on the left and on the right subtree, trusts that those calls return correct answers, and combines them with the node's own data. Three functions show the pattern; the first two recap the size and height of [trees and binary trees](/introduction-to-trees#height-code) and [the traversals chapter](/binary-tree-traversals#uses):

- the **size** of a tree is the size of the left subtree, plus 1 for the node, plus the size of the right subtree, and an empty tree has size 0;
- the **height** is 1 plus the larger of the two subtree heights, and an empty tree has height 0;
- a **leaf** count adds the two subtree counts, except that a node with no children counts as 1.

The running tree of the first sections, drawn in Figure 1 at the start of the next section, has the level-order list 1, 2, 3, 4, 5, -1, -1, 6, -1, -1, 7, 8, -1, -1, 9: the root 1 has children 2 and 3, 2 has children 4 and 5, and below them hang the chains 4, 6, 8 on the left and 5, 7, 9 on the right. It has 9 nodes, 3 leaves (8, 9 and 3) and height 5.

```c id="basics"
int size(const struct node *t)
{
    if (t == NULL)
        return 0;
    return size(t->left) + 1 + size(t->right);
}

int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int lh = height(t->left), rh = height(t->right);
    return 1 + (lh > rh ? lh : rh);
}

/* nodes on the shortest path from the root down to a leaf */
int min_depth(const struct node *t)
{
    if (t == NULL)
        return 0;
    if (t->left == NULL)
        return 1 + min_depth(t->right);
    if (t->right == NULL)
        return 1 + min_depth(t->left);
    int l = min_depth(t->left), r = min_depth(t->right);
    return 1 + (l < r ? l : r);
}
```

The combine step needs care whenever the empty tree is not a valid answer to the question. The **minimum depth** (LeetCode 111) is the number of nodes on the shortest path from the root to a leaf. Copying `height` with the larger value replaced by the smaller one gives a wrong answer: for a root 1 whose only child is a left child 2, the empty right subtree reports 0, so the copy returns 1, although the only leaf is 2 and the answer is 2. An empty subtree contains no leaf, so `min_depth` ignores it when the other side is non-empty. In the running tree the nearest leaf is 3, and the minimum depth is 2. Both values can also be found without recursion: a [level-order walk](/binary-tree-traversals#level-order) that counts the levels gives the height, and one that stops at the first leaf it meets gives the minimum depth without visiting the deeper levels at all.

**What a call costs.** Each of these functions makes one call for every node and at most one for every empty link, and each call does a constant amount of work besides its two calls, so the running time is $\Theta(n)$ for $n$ nodes, as for the [traversals](/binary-tree-traversals#dfs-cost). The extra space is the [call stack](/performance-of-algorithms#stack-space), which holds one frame per node on the current path, at most $h$ frames for a tree of height $h$. That is $O(\log n)$ for a balanced tree and $\Theta(n)$ for a chain, where a very deep tree can [overflow the stack](/recursion-in-c#stack-overflow).

**Two directions for information.** In the functions above, information flows up: each call returns a value to its parent. Some problems also need information to flow down, from the root to the nodes, as a parameter: the depth of the node, or the part of a target sum still to be reached. A third kind of problem needs a value that is about the whole tree but is not what a call returns, such as the longest path seen so far. The next section shows how to carry such a value.

<details><summary>Full program</summary>

```c title="tree_basics.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

int size(const struct node *t)
{
    if (t == NULL)
        return 0;
    return size(t->left) + 1 + size(t->right);
}

int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int lh = height(t->left), rh = height(t->right);
    return 1 + (lh > rh ? lh : rh);
}

/* nodes on the shortest path from the root down to a leaf */
int min_depth(const struct node *t)
{
    if (t == NULL)
        return 0;
    if (t->left == NULL)
        return 1 + min_depth(t->right);
    if (t->right == NULL)
        return 1 + min_depth(t->left);
    int l = min_depth(t->left), r = min_depth(t->right);
    return 1 + (l < r ? l : r);
}

int leaves(const struct node *t)
{
    if (t == NULL)
        return 0;
    if (t->left == NULL && t->right == NULL)
        return 1;
    return leaves(t->left) + leaves(t->right);
}

int main(void)
{
    int keys[] = {1, 2, 3, 4, 5, -1, -1, 6, -1, -1, 7, 8, -1, -1, 9};
    int two[] = {1, 2};
    struct node *t = from_level(keys, sizeof keys / sizeof keys[0]);
    struct node *u = from_level(two, 2);

    printf("size %d, leaves %d, height %d, min depth %d\n",
           size(t), leaves(t), height(t), min_depth(t));
    printf("root 1 with left child 2: height %d, min depth %d\n",
           height(u), min_depth(u));
    free_tree(t);
    free_tree(u);
    return 0;
}
```

```text output-of="tree_basics.c"
size 9, leaves 3, height 5, min depth 2
root 1 with left child 2: height 2, min depth 2
```

</details>

<Quiz id="q1" />

## The diameter: the longest path can miss the root {#diameter}

The **diameter** of a tree (LeetCode 543) is the number of edges on the longest path between any two nodes. Every such path goes up from one end to a highest node and then down to the other end, so it bends at exactly one node. If the path bends at node $v$, its best length is the height of $v$'s left subtree plus the height of its right subtree, because each subtree contributes one edge per node on its deepest branch. With height counted in nodes:

$$
\text{path bending at } v = h(v.\text{left}) + h(v.\text{right}).
$$

The diameter is the largest of these sums over all nodes. In the running tree the root's sum is $4 + 1 = 5$, but the node with key 2 has two deep branches and its sum is $3 + 3 = 6$. The longest path, 8, 6, 4, 2, 5, 7, 9, does not touch the root at all, which is the classic trap: returning $h(\text{left}) + h(\text{right})$ at the root alone is wrong.

![The running tree. Root 1 has children 2 and 3. Then 2 has children 4 and 5; 4 has a left child 6, whose left child is 8; 5 has a right child 7, whose right child is 9. Each node carries its height: 8 and 9 have height 1, 6 and 7 height 2, 4 and 5 height 3, 2 height 4, 3 height 1 and 1 height 5. The path 8, 6, 4, 2, 5, 7, 9 is highlighted and bends at 2, where the subtree heights 3 and 3 give 6 edges. At the root the sum is 4 plus 1, only 5.](figures/diameter-bend.svg)

*Figure 1. The longest path bends at 2. The small number beside each node is its height.*

Computing the two heights separately at every node repeats work: the height of a subtree is measured once for each of its ancestors. A single postorder walk does better. The function returns the height of its subtree, as `height` does, and in passing it compares the bend at the current node with the best path seen so far, kept in a variable owned by the caller and passed by address:

```c id="diameter"
/* returns the height of the tree; *best keeps the longest path seen
   so far, counted in edges */
int diameter(const struct node *root, int *best)
{
    if (root == NULL)
        return 0;
    int lh = diameter(root->left, best);
    int rh = diameter(root->right, best);
    if (lh + rh > *best)
        *best = lh + rh;
    return 1 + (lh > rh ? lh : rh);
}
```

The caller sets `best` to 0 and calls `diameter(root, &best)`. The returned value and the answer differ: the parent needs the height of a subtree to compute its own bend, while the answer is the best bend anywhere. Returning one value and updating the other is the "global best" form of the pattern. A global variable would work too, but a pointer keeps the function reentrant and makes it obvious where the answer lives.

On the running tree the walk compares a bend at each of the 9 nodes and improves `best` 3 times, at 6, 4 and 2, and prints 6 edges.

<StruxReplay input="verify/strux/diameter-misses-root.json" label="Watch every node try to be the bend in Strux" />

> [!DEEPER] Going deeper: what the naive version costs
>
> The naive version calls `height` on both children at every node. The call at node $v$ visits every node of $v$'s subtree except $v$, so a node at depth $d$ is visited once by each of its $d$ ancestors and the total is the sum of all depths. On the running tree that sum is 20 visits for 9 nodes. On a chain of $n$ nodes it is $0 + 1 + \dots + (n-1) = n(n-1)/2$, which is $\Theta(n^2)$; on a perfect tree it is $\Theta(n \log n)$. The single walk visits each node once, $\Theta(n)$ on every tree.
>
> The same idea, with weights, solves the maximum path sum problem in the [interview section](#interview), and it is the simplest case of [dynamic programming on trees](/dynamic-programming-patterns#tree-dp), where each node returns a small summary of its subtree.

<details><summary>Full program</summary>

```c title="diameter.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* returns the height of the tree; *best keeps the longest path seen
   so far, counted in edges */
int diameter(const struct node *root, int *best)
{
    if (root == NULL)
        return 0;
    int lh = diameter(root->left, best);
    int rh = diameter(root->right, best);
    if (lh + rh > *best)
        *best = lh + rh;
    return 1 + (lh > rh ? lh : rh);
}

int main(void)
{
    int keys[] = {1, 2, 3, 4, 5, -1, -1, 6, -1, -1, 7, 8, -1, -1, 9};
    int full[] = {4, 2, 6, 1, 3, 5, 7};
    struct node *t = from_level(keys, sizeof keys / sizeof keys[0]);
    struct node *f = from_level(full, sizeof full / sizeof full[0]);
    int best = 0;

    int h = diameter(t, &best);
    printf("height %d, diameter = %d edges\n", h, best);
    best = 0;
    h = diameter(f, &best);
    printf("full tree: height %d, diameter = %d edges\n", h, best);
    free_tree(t);
    free_tree(f);
    return 0;
}
```

```text output-of="diameter.c"
height 5, diameter = 6 edges
full tree: height 3, diameter = 4 edges
```

</details>

<Quiz id="q2" />

## Mirror, identical and symmetric trees {#mirror-identical-symmetric}

Three classic problems compare shapes.

- **Mirror** (LeetCode 226, Invert Binary Tree): swap the two children of every node. The whole tree then reads right to left, and an inorder walk of the mirror gives the original inorder sequence reversed.
- **Identical** (LeetCode 100, Same Tree): two trees are identical if both are empty, or both roots have the same key and the left subtrees are identical and the right subtrees are identical.
- **Symmetric** (LeetCode 101): a tree is symmetric if its left subtree is the mirror image of its right subtree.

The test for "b is the mirror of a" is the identical test with the pairs crossed: the left subtree of one is compared with the right subtree of the other. A symmetric tree is then a tree whose two subtrees mirror each other, and no copy of the tree is needed.

```c id="compare"
void mirror(struct node *root)
{
    if (root == NULL)
        return;
    struct node *tmp = root->left;
    root->left = root->right;
    root->right = tmp;
    mirror(root->left);
    mirror(root->right);
}

bool same(const struct node *a, const struct node *b)
{
    if (a == NULL || b == NULL)
        return a == b;
    return a->key == b->key && same(a->left, b->left)
           && same(a->right, b->right);
}

bool mirrored(const struct node *a, const struct node *b)
{
    if (a == NULL || b == NULL)
        return a == b;
    return a->key == b->key && mirrored(a->left, b->right)
           && mirrored(a->right, b->left);
}
```

In `same` and `mirrored`, the line `return a == b;` handles both base cases at once: if either pointer is `NULL`, the trees agree only when both are. The `&&` stops at the first difference, so a mismatch near the root ends the comparison early. With `symmetric(t)` written as `t == NULL || mirrored(t->left, t->right)`, the tree with level order 1, 2, 2, 3, 4, 4, 3 is symmetric, while 1, 2, 2, -1, 3, -1, 3 is not: both of its 3s hang on the right.

Each function visits each node at most once, so all three take $O(n)$ time and $O(h)$ stack space. `mirror` changes the tree in place; calling it twice gives the original tree back, which the full program checks with `same`.

Comparing traversals is a common shortcut that does not work, because [a single traversal does not determine a tree](/binary-tree-traversals#uses). Two different trees can have the same preorder (a root 1 with a left child 2, and a root 1 with a right child 2), and a tree can have an inorder sequence that reads the same both ways without being symmetric (a root 1 with a left child 1). The traversals lose the shape unless empty places are written down, which is what the section on [serializing](#serialize) does.

<details><summary>Full program</summary>

```c title="compare.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

void mirror(struct node *root)
{
    if (root == NULL)
        return;
    struct node *tmp = root->left;
    root->left = root->right;
    root->right = tmp;
    mirror(root->left);
    mirror(root->right);
}

bool same(const struct node *a, const struct node *b)
{
    if (a == NULL || b == NULL)
        return a == b;
    return a->key == b->key && same(a->left, b->left)
           && same(a->right, b->right);
}

bool mirrored(const struct node *a, const struct node *b)
{
    if (a == NULL || b == NULL)
        return a == b;
    return a->key == b->key && mirrored(a->left, b->right)
           && mirrored(a->right, b->left);
}

bool symmetric(const struct node *t)
{
    return t == NULL || mirrored(t->left, t->right);
}

/* is t a subtree of s: some node of s with t below it, exactly? */
bool subtree(const struct node *s, const struct node *t)
{
    if (s == NULL)
        return t == NULL;
    return same(s, t) || subtree(s->left, t) || subtree(s->right, t);
}

void print_pre(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_pre(t->left);
    print_pre(t->right);
}

#define BUILD(a) from_level(a, sizeof a / sizeof a[0])

int main(void)
{
    int k1[] = {4, 2, 7, 1, 3, 6, 9};
    int k2[] = {1, 2, 2, 3, 4, 4, 3};
    int k3[] = {1, 2, 2, -1, 3, -1, 3};
    int k4[] = {3, 4, 5, 1, 2};
    int k5[] = {4, 1, 2};
    int k6[] = {3, 4, 5, 1, 2, -1, -1, -1, -1, 0};
    struct node *t = BUILD(k1), *copy = BUILD(k1);
    struct node *sym = BUILD(k2), *lop = BUILD(k3);
    struct node *s = BUILD(k4), *small = BUILD(k5), *s2 = BUILD(k6);

    printf("preorder:");
    print_pre(t);
    mirror(t);
    printf("\nmirror:  ");
    print_pre(t);
    printf("\nsame as before: %d, mirror of before: %d\n",
           same(t, copy), mirrored(t, copy));
    mirror(t);
    printf("mirrored twice, same: %d\n", same(t, copy));
    printf("symmetric: %d and %d\n", symmetric(sym), symmetric(lop));
    printf("subtree: %d and %d\n", subtree(s, small), subtree(s2, small));
    free_tree(t);
    free_tree(copy);
    free_tree(sym);
    free_tree(lop);
    free_tree(s);
    free_tree(small);
    free_tree(s2);
    return 0;
}
```

```text output-of="compare.c"
preorder: 4 2 1 3 7 6 9
mirror:   4 7 9 6 2 3 1
same as before: 0, mirror of before: 1
mirrored twice, same: 1
symmetric: 1 and 0
subtree: 1 and 0
```

</details>

<Quiz id="q3" />

## Height-balanced in one pass {#balanced}

A binary tree is **height-balanced** (LeetCode 110) if at every node the heights of the two subtrees differ by at most 1. The condition must hold at every node: two tall chains under a root have equal heights there, yet the tree is badly out of balance inside them. [AVL trees](/avl-trees#balance-factor) keep exactly this condition after every insertion and deletion.

The obvious solution checks the root with two calls to `height` and then checks both subtrees in the same way. Every node measures its subtrees again, so heights are recomputed many times. The one-pass version lets each call return the height of its subtree, or -1 if it found a node out of balance somewhere below. Heights are never negative, so -1 is free to carry the second answer, and a parent that receives -1 passes it straight up without further work:

```c id="balanced"
/* the height of the tree, or -1 if somewhere the two subtrees
   of a node differ in height by more than 1 */
int check(const struct node *root)
{
    if (root == NULL)
        return 0;
    int lh = check(root->left);
    if (lh == -1)
        return -1;
    int rh = check(root->right);
    if (rh == -1)
        return -1;
    if (lh - rh > 1 || rh - lh > 1)
        return -1;
    return 1 + (lh > rh ? lh : rh);
}
```

The tree is balanced exactly when `check(root)` is not -1. Each node is visited at most once, so the check costs $O(n)$ time and $O(h)$ stack space. For the tree with level order 8, 4, 12, 2, 6, 10, -1, 1 it returns the height 4. For 10, 5, 20, 3, 7, -1, 30, 2, -1, -1, -1, -1, -1, 1 it returns -1: the node with key 3 has a left subtree of height 2 and no right subtree, and the walk never looks at 20 or 30.

**Why the naive check is slow.** Its call at node $v$ visits all of $v$'s subtree except $v$ to get the two heights. On a perfect tree, which passes everywhere, every node is checked, and a node at depth $d$ is visited by $d$ height calls. For 127 nodes the full program counts 642 visits, and for 1023 nodes 8194, about 5 and 8 per node, growing like $\log_2 n$: the naive check costs $\Theta(n \log n)$ on balanced trees, against $\Theta(n)$ for the single pass. The usual interview answer, $O(n^2)$, is an upper bound, since each of $n$ checks measures at most $n$ nodes. A version that evaluates both recursive checks before looking at the result reaches it on a chain: the root measures $n - 1$ nodes, its child $n - 2$, and so on, $n(n-1)/2$ in all.

> [!DEEPER] Going deeper: the exact worst case of the naive check
>
> With `&&`, the naive check stops at the first node out of balance, so a chain costs only $n - 1$ visits: the root fails at once. The worst case lies between the two answers above. Take a left spine of $d$ nodes in which the spine node at height $i$ also has a right chain of $i - 2$ nodes, so every spine node is in balance locally. The tree has about $d^2/2$ nodes, the check descends the whole spine before any chain fails, and the visits add up to about $d^3/6$, which is $\Theta(n^{3/2})$. No tree is worse: the nodes the check reaches all lie below a run of ancestors that are in balance, and a run of $k$ such ancestors forces about $k^2/2$ nodes beside it, so each node is visited by at most about $\sqrt{2n}$ checks. For $d = 40$ the spine tree has 781 nodes and the naive check makes 10663 visits.

<details><summary>Full program</summary>

```c title="balanced.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* the height of the tree, or -1 if somewhere the two subtrees
   of a node differ in height by more than 1 */
int check(const struct node *root)
{
    if (root == NULL)
        return 0;
    int lh = check(root->left);
    if (lh == -1)
        return -1;
    int rh = check(root->right);
    if (rh == -1)
        return -1;
    if (lh - rh > 1 || rh - lh > 1)
        return -1;
    return 1 + (lh > rh ? lh : rh);
}

/* the naive version, for comparison; visits counts the nodes
   that height() looks at */
static long visits;

int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    visits++;
    int lh = height(t->left), rh = height(t->right);
    return 1 + (lh > rh ? lh : rh);
}

bool naive_balanced(const struct node *t)
{
    if (t == NULL)
        return true;
    int d = height(t->left) - height(t->right);
    return d >= -1 && d <= 1 && naive_balanced(t->left)
           && naive_balanced(t->right);
}

#define BUILD(a) from_level(a, sizeof a / sizeof a[0])

int main(void)
{
    int ok[] = {8, 4, 12, 2, 6, 10, -1, 1};
    int bad[] = {10, 5, 20, 3, 7, -1, 30, 2, -1, -1, -1, -1, -1, 1};
    struct node *a = BUILD(ok), *b = BUILD(bad);

    printf("check: %d and %d\n", check(a), check(b));
    free_tree(a);
    free_tree(b);

    for (int n = 127; n <= 1023; n = 8 * n + 7) {
        int *keys = malloc(n * sizeof *keys);
        if (keys == NULL)
            return EXIT_FAILURE;
        for (int i = 0; i < n; i++)
            keys[i] = i + 1;
        struct node *p = from_level(keys, n);
        visits = 0;
        bool ans = naive_balanced(p);
        printf("perfect tree of %d nodes: balanced %d, naive visits %ld\n",
               n, ans, visits);
        free_tree(p);
        free(keys);
    }
    return 0;
}
```

```text output-of="balanced.c"
check: 4 and -1
perfect tree of 127 nodes: balanced 1, naive visits 642
perfect tree of 1023 nodes: balanced 1, naive visits 8194
```

</details>

> [!STRUX] Practice in Strux
> - [Mirror a tree](strux:topic/bt-mirror) swaps the children of every node; with the "Lopsided" preset, predict the shape before playing.
> - [Are two trees identical?](strux:topic/bt-identical) walks two trees in step; try "Same keys, other shape" and find the first pair that differs.
> - [Is it height-balanced?](strux:topic/bt-balanced) runs the one-pass check; with "Root tips, children fine", work out where the -1 starts.

<Quiz id="q4" />

## Passing values down: path sum and the right-side view {#top-down}

Some questions depend on where a node sits, and that information has to travel down from the root as a parameter.

**Path sum** (LeetCode 112). Given a target, is there a path from the root to a leaf whose keys add up to it? Each call subtracts its own key from the target and passes the rest down. At a leaf the answer is whether the rest is 0. The test has to happen at a leaf: a version that answers at an empty link accepts paths that stop at a node with one child, such as the path 1 alone in a root 1 whose only child is 2, which is not a root-to-leaf path.

**Right-side view** (LeetCode 199). Looking at the tree from the right, which key does one see on each level? It is the last node of each level in level order, so a [level-order walk with a queue](/binary-tree-traversals#level-order) that remembers the last node of every level answers it. A depth-first walk works too: visit the right subtree before the left and pass the depth down; the first node met at each new depth is the one seen from the right.

```c id="top-down"
bool has_path_sum(const struct node *t, int target)
{
    if (t == NULL)
        return false;
    int rest = target - t->key;
    if (t->left == NULL && t->right == NULL)
        return rest == 0;
    return has_path_sum(t->left, rest) || has_path_sum(t->right, rest);
}

/* right child first: the first node met at each depth is the one
   seen from the right */
void right_view(const struct node *t, int depth, int view[], int *levels)
{
    if (t == NULL)
        return;
    if (depth == *levels)
        view[(*levels)++] = t->key;
    right_view(t->right, depth + 1, view, levels);
    right_view(t->left, depth + 1, view, levels);
}
```

The full program uses the tree with level order 5, 4, 8, 11, -1, 13, 4, 7, 2, -1, -1, -1, 1 from LeetCode 112. Its four root-to-leaf paths are 5, 4, 11, 7 (sum 27), 5, 4, 11, 2 (22), 5, 8, 13 (26) and 5, 8, 4, 1 (18), so the targets 22, 26 and 18 succeed. The target 9 fails although $5 + 4 = 9$, because the 4 below the root has the child 11 and is not a leaf. The right-side view is 5, 8, 4, 1, and the level-order version prints the same keys. Here the view happens to be the right edge of the tree. In general it is not: when the right side is shorter, the deeper levels are seen through nodes of the left subtree.

Both walks take $O(n)$ time. The depth-first versions use $O(h)$ stack space; the queue holds up to one whole level, which is about $n/2$ nodes on the last level of a perfect tree.

> [!DEEPER] Going deeper: paths that need not start at the root
>
> LeetCode 437 (Path Sum III) counts the downward paths with a given sum that may start and end at any node. Pass down the sum of the keys from the root to the current node, a prefix sum, and keep a [hash map](/hashing#frequency-counting) that counts the prefix sums on the current root path, starting with the empty prefix 0 counted once so that paths beginning at the root are found. A path ending at the current node has sum $k$ exactly when some earlier prefix on the path equals the current prefix minus $k$, the same idea as [subarray sum equals k](/prefix-sums-and-subarray-problems#subarray-sum-k). The count of the current prefix is removed from the map on the way back up, so the map always describes one root path, and the whole search takes $O(n)$ expected time.

<details><summary>Full program</summary>

```c title="paths.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

bool has_path_sum(const struct node *t, int target)
{
    if (t == NULL)
        return false;
    int rest = target - t->key;
    if (t->left == NULL && t->right == NULL)
        return rest == 0;
    return has_path_sum(t->left, rest) || has_path_sum(t->right, rest);
}

/* right child first: the first node met at each depth is the one
   seen from the right */
void right_view(const struct node *t, int depth, int view[], int *levels)
{
    if (t == NULL)
        return;
    if (depth == *levels)
        view[(*levels)++] = t->key;
    right_view(t->right, depth + 1, view, levels);
    right_view(t->left, depth + 1, view, levels);
}

/* the same view by levels: the last node taken from the queue
   in each level; returns the number of levels */
int right_view_bfs(struct node *root, int n, int view[])
{
    if (root == NULL)
        return 0;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    int head = 0, tail = 0, levels = 0;
    queue[tail++] = root;
    while (head < tail) {
        int end = tail;                 /* this level is queue[head..end-1] */
        view[levels++] = queue[end - 1]->key;
        while (head < end) {
            struct node *p = queue[head++];
            if (p->left != NULL)
                queue[tail++] = p->left;
            if (p->right != NULL)
                queue[tail++] = p->right;
        }
    }
    free(queue);
    return levels;
}

int main(void)
{
    int keys[] = {5, 4, 8, 11, -1, 13, 4, 7, 2, -1, -1, -1, 1};
    int n = sizeof keys / sizeof keys[0];
    int two[] = {1, 2};
    struct node *t = from_level(keys, n);
    struct node *u = from_level(two, 2);
    int view[16], levels = 0;

    printf("sum 22: %d, sum 26: %d, sum 18: %d, sum 9: %d\n",
           has_path_sum(t, 22), has_path_sum(t, 26),
           has_path_sum(t, 18), has_path_sum(t, 9));
    printf("root 1 with left child 2, sum 1: %d\n", has_path_sum(u, 1));
    right_view(t, 0, view, &levels);
    printf("right view:");
    for (int i = 0; i < levels; i++)
        printf(" %d", view[i]);
    levels = right_view_bfs(t, n, view);
    printf("\nby levels:");
    for (int i = 0; i < levels; i++)
        printf(" %d", view[i]);
    printf("\n");
    free_tree(t);
    free_tree(u);
    return 0;
}
```

```text output-of="paths.c"
sum 22: 1, sum 26: 1, sum 18: 1, sum 9: 0
root 1 with left child 2, sum 1: 0
right view: 5 8 4 1
by levels: 5 8 4 1
```

</details>

<Quiz id="q5" />

## The lowest common ancestor {#lca}

The **lowest common ancestor** (LCA) of two nodes $x$ and $y$ is the deepest node that has both of them in its subtree, where a node counts as being in its own subtree. In a family tree it is the most recent common ancestor; in a file system it is the deepest folder that contains both files. In a [binary search tree](/binary-search-trees#interview) the order of the keys leads straight to the LCA. A general binary tree has no order, so both subtrees have to be searched (LeetCode 236).

The recursive solution lets every call report what it found in its subtree:

1. An empty subtree reports nothing (`NULL`).
2. A node holding $x$ or $y$ reports itself, without looking further down.
3. Otherwise the node asks both subtrees. If both report something, $x$ is on one side and $y$ on the other, so this node is the LCA and reports itself. If only one side reports something, the node passes that report up.

```c id="lca"
/* the deepest node with both x and y in its subtree
   (both keys are in the tree) */
struct node *lca(struct node *root, int x, int y)
{
    if (root == NULL)
        return NULL;
    if (root->key == x || root->key == y)
        return root;
    struct node *l = lca(root->left, x, y);
    struct node *r = lca(root->right, x, y);
    if (l != NULL && r != NULL)
        return root;
    return l != NULL ? l : r;
}
```

Figure 2 follows the reports for $x = 7$ and $y = 8$ in the tree with level order 3, 5, 1, 6, 2, 0, 8, -1, -1, 7, 4. The node holding 7 reports itself to 2, which passes it to 5, which passes it to the root. The node holding 8 reports itself to 1, which passes it up. The root receives a report from each side, so the LCA is 3.

![The tree with root 3. Its left child 5 has children 6 and 2, and 2 has children 7 and 4. Its right child 1 has children 0 and 8. Nodes 7 and 8 are highlighted. Arrows next to the edges carry the reports: 7 goes up from 7 to 2, from 2 to 5 and from 5 to 3; 8 goes up from 8 to 1 and from 1 to 3. The empty reports of 6, 4 and 0 are not drawn. The root receives 7 from the left and 8 from the right and is the answer.](figures/lca-reports.svg)

*Figure 2. Each call reports x, y or nothing to its parent. The two reports meet at the LCA, 3.*

<StruxReplay input="verify/strux/lca-7-8.json" label="Watch the reports meet in Strux" />

**One node above the other.** For $x = 5$ and $y = 4$, the call at 5 reports 5 at once and never looks at 4 below it. The answer 5 is still right: since 4 is in the tree and nothing else reports, 4 must lie below 5, and 5 is then the deepest node above both.

**A key that is missing.** That shortcut assumes both keys are in the tree, as LeetCode 236 promises. If $y$ is absent, `lca` returns the node holding $x$ as if it were an answer: for 7 and 42 it returns 7. When the keys may be missing, a version that searches the whole tree and counts how many of the two keys it met returns the LCA only when the count is 2; the full program has one. The function compares keys, which identifies the nodes because the keys are distinct; with repeated keys, pass the two node pointers and compare addresses instead.

The search visits each node at most once, $O(n)$ time and $O(h)$ stack space. Another solution records the path from the root to each node and walks the two paths together until they part; it needs $O(h)$ extra memory for the paths. With parent pointers, one can lift the deeper node until both are at the same depth and then lift both until they meet, in $O(h)$ time.

> [!DEEPER] Going deeper: many LCA queries
>
> Each call above costs $O(n)$. When one tree receives many queries, it pays to preprocess it. Binary lifting stores, for every node, its ancestors $2^0, 2^1, 2^2, \dots$ levels up, in $O(n \log n)$ space, and answers a query in $O(\log n)$ by jumping in powers of two. A walk that writes the depth of each node every time it passes it turns the LCA of $x$ and $y$ into the shallowest node written between them, a range-minimum query, which a [sparse table or a segment tree](/segment-trees-and-fenwick-trees#range-queries) answers quickly.

<details><summary>Full program</summary>

```c title="lca.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* the deepest node with both x and y in its subtree
   (both keys are in the tree) */
struct node *lca(struct node *root, int x, int y)
{
    if (root == NULL)
        return NULL;
    if (root->key == x || root->key == y)
        return root;
    struct node *l = lca(root->left, x, y);
    struct node *r = lca(root->right, x, y);
    if (l != NULL && r != NULL)
        return root;
    return l != NULL ? l : r;
}

/* the same search over the whole tree, counting in *found how many
   of x and y it met (x and y are different keys) */
struct node *lca_count(struct node *root, int x, int y, int *found)
{
    if (root == NULL)
        return NULL;
    struct node *l = lca_count(root->left, x, y, found);
    struct node *r = lca_count(root->right, x, y, found);
    if (root->key == x || root->key == y) {
        (*found)++;
        return root;
    }
    if (l != NULL && r != NULL)
        return root;
    return l != NULL ? l : r;
}

/* NULL unless both keys are in the tree */
struct node *lca_checked(struct node *root, int x, int y)
{
    int found = 0;
    struct node *a = lca_count(root, x, y, &found);
    return found == 2 ? a : NULL;
}

int main(void)
{
    int keys[] = {3, 5, 1, 6, 2, 0, 8, -1, -1, 7, 4};
    struct node *t = from_level(keys, sizeof keys / sizeof keys[0]);
    int pairs[][2] = {{7, 8}, {6, 4}, {5, 4}, {7, 42}};

    for (int i = 0; i < 4; i++) {
        int x = pairs[i][0], y = pairs[i][1];
        struct node *a = lca(t, x, y), *b = lca_checked(t, x, y);
        printf("lca(%d, %d) = %d, checked: ", x, y, a->key);
        if (b != NULL)
            printf("%d\n", b->key);
        else
            printf("not both in the tree\n");
    }
    free_tree(t);
    return 0;
}
```

```text output-of="lca.c"
lca(7, 8) = 3, checked: 3
lca(6, 4) = 5, checked: 5
lca(5, 4) = 5, checked: 5
lca(7, 42) = 7, checked: not both in the tree
```

</details>

<Quiz id="q6" />

## Rebuilding a tree from two traversals {#rebuild}

A single traversal does not fix the shape of a tree, as [the traversals chapter](/binary-tree-traversals#uses) showed, but preorder and inorder together do, as long as the keys are distinct (LeetCode 105). The two orders answer different questions:

- the **preorder** names the root first: the first key is the root of the whole tree, and after it come all the keys of the left subtree, then all the keys of the right subtree;
- the **inorder** lists every key of the left subtree before the root and every key of the right subtree after it, so the position of the root splits the inorder into the two subtrees.

Take preorder 1, 2, 4, 5, 3, 6, 7 and inorder 4, 2, 5, 1, 6, 3, 7. The root is 1. In the inorder, 1 stands at index 3, so the left subtree holds the 3 keys 4, 2, 5 and the right subtree the 3 keys 6, 3, 7. The next keys of the preorder, 2 and then 3, are the roots of these two subtrees, and the same split repeats inside each part until the parts are empty.

![Two rows of seven cells. The preorder row holds 1, 2, 4, 5, 3, 6, 7 and the inorder row holds 4, 2, 5, 1, 6, 3, 7. The root 1 is the first preorder cell and the fourth inorder cell. The inorder cells 4, 2, 5 left of it are shaded as the left subtree and 6, 3, 7 right of it as the right subtree; in the preorder the same two groups follow the root, as 2, 4, 5 and 3, 6, 7. Below, the rebuilt tree: 1 with children 2 and 3, 2 with children 4 and 5, 3 with children 6 and 7.](figures/rebuild-split.svg)

*Figure 3. The root comes first in the preorder; its place in the inorder splits the remaining keys into the two subtrees.*

The function below builds the tree whose inorder is `in[lo..hi]`. It takes the next preorder key as the root, finds it in that part of the inorder, and builds the left part before the right part, which is exactly the order in which their roots appear in the preorder. A single index `*next` therefore walks through the preorder once.

```c id="build"
/* build the tree whose inorder is in[lo..hi]; its preorder is in pre[],
   and *next is the place in pre[] of the next root to use */
struct node *build(const int pre[], const int in[], int lo, int hi,
                   int *next)
{
    if (lo > hi)
        return NULL;
    struct node *root = new_node(pre[*next]);
    (*next)++;
    int k = lo;
    while (in[k] != root->key)
        k++;
    root->left = build(pre, in, lo, k - 1, next);
    root->right = build(pre, in, k + 1, hi, next);
    return root;
}
```

Called as `build(pre, in, 0, n - 1, &next)` with `next` set to 0, it makes 7 nodes, and its postorder is 4, 5, 2, 6, 7, 3, 1. Duplicate keys break the method, because the root could then match at more than one place in the inorder.

<StruxReplay input="verify/strux/build-pre-in.json" label="Watch the tree being rebuilt in Strux" />

**Cost.** The scan for the root is the expensive part. On this tree the scans make 12 key comparisons in all. For a chain to the left, with preorder $1, 2, \dots, n$ and inorder $n, \dots, 1$, every root sits at the far end of its part, and the scans make $n + (n-1) + \dots + 1 = n(n+1)/2$ comparisons, which is $\Theta(n^2)$; for $n = 7$ that is 28. Storing the inorder position of every key first, in an array indexed by key when the keys are small or in a [hash map](/hashing#in-practice) otherwise, turns each scan into one lookup, and the whole rebuild takes $\Theta(n)$ time, expected time when a hash map is used.

**Postorder and inorder** (LeetCode 106) work the same way from the other end: the root is the last key of the postorder. The full program rebuilds the tree with postorder 9, 15, 7, 20, 3 and inorder 9, 3, 15, 20, 7, whose root 3 has a left child 9 and a right child 20 with children 15 and 7. When the postorder is consumed from the end with a single index, the right subtree has to be built before the left, because its keys come just before the root.

**Preorder and postorder are not enough.** Both list the root at one end and the subtrees in the same left-then-right order, so neither says where the left subtree ends when a node has a single child. A root 1 with a left child 2 and a root 1 with a right child 2 both have preorder 1, 2 and postorder 2, 1 (Figure 4). The inorder tells them apart, 2, 1 against 1, 2. If every node has zero or two children, preorder and postorder do determine the tree; LeetCode 889 asks for any one tree that fits both orders. Level order with inorder also works, by the same splitting idea.

![Two small trees side by side. On the left, root 1 with a left child 2; on the right, root 1 with a right child 2. Under each tree its traversals: both have preorder 1, 2 and postorder 2, 1. The inorders differ: 2, 1 on the left and 1, 2 on the right.](figures/pre-post-ambiguous.svg)

*Figure 4. Two different trees with the same preorder and postorder. Only the inorder tells them apart.*

<details><summary>Full program</summary>

```c title="build.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* build the tree whose inorder is in[lo..hi]; its preorder is in pre[],
   and *next is the place in pre[] of the next root to use */
struct node *build(const int pre[], const int in[], int lo, int hi,
                   int *next)
{
    if (lo > hi)
        return NULL;
    struct node *root = new_node(pre[*next]);
    (*next)++;
    int k = lo;
    while (in[k] != root->key)
        k++;
    root->left = build(pre, in, lo, k - 1, next);
    root->right = build(pre, in, k + 1, hi, next);
    return root;
}

/* build the tree whose inorder is in[lo..hi] and whose postorder
   is post[plo..phi]: the same keys, in another order */
struct node *build_post(const int in[], const int post[], int lo, int hi,
                        int plo, int phi)
{
    if (lo > hi)
        return NULL;
    struct node *root = new_node(post[phi]);
    int k = lo;
    while (in[k] != root->key)
        k++;
    int nleft = k - lo;
    root->right = build_post(in, post, k + 1, hi, plo + nleft, phi - 1);
    root->left = build_post(in, post, lo, k - 1, plo, plo + nleft - 1);
    return root;
}

void print_pre(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_pre(t->left);
    print_pre(t->right);
}

void print_post(const struct node *t)
{
    if (t == NULL)
        return;
    print_post(t->left);
    print_post(t->right);
    printf(" %d", t->key);
}

int main(void)
{
    int pre[] = {1, 2, 4, 5, 3, 6, 7};
    int in[] = {4, 2, 5, 1, 6, 3, 7};
    int next = 0;
    struct node *t = build(pre, in, 0, 6, &next);
    printf("from preorder and inorder, postorder:");
    print_post(t);

    int post2[] = {9, 15, 7, 20, 3};
    int in2[] = {9, 3, 15, 20, 7};
    struct node *u = build_post(in2, post2, 0, 4, 0, 4);
    printf("\nfrom postorder and inorder, preorder:");
    print_pre(u);
    printf("\n");
    free_tree(t);
    free_tree(u);
    return 0;
}
```

```text output-of="build.c"
from preorder and inorder, postorder: 4 5 2 6 7 3 1
from postorder and inorder, preorder: 3 9 20 15 7
```

</details>

<Quiz id="q7" />

## Serializing with null markers {#serialize}

To save a tree to a file or send it over a network, it has to become a flat sequence of values from which the same tree can be built again (LeetCode 297). One traversal alone loses the shape, as the previous section showed. The fix is to write down the empty places too. The **preorder with null markers** writes each key in preorder and a marker, here -1, for every empty subtree.

For the tree with level order 1, 2, 3, -1, 4, 5, the walk writes 1, goes left and writes 2, finds that 2 has no left child and writes -1, writes 4 and the two empty children of 4, and so on, as Figure 5 shows. The result is 1 2 -1 4 -1 -1 3 5 -1 -1 -1: 11 values for 5 keys.

![The tree with root 1, whose left child 2 has a right child 4, and whose right child 3 has a left child 5. Every empty child place is drawn as a small square marked -1: the left place of 2, both places of 4, both places of 5 and the right place of 3, six in all. Below the tree, the eleven values in preorder: 1, 2, -1, 4, -1, -1, 3, 5, -1, -1, -1, with the six markers shaded.](figures/serialize-markers.svg)

*Figure 5. Preorder with a marker for every empty place. There is always one more marker than there are keys.*

**Why there are n + 1 markers.** Each of the $n$ nodes has two child places, $2n$ in all. Every node except the root fills exactly one of them, so $n - 1$ places hold nodes and $2n - (n - 1) = n + 1$ are empty, the [counting rule](/introduction-to-trees#leaves) that also counts the `NULL` links in [the traversals chapter](/binary-tree-traversals#dfs-cost). A tree with $n$ keys is therefore always written as $2n + 1$ values.

**Reading it back.** Deserializing reads the values from the left. A marker means an empty subtree. A key makes a node, which then takes the values that follow for its left subtree and, after that subtree is complete, for its right subtree. The markers tell each call where its subtree ends, so no lengths are stored.

```c id="serialize"
/* write the tree into out[] in preorder, with -1 for every empty
   subtree; *n counts the values written so far */
void serialize(const struct node *root, int out[], int *n)
{
    if (root == NULL) {
        out[(*n)++] = -1;
        return;
    }
    out[(*n)++] = root->key;
    serialize(root->left, out, n);
    serialize(root->right, out, n);
}

/* rebuild a tree from in[], written in preorder with -1 for every
   empty subtree; *pos is the place of the next value to read */
struct node *deserialize(const int in[], int *pos)
{
    int key = in[(*pos)++];
    if (key == -1)
        return NULL;
    struct node *root = new_node(key);
    root->left = deserialize(in, pos);
    root->right = deserialize(in, pos);
    return root;
}
```

Both functions take $\Theta(n)$ time. The full program serializes the tree, reads all 11 values back, serializes the copy and finds the same 11 values.

<StruxReplay input="verify/strux/serialize-small.json" label="Watch the tree being written out in Strux" />

**Choosing the marker.** The marker must be a value that no key can take. The -1 of this chapter works only because its keys are non-negative; for arbitrary integers, a text format writes a separate token such as `#` or `null`, and a binary format puts a flag before each value. This is the same rule as for [return values](/introduction-to-stacks#error-signalling): a status must not be a value that could also be real data.

**Other orders.** Level order with markers, the format used for input throughout this chapter, works as well, and trailing markers can be dropped. Postorder with markers can be read from the right end. Inorder with markers cannot be decoded: a root 1 with a left child 2 and a root 2 with a right child 1 are both written -1 2 -1 1 -1, because the root's position inside the sequence is unknown.

<details><summary>Full program</summary>

```c title="serialize.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* build a tree from its keys in level order; -1 marks an empty place,
   and an empty place has no children listed */
struct node *from_level(const int a[], int n)
{
    if (n == 0 || a[0] == -1)
        return NULL;
    struct node **queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    struct node *root = new_node(a[0]);
    int head = 0, tail = 0;
    queue[tail++] = root;
    for (int i = 1; i < n && head < tail; i += 2) {
        struct node *p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* write the tree into out[] in preorder, with -1 for every empty
   subtree; *n counts the values written so far */
void serialize(const struct node *root, int out[], int *n)
{
    if (root == NULL) {
        out[(*n)++] = -1;
        return;
    }
    out[(*n)++] = root->key;
    serialize(root->left, out, n);
    serialize(root->right, out, n);
}

/* rebuild a tree from in[], written in preorder with -1 for every
   empty subtree; *pos is the place of the next value to read */
struct node *deserialize(const int in[], int *pos)
{
    int key = in[(*pos)++];
    if (key == -1)
        return NULL;
    struct node *root = new_node(key);
    root->left = deserialize(in, pos);
    root->right = deserialize(in, pos);
    return root;
}

int main(void)
{
    int keys[] = {1, 2, 3, -1, 4, 5};
    struct node *t = from_level(keys, sizeof keys / sizeof keys[0]);
    int out[32], n = 0;

    serialize(t, out, &n);
    printf("%d values:", n);
    for (int i = 0; i < n; i++)
        printf(" %d", out[i]);

    int pos = 0, again[32], m = 0;
    struct node *copy = deserialize(out, &pos);
    serialize(copy, again, &m);
    bool equal = (m == n);
    for (int i = 0; equal && i < n; i++)
        equal = (again[i] == out[i]);
    printf("\nread back %d values, serialized again: %s\n",
           pos, equal ? "the same" : "different");
    free_tree(t);
    free_tree(copy);
    return 0;
}
```

```text output-of="serialize.c"
11 values: 1 2 -1 4 -1 -1 3 5 -1 -1 -1
read back 11 values, serialized again: the same
```

</details>

> [!STRUX] Practice in Strux
> - [Deserialize](strux:topic/bt-deserialize) grows the tree back from the values; with the "Just -1" preset, predict what comes out.
> - [Build from postorder and inorder](strux:topic/bt-build-post-in) cuts both arrays at the root; try "Chain to the right" and count the scan steps.

<Quiz id="q8" />

## Classic interview questions {#interview}

Most of this chapter's problems are interview staples as they stand: maximum depth (LeetCode 104), minimum depth (111), invert (226), same tree (100), symmetric tree (101), balanced tree (110), diameter (543), path sum (112), right-side view (199), the LCA (236), the two rebuilds (105 and 106) and serialization (297). Two more need one extra idea each.

**Problem 1 (LeetCode 572).** Given trees $s$ and $t$, decide whether $t$ is a subtree of $s$: some node of $s$ together with everything below it is identical to $t$. For $s$ with level order 3, 4, 5, 1, 2 and $t$ with level order 4, 1, 2, what is the answer, and what changes if the 2 in $s$ gets a left child 0?

> [!SOLUTION] Show solution
>
> 1. Try every node of $s$ as the root of a copy of $t$: the answer is `same(s, t)`, or the same question for the left subtree of $s$, or for its right subtree. An empty $s$ contains only the empty tree.
> 2. In the first case the left child 4 of $s$ has children 1 and 2, exactly like $t$, so the answer is yes.
> 3. In the second case the 4 of $s$ has a 0 below its 2, so the comparison at 4 fails, and no other node of $s$ holds the key 4. The answer is no: $t$ must match a whole subtree, down to its leaves.
> 4. Each call of `same` stops at the first difference but can cost up to the size $m$ of $t$, and it may run at each of the $n$ nodes of $s$, so the worst case is $O(mn)$. Serializing both trees with null markers and searching for one sequence inside the other with a linear-time [string-matching](/string-matching#kmp-matching) algorithm gives $O(m + n)$; the markers are what make a match of sequences equal to a match of subtrees.

**Problem 2 (LeetCode 124).** Every node holds an integer, possibly negative. A path is a sequence of nodes joined by edges, used at most once each, with at least one node. Find the largest sum of keys on any path. In the tree whose root -10 has children 9 and 20, where 20 has children 15 and 7, what is it? (The keys here may be negative, so this tree is described in words.)

> [!SOLUTION] Show solution
>
> 1. This is the diameter with weights. Let each call return the best sum of a path that starts at its node and goes down into at most one subtree, its "gain". The best path bending at a node $v$ is $v$'s key plus the gains of its two children, where a negative gain is replaced by 0, since the path can leave that side out.
> 2. Keep the best bend seen so far in a variable passed by address, as in `diameter`, and start it at the smallest possible value, because every path may be negative.
> 3. Gains: 9 at the leaf 9, 15 and 7 at the leaves, and $20 + \max(15, 7) = 35$ at 20. The bend at 20 is $20 + 15 + 7 = 42$.
> 4. At the root, the bend is $-10 + 9 + 35 = 34$, which is smaller. The answer is 42, the path 15, 20, 7, which does not use the root.
> 5. One postorder walk, $\Theta(n)$ time and $O(h)$ space, as for the diameter.

**Last exercise.** The full programs build trees from level order with -1 for empty places, which is the same format as the level-order serialization above. Write the opposite function, which prints a tree in that format with the trailing -1s removed, and check that the trees of this chapter print back as the lists they were built from. The next chapter, [binary search trees](/binary-search-trees), adds an order to the keys, and several problems of this chapter, the [LCA](/binary-search-trees#interview) among them, become a single walk down one path.
