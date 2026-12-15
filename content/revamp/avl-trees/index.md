---
title: "AVL Trees: Self-Balancing by Rotation"
slug: "avl-trees"
date: "2026-12-14"
updated: "2026-12-14"
description: "An AVL tree is a binary search tree that keeps the heights of every node's two subtrees within one of each other. This chapter builds its rotations, insertion and deletion in C, proves that its height stays below about 1.44 log2 n, and tests the code against a simple reference."
tags: [data-structures, trees, avl-tree, balanced-trees, rotations, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 30
teaches: [balance-factor, avl-invariant, ll-rr-lr-rl-cases, single-rotation, double-rotation, rotations-preserve-inorder, height-maintenance, avl-insert, avl-delete, avl-height-bound-fibonacci-proof]
mentions: [bst-property, bst-insert, bst-delete-three-cases, inorder, height-depth-level, binary-tree-min-height, bst-cost-equals-height, skewed-bst-from-sorted-input, height-balanced-check, bst-from-sorted-array, fibonacci-dp, red-black-properties, rb-height-bound, rb-vs-avl, red-black-trees-in-libraries, b-tree-order]
prerequisites: [binary-search-trees, introduction-to-trees]
merged_from: []
---

Every operation on a [binary search tree](/binary-search-trees) walks one path, so it costs time proportional to the height of the tree, and plain insertion lets that height grow to $n$: keys that arrive in increasing order build a chain. An AVL tree is a binary search tree that repairs its shape after every insertion and deletion, so that its height stays below about $1.44 \log_2 n$ for every sequence of operations. It is the oldest balanced search tree. G. M. Adelson-Velsky and E. M. Landis described it in 1962, and the name is formed from their initials. The repair is a rotation, a change of three links that moves one node up and another down while keeping the keys in order.

**Prerequisites:** [Binary search trees](/binary-search-trees) for search, insertion and the three cases of deletion, and [trees and binary trees](/introduction-to-trees#height-depth) for height. As everywhere in this series, height counts nodes: an empty tree has height 0 and a single node has height 1.

## The balance factor and the AVL rule {#balance-factor}

For $n$ keys the [smallest possible height](/introduction-to-trees#min-height) is $\lceil \log_2(n + 1) \rceil$. Keeping a tree exactly that short can force a single insertion to rearrange a large part of the tree. The AVL tree accepts a slightly taller shape in exchange for cheap repairs, and it states the shape as a condition on every node.

> [!DEFINITION] Balance factor and the AVL rule
> The balance factor of a node is the height of its left subtree minus the height of its right subtree. A binary search tree is an AVL tree if the balance factor of every node is $-1$, $0$ or $+1$.

The top tree in Figure 1 holds the keys 40, 20, 60, 10, 30, 50, 70 and 25. Key 30 has a left child 25 of height 1 and an empty right subtree of height 0, so its balance factor is $1 - 0 = +1$. Key 20 has the leaf 10 on its left and the subtree of 30, of height 2, on its right, so its balance factor is $1 - 2 = -1$. The root has a left subtree of height 3 and a right subtree of height 2, which gives $+1$. Every leaf has balance factor 0, so the tree is an AVL tree.

![Two trees with a balance factor written next to every node. Top, an AVL tree: root 40 (+1) with children 20 (−1) and 60 (0); 20 has children 10 (0) and 30 (+1); 30 has a left child 25 (0); 60 has children 50 and 70 (both 0). Bottom, the same tree after 27 is inserted as the right child of 25 with no rebalancing: 25 is −1, and three nodes are highlighted because they break the rule, 30 with +2, 20 with −2 and the root 40 with +2.](figures/balance-factors.svg)

*Figure 1. Balance factors before and after a plain insert. After 27 is added without any repair, three nodes on its path break the AVL rule.*

The bottom tree shows what a plain insert of 27 does. The new leaf hangs below 25, and the heights grow along the path from 27 up to the root. Key 30 now has a left subtree of height 2 and an empty right subtree, so its balance factor is $+2$, and 20 and 40 are also out of range. The next sections repair exactly this tree.

The rule is about every node. A root with balance factor 0 says little about the nodes below it: a root whose two subtrees are chains of three nodes each has balance factor 0, while its two children have $+2$ and $-2$. The rule also bounds heights and says nothing about the number of keys on each side. The left subtree of a node can be a perfect tree of height 9 with 511 keys while its right subtree is the smallest AVL tree of height 8, which has only 54 keys, as the [height bound](#height-bound) section shows. An AVL tree is balanced in height and can be quite unbalanced in size.

To compute balance factors in constant time, each node stores the height of its subtree. The node of the [BST chapter](/binary-search-trees#search) gets one more field, and three small functions read and maintain it:

```c id="node"
struct node {
    int key;
    int height;              /* height of this subtree; a leaf has 1 */
    struct node *left;
    struct node *right;
};

/* the height of a subtree; an empty one has height 0 */
int height(const struct node *n)
{
    return n == NULL ? 0 : n->height;
}

/* recompute n's height from the heights of its children */
void update(struct node *n)
{
    int hl = height(n->left), hr = height(n->right);
    n->height = 1 + (hl > hr ? hl : hr);
}

/* left height minus right height: the AVL rule allows -1, 0 or +1 */
int balance(const struct node *n)
{
    return height(n->left) - height(n->right);
}
```

`update` is correct only if both children already store correct heights. Every function that changes links must therefore call it bottom-up, on lower nodes before higher ones. The rest of the chapter keeps to that order.

> [!DEEPER] Going deeper: storing the balance factor instead of the height
> Knuth's presentation in *The Art of Computer Programming* stores only the balance factor, which takes two bits. The updates then depend on case analysis: a rotation sets new balance factors from the old ones by a small table instead of recomputing heights. Storing the height is simpler to get right, and it costs little. By the count of the smallest AVL trees in the [height bound](#height-bound) section, a tree with fewer than $2^{64}$ nodes has height at most 91, so one byte would hold it.

<Quiz id="q1" />

## Rotations {#rotations}

A node with balance factor $+2$ has one subtree two levels taller than the other. To repair it, some nodes must move from the tall side to the short side, and the keys must stay in order. A rotation moves nodes in this way and keeps the order.

A **right rotation** at a node $y$ whose left child is $x$ lifts $x$ into $y$'s place. Node $y$ becomes the right child of $x$, and the subtree $T_2$ that was the right subtree of $x$ becomes the left subtree of $y$ (Figure 2). Every key in $T_2$ is larger than $x$, because it lay in the right subtree of $x$, and smaller than $y$, because it lay in the left subtree of $y$, so $T_2$ is a legal left subtree of $y$. The other subtrees keep their parents. A **left rotation** at $x$ is the mirror image and undoes the right rotation.

![Left: node y with left child x; x has subtrees T1 and T2, and y has the right subtree T3. An arrow labelled right points to the right side, where x is on top with T1 on its left and y on its right, and y holds T2 and T3. An arrow labelled left points back. Under both trees the in-order sequence reads T1, x, T2, y, T3.](figures/rotation.svg)

*Figure 2. A right rotation at y and the left rotation at x that undoes it. Only T2 changes its parent, and the in-order sequence stays the same.*

> [!THEOREM] Rotations keep the order
> A right or left rotation turns a binary search tree into a binary search tree with the same in-order sequence.

In-order, the tree on the left of Figure 2 lists $T_1$, then $x$, then $T_2$, then $y$, then $T_3$, and so does the tree on the right. By the theorem of the [BST chapter](/binary-search-trees#bst-property), a binary tree is a search tree exactly when its in-order sequence is increasing, so the rotated tree is a search tree too. The rest of the tree does not notice the rotation, apart from the one link that pointed to $y$ and must now point to $x$.

```c id="rotations"
/* y's left child x comes up; y goes down to the right */
struct node *rotate_right(struct node *y)
{
    struct node *x = y->left;
    struct node *t2 = x->right;
    y->left = t2;
    x->right = y;
    update(y);               /* y is now below x: fix y first */
    update(x);
    return x;
}

/* y's right child x comes up; y goes down to the left */
struct node *rotate_left(struct node *y)
{
    struct node *x = y->right;
    struct node *t2 = x->left;
    y->right = t2;
    x->left = y;
    update(y);
    update(x);
    return x;
}
```

Three links change. The function sets two of them, `y->left` and `x->right`, and returns `x`; the caller stores it in the link that pointed to `y`, the third change. Only $x$ and $y$ get new subtrees, so only their heights change, and $y$ is updated first because it now sits below $x$. A rotation takes constant time, whatever the sizes of the subtrees.

A rotation can change the height of the subtree. Suppose that in Figure 2 $T_1$ has height $h + 1$ while $T_2$ and $T_3$ have height $h$. Before the rotation, $x$ has height $h + 2$ and $y$ has height $h + 3$ with balance factor $+2$. Afterwards, $y$ holds $T_2$ and $T_3$ and has height $h + 1$, and $x$ holds $T_1$ and $y$ and has height $h + 2$. Both balance factors are 0, and the subtree became one level shorter, which is exactly the repair an unbalanced node needs.

<Quiz id="q2" />

## Four cases: LL, RR, LR and RL {#four-cases}

After an insertion or a deletion, a node $z$ on the changed path can end up with balance factor $+2$ or $-2$. Take $+2$, so the left subtree is too tall, and look at the left child $x$. Which rotation repairs $z$ depends on which subtree of $x$ is taller.

1. **LL**: $x$ has balance factor $+1$ or 0. The extra height is on the outside, in the left subtree of $x$. One right rotation at $z$ repairs it, exactly as in the height example above.
2. **LR**: $x$ has balance factor $-1$. The extra height is on the inside, in the right subtree of $x$, under its child $y$. A right rotation at $z$ alone would lift $x$ and give its tall right subtree to $z$ as a left subtree. Since $z$ is now the right child of $x$, the extra height ends up on the right side of $x$, and the tree leans the other way. Instead, a left rotation at $x$ first turns the zig-zag into a straight line, which is the LL shape, and a right rotation at $z$ follows. Node $y$ ends on top, with $x$ and $z$ as its children (Figure 3).

The cases with balance factor $-2$ are the mirror images: **RR** (the right child has $-1$ or 0) takes one left rotation, and **RL** (the right child has $+1$) takes a right rotation at the child and then a left rotation at $z$. The names give the two steps from $z$ toward the taller part. LL and RR are fixed by a **single rotation**, LR and RL by a **double rotation**.

![Top left: node z, too tall on the left, has left child x, and x has right child y; the subtrees are T1 under x, T2 and T3 under y, and T4 under z. Top right: after a left rotation at x, y is the left child of z and x is the left child of y. Bottom: after a right rotation at z, y is on top with x on its left holding T1 and T2, and z on its right holding T3 and T4. The in-order sequence is T1, x, T2, y, T3, z, T4 throughout.](figures/double-rotation.svg)

*Figure 3. The LR case. The first rotation straightens the zig-zag; the second lifts the middle key y to the top.*

The smallest examples have three keys. Inserting 10, 20 and 30 into an empty tree gives a chain to the right. Key 10 has balance factor $-2$ and its right child 20 has $-1$, the RR case, so one left rotation at 10 lifts 20 to the root with children 10 and 30. Inserting 30, 10 and 20 gives a zig-zag: 30 has $+2$ and its left child 10 has $-1$, the LR case. A single right rotation at 30 would give 10 on top with 30 as its right child and 20 under 30, a zig-zag leaning the other way. The double rotation brings 20 to the top instead.

One function handles all four cases:

```c id="rebalance"
/* make the subtree at n obey the AVL rule again; returns its root */
struct node *rebalance(struct node *n)
{
    update(n);
    int bf = balance(n);
    if (bf > 1) {                            /* too tall on the left */
        if (balance(n->left) < 0)            /* LR: straighten first */
            n->left = rotate_left(n->left);
        return rotate_right(n);              /* LL */
    }
    if (bf < -1) {                           /* too tall on the right */
        if (balance(n->right) > 0)           /* RL: straighten first */
            n->right = rotate_right(n->right);
        return rotate_left(n);               /* RR */
    }
    return n;
}
```

The test `balance(n->left) < 0` sends a child with balance factor 0 to the single rotation. That case never occurs after an insertion, but it does after a deletion, and there the double rotation would be wrong.

A larger example: the keys 60, 20, 80, 10, 40, 30 and 50, inserted as in a plain BST, give a root 60 whose left subtree has height 3 and whose right subtree has height 1. The root's balance factor is $+2$, and its left child 20 has $-1$ (10 on its left, the subtree of 40 on its right). This is the LR case. A left rotation at 20 lifts 40 above 20, and 30 moves from 40 to 20. A right rotation at 60 then lifts 40 to the root, and 50 moves from 40 to 60. The result has root 40, children 20 and 60, and leaves 10, 30, 50 and 80. The height drops from 4 to 3, and the in-order sequence is unchanged.

<StruxReplay input="verify/strux/avl-rotate-lr.json" label="Watch the LR double rotation in Strux" />

<Quiz id="q3" />

## Insertion {#insert}

An AVL insertion is the BST insertion followed by a repair on the way back up. Only the nodes on the path from the root to the new leaf get a new subtree, so only their heights can change, and only they can break the rule. The recursive insert of the BST chapter visits exactly these nodes as its calls return, so each call ends with `rebalance`:

```c id="insert"
/* insert key below n; returns the subtree's root, which a rotation may change */
struct node *insert(struct node *n, int key)
{
    if (n == NULL)
        return new_node(key);
    if (key < n->key)
        n->left = insert(n->left, key);
    else if (key > n->key)
        n->right = insert(n->right, key);
    else
        return n;            /* an equal key is already there: ignored */
    return rebalance(n);
}
```

A new node is a leaf of height 1. As in the BST chapter, an equal key is ignored. Strux's AVL insertion sends an equal key into the right subtree instead; all the examples here use distinct keys, so the two agree on them.

Now insert 27 into the top tree of Figure 1. The key is compared with 40, 20, 30 and 25 and becomes the right child of 25. On the way back up, 25 gets height 2 and balance factor $-1$, which is allowed. Key 30 gets height 3 and balance factor $+2$, and its left child 25 has $-1$: the LR case. A left rotation at 25 lifts 27, and a right rotation at 30 lifts 27 again, so 27 roots that subtree with children 25 and 30. Its height is 2, which is what the subtree of 30 had before the insertion. Key 20 therefore keeps height 3 and balance factor $-1$, the root keeps height 4 and $+1$, and the tree holds 9 keys in 4 levels.

<StruxReplay input="verify/strux/avl-insert-27.json" label="Watch 27 inserted and rebalanced in Strux" />

The example shows a general fact. Once the lowest unbalanced node is repaired, nothing above it needs repair.

> [!THEOREM] One rebalance per insertion
> After an insertion into an AVL tree, at most one node needs a rotation, single or double. That rotation gives its subtree the height the subtree had before the insertion.

Take the LL case. Let $z$ be the lowest node with balance factor $+2$, let $x$ be its left child, and let $T_3$ be its right subtree of height $h$. Before the insertion $x$ had height $h + 1$, and the insertion made it $h + 2$. Node $x$ itself is in balance, and its height grew, so its balance factor is not 0; in the LL case it is $+1$, which means its left subtree $T_1$ has height $h + 1$ and its right subtree $T_2$ height $h$. This is the situation computed in the [rotations section](#rotations): after the right rotation, $z$ has height $h + 1$, $x$ has height $h + 2$, and both are in balance. The subtree is back at height $h + 2$, its height before the insertion, so every ancestor sees the same heights as before and keeps its old, legal balance factor. In the LR case the new key lies under $y$, whose subtrees have heights $h$ and $h - 1$ in some order, or are both empty when $y$ is the new node. After the double rotation, $x$ and $z$ each have height $h + 1$ and $y$ has height $h + 2$, again the old height. The RR and RL cases are mirror images.

An insertion therefore walks one path down, does constant work per node on the way up, and performs at most two rotations. It costs $\Theta(\log n)$ time in the worst case, and the recursion uses $O(\log n)$ stack space. The code keeps calling `rebalance` above the repaired node, where it finds nothing to do. An iterative version can stop as soon as a node's height does not change.

> [!WARNING] A rotation must update the heights it changes
> If `rotate_right` and `rotate_left` move nodes without calling `update`, the two moved nodes keep their old heights, every balance factor computed from them is wrong, and the tree drifts out of shape while staying a valid BST. With such rotations, inserting the keys 1 to 10 in increasing order leaves a root whose true balance factor is $-2$ while the stored heights give $+1$. The tree has height 5, although a correct AVL tree of these 10 keys has height 4. The 11th insertion then takes the LR branch at a node whose left child has no right child, and the program follows a null pointer.

<details><summary>Full program</summary>

```c title="avl_stale.c"
#include <stdio.h>
#include <stdlib.h>

/* An AVL insert whose rotations forget to update the heights of the two nodes they move.
   insert() recomputes a node's height before it rotates, and never after. */

struct node {
    int key;
    int height;
    struct node *left;
    struct node *right;
};

int height(const struct node *n)
{
    return n == NULL ? 0 : n->height;
}

int max(int a, int b)
{
    return a > b ? a : b;
}

int balance(const struct node *n)
{
    return n == NULL ? 0 : height(n->left) - height(n->right);
}

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->height = 1;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct node *rotate_right(struct node *y)       /* no height updates */
{
    struct node *x = y->left;
    struct node *t2 = x->right;
    x->right = y;
    y->left = t2;
    return x;
}

struct node *rotate_left(struct node *x)        /* no height updates */
{
    struct node *y = x->right;
    struct node *t2 = y->left;
    y->left = x;
    x->right = t2;
    return y;
}

struct node *insert(struct node *n, int key)
{
    if (n == NULL)
        return new_node(key);
    if (key < n->key)
        n->left = insert(n->left, key);
    else if (key > n->key)
        n->right = insert(n->right, key);
    else
        return n;
    n->height = 1 + max(height(n->left), height(n->right));
    int bf = balance(n);
    if (bf > 1 && key < n->left->key)
        return rotate_right(n);
    if (bf < -1 && key > n->right->key)
        return rotate_left(n);
    if (bf > 1 && key > n->left->key) {
        n->left = rotate_left(n->left);
        return rotate_right(n);
    }
    if (bf < -1 && key < n->right->key) {
        n->right = rotate_right(n->right);
        return rotate_left(n);
    }
    return n;
}

/* the true height, counted from scratch */
int real_height(const struct node *n)
{
    return n == NULL ? 0 : 1 + max(real_height(n->left), real_height(n->right));
}

void print_preorder(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_preorder(t->left);
    print_preorder(t->right);
}

int main(void)
{
    struct node *root = NULL;
    for (int key = 1; key <= 10; key++) {
        root = insert(root, key);
        printf("after %2d: root %d stored height %d, true height %d,"
               " stored balance %+d, true balance %+d\n", key, root->key,
               root->height, real_height(root), balance(root),
               real_height(root->left) - real_height(root->right));
    }
    printf("preorder:");
    print_preorder(root);
    printf("\ninserting 11 ...\n");
    fflush(stdout);
    root = insert(root, 11);                 /* follows a null pointer */
    printf("still running\n");
    return 0;
}
```

The program stops with a crash after the last line; the operating system reports a segmentation fault.

```text output-of="avl_stale.c"
after  1: root 1 stored height 1, true height 1, stored balance +0, true balance +0
after  2: root 1 stored height 2, true height 2, stored balance -1, true balance -1
after  3: root 2 stored height 2, true height 2, stored balance +2, true balance +0
after  4: root 2 stored height 4, true height 3, stored balance +1, true balance -1
after  5: root 2 stored height 4, true height 3, stored balance +1, true balance -1
after  6: root 2 stored height 5, true height 4, stored balance -1, true balance -2
after  7: root 2 stored height 5, true height 4, stored balance -1, true balance -2
after  8: root 4 stored height 5, true height 4, stored balance +2, true balance -1
after  9: root 3 stored height 3, true height 5, stored balance -1, true balance -2
after 10: root 3 stored height 7, true height 5, stored balance +1, true balance -2
preorder: 3 2 1 6 4 5 8 7 9 10
inserting 11 ...
```

</details>

<Quiz id="q4" />

## Deletion {#delete}

An AVL deletion is the BST deletion followed by the same repair on the way back up. The node to remove is found, then removed in one of the three cases of the [BST chapter](/binary-search-trees#delete). A node with two children takes the key of its in-order successor, and the successor is deleted from the right subtree, so the recursion also passes through every node on the path down to the successor. Each of these calls ends with `rebalance`:

```c id="delete"
/* remove key from the subtree at n; returns the subtree's new root */
struct node *delete_key(struct node *n, int key)
{
    struct node *t;
    if (n == NULL)
        return NULL;                         /* key is not in the tree */
    if (key < n->key)
        n->left = delete_key(n->left, key);
    else if (key > n->key)
        n->right = delete_key(n->right, key);
    else if (n->left == NULL || n->right == NULL) {
        t = n->left != NULL ? n->left : n->right;
        free(n);                             /* no child or one child */
        return t;
    } else {                                 /* two children: successor */
        t = min_node(n->right);
        n->key = t->key;
        n->right = delete_key(n->right, t->key);
    }
    return rebalance(n);
}
```

The helper `min_node` follows left links to the smallest key, as in the BST chapter. Deletion differs from insertion in two ways.

1. **The taller child can have balance factor 0.** Suppose a deletion shortens the right subtree of $z$ to height $h$ while its left child $x$ has two subtrees of height $h + 1$. The single right rotation at $z$ repairs this: $z$ gets the right subtree of $x$ and the short subtree, so it has height $h + 2$ and balance factor $+1$, and $x$ gets height $h + 3$ and balance factor $-1$. A double rotation would split the left subtree of $x$ from its right subtree and can leave $x$ out of balance. This is why `rebalance` tests for a negative balance factor and treats 0 as the LL case.
2. **A repair can make its subtree shorter.** After an insertion, a rotation restores the height the subtree had before. After a deletion, the rotation leaves the subtree one level shorter than it was before the deletion, except in the single rotation with a balanced child just described. The parent of the subtree may then be out of balance in turn. In the worst case a deletion rotates at every level of the path, so it can make $\Theta(\log n)$ rotations.

Figure 4 shows a deletion that rotates at two levels. The tree holds the keys 45, 25, 70, 15, 40, 60, 90, 35, 65, 75, 95 and 85, inserted in that order, and has height 5. Deleting the leaf 15 leaves 25 with an empty left subtree and a right subtree of height 2, a balance factor of $-2$. Its right child 40 has $+1$, the RL case: a right rotation at 40 and a left rotation at 25 put 35 on top of that subtree, with children 25 and 40. The subtree now has height 2, one less than the subtree of 25 had, so the root 45 has a left subtree of height 2 and a right subtree of height 4. Its balance factor is $-2$, and its right child 70 has $-1$: the RR case. A left rotation at 45 makes 70 the root. The deletion made three rotations at two levels, and the tree has 11 keys and height 4.

![Three trees, top to bottom. Top: an AVL tree of height 5 with root 45. Its left child 25 has children 15 and 40, and 40 has a left child 35; its right child 70 has children 60 and 90, 60 has a right child 65, 90 has children 75 and 95, and 75 has a right child 85. The leaf 15, drawn dashed, is to be deleted. Middle: after the RL repair at 25, 35 has children 25 and 40, and the root 45 has balance factor −2. Bottom: after a left rotation at 45, 70 is the root with children 45 and 90; 45 has children 35 and 60. Every balance factor is between −1 and +1 and the height is 4.](figures/delete-two-levels.svg)

*Figure 4. Deleting 15. The repair at 25 shortens the left subtree of 45, which then needs a repair of its own.*

<StruxReplay input="verify/strux/avl-delete-two-levels.json" label="Watch 15 deleted with rotations at two levels in Strux" />

The 12 keys of this tree are as few as an AVL tree of height 5 can hold, a fact the next section explains. Such thin trees are where a deletion rotates at many levels. A deletion costs $\Theta(\log n)$ time in the worst case: one path down to the node, perhaps one more down to its successor, and constant work per node on the way back, including at most one rebalance per node.

<details><summary>Full program</summary>

```c title="avl.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    int height;              /* height of this subtree; a leaf has 1 */
    struct node *left;
    struct node *right;
};

/* the height of a subtree; an empty one has height 0 */
int height(const struct node *n)
{
    return n == NULL ? 0 : n->height;
}

/* recompute n's height from the heights of its children */
void update(struct node *n)
{
    int hl = height(n->left), hr = height(n->right);
    n->height = 1 + (hl > hr ? hl : hr);
}

/* left height minus right height: the AVL rule allows -1, 0 or +1 */
int balance(const struct node *n)
{
    return height(n->left) - height(n->right);
}

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->height = 1;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* y's left child x comes up; y goes down to the right */
struct node *rotate_right(struct node *y)
{
    struct node *x = y->left;
    struct node *t2 = x->right;
    y->left = t2;
    x->right = y;
    update(y);               /* y is now below x: fix y first */
    update(x);
    return x;
}

/* y's right child x comes up; y goes down to the left */
struct node *rotate_left(struct node *y)
{
    struct node *x = y->right;
    struct node *t2 = x->left;
    y->right = t2;
    x->left = y;
    update(y);
    update(x);
    return x;
}

/* make the subtree at n obey the AVL rule again; returns its root */
struct node *rebalance(struct node *n)
{
    update(n);
    int bf = balance(n);
    if (bf > 1) {                            /* too tall on the left */
        if (balance(n->left) < 0)            /* LR: straighten first */
            n->left = rotate_left(n->left);
        return rotate_right(n);              /* LL */
    }
    if (bf < -1) {                           /* too tall on the right */
        if (balance(n->right) > 0)           /* RL: straighten first */
            n->right = rotate_right(n->right);
        return rotate_left(n);               /* RR */
    }
    return n;
}

/* insert key below n; returns the subtree's root, which a rotation may change */
struct node *insert(struct node *n, int key)
{
    if (n == NULL)
        return new_node(key);
    if (key < n->key)
        n->left = insert(n->left, key);
    else if (key > n->key)
        n->right = insert(n->right, key);
    else
        return n;            /* an equal key is already there: ignored */
    return rebalance(n);
}

/* the node with the smallest key in a non-empty subtree */
struct node *min_node(struct node *n)
{
    while (n->left != NULL)
        n = n->left;
    return n;
}

/* remove key from the subtree at n; returns the subtree's new root */
struct node *delete_key(struct node *n, int key)
{
    struct node *t;
    if (n == NULL)
        return NULL;                         /* key is not in the tree */
    if (key < n->key)
        n->left = delete_key(n->left, key);
    else if (key > n->key)
        n->right = delete_key(n->right, key);
    else if (n->left == NULL || n->right == NULL) {
        t = n->left != NULL ? n->left : n->right;
        free(n);                             /* no child or one child */
        return t;
    } else {                                 /* two children: successor */
        t = min_node(n->right);
        n->key = t->key;
        n->right = delete_key(n->right, t->key);
    }
    return rebalance(n);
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

struct node *build(const int *keys, int n)
{
    struct node *root = NULL;
    for (int i = 0; i < n; i++)
        root = insert(root, keys[i]);
    return root;
}

void report(const char *what, struct node *root)
{
    printf("%s: height %d, preorder", what, height(root));
    print_preorder(root);
    printf("\n");
}

int main(void)
{
    int three[] = {10, 20, 30};
    int seven[] = {40, 20, 60, 10, 30, 50, 70, 25};
    int twelve[] = {45, 25, 70, 15, 40, 60, 90, 35, 65, 75, 95, 85};
    struct node *root;

    root = build(three, 3);
    report("insert 10, 20, 30", root);
    free_tree(root);

    root = build(seven, 8);
    report("before inserting 27", root);
    root = insert(root, 27);
    report("after inserting 27", root);
    free_tree(root);

    root = build(twelve, 12);
    report("before deleting 15", root);
    root = delete_key(root, 15);
    report("after deleting 15", root);
    free_tree(root);
    return 0;
}
```

```text output-of="avl.c"
insert 10, 20, 30: height 2, preorder 20 10 30
before inserting 27: height 4, preorder 40 20 10 30 25 60 50 70
after inserting 27: height 4, preorder 40 20 10 27 25 30 60 50 70
before deleting 15: height 5, preorder 45 25 15 40 35 70 60 65 90 75 85 95
after deleting 15: height 4, preorder 70 45 35 25 40 60 65 90 75 85 95
```

</details>

> [!STRUX] Practice in Strux
> - [Keeping trees balanced](strux:course/balanced) goes through rotations, AVL insertion and deletion in order, with a note on what to watch at each step.
> - [AVL insertion beside plain BST insertion](strux:compare/avl-insert,bst-insert) runs both on the same keys; type 10, 20, 30, 40, 50, 60, 70 and compare the heights at the end.
> - [Delete and rebalance](strux:topic/avl-delete) has presets for a leaf, a node with two children and a double rotation; predict the rotations before playing each one.

<Quiz id="q5" />

## How tall can an AVL tree be? {#height-bound}

The rule allows each node to lean by one level, and these small leans can add up along a path. To see how tall the tree can get, turn the question around: what is the smallest number of nodes $N(h)$ in an AVL tree of height $h$?

A tree of height $h$ has a root and, on one side, a subtree of height $h - 1$. The AVL rule forces the other subtree to have height at least $h - 2$. With as few nodes as possible, the subtrees are the smallest AVL trees of heights $h - 1$ and $h - 2$, so

$$
\begin{aligned}
N(h) &= 1 + N(h - 1) + N(h - 2),\\
N(0) &= 0, \quad N(1) = 1.
\end{aligned}
$$

The first values are 0, 1, 2, 4, 7, 12, 20, 33, 54, 88 and 143 for $h = 0$ to $10$. Figure 5 draws the smallest trees for heights 1 to 4. Each one is a root with the smallest tree one level shorter on its left and the smallest tree two levels shorter on its right.

![Top row: the smallest AVL trees of height 1 (one node), height 2 (two nodes, a root and a left child) and height 3 (four nodes: a root whose left subtree is the height-2 tree and whose right subtree is a single node). Bottom: the smallest tree of height 4 has seven nodes, a root with the height-3 tree on its left and the height-2 tree on its right. Each tree is labelled with its height h and its number of nodes N.](figures/minimal-trees.svg)

*Figure 5. The smallest AVL trees of heights 1 to 4. Each is built from the two before it.*

The numbers are the Fibonacci numbers $F(0) = 0$, $F(1) = 1$, $F(k) = F(k - 1) + F(k - 2)$ shifted by two places and reduced by one:

$$
N(h) = F(h + 2) - 1.
$$

The formula holds for $h = 0$ and $h = 1$, since $F(2) - 1 = 0$ and $F(3) - 1 = 1$. Adding 1 to both sides of the recurrence gives $N(h) + 1 = \bigl(N(h - 1) + 1\bigr) + \bigl(N(h - 2) + 1\bigr)$, the Fibonacci recurrence, so it holds for every $h$. These smallest trees are called Fibonacci trees.

Fibonacci numbers grow by a factor of the golden ratio $\varphi = (1 + \sqrt 5)/2 \approx 1.618$ per step. Precisely, $F(k) \ge \varphi^{k-2}$ for every $k \ge 1$. This holds for $k = 1$ and $k = 2$, and for larger $k$ the induction step uses $\varphi^2 = \varphi + 1$:

$$
\begin{aligned}
F(k) &\ge \varphi^{k-3} + \varphi^{k-4}\\
&= \varphi^{k-4}(\varphi + 1) = \varphi^{k-2}.
\end{aligned}
$$

An AVL tree with $n$ nodes and height $h$ has at least $N(h)$ nodes, so $n + 1 \ge F(h + 2) \ge \varphi^h$. Taking logarithms gives the bound.

> [!THEOREM] Height of an AVL tree
> An AVL tree with $n$ nodes has height
> $$
> \begin{aligned}
> h &\le \log_\varphi(n + 1)\\
> &\approx 1.4404 \log_2(n + 1).
> \end{aligned}
> $$

Since every binary tree with $n$ nodes has height at least $\lceil \log_2(n + 1) \rceil$, an AVL tree is never more than about 44% taller than the best possible tree, and search, insertion and deletion all cost $\Theta(\log n)$ in the worst case. Knuth's sharper form of the bound is $h < 1.4405 \log_2(n + 2) - 0.3277$.

For concrete sizes, use the table directly: the largest height for $n$ nodes is the largest $h$ with $N(h) \le n$. A tree with 12 nodes can have height 5, as in Figure 4, but not 6. For a million keys, $N(28) = 832{,}039$ and $N(29) = 1{,}346{,}268$, so the height is at most 28, against at least 20 for any binary tree and up to a million for a plain BST.

> [!DEEPER] Going deeper: where 1.4405 and 0.3277 come from
> Binet's formula gives $F(k) = (\varphi^k - \psi^k)/\sqrt 5$ with $\psi = (1 - \sqrt 5)/2$, and $|\psi^k/\sqrt 5| < 1/2$, so $F(k)$ is the integer nearest to $\varphi^k/\sqrt 5$. From $n + 1 \ge F(h + 2) > \varphi^{h+2}/\sqrt 5 - 1/2$,
>
> $$
> \begin{aligned}
> h + 2 &< \log_\varphi\bigl(\sqrt 5\,(n + 3/2)\bigr)\\
> &< \log_\varphi(n + 2) + \log_\varphi \sqrt 5.
> \end{aligned}
> $$
>
> Here $1/\log_2 \varphi \approx 1.4404$ turns $\log_\varphi$ into $\log_2$, and $\log_\varphi \sqrt 5 - 2 \approx -0.3277$. Knuth states the factor as 1.4405, rounded up from 1.44042 so that the inequality stays true. The bound is nearly tight because the Fibonacci trees reach it.

<Quiz id="q6" />

## Testing an implementation {#testing}

Mistakes in balanced-tree code are hard to see. A tree with stale heights or a wrong rotation case is still a valid binary search tree, so every search still succeeds, and only the cost grows. A good test runs many random operations and, after each one, compares the tree with a simple reference and checks the whole structure. The function below checks three things at once: the order of the keys (by the window of the [BST validation](/binary-search-trees#validate)), the AVL rule, and every stored height.

```c id="check"
/* height of a correct AVL subtree with keys in (lo, hi), or -1 if anything is wrong */
int check(const struct node *n, long lo, long hi)
{
    if (n == NULL)
        return 0;
    if (n->key <= lo || n->key >= hi)
        return -1;                           /* order broken */
    int hl = check(n->left, lo, n->key);
    int hr = check(n->right, n->key, hi);
    if (hl < 0 || hr < 0 || hl - hr > 1 || hr - hl > 1)
        return -1;                           /* AVL rule broken below */
    if (n->height != 1 + (hl > hr ? hl : hr))
        return -1;                           /* stored height is stale */
    return n->height;
}
```

The middle test alone, the height check without the order and the stored heights, is LeetCode 110 (Balanced Binary Tree), solved in [the tree problems chapter](/binary-tree-problems#balanced).

The full program below makes 100,000 random insertions and deletions of keys from 0 to 999. A Boolean array records which keys should be present. After every operation the program runs `check`, compares the node count with the array, compares the presence of the key just used, and checks that the height is within the bound of the previous section; every 1,000 operations it compares all 1,000 keys. It also counts rotations. All checks pass. Of the insertions, 10,234 needed a rotation and none needed more than 2, which is the one rebalance the theorem allows. Of the deletions, 5,855 needed rotations, and the most any one of them needed was 6. Finally the program inserts the keys 1 to 1,000 in increasing order, the input that builds a chain of height 1,000 in a plain BST, and the AVL tree ends with height 10, the smallest possible for 1,000 keys.

<details><summary>Full program</summary>

```c title="avl_test.c"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define KEYS 1000            /* keys are 0 .. KEYS - 1 */
#define OPS 100000

struct node {
    int key;
    int height;
    struct node *left;
    struct node *right;
};

static int rotations;        /* rotations since the counter was last cleared */

int height(const struct node *n)
{
    return n == NULL ? 0 : n->height;
}

void update(struct node *n)
{
    int hl = height(n->left), hr = height(n->right);
    n->height = 1 + (hl > hr ? hl : hr);
}

int balance(const struct node *n)
{
    return height(n->left) - height(n->right);
}

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->height = 1;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct node *rotate_right(struct node *y)
{
    struct node *x = y->left;
    y->left = x->right;
    x->right = y;
    update(y);
    update(x);
    rotations++;
    return x;
}

struct node *rotate_left(struct node *y)
{
    struct node *x = y->right;
    y->right = x->left;
    x->left = y;
    update(y);
    update(x);
    rotations++;
    return x;
}

struct node *rebalance(struct node *n)
{
    update(n);
    int bf = balance(n);
    if (bf > 1) {
        if (balance(n->left) < 0)
            n->left = rotate_left(n->left);
        return rotate_right(n);
    }
    if (bf < -1) {
        if (balance(n->right) > 0)
            n->right = rotate_right(n->right);
        return rotate_left(n);
    }
    return n;
}

struct node *insert(struct node *n, int key)
{
    if (n == NULL)
        return new_node(key);
    if (key < n->key)
        n->left = insert(n->left, key);
    else if (key > n->key)
        n->right = insert(n->right, key);
    else
        return n;
    return rebalance(n);
}

struct node *min_node(struct node *n)
{
    while (n->left != NULL)
        n = n->left;
    return n;
}

struct node *delete_key(struct node *n, int key)
{
    struct node *t;
    if (n == NULL)
        return NULL;
    if (key < n->key)
        n->left = delete_key(n->left, key);
    else if (key > n->key)
        n->right = delete_key(n->right, key);
    else if (n->left == NULL || n->right == NULL) {
        t = n->left != NULL ? n->left : n->right;
        free(n);
        return t;
    } else {
        t = min_node(n->right);
        n->key = t->key;
        n->right = delete_key(n->right, t->key);
    }
    return rebalance(n);
}

/* height of a correct AVL subtree with keys in (lo, hi), or -1 if anything is wrong */
int check(const struct node *n, long lo, long hi)
{
    if (n == NULL)
        return 0;
    if (n->key <= lo || n->key >= hi)
        return -1;                           /* order broken */
    int hl = check(n->left, lo, n->key);
    int hr = check(n->right, n->key, hi);
    if (hl < 0 || hr < 0 || hl - hr > 1 || hr - hl > 1)
        return -1;                           /* AVL rule broken below */
    if (n->height != 1 + (hl > hr ? hl : hr))
        return -1;                           /* stored height is stale */
    return n->height;
}

bool contains(const struct node *n, int key)
{
    while (n != NULL && n->key != key)
        n = key < n->key ? n->left : n->right;
    return n != NULL;
}

int count(const struct node *n)
{
    return n == NULL ? 0 : 1 + count(n->left) + count(n->right);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* the tallest an AVL tree with n nodes can be: the largest h with N(h) <= n */
int max_height(int n)
{
    int h = 1, a = 0, b = 1;                 /* a = N(h - 1), b = N(h) */
    if (n == 0)
        return 0;
    while (1 + b + a <= n) {
        int next = 1 + b + a;
        a = b;
        b = next;
        h++;
    }
    return h;
}

/* a small fixed-seed generator (xorshift64), so every run prints the same */
static uint64_t state = 88172645463325252u;

static uint64_t next_random(void)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

int main(void)
{
    static bool present[KEYS];               /* the reference: which keys are in */
    struct node *root = NULL;
    int size = 0, ins_rot = 0, del_rot = 0, ins_max = 0, del_max = 0;

    for (int op = 0; op < OPS; op++) {
        int key = (int)(next_random() % KEYS);
        bool add = next_random() % 2 == 0;
        rotations = 0;
        if (add) {
            root = insert(root, key);
            size += !present[key];
            present[key] = true;
        } else {
            root = delete_key(root, key);
            size -= present[key];
            present[key] = false;
        }
        if (add && rotations > 0)
            ins_rot++;
        if (!add && rotations > 0)
            del_rot++;
        if (add && rotations > ins_max)
            ins_max = rotations;
        if (!add && rotations > del_max)
            del_max = rotations;
        int h = check(root, -1, KEYS);
        if (h < 0 || count(root) != size || h > max_height(size)) {
            printf("operation %d (%s %d): check failed\n", op, add ? "insert" : "delete", key);
            return 1;
        }
        bool same = contains(root, key) == present[key];
        for (int k = 0; op % 1000 == 0 && k < KEYS; k++)
            same = same && contains(root, k) == present[k];
        if (!same) {
            printf("operation %d (%s %d): membership differs\n", op, add ? "insert" : "delete", key);
            return 1;
        }
    }
    printf("%d random operations on keys 0..%d: every check passed\n", OPS, KEYS - 1);
    printf("inserts that rotated: %d, most rotations in one insert: %d\n", ins_rot, ins_max);
    printf("deletes that rotated: %d, most rotations in one delete: %d\n", del_rot, del_max);
    printf("final tree: %d keys, height %d, at most %d allowed\n", size, height(root), max_height(size));
    free_tree(root);

    root = NULL;
    for (int key = 1; key <= KEYS; key++)
        root = insert(root, key);
    printf("keys 1..%d in increasing order: height %d\n", KEYS, height(root));
    free_tree(root);
    return 0;
}
```

```text output-of="avl_test.c"
100000 random operations on keys 0..999: every check passed
inserts that rotated: 10234, most rotations in one insert: 2
deletes that rotated: 5855, most rotations in one delete: 6
final tree: 493 keys, height 11, at most 12 allowed
keys 1..1000 in increasing order: height 10
```

</details>

## AVL trees or red-black trees? {#avl-vs-rb}

The other widely used balanced tree, the [red-black tree](/red-black-trees), keeps a looser shape. Its height is at most $2 \log_2(n + 1)$ and can come close to $2 \log_2 n$, against about $1.44 \log_2 n$ for an AVL tree. In return, a red-black deletion makes at most three rotations, while an AVL deletion can rotate at every level. On insertion the two are alike: each makes at most two rotations. Both guarantee $\Theta(\log n)$ worst-case time for search, insertion and deletion.

The difference matters at the margins. An AVL tree is shorter, so a search compares with fewer nodes, which suits data that is read far more often than it changes. A red-black tree restructures less on deletions, which suits a general-purpose library that cannot know its workload; Java's `TreeMap` is a red-black tree. The red-black chapter proves [its height bound](/red-black-trees#height-bound) and returns to this choice in [its own comparison](/red-black-trees#rb-vs-avl), with measured numbers for both trees. For data on disk, where [each node visited costs a block read](/b-trees#disk-blocks), both lose to the [B-trees](/b-trees), whose nodes hold many keys each.

<Quiz id="q7" />

## Classic interview questions {#interview}

AVL questions in interviews usually ask for a hand simulation of the four cases or for the height bound. Inserting 10, 20 and 30 into an empty tree, the most common one, is worked in [the four cases](#four-cases). The comparison with red-black trees in the previous section is the usual design question.

**Problem 1.** Insert the keys 1 to 7, in increasing order, into an empty AVL tree. Which rotations happen, and what is the final tree?

> [!SOLUTION] Show solution
>
> 1. Inserting 3 makes 1 have balance factor $-2$ with right child 2 at $-1$: the RR case. A left rotation at 1 gives root 2 with children 1 and 3.
> 2. Inserting 4 changes no balance factor beyond $\pm 1$. Inserting 5 makes 3 have $-2$ (RR), and a left rotation at 3 puts 4 above 3 and 5.
> 3. Inserting 6 makes the root 2 have $-2$: its left subtree has height 1 and its right subtree, rooted at 4, height 3. Key 4 has $-1$, so the case is RR, and a left rotation at 2 makes 4 the root. Key 2 keeps 1 and takes 3 as its right child.
> 4. Inserting 7 makes 5 have $-2$ (RR), and a left rotation at 5 puts 6 above 5 and 7.
> 5. Four single left rotations happen in total. The final tree is the perfect tree of height 3 with root 4, children 2 and 6, and leaves 1, 3, 5 and 7. A plain BST would have built a chain of height 7.

**Problem 2.** What is the largest possible height of an AVL tree with 20 nodes, and with 19 nodes? What is the smallest possible height of a binary tree with 20 nodes?

> [!SOLUTION] Show solution
>
> 1. The largest height for $n$ nodes is the largest $h$ with $N(h) \le n$. From the recurrence, $N(5) = 12$, $N(6) = 1 + 12 + 7 = 20$ and $N(7) = 1 + 20 + 12 = 33$.
> 2. For 20 nodes, $N(6) = 20 \le 20 < 33$, so the largest height is 6, reached by the Fibonacci tree of height 6.
> 3. For 19 nodes, $N(6) = 20 > 19$, so a tree of height 6 is impossible, and the largest height is 5.
> 4. The smallest height of any binary tree with 20 nodes is $\lceil \log_2 21 \rceil = 5$. An AVL tree of 20 nodes therefore has height 5 or 6.

**Problem 3 (LeetCode 1382, Balance a Binary Search Tree).** Given a BST that may be badly unbalanced, return a balanced BST with the same keys. How fast can it be done?

> [!SOLUTION] Show solution
>
> 1. An in-order walk copies the keys into an array in increasing order in $\Theta(n)$ time.
> 2. The [build from a sorted array](/binary-search-trees#from-sorted) makes the middle key the root and builds both halves the same way. It takes $\Theta(n)$ time and gives height $\lceil \log_2(n + 1) \rceil$, the minimum.
> 3. In that tree the two halves under every node differ in size by at most one, so their heights differ by at most one, and the result is also an AVL tree.
> 4. Inserting the keys one by one into an AVL tree would also give a balanced tree, but it costs $\Theta(n \log n)$. The whole method takes $\Theta(n)$ time and $\Theta(n)$ extra space for the array.

The next chapter, [red-black trees](/red-black-trees), reaches the same logarithmic guarantee with colours instead of heights. Its nodes carry a parent pointer, and its rotations must keep those pointers correct as well.
