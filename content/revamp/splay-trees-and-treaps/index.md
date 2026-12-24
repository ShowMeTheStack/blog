---
title: "Splay Trees and Treaps: Self-Adjusting and Randomized Search Trees"
slug: "splay-trees-and-treaps"
date: "2026-12-14"
updated: "2026-12-14"
description: "Two search trees that stay fast without storing balance information: a splay tree moves every key it touches to the root and is fast over any sequence of operations, and a treap uses random priorities to be fast in expectation on every input. Skip lists apply the same randomness to linked lists."
tags: [data-structures, trees, splay-tree, treap, skip-list, amortized-analysis, randomized-algorithms, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 33
teaches: [splay-tree, zig-zig-zag, splay-amortized-bound, treap, heap-ordered-priorities, randomized-bst-expected-depth, skip-list]
mentions: [bst-property, bst-insert, bst-delete-three-cases, bst-cost-equals-height, skewed-bst-from-sorted-input, expected-height-random-insertion, single-rotation, double-rotation, rotations-preserve-inorder, potential-method, amortized-analysis, heap-order-property, sift-up, rb-vs-avl, red-black-trees-in-libraries]
prerequisites: [binary-search-trees, avl-trees, dynamic-arrays-and-amortized-analysis]
merged_from: []
---

[AVL trees](/avl-trees) and [red-black trees](/red-black-trees) keep a search tree shallow by storing balance information in every node and repairing the tree after each update. This chapter studies two simpler designs that reach the same logarithmic costs by other means. A **splay tree** stores nothing extra. After every operation it rotates the node it reached up to the root, and although a single operation can be slow, every long sequence of operations is fast. A **treap** gives every key a random priority and keeps the priorities in heap order; its shape is then that of a binary search tree built from a random insertion order, so every operation is fast in expectation, whatever the input. Skip lists, at the end, apply the same randomness to linked lists.

**Prerequisites:** [Binary search trees](/binary-search-trees) for search, insert and delete, [AVL trees](/avl-trees#rotations) for rotations, and the [potential method](/dynamic-arrays-and-amortized-analysis#potential) of amortized analysis. Height counts nodes, as everywhere in this series, and the root has depth 0.

## Splaying: move the key you touched to the root {#splaying}

Real access patterns are uneven. A few keys receive most of the lookups, and a key that was just looked up is often looked up again soon. A search tree that keeps recently used keys near the root serves such patterns cheaply. A splay tree does this after every operation: the node the operation reached is rotated up until it becomes the root, and the rotations are chosen so that the rest of the search path becomes shorter on the way.

The tool is the rotation from the [AVL chapter](/avl-trees#rotations), which lifts a child above its parent and keeps the in-order sequence. Lifting a node one level at a time until it reaches the root is called move-to-root. It brings the node up, but it can leave the rest of the path as long as it was, as the section on [the parent-first rule](#why-zigzig) shows. Splaying looks two levels up instead, at the parent $p$ and the grandparent $g$ of the node $x$, and takes one of three steps.

### Zig, zig-zig and zig-zag {#three-cases}

- **Zig.** The parent $p$ is the root. One rotation lifts $x$ above $p$, and the splay is over. This step happens at most once, as the last step.
- **Zig-zig.** $x$ and $p$ are both left children, or both right children, so the path from $g$ to $x$ is a straight line. Rotate $p$ above $g$ first, then $x$ above $p$. $x$ rises two levels, and $p$ and $g$ hang below it on the side they came from.
- **Zig-zag.** One of $x$ and $p$ is a left child and the other a right child, so the path bends. Rotate $x$ above $p$, then $x$ above $g$. $x$ rises two levels and gets $p$ and $g$ as its two children.

The steps repeat until $x$ has no parent. Every rotation keeps the in-order sequence, so the subtrees A to D in Figure 1 keep their left-to-right order and the result is still a binary search tree.

![Three rows, each showing a small tree before and after one splay step, with x highlighted. Zig: x is the left child of the root p; one rotation puts x on top with p as its right child. Zig-zig: x is the left child of p, which is the left child of g; after rotating p and then x, x is on top, p is its right child and g is the right child of p. Zig-zag: x is the right child of p, which is the left child of g; after rotating x twice, x is on top with p on its left and g on its right. The subtrees A, B, C and D keep their left-to-right order in every row.](figures/splay-cases.svg)

*Figure 1. The three splay steps. Each tree is drawn with every key in its in-order column, so only the depths change.*

The zig-zag step is the AVL double rotation. The zig-zig step is the new part: it rotates the parent first, which is a different result from rotating $x$ twice, and this order is what makes splay trees efficient.

## A splay, step by step {#worked-splay}

Insert the keys 50, 30, 70, 20, 40, 60, 80, 10, 25 and 5 in this order as a plain binary search tree, without splaying. The tree has height 5, and 5 sits at depth 4 at the end of the path 50, 30, 20, 10, 5. Now access 5.

1. $x = 5$, $p = 10$, $g = 20$. Both 5 and 10 are left children, so this is a zig-zig. Rotate 10 above 20, then 5 above 10. Now 5 is the left child of 30, and 10, 20 and 25 hang below it as a path going down to the right.
2. $x = 5$, $p = 30$, $g = 50$. Both are left children again, another zig-zig. Rotate 30 above 50, then 5 above 30. 5 is the root.

The search compared 5 with four keys on the way down, and the splay made four rotations. Figure 2 shows the result. The depths of the nodes on the old path changed from 0, 1, 2, 3 and 4 (for 50, 30, 20, 10 and 5) to 2, 1, 3, 2 and 0: the deep end of the path moved up and the top moved down a little, so the path was folded roughly in half. In this small tree the height stays 5. On a long path the same folding roughly halves the depth of every node on it, which the [next experiment](#why-zigzig) measures.

![Top: the tree built by inserting 50, 30, 70, 20, 40, 60, 80, 10, 25 and 5 without splaying; the search path 50, 30, 20, 10, 5 is highlighted and 5 is at depth 4. Bottom: the tree after the access. 5 is the root, its right child is 30, 30 has children 10 and 50, 10 has right child 20, 20 has right child 25, 50 has children 40 and 70, and 70 has children 60 and 80.](figures/splay-worked.svg)

*Figure 2. Accessing 5 with two zig-zig steps. Blue nodes were on the search path.*

<StruxReplay input="verify/strux/splay-zigzig.json" label="Watch 5 splayed to the root in Strux" />

If the key is missing, the search ends at an empty link, and the last node it met is splayed instead. Without that rule an unsuccessful search could be long, leave the tree unchanged, and be repeated as often as an adversary likes.

<Quiz id="q1" />

## Splaying in C {#splay-code}

Splaying works from the bottom of the path upward, so each node keeps a pointer to its parent. The function `rotate(x)` lifts `x` one level: it is the AVL rotation plus the work of keeping parent pointers right and of updating the link from the grandparent (or `root`) to `x`. With it, `splay()` is short.

```c id="splay"
/* bring x up to the root, two levels at a time */
void splay(struct node *x)
{
    struct node *p, *g;
    while (x->parent != NULL) {
        p = x->parent;
        g = p->parent;
        if (g == NULL)
            rotate(x);                          /* zig */
        else if ((g->left == p) == (p->left == x)) {
            rotate(p);                          /* zig-zig: parent first */
            rotate(x);
        } else {
            rotate(x);                          /* zig-zag: x twice */
            rotate(x);
        }
    }
}
```

The test `(g->left == p) == (p->left == x)` is true exactly when both are left children or both are right children, the zig-zig case. The full program builds the tree of Figure 2, accesses 5 and prints the depths, deletes 30 as the [next section](#splay-operations) describes, and runs the experiment of the section after that.

<details><summary>Full program</summary>

```c title="splay.c"
#include <stdio.h>
#include <stdlib.h>

/* a binary search tree node that also knows its parent */
struct node {
    int key;
    struct node *left;
    struct node *right;
    struct node *parent;
};

struct node *root = NULL;
long rotations = 0;

struct node *new_node(int key, struct node *parent)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(1);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    n->parent = parent;
    return n;
}

/* a plain BST insert with no splaying: used to build an example tree */
void add(int key)
{
    struct node *p = NULL;
    struct node *cur = root;
    while (cur != NULL) {
        p = cur;
        cur = key < cur->key ? cur->left : cur->right;
    }
    if (p == NULL)
        root = new_node(key, NULL);
    else if (key < p->key)
        p->left = new_node(key, p);
    else
        p->right = new_node(key, p);
}

/* lift x one level: it takes its parent's place and the parent becomes its child */
void rotate(struct node *x)
{
    struct node *p = x->parent;
    struct node *g = p->parent;
    if (p->left == x) {               /* x is a left child: rotate right */
        p->left = x->right;
        if (x->right != NULL)
            x->right->parent = p;
        x->right = p;
    } else {                          /* x is a right child: rotate left */
        p->right = x->left;
        if (x->left != NULL)
            x->left->parent = p;
        x->left = p;
    }
    p->parent = x;
    x->parent = g;
    if (g == NULL)
        root = x;
    else if (g->left == p)
        g->left = x;
    else
        g->right = x;
    rotations++;
}

/* bring x up to the root, two levels at a time */
void splay(struct node *x)
{
    struct node *p, *g;
    while (x->parent != NULL) {
        p = x->parent;
        g = p->parent;
        if (g == NULL)
            rotate(x);                          /* zig */
        else if ((g->left == p) == (p->left == x)) {
            rotate(p);                          /* zig-zig: parent first */
            rotate(x);
        } else {
            rotate(x);                          /* zig-zag: x twice */
            rotate(x);
        }
    }
}

/* the naive alternative: single rotations of x until it is the root */
void move_to_root(struct node *x)
{
    while (x->parent != NULL)
        rotate(x);
}

/* find key and lift it to the root; if it is missing, lift the last node met */
struct node *access(int key, void (*lift)(struct node *))
{
    struct node *cur = root;
    struct node *last = NULL;
    while (cur != NULL && cur->key != key) {
        last = cur;
        cur = key < cur->key ? cur->left : cur->right;
    }
    if (cur == NULL)
        cur = last;
    if (cur != NULL)
        lift(cur);
    return cur;
}

/* insert as in a plain BST, then lift the new node to the root */
void insert(int key, void (*lift)(struct node *))
{
    struct node *p = NULL;
    struct node *cur = root;
    while (cur != NULL && cur->key != key) {
        p = cur;
        cur = key < cur->key ? cur->left : cur->right;
    }
    if (cur == NULL) {
        cur = new_node(key, p);
        if (p == NULL)
            root = cur;
        else if (key < p->key)
            p->left = cur;
        else
            p->right = cur;
    }
    lift(cur);
}

/* delete key: splay it to the root, remove it, then join the two subtrees */
void remove_key(int key)
{
    struct node *x = access(key, splay);
    if (x == NULL || x->key != key)
        return;
    struct node *l = x->left, *r = x->right;
    free(x);
    if (r != NULL)
        r->parent = NULL;
    if (l == NULL) {
        root = r;
        return;
    }
    l->parent = NULL;
    root = l;
    struct node *m = l;
    while (m->right != NULL)
        m = m->right;
    splay(m);              /* the largest key on the left: at the root it has no right child */
    m->right = r;
    if (r != NULL)
        r->parent = m;
}

int depth_of(int key)
{
    int d = 0;
    struct node *cur = root;
    while (cur != NULL && cur->key != key) {
        cur = key < cur->key ? cur->left : cur->right;
        d++;
    }
    return cur == NULL ? -1 : d;
}

int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int l = height(t->left), r = height(t->right);
    return 1 + (l > r ? l : r);
}

void print_preorder(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_preorder(t->left);
    print_preorder(t->right);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* insert 1..n, then access 1..n in increasing order; return the rotations of the accesses */
long sequential(int n, void (*lift)(struct node *), int *h_before, int *h_first)
{
    for (int i = 1; i <= n; i++)
        insert(i, lift);
    *h_before = height(root);
    rotations = 0;
    for (int i = 1; i <= n; i++) {
        access(i, lift);
        if (i == 1)
            *h_first = height(root);
    }
    long total = rotations;
    free_tree(root);
    root = NULL;
    return total;
}

int main(void)
{
    int keys[] = { 50, 30, 70, 20, 40, 60, 80, 10, 25, 5 };
    int path[] = { 50, 30, 20, 10, 5 };
    int before[5];
    for (int i = 0; i < 10; i++)
        add(keys[i]);
    for (int i = 0; i < 5; i++)
        before[i] = depth_of(path[i]);
    printf("height before: %d\n", height(root));
    access(5, splay);
    printf("access 5: %ld rotations\n", rotations);
    printf("depth before -> after:");
    for (int i = 0; i < 5; i++)
        printf(" %d: %d -> %d%s", path[i], before[i], depth_of(path[i]), i < 4 ? "," : "\n");
    printf("height after: %d\npreorder after:", height(root));
    print_preorder(root);
    rotations = 0;
    remove_key(30);
    printf("\ndelete 30: %ld rotations, preorder:", rotations);
    print_preorder(root);
    printf("\n");
    free_tree(root);
    root = NULL;

    int n = 1000, h, h1;
    long s = sequential(n, splay, &h, &h1);
    printf("keys 1 to %d inserted in order: height %d\n", n, h);
    printf("splaying: height %d after accessing 1, %ld rotations for all %d accesses\n", h1, s, n);
    long m = sequential(n, move_to_root, &h, &h1);
    printf("move-to-root: height %d after accessing 1, %ld rotations for all %d accesses\n", h1, m, n);
    return 0;
}
```

</details>

```text output-of="splay.c"
height before: 5
access 5: 4 rotations
depth before -> after: 50: 0 -> 2, 30: 1 -> 1, 20: 2 -> 3, 10: 3 -> 2, 5: 4 -> 0
height after: 5
preorder after: 5 30 10 20 25 50 40 70 60 80
delete 30: 4 rotations, preorder: 25 5 20 10 50 40 70 60 80
keys 1 to 1000 inserted in order: height 1000
splaying: height 502 after accessing 1, 4374 rotations for all 1000 accesses
move-to-root: height 1000 after accessing 1, 500499 rotations for all 1000 accesses
```

## Search, insert and delete {#splay-operations}

Every splay-tree operation is the ordinary [BST operation](/binary-search-trees) followed by a splay, so the node it worked on ends at the root.

- **Search** is the access above. Found or not, the last node reached is splayed.
- **Insert** places the new key as a leaf, as in a plain BST, and splays the new node.
- **Delete** splays the key to the root and removes it, which leaves a left part L and a right part R, with every key of L smaller than every key of R. If L is empty, R is the new tree. Otherwise the largest key of L is splayed to the root of L. That root has no right child, since nothing in L is larger, so R becomes its right child.

In the tree of Figure 2, deleting 30 first splays 30 with a single zig, so 30 is the root with 5 on its left. Removing 30 leaves L as the path 5, 10, 20, 25 going down to the right, and R as the subtree rooted at 50. Splaying 25, the largest key of L, takes a zig-zig and a zig, three rotations, and R hangs on its right. The program prints the preorder 25, 5, 20, 10, 50, 40, 70, 60, 80 after four rotations in all.

Every one of these operations costs the length of a search path plus the rotations of one or two splays, and a splay along a path costs about as much as walking it. So the cost of each operation is proportional to the depth of the node splayed, which is why the analysis below needs only the splay.

> [!STRUX] Practice in Strux
> - [Splay-tree insert](strux:topic/splay-insert) has presets for a balanced tree, the end of a chain and a new smallest key; predict the sequence of steps before playing each.
> - [Splay insert against plain BST insert](strux:compare/splay-insert,bst-insert) runs both on the same keys; type 10, 20, 30, 40, 50, 60 and insert 70 to see the chain fold.

### Why zig-zig rotates the parent first {#why-zigzig}

Insert the keys 1 to 7 in increasing order into an empty splay tree. Each new key is the largest so far, so it lands as the right child of the root and one zig makes it the root. Every insert after the first costs one rotation, and the result is a chain: 7 at the root, 6 as its left child, and so on down to 1 at depth 6, height 7. Now access 1, and compare the two ways of lifting it in Figure 3.

- **Splaying** takes three zig-zig steps, six rotations, and leaves a tree of height 5 in which the old path is folded in half.
- **Move-to-root** also takes six rotations, but it leaves 1 at the root with the other six keys hanging from it as the same kind of chain: height 7, with 2 now at depth 6.

![Top: keys 1 to 7 as a chain going down to the left from 7, with 1 at the bottom. Bottom left: after splaying 1 with three zig-zig steps, 1 is the root, 6 is its right child, 6 has children 4 and 7, 4 has children 2 and 5, and 2 has right child 3; height 5. Bottom right: after lifting 1 by single rotations, 1 is the root and the other six keys hang from it as a chain 7, 6, 5, 4, 3, 2 going down to the left; height 7.](figures/chain-fold.svg)

*Figure 3. The same access on a chain of seven keys. Splaying halves the path; move-to-root keeps it.*

Under move-to-root the next access, of 2, again costs six rotations, the access of 3 costs five, and each later access costs one fewer: walking through the keys in order costs $n - 1, n - 1, n - 2, \dots, 1$ rotations, about $n/2$ per access. The program repeats the experiment with 1000 keys. Splaying 1 out of the chain of 1000 costs 999 rotations and leaves height 502, while move-to-root leaves height 1000. Accessing 1, 2, …, 1000 in order then costs 4374 rotations in all with splaying, under five per access, and 500499 with move-to-root, about $n^2/2$. The first number is an instance of the **sequential access theorem** (Tarjan, 1985): accessing all $n$ keys of a splay tree in increasing order costs $O(n)$ in total, from any starting tree.

<Quiz id="q2" />

## The amortized bound {#amortized}

A single splay can cost $\Theta(n)$ rotations, as the first access to the chain showed, so splay trees give no logarithmic bound per operation. Their guarantee is about sequences: an expensive splay leaves the tree much shallower, and that pays for it. The [potential method](/dynamic-arrays-and-amortized-analysis#potential) makes this precise, with a potential that is large for unbalanced trees and small for balanced ones.

> [!DEFINITION] Size, rank and potential
> For a node $x$, the **size** $s(x)$ is the number of nodes in the subtree of $x$, and the **rank** is $r(x) = \log_2 s(x)$. The potential of a tree is the sum of the ranks of all its nodes, $\Phi = \sum_x r(x)$.

In a chain of 7 the sizes are 1 to 7, so $\Phi = \log_2 7! = \log_2 5040 \approx 12.30$. In a perfect tree of 7 nodes the sizes are 7, 3, 3, 1, 1, 1 and 1, so $\Phi = \log_2 63 \approx 5.98$. The amortized cost of a splay is its number of rotations plus the change in $\Phi$.

> [!THEOREM] Access lemma
> Splaying a node $x$ in a tree with root $t$ has amortized cost at most $3\,(r(t) - r(x)) + 1$. With $n$ nodes this is at most $3 \log_2 n + 1$, because $r(t) = \log_2 n$ and $r(x) \ge 0$.

The proof bounds each step separately: a zig-zig or zig-zag step has amortized cost at most $3\,(r'(x) - r(x))$, where $r'$ is the rank after the step, and the single zig at most $1 + 3\,(r'(x) - r(x))$. The ranks of $x$ telescope along the splay, from $r(x)$ up to the rank of the root, and only the zig adds the $+1$. The zig-zig bound is the one that needs the parent-first order; it is proved in the box below.

The two examples show both sides of the bound. Splaying 1 in the chain of 7 costs six rotations, but $\Phi$ drops from about 12.30 to about 8.39, so the amortized cost is about $6 - 3.91 = 2.09$, below the bound $3 \log_2 7 + 1 \approx 9.42$. Accessing 5 in the tree of Figure 2 costs four rotations, and $\Phi$ rises from about 10.49 to about 12.98, an amortized cost of about 6.49, below $3 \log_2 10 + 1 \approx 10.97$. Cheap splays may raise the potential a little; expensive ones must lower it a lot.

> [!THEOREM] Splay trees are fast over every sequence
> A sequence of $m$ operations on a splay tree that never holds more than $n$ keys costs $O((m + n) \log n)$ time in total. For $m \ge n$ this is $O(\log n)$ amortized per operation.

The amortized costs add up to at most $m\,(3 \log_2 n + 1)$ plus a little for inserts, since a new leaf raises the ranks of its ancestors by at most $\log_2(n + 1)$ in total. By the telescoping sum of the potential method, the actual total is at most that plus the starting potential minus the final one. Every rank is at least 0, so the final potential is at least 0, and the starting potential is at most $n \log_2 n$.

The bound has costs that matter in practice. One operation can still take linear time, which rules splay trees out where every single response must be fast. Every search rewrites links near the root, so even read-only lookups modify the tree, which hurts caches and makes concurrent readers impossible without locks. In return the tree adapts: keys that are used often stay near the root.

> [!DEEPER] Going deeper: the zig-zig step, and what else splay trees achieve
> In a zig-zig step only $x$, $p$ and $g$ change their subtrees. Write $r$ for ranks before the step and $r'$ after. Since $x$ takes the old place of $g$, $r'(x) = r(g)$, so the change in potential is
>
> $$
> \begin{aligned}
> \Delta\Phi &= r'(p) + r'(g) - r(p) - r(x)\\
> &\le r'(x) + r'(g) - 2\,r(x),
> \end{aligned}
> $$
>
> using $r'(p) \le r'(x)$ and $r(p) \ge r(x)$. Now the parent-first order matters: after the step, the old subtree of $x$ and the new subtree of $g$ are disjoint and both lie inside the new subtree of $x$, so $s(x) + s'(g) \le s'(x)$. For positive $a + b \le c$, $\log_2 a + \log_2 b \le 2 \log_2 c - 2$ (the product $ab$ is largest at $a = b = c/2$). Hence $r(x) + r'(g) \le 2\,r'(x) - 2$, and the two rotations plus $\Delta\Phi$ come to at most
>
> $$
> \begin{aligned}
> 2 + \Delta\Phi &\le 2 + r'(x)\\
> &\quad + \bigl(2\,r'(x) - r(x) - 2\bigr)\\
> &\quad - 2\,r(x)\\
> &= 3\,(r'(x) - r(x)).
> \end{aligned}
> $$
>
> With two single rotations of $x$, the new subtree of $g$ holds $p$ and the subtrees B, C and D, so it shares B with the old subtree of $x$; then $s(x) + s'(g) = s'(x) + |B|$, the inequality fails, and so does the bound. The zig-zag case uses the same inequality on the two new children $p$ and $g$ and gives $2\,(r'(x) - r(x))$.
>
> Sleator and Tarjan, who introduced splay trees in 1985, proved more with other weights in the same potential. Over a long sequence, a splay tree is within a constant factor of the best fixed search tree for the access frequencies (static optimality), and accessing a key costs $O(\log t)$ amortized when $t$ distinct keys were accessed since its last access (the working-set property). Whether splay trees are within a constant factor of every dynamic search tree on every sequence, the dynamic optimality conjecture, is still open.

<Quiz id="q3" />

## Treaps {#treaps}

A plain binary search tree is shallow on average over random insertion orders, as the [BST chapter](/binary-search-trees#random-order) showed, but real inputs are often sorted or nearly so. A treap, a name made from tree and heap, takes the randomness away from the input and supplies its own.

> [!DEFINITION] Treap
> A treap stores a key and a priority in every node. By key it is a binary search tree. By priority it is a heap: every node's priority is larger than the priorities of its children.

Some texts put the smallest priority on top; this chapter, like Strux, puts the largest. This is the order of a max-heap, which the [next chapter](/heaps-priority-queues-and-heapsort#binary-heap) builds into a data structure of its own. Take the keys 50, 30, 70, 20, 40, 60 and 80 with priorities 90, 60, 80, 30, 50, 40 and 70. The root must hold the largest priority, 90, so it is 50. The keys below 50 go to its left subtree, whose root must be the one with the largest priority among 20, 30 and 40, which is 30 with 60. On the right, 70 with 80 wins. The result is the perfect tree of height 3 in the top half of Figure 4, without the new key 45.

> [!THEOREM] A treap is determined by its keys and priorities
> For distinct keys and distinct priorities there is exactly one treap. It is the binary search tree obtained by inserting the keys in decreasing order of priority.

The root is forced, because it must hold the largest priority. The keys smaller than the root form its left subtree and the larger ones its right subtree, and the same argument applies inside each, so the whole tree is forced. In the BST built by inserting keys by decreasing priority, every node arrives after all its ancestors, so the priorities fall along every path and that BST is a treap; by uniqueness it is the treap.

This is the point of the structure. If the priorities are drawn at random, independently of the keys, the treap has the shape of a BST built from a random insertion order, whatever order the keys actually arrived in. Priorities come from a random number generator when a key is inserted, or from a hash of the key; a hash needs a good hash function and an input that was not chosen by someone who knows it.

<Quiz id="q4" />

### Insert: a leaf, then rotations up {#treap-insert}

An insert first places the new key as a leaf, exactly as in a plain BST. The new node's priority may be larger than its parent's, which breaks the heap order. A rotation lifts the new node above its parent, keeping the key order, and the climb repeats while the priority is larger than the new parent's. This is the [sift-up of a binary heap](/heaps-priority-queues-and-heapsort#sift-up), with rotations instead of swaps, because swapping two nodes' contents would break the key order. The recursive version does the climb as the calls return.

```c id="treap-insert"
/* insert key with priority pri below *t: BST order by key, heap order by pri */
void insert(struct node **t, int key, int pri)
{
    if (*t == NULL) {
        *t = new_node(key, pri);
        return;
    }
    if (key < (*t)->key) {
        insert(&(*t)->left, key, pri);
        if ((*t)->left->pri > (*t)->pri)
            rotate_right(t);
    } else {
        insert(&(*t)->right, key, pri);
        if ((*t)->right->pri > (*t)->pri)
            rotate_left(t);
    }
}
```

Each call receives the address of the link that points to its subtree, so `rotate_right(t)` and `rotate_left(t)` can replace that link with the lifted child. Insert key 45 with priority 95 into the treap above. The search path goes 50, 30, 40, and 45 becomes the right child of 40 at depth 3. As the calls return, 95 beats 50 at 40 (rotate left), 60 at 30 (rotate left) and 90 at 50 (rotate right), so 45 climbs to the root in three rotations.

![Each node shows its key and, below it, its priority. Top: the treap with keys 50, 30, 70, 20, 40, 60, 80 and priorities 90, 60, 80, 30, 50, 40, 70, rooted at 50 with priority 90, and the new key 45 with priority 95 attached as the right child of 40, its place in key order. Bottom: after a left rotation at 40, a left rotation at 30 and a right rotation at 50, 45 is the root; its left child is 30 with children 20 and 40, and its right child is 50, whose right child is 70 with children 60 and 80.](figures/treap-insert.svg)

*Figure 4. Inserting 45 with priority 95. Keys are in black, priorities in green below them.*

<StruxReplay input="verify/strux/treap-climb.json" label="Watch 45 climb to the root in Strux" />

The number of rotations is the number of levels the new node climbs, so it is at most the depth of the leaf where it landed. A key whose priority is the largest in the treap always climbs all the way to the root.

### Delete: rotations down, then cut {#treap-delete}

Deletion runs the climb backwards. A leaf can simply be removed, so the node to delete is pushed down until it is one. At each step the child with the larger priority is rotated up into the node's place. That child now sits above the sinking node and, through it, above the other child, and its priority is the larger of the two, so the heap order holds everywhere except at the sinking node, which is about to disappear.

```c id="treap-delete"
/* delete key below *t: rotate it down until it is a leaf, then cut it off */
void delete(struct node **t, int key)
{
    if (*t == NULL)
        return;
    if (key < (*t)->key)
        delete(&(*t)->left, key);
    else if (key > (*t)->key)
        delete(&(*t)->right, key);
    else {
        struct node *l = (*t)->left, *r = (*t)->right;
        if (l == NULL && r == NULL) {
            free(*t);
            *t = NULL;
        } else if (r == NULL || (l != NULL && l->pri > r->pri)) {
            rotate_right(t);
            delete(&(*t)->right, key);
        } else {
            rotate_left(t);
            delete(&(*t)->left, key);
        }
    }
}
```

Delete 45 from the treap of Figure 4. Its right child 50 (priority 90) beats its left child 30 (60), so a left rotation lifts 50. Now 45 has only the left child 30, and a right rotation lifts it; then only 40, and another right rotation. 45 is a leaf and is freed after three rotations. The tree is exactly the treap from before the insert, as the uniqueness theorem says it must be, since the keys and priorities are the same again.

<StruxReplay input="verify/strux/treap-sink.json" label="Watch 45 sink and be cut off in Strux" />

The full program runs both examples and then the experiment of the next section.

<details><summary>Full program</summary>

```c title="treap.c"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* a treap node: ordered by key like a BST, and by pri like a heap (parents have bigger pri) */
struct node {
    int key;
    int pri;
    struct node *left;
    struct node *right;
};

struct node *root = NULL;
long rotations = 0;

struct node *new_node(int key, int pri)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(1);
    }
    n->key = key;
    n->pri = pri;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* lift the left child of *t into its place */
void rotate_right(struct node **t)
{
    struct node *l = (*t)->left;
    (*t)->left = l->right;
    l->right = *t;
    *t = l;
    rotations++;
}

/* lift the right child of *t into its place */
void rotate_left(struct node **t)
{
    struct node *r = (*t)->right;
    (*t)->right = r->left;
    r->left = *t;
    *t = r;
    rotations++;
}

/* insert key with priority pri below *t: BST order by key, heap order by pri */
void insert(struct node **t, int key, int pri)
{
    if (*t == NULL) {
        *t = new_node(key, pri);
        return;
    }
    if (key < (*t)->key) {
        insert(&(*t)->left, key, pri);
        if ((*t)->left->pri > (*t)->pri)
            rotate_right(t);
    } else {
        insert(&(*t)->right, key, pri);
        if ((*t)->right->pri > (*t)->pri)
            rotate_left(t);
    }
}

/* delete key below *t: rotate it down until it is a leaf, then cut it off */
void delete(struct node **t, int key)
{
    if (*t == NULL)
        return;
    if (key < (*t)->key)
        delete(&(*t)->left, key);
    else if (key > (*t)->key)
        delete(&(*t)->right, key);
    else {
        struct node *l = (*t)->left, *r = (*t)->right;
        if (l == NULL && r == NULL) {
            free(*t);
            *t = NULL;
        } else if (r == NULL || (l != NULL && l->pri > r->pri)) {
            rotate_right(t);
            delete(&(*t)->right, key);
        } else {
            rotate_left(t);
            delete(&(*t)->left, key);
        }
    }
}

int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int l = height(t->left), r = height(t->right);
    return 1 + (l > r ? l : r);
}

/* sum of the depths of all nodes below t, where t itself is at depth d */
long depth_sum(const struct node *t, int d)
{
    if (t == NULL)
        return 0;
    return d + depth_sum(t->left, d + 1) + depth_sum(t->right, d + 1);
}

void print_preorder(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d/%d", t->key, t->pri);
    print_preorder(t->left);
    print_preorder(t->right);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* xorshift32: a small generator, so every machine draws the same priorities */
uint32_t state = 2463534242u;

int random_priority(void)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (int)(state >> 1);
}

int main(void)
{
    int keys[] = { 50, 30, 70, 20, 40, 60, 80 };
    int pris[] = { 90, 60, 80, 30, 50, 40, 70 };
    for (int i = 0; i < 7; i++)
        insert(&root, keys[i], pris[i]);
    printf("built: %ld rotations, height %d\npreorder:", rotations, height(root));
    print_preorder(root);
    rotations = 0;
    insert(&root, 45, 95);
    printf("\ninsert 45/95: %ld rotations, height %d\npreorder:", rotations, height(root));
    print_preorder(root);
    rotations = 0;
    delete(&root, 45);
    printf("\ndelete 45: %ld rotations, height %d\npreorder:", rotations, height(root));
    print_preorder(root);
    printf("\n");
    free_tree(root);
    root = NULL;

    int n = 1000, trials = 100, lo = n, hi = 0;
    long hsum = 0, dsum = 0, rsum = 0;
    for (int t = 0; t < trials; t++) {
        rotations = 0;
        for (int k = 0; k < n; k++)                 /* sorted keys, random priorities */
            insert(&root, k, random_priority());
        int h = height(root);
        hsum += h;
        lo = h < lo ? h : lo;
        hi = h > hi ? h : hi;
        dsum += depth_sum(root, 0);
        rsum += rotations;
        free_tree(root);
        root = NULL;
    }
    printf("%d treaps, keys 0 to %d in increasing order\n", trials, n - 1);
    printf("average height %.1f (lowest %d, highest %d)\n", (double)hsum / trials, lo, hi);
    printf("average depth %.2f\n", (double)dsum / ((double)trials * n));
    printf("average rotations per insert %.3f\n", (double)rsum / ((double)trials * n));
    return 0;
}
```

</details>

```text output-of="treap.c"
built: 0 rotations, height 3
preorder: 50/90 30/60 20/30 40/50 70/80 60/40 80/70
insert 45/95: 3 rotations, height 4
preorder: 45/95 30/60 20/30 40/50 50/90 70/80 60/40 80/70
delete 45: 3 rotations, height 3
preorder: 50/90 30/60 20/30 40/50 70/80 60/40 80/70
100 treaps, keys 0 to 999 in increasing order
average height 22.1 (lowest 19, highest 28)
average depth 11.05
average rotations per insert 0.992
```

The program inserts the seven example keys in the order given, which happens to be one where every parent arrives before its children, so building the treap needs no rotation at all.

> [!STRUX] Practice in Strux
> - [Treap insert](strux:topic/treap-insert) has presets where the new key climbs to the root, climbs part way or stays a leaf; predict the number of rotations from the priorities first.
> - [Treap delete](strux:topic/treap-delete) has presets for the root, a node in the middle, a leaf and a missing key; for each, predict which child rises first.

<Quiz id="q5" />

## Why random priorities keep a treap shallow {#expected-depth}

Number the keys by rank, $1$ to $n$ in sorted order, and give them independent random priorities, all distinct. The depth of a key is the number of its ancestors, so it is enough to know when one key is an ancestor of another.

> [!THEOREM] Ancestor lemma
> Key $i$ is an ancestor of key $j \ne i$ exactly when $i$ has the largest priority among the keys of ranks between $i$ and $j$, both included. With random priorities this happens with probability $1/(|i - j| + 1)$.

Build the treap from the root down, as in the uniqueness proof. As long as no key from the range between $i$ and $j$ has been chosen as the root of a subtree, $i$ and $j$ stay together in the same subtree. The first key of that range to become a subtree root is the one with the largest priority in it. If that key is $i$, then $j$ lies below it and $i$ is an ancestor of $j$. If it is $j$, the reverse holds. If it is a key strictly between them, it sends $i$ and $j$ into different subtrees, and neither is an ancestor of the other. The range holds $|i - j| + 1$ keys, each equally likely to have the largest priority.

By linearity of expectation, the expected depth of key $j$ is the sum of these probabilities over all $i \ne j$. The keys below $j$ contribute $1/2 + 1/3 + \dots + 1/j$ and the keys above it $1/2 + \dots + 1/(n - j + 1)$, so with the harmonic numbers $H_m = 1 + 1/2 + \dots + 1/m$,

$$
\operatorname{E}[\text{depth}(j)] = H_j + H_{n-j+1} - 2 .
$$

For $n = 7$ and the middle key $j = 4$, this is $2\,(1/2 + 1/3 + 1/4) = 13/6 \approx 2.17$. Since $H_m \le 1 + \ln m$, the expected depth of every key is at most $2 \ln n \approx 1.39 \log_2 n$. The expectation is over the priorities only, so the bound holds for every key and every input order, sorted input included. The expected height is also $O(\log n)$: the treap has the shape distribution of a random BST, whose height the [BST chapter](/binary-search-trees#random-order) discusses.

The experiment in the program inserts the keys 0 to 999 in increasing order, the input that turns a plain BST into a chain of height 1000, into 100 treaps with random priorities. The average height is 22.1, between 19 and 28, close to what random insertion orders gave a plain BST. Averaging the formula over all $j$ gives an expected average depth of $2\,(1 + 1/n)\,H_n - 4 \approx 10.99$ for $n = 1000$, and the program measures 11.05.

Rotations are cheap too. An insert rotates the new node up once for every node that ends up on the right spine of its left subtree or the left spine of its right subtree, and a calculation like the ancestor lemma gives an expected count of $(1 - 1/k) + (1 - 1/(n - k + 1))$ for the key of rank $k$ among $n$, always less than 2. When the keys arrive in increasing order, the $i$-th key is the largest so far, its right subtree is empty, and it expects $1 - 1/i$ rotations. Over 1000 inserts that averages $1 - H_{1000}/1000 \approx 0.9925$, and the program measures 0.992.

> [!DEEPER] Going deeper: split, merge and implicit treaps
> Treaps support two operations that balanced trees make awkward. **Split** by a key $k$ inserts $k$ with a priority larger than every other, so it climbs to the root; its left and right subtrees are then the treaps of the keys below and above $k$. **Merge** of two treaps whose keys are all smaller in the first runs this backwards: a dummy root with the two treaps as children is deleted by rotating it down. Both cost expected $O(\log n)$. Union, intersection and range operations follow from them. An **implicit treap** drops the keys and orders the nodes by position, keeping a subtree size in each node; split and merge by position then give a sequence with expected $O(\log n)$ insert, delete, reverse and concatenate anywhere, a favourite of competitive programmers. Treaps were introduced by Aragon and Seidel in 1989.

<Quiz id="q6" />

## Skip lists {#skip-lists}

A skip list reaches expected logarithmic search time with the same kind of coin flips and no tree at all. It starts from a sorted linked list and adds express lanes. Every node gets a random height when it is inserted: start at 1 and add a level for as long as a fair coin shows heads. Level 0 is the full sorted list, and level $i$ is a sorted list of the nodes whose height is more than $i$. A header node with a full-height tower starts every level, and every level ends at NIL.

A search starts at the top level of the header. It moves right while the next key on the current level is smaller than the target, and drops one level when the next key is not smaller or the level ends. When it drops below level 0, the next node on level 0 holds the target if the target is present. In Figure 5 the search for 70 finds 80 too large on the top level and drops, moves right to 40, drops, moves right to 60, drops, and finds 70 next on the bottom level.

![Eight keys 10 to 80 in sorted order, each with a tower of links: 10, 30, 50 and 70 have one level, 20 and 60 two, 40 three and 80 four; the header has four. Every level is a sorted linked list ending at NIL. The search for 70 starts at the top of the header, finds 80 too large and drops, moves right to 40 on the third level, drops, moves right to 60 on the second level, drops, and finds 70 next on the bottom level.](figures/skip-list.svg)

*Figure 5. A skip list with eight keys. The search path is orange and the key found is green.*

```c id="skip-contains"
bool contains(int key)
{
    struct node *x = head;
    for (int i = levels - 1; i >= 0; i--) {
        while (x->next[i] != NULL && x->next[i]->key < key) {
            x = x->next[i];               /* move right on level i */
            steps++;
        }
        steps++;                          /* move down (or stop) */
    }
    x = x->next[0];
    return x != NULL && x->key == key;
}
```

An insert runs the same search but remembers, on every level, the last node before the new key. It then draws the new node's height and splices the node into each level of its tower, two pointer writes per level. Deletion unlinks the node from each level in the same way. Nothing is rotated or rebalanced, and every change is local, which is why skip lists are a popular base for concurrent sorted maps.

With a fair coin, a node reaches level $i$ with probability $1/2^i$, so level $i$ holds about $n/2^i$ nodes, the expected number of links is $n\,(1 + 1/2 + 1/4 + \dots) = 2n$, and about $\log_2 n$ levels are in use. A search makes on average about one move right per level before it drops, so it takes about $2 \log_2 n$ steps. The program inserts the keys 0 to 999 in increasing order and counts.

<details><summary>Full program</summary>

```c title="skiplist.c"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_LEVEL 16

/* a skip-list node: one key and a tower of forward links, next[0] is the bottom list */
struct node {
    int key;
    int height;
    struct node *next[];   /* height links, allocated with the node */
};

struct node *head;         /* the header: no key, a full-height tower */
int levels = 1;            /* levels in use */
long steps = 0;            /* links followed plus moves down, over all searches */

uint32_t state = 2463534242u;

/* coin flips: add one more level while the coin shows heads (p = 1/2) */
int random_height(void)
{
    int h = 1;
    for (;;) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        if ((state & 1u) == 0 || h == MAX_LEVEL)
            return h;
        h++;
    }
}

struct node *new_node(int key, int height)
{
    struct node *n = malloc(sizeof *n + height * sizeof n->next[0]);
    if (n == NULL) {
        perror("malloc");
        exit(1);
    }
    n->key = key;
    n->height = height;
    for (int i = 0; i < height; i++)
        n->next[i] = NULL;
    return n;
}

bool contains(int key)
{
    struct node *x = head;
    for (int i = levels - 1; i >= 0; i--) {
        while (x->next[i] != NULL && x->next[i]->key < key) {
            x = x->next[i];               /* move right on level i */
            steps++;
        }
        steps++;                          /* move down (or stop) */
    }
    x = x->next[0];
    return x != NULL && x->key == key;
}

void insert(int key)
{
    struct node *update[MAX_LEVEL];       /* last node before key on each level */
    struct node *x = head;
    for (int i = MAX_LEVEL - 1; i >= 0; i--) {
        while (x->next[i] != NULL && x->next[i]->key < key)
            x = x->next[i];
        update[i] = x;
    }
    if (x->next[0] != NULL && x->next[0]->key == key)
        return;                           /* already present */
    struct node *n = new_node(key, random_height());
    for (int i = 0; i < n->height; i++) { /* splice into every level of its tower */
        n->next[i] = update[i]->next[i];
        update[i]->next[i] = n;
    }
    if (n->height > levels)
        levels = n->height;
}

int main(void)
{
    int n = 1000;
    head = new_node(0, MAX_LEVEL);
    for (int k = 0; k < n; k++)
        insert(k);
    long links = 0;
    printf("%d keys, %d levels in use\nnodes per level:", n, levels);
    for (int i = 0; i < levels; i++) {
        int count = 0;
        for (struct node *x = head->next[i]; x != NULL; x = x->next[i])
            count++;
        links += count;
        printf(" %d", count);
    }
    printf("\nforward links in nodes: %ld\n", links);
    int found = 0;
    for (int k = 0; k < n; k++)
        found += contains(k);
    printf("%d searches found, average %.1f steps\n", found, (double)steps / n);
    printf("contains(1000): %s\n", contains(n) ? "yes" : "no");
    struct node *x = head;
    while (x != NULL) {
        struct node *next = x->next[0];
        free(x);
        x = next;
    }
    return 0;
}
```

</details>

```text output-of="skiplist.c"
1000 keys, 11 levels in use
nodes per level: 1000 520 245 120 74 41 20 11 4 2 1
forward links in nodes: 2038
1000 searches found, average 18.6 steps
contains(1000): no
```

The level counts roughly halve from one level to the next, the 2038 links are close to the expected 2000, and a successful search takes 18.6 steps on average against the estimate $2 \log_2 1000 \approx 19.9$. Like a treap, a skip list is fast in expectation for every input, sorted input included, because the randomness comes from the coin flips. A coin that shows heads with probability $p$ gives $n/(1 - p)$ links on average and searches of about $(1/p) \log_{1/p} n$ steps; for $p = 1/4$ that is again $2 \log_2 n$ steps, with fewer links.

> [!DEEPER] Going deeper: why a search takes about 2 log2 n steps, and skip lists in Java
> Follow a successful search path backwards, from the bottom level up to the top of the header. At each node of the path, the path came down from above if the node's tower continues upward at that level, which happened with probability $p$ when the coin was flipped, and otherwise it came from the left. So on every level the number of left moves before the path goes up is a geometric count with expectation $(1 - p)/p$, which is 1 for a fair coin. Up to level $\log_{1/p} n$ that gives at most $\log_{1/p} n \cdot (1 - p)/p$ left moves plus as many up moves; above that level fewer than one node is expected, which adds only a constant. For $p = 1/2$ the total is about $2 \log_2 n$. The skip list was introduced by Pugh in 1990.
>
> In Java's library, `ConcurrentSkipListMap` and `ConcurrentSkipListSet` are skip lists, chosen because inserts and deletes change only a few links and can be made safe for concurrent threads without locking the whole structure; see [collections in Java](/collections-in-java).

<Quiz id="q7" />

## Splay tree, treap or balanced tree? {#choosing}

All four structures give logarithmic search, insert and delete, but the guarantees differ in kind.

| Structure | Cost per operation | Extra per node | Search changes the structure |
|---|---|---|---|
| AVL or red-black tree | worst case $\Theta(\log n)$ | a height or a colour | no |
| Splay tree | amortized $O(\log n)$, one operation up to $\Theta(n)$ | none (a parent pointer in this version) | yes |
| Treap | expected $O(\log n)$ for every input | a priority | no |
| Skip list | expected $O(\log n)$ for every input | on average one extra link | no |

A balanced tree is the choice when every single operation must be fast, as in a real-time system or a library map that cannot predict its users; this is why library sorted maps are usually [red-black trees](/red-black-trees#libraries). The red-black chapter compares the two worst-case trees [with each other](/red-black-trees#rb-vs-avl). A splay tree suits workloads with strong locality, where a few keys are used again and again, and it is the simplest to write without a priority or a height to maintain. A treap is the simplest to write with a probabilistic guarantee, and its split and merge make it convenient for set operations and sequences. A skip list does without rotations altogether, which helps concurrent versions.

## Classic interview questions {#interview}

Splay trees and treaps are rarely asked about by name, but they appear as follow-up questions after balanced trees, and the skip list has its own design problem.

**Question 1.** What is a treap, and why is its expected depth logarithmic even for sorted input?

> [!SOLUTION] Show solution
>
> 1. A treap is a binary search tree by key and a heap by priority. With distinct keys and priorities it is unique: the BST obtained by inserting the keys in decreasing order of priority.
> 2. With random priorities, that order is a uniformly random permutation of the keys, independent of the order in which the keys arrived. The treap therefore has the shape of a random BST.
> 3. Key $i$ is an ancestor of key $j$ with probability $1/(|i - j| + 1)$, so the expected depth of $j$ is
>
>    $$
>    H_j + H_{n-j+1} - 2 \le 2 \ln n .
>    $$

**Question 2.** Can one splay-tree operation take linear time? What does "amortized $O(\log n)$" promise then?

> [!SOLUTION] Show solution
>
> 1. Yes. Inserting $1, 2, \dots, n$ in increasing order builds a chain, and the next access of 1 costs $n - 1$ rotations.
> 2. The promise is about totals: any $m$ operations on a tree of at most $n$ keys cost $O((m + n) \log n)$. The expensive access to 1 roughly halves the depths along the chain and lowers the potential $\sum_x \log_2 s(x)$ by about as much as it cost.

**Question 3.** Design a skip list with `search`, `add` and `erase` in expected $O(\log n)$ time, without using a library. Duplicates are allowed.

> [!SOLUTION] Show solution
>
> 1. Each node holds a key and an array of `next` links whose length, its height, comes from coin flips when the node is created. A header node has the maximum height.
> 2. `search` walks as `contains()` above: right while the next key is smaller, else down; at the bottom, compare the next node's key.
> 3. `add` walks the same way, records in `update[i]` the last node before the key on each level $i$, and splices the new node in after `update[i]` on each of its levels. Duplicates need no special case: the new copy goes before the existing ones.
> 4. `erase` records `update[i]` the same way; if the next node on level 0 holds the key, it unlinks that node from every level where `update[i]->next[i]` is that node, and frees it. It returns whether a node was removed.
> 5. Each operation follows one search path, about $2 \log_2 n$ steps in expectation, and changes at most one link per level.

**Question 4.** In a splay tree, why does the zig-zig step rotate the parent before the node, and what goes wrong with two rotations of the node instead?

> [!SOLUTION] Show solution
>
> 1. Rotating the node twice is move-to-root. On a chain it lifts the node but leaves the rest of the chain as deep as before, so accessing the keys of the chain in order costs $n - 1, n - 1, n - 2, \dots, 1$ rotations, about $n^2/2$ in all, which is $\Theta(n^2)$.
> 2. Rotating the parent first folds the path: every node on it ends up about half as deep. In the potential argument, the parent-first order is what guarantees $s(x) + s'(g) \le s'(x)$, which bounds a zig-zig step by $3\,(r'(x) - r(x))$ and gives the $3 \log_2 n + 1$ bound per splay.

<Quiz id="q8" />

> [!NOTE] Practice
> - Elsewhere: [A sorted list with express lanes](/design-problems-18#lc1206)

A treap orders its nodes by key and its priorities by heap order. The next chapter, [heaps, priority queues and heapsort](/heaps-priority-queues-and-heapsort), keeps only the heap order, which is enough to hand out the largest item quickly and lets the whole tree live in a plain array.
