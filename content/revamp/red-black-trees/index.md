---
title: "Red-Black Trees"
slug: "red-black-trees"
date: "2026-12-14"
updated: "2026-12-14"
description: "A red-black tree is a binary search tree that keeps one colour bit per node and five rules about the colours, which hold its height below 2 log2(n + 1). This chapter proves the bound and builds rotations with parent pointers, insertion and deletion with their fix-up cases in C."
tags: [data-structures, trees, red-black-tree, balanced-trees, rotations, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 31
teaches: [red-black-properties, black-height, rb-height-bound, nil-sentinel, rotations-with-parent-pointers, rb-insert-fixup-cases, rb-delete-fixup-cases, rb-vs-avl, two-three-four-correspondence, red-black-trees-in-libraries]
mentions: [bst-property, bst-insert, bst-delete-three-cases, inorder-successor-predecessor, single-rotation, rotations-preserve-inorder, avl-invariant, avl-height-bound-fibonacci-proof, avl-delete, height-depth-level, binary-tree-min-height, bst-cost-equals-height, validate-bst, multiway-search-tree, node-split, b-tree-delete-borrow-merge, hashmap-internals-and-treeification]
prerequisites: [binary-search-trees, avl-trees]
merged_from: []
---

The [AVL tree](/avl-trees) keeps a search tree short by storing a height in every node and rotating as soon as two sibling subtrees differ in height by two. A red-black tree keeps a looser shape with less information. Each node carries a colour, red or black, and five rules about the colours guarantee that no path from the root down is more than twice as long as any other. The looser shape makes updates cheaper: an insertion makes at most two rotations and a deletion at most three, while an AVL deletion may rotate at every level. This is the balanced tree inside Java's `TreeMap`, the common implementations of C++'s `std::map`, and the Linux kernel. Rudolf Bayer described the structure in 1972 as the symmetric binary B-tree, and Leo Guibas and Robert Sedgewick introduced the red and black colouring in 1978.

**Prerequisites:** [Binary search trees](/binary-search-trees) for search, insertion and deletion, and [AVL trees](/avl-trees#rotations) for rotations. As everywhere in this series, height counts nodes: an empty tree has height 0 and a single node has height 1.

## The five rules {#properties}

A red-black tree treats its empty child positions as nodes of their own: leaves called NIL that hold no key. With them, every node that holds a key has exactly two children.

> [!DEFINITION] Red-black tree
> A red-black tree is a binary search tree whose nodes are coloured so that
> 1. every node is red or black;
> 2. the root is black;
> 3. every leaf (NIL) is black;
> 4. a red node has two black children;
> 5. for every node, all paths from it down to a NIL leaf contain the same number of black nodes.

Rule 4 says that a red node never has a red parent or a red child, so red nodes are spread thin along every path. Rule 5 says that the black nodes alone are perfectly balanced. Together they limit how lopsided the tree can be. The shortest path from the root to a NIL can be all black, the longest can alternate black and red, and both contain the same number of black nodes, so the longest is at most about twice the shortest. The [next section](#height-bound) turns this into a bound on the height.

Figure 1 shows a red-black tree with seven keys and its eight NIL leaves. The red key 30 has the black children 20 and 40, and the red keys 10 and 60 have NIL children, so Rule 4 holds. Every path from the root to a NIL meets exactly two black nodes below the root. The path through 30, 20 and 10 meets 20 and the NIL under 10; the path through 70 meets 70 and the NIL to its right.

![A red-black tree drawn with its NIL leaves as small black squares. The root 50 is black. Its left child 30 is red and its right child 70 is black. 30 has the black children 20 and 40; 20 has a red left child 10; 70 has a red left child 60. A note under the tree reads bh(50) = 2, and a key says that a black square stands for a NIL leaf.](figures/rb-tree.svg)

*Figure 1. A red-black tree. Every red node has black children, and every path from the root meets two black nodes below it.*

In code, all the NIL leaves are one shared node, the **sentinel**. It is black, so a test such as `u->color == RED` works for a missing child without a separate test for a null pointer, and it also serves as the parent of the root. Strux's red-black topics use the same layout, and so does every program in this chapter:

```c id="node"
#define RED 0
#define BLACK 1

struct node {
    int key;
    int color;                       /* RED or BLACK */
    struct node *left;
    struct node *right;
    struct node *parent;
};

/* one black sentinel stands for every empty child and for the root's parent */
struct node sentinel = {0, BLACK, NULL, NULL, NULL};
struct node *NIL = &sentinel;
struct node *root = &sentinel;

struct node *new_node(int key, int color)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->color = color;
    n->left = n->right = n->parent = NIL;
    return n;
}
```

The tree is the global `root`, which points to the sentinel while the tree is empty. A new node starts with the sentinel in all three links. Compared with the AVL node, the colour replaces the height, and the parent pointer is new; the [rotations section](#rotations) explains why it is needed.

<Quiz id="q1" />

## Black height and the height bound {#height-bound}

Rule 5 gives every node a number that the height proof is built on.

> [!DEFINITION] Black height
> The black height $\mathrm{bh}(x)$ of a node $x$ is the number of black nodes on any path from $x$ down to a NIL leaf, counting the NIL and leaving $x$ itself out.

In Figure 1, $\mathrm{bh}(50) = 2$ and $\mathrm{bh}(30) = 2$, the nodes 10, 20, 40, 60 and 70 have black height 1, and a NIL has black height 0. The black height of the tree is that of its root. The bound on the height follows from two facts.

**A subtree whose root has black height $b$ holds at least $2^b - 1$ keys.** The proof is by induction on the height of the subtree. A NIL has black height 0 and holds $0 = 2^0 - 1$ keys. A node $x$ with $\mathrm{bh}(x) = b$ has two children, and each child has black height $b - 1$ if it is black and $b$ if it is red, so at least $b - 1$. By induction each child's subtree holds at least $2^{b-1} - 1$ keys, and the subtree of $x$ holds at least

$$
1 + 2\,(2^{b-1} - 1) = 2^b - 1.
$$

**The black height of the root is at least half the height of the tree.** Take a longest path, with $h$ nodes from the root down, followed by a NIL. Below the root it has $h - 1$ nodes and the NIL, $h$ positions in all. By Rule 4, each red node among them is followed by its black child, and the NIL at the end is black, so at most half of the $h$ positions are red. Hence $\mathrm{bh}(\text{root}) \ge h/2$.

Applied to the whole tree with $n$ keys, the two facts give

$$
\begin{aligned}
n &\ge 2^{h/2} - 1,\\
h &\le 2 \log_2(n + 1).
\end{aligned}
$$

> [!THEOREM] Height of a red-black tree
> A red-black tree with $n$ keys has height at most $2 \log_2(n + 1)$.

Search, insertion and deletion each follow one path from the root, so all three take $\Theta(\log n)$ time in the worst case. For a million keys the bound gives a height of at most 39. An AVL tree with as many keys has height at most 28, and no binary tree with a million keys has height below 20. Cormen, Leiserson, Rivest and Stein state the same bound in their textbook Introduction to Algorithms; they count the edges of a path down to the NIL leaves, which gives the same number as counting the nodes that hold keys.

> [!DEEPER] Going deeper: how tall a red-black tree really gets
> The bound is nearly tight. To find the tallest tree with $n$ keys, ask for the fewest keys $n_{\min}(h)$ in a red-black tree of height $h$. In such a tree one path alternates black and red, and every subtree hanging off it is as small as Rule 5 allows. A dynamic program over the colour, the black height and the height of each subtree gives
>
> $$
> \begin{aligned}
> n_{\min}(2k) &= 2^{k+1} - 2,\\
> n_{\min}(2k + 1) &= 3 \cdot 2^k - 2,
> \end{aligned}
> $$
>
> which is 1, 2, 4, 6, 10, 14, 22 and 30 for the heights 1 to 8. A red-black tree with 15 keys can therefore have height 6 but not 7, while the bound allows 8. For a million keys the true maximum is 37, against the bound of 39.

<Quiz id="q2" />

## Rotations with parent pointers {#rotations}

The fix-ups below repair the colours by recolouring nodes and by the same rotations that AVL trees use; [the AVL chapter](/avl-trees#rotations) shows why a rotation keeps the in-order sequence. Red-black code repairs the tree by walking up from the place of a change, so every node keeps a pointer to its parent, and a rotation must keep these pointers correct as well.

A left rotation at $x$ lifts its right child $y$. Three links change, and each change has a downward half and an upward half (Figure 2):

1. The left subtree $\beta$ of $y$ becomes the right subtree of $x$, and the parent of $\beta$ becomes $x$.
2. $y$ takes the place of $x$. The parent $p$ of $x$ now points down to $y$ (or the root pointer does, if $x$ was the root), and the parent of $y$ becomes $p$.
3. $x$ becomes the left child of $y$, and the parent of $x$ becomes $y$.

![Left: node x under its parent p, with a left subtree alpha and a right child y; y has the subtrees beta and gamma. An arrow labelled rotate_left(x) leads to the right picture: y under p, x as the left child of y holding alpha and beta, and gamma still under y. The three changed links carry the numbers 1 (beta under x), 2 (y under p) and 3 (x under y). A line at the bottom says that the in-order sequence is alpha, x, beta, y, gamma before and after.](figures/rotation.svg)

*Figure 2. A left rotation at x. Each numbered link change also sets one parent pointer.*

```c id="rotate"
/* x's right child y comes up; x goes down to the left */
void rotate_left(struct node *x)
{
    struct node *y = x->right;
    x->right = y->left;              /* 1: y's left subtree moves to x */
    if (y->left != NIL)
        y->left->parent = x;
    y->parent = x->parent;           /* 2: y takes x's place */
    if (x->parent == NIL)
        root = y;
    else if (x == x->parent->left)
        x->parent->left = y;
    else
        x->parent->right = y;
    y->left = x;                     /* 3: x goes below y */
    x->parent = y;
}
```

A right rotation is the mirror image, with `left` and `right` exchanged everywhere. A rotation takes constant time and changes no colour; the fix-ups set colours separately. The test `y->left != NIL` keeps the rotation from writing into the sentinel. That is more than tidiness: during a deletion the sentinel's parent field holds information the repair still needs, as the [delete fix-up](#delete-fixup) explains.

<Quiz id="q3" />

## Insertion {#insert}

A new key goes in as in a plain binary search tree, as a new leaf in place of a NIL, and the new node is red. A red node adds no black node to any path, so Rule 5 still holds. Only two rules can break. If the tree was empty, the new node is a red root, against Rule 2. If its parent is red, two red nodes touch, against Rule 4. The fix-up repairs both.

```c id="insert"
/* a search-tree insert of a red node, then the repair */
bool insert(int key)
{
    struct node *y = NIL;            /* trails one step behind x */
    struct node *x = root;
    while (x != NIL) {
        if (key == x->key)
            return false;            /* already there: ignored */
        y = x;
        x = key < x->key ? x->left : x->right;
    }
    struct node *z = new_node(key, RED);
    z->parent = y;
    if (y == NIL)
        root = z;                    /* the tree was empty */
    else if (key < y->key)
        y->left = z;
    else
        y->right = z;
    insert_fixup(z);
    return true;
}
```

As in the [BST chapter](/binary-search-trees), a key that is already present is ignored, and the function reports whether it inserted.

## The insert fix-up {#insert-fixup}

Call the new red node $z$ and suppose that its parent $p$ is red. Then $p$ is not the root, which is black, so $z$ has a grandparent $g$, and $g$ is black because the tree obeyed Rule 4 before $z$ arrived. The other child of $g$ is the **uncle** $u$ of $z$. It may be a NIL, which counts as black. The colour of the uncle decides what to do. The cases below take $p$ to be the left child of $g$; when it is the right child, everything is mirrored.

1. **Case 1: the uncle is red.** Colour $p$ and $u$ black and $g$ red. The black of $g$ has moved down to both its children, so every path through $g$ meets as many black nodes as before. Rule 4 now holds at $z$, but $g$ is red and its parent may be red too, so the repair continues with $z = g$, two levels higher.
2. **Case 2: the uncle is black and $z$ is an inner grandchild**, the right child of a left child. A left rotation at $p$ turns the zig-zag into a straight line. Now the old $p$ is a red left child of the red old $z$, which is Case 3 with the names of $z$ and $p$ exchanged.
3. **Case 3: the uncle is black and $z$ is an outer grandchild**, the left child of a left child. Colour $p$ black and $g$ red, and rotate right at $g$. Now $p$ stands black where $g$ stood, with the red children $z$ and $g$, and every path keeps its black count. The node above $p$ sees a black child, so the repair is complete.

![Three rows, each showing a small tree before and after one step. z is the new red node, p its red parent, g the black grandparent and u the uncle. Case 1, red uncle: after recolouring, g is red and p and u are black. Case 2, black uncle and z the right child of p: after a left rotation at p, z is the left child of g and p the left child of z. Case 3, black uncle and z the left child of p: after recolouring and a right rotation at g, the black p is on top with the red children z and g, and u hangs under g.](figures/insert-cases.svg)

*Figure 3. The three cases of the insert fix-up when the parent p is a left child.*

The loop runs while the parent of $z$ is red. If Case 1 carries $z$ up to the root, the root ends red, and the last line paints it black. Apart from the first insertion into an empty tree, that is the only way an insertion makes the black height of the tree grow.

```c id="insert-fixup"
void insert_fixup(struct node *z)
{
    while (z->parent->color == RED) {
        struct node *p = z->parent, *g = p->parent;
        struct node *u = p == g->left ? g->right : g->left;
        if (u->color == RED) {       /* Case 1: red uncle */
            p->color = BLACK;
            u->color = BLACK;
            g->color = RED;
            z = g;                   /* the problem moves up */
        } else if (p == g->left) {
            if (z == p->right) {     /* Case 2: inner grandchild */
                z = p;
                rotate_left(z);
                p = z->parent;
            }
            p->color = BLACK;        /* Case 3: outer grandchild */
            g->color = RED;
            rotate_right(g);
        } else {
            /* the mirror image: left and right swapped */
        }
    }
    root->color = BLACK;
}
```

Case 1 can repeat all the way up, but it only recolours. Case 2 and Case 3 each run at most once and end the loop, so an insertion makes at most two rotations. The walk down and the repair both follow one path, so an insertion takes $\Theta(\log n)$ time in the worst case.

Two examples show every case. The keys 50, 30, 70, 20, 40 and 60, inserted in this order, give the black root 50 with the black children 30 and 70, where 30 has the red children 20 and 40 and 70 has the red child 60. Inserting 10 makes it the left child of the red 20, and its uncle 40 is red: Case 1. Then 20 and 40 turn black, 30 turns red, and $z$ moves up to 30, whose parent 50 is black, so the loop stops. The result is the tree of Figure 1, reached without a rotation.

<StruxReplay input="verify/strux/rb-red-uncle.json" label="Watch 10 inserted with a red uncle in Strux" />

The keys 30, 20, 40 and 10 give the black root 30 with the black children 20 and 40, and 10 red under 20. Inserting 15 makes it the right child of the red 10, and its uncle, the right child of 20, is a NIL. This is Case 2: a left rotation at 10 lifts 15 above 10. Case 3 follows. It colours 15 black and 20 red and rotates right at 20, so 15 ends with the red children 10 and 20, after two rotations. Inserting 5 instead of 15 would give an outer grandchild, and Case 3 alone would lift 10 with a single rotation.

<StruxReplay input="verify/strux/rb-inner.json" label="Watch the inner case take two rotations in Strux" />

<Quiz id="q4" />

## Deletion {#delete}

Deletion starts as in the [BST chapter](/binary-search-trees#delete). A node with two children takes the key of its in-order successor, the smallest key in its right subtree, and the successor's node is removed instead; the successor has no left child. So the node that actually leaves the tree has at most one child that holds a key, and that child, or a NIL, moves into its place. The helper `transplant` makes this move and sets the parent pointer of the node that moves up, even when that node is the sentinel:

```c id="delete"
/* put the subtree v where the subtree u was */
void transplant(struct node *u, struct node *v)
{
    if (u->parent == NIL)
        root = v;
    else if (u == u->parent->left)
        u->parent->left = v;
    else
        u->parent->right = v;
    v->parent = u->parent;           /* even when v is NIL */
}

/* remove node z from the tree */
void delete_node(struct node *z)
{
    if (z->left != NIL && z->right != NIL) {
        struct node *s = minimum(z->right);
        z->key = s->key;             /* two children: copy the successor */
        z = s;                       /* and remove the successor's node */
    }
    struct node *x = z->left != NIL ? z->left : z->right;
    transplant(z, x);
    if (z->color == BLACK)           /* a black node left the tree */
        delete_fixup(x);
    free(z);
}
```

The helper `minimum` follows left links, as in the BST chapter. The colour of the node that left decides what happens next. If it was red, no path lost a black node and no two red nodes can meet, so the tree still obeys every rule. If it was black, every path through its old place is one black node short. Call $x$ the node that took its place. If $x$ is red, colouring it black restores every count. This covers a black node with one child, because by Rule 5 that child must be a red leaf. Otherwise $x$ is black, often the sentinel itself, and the fix-up must find a black node for the paths through $x$.

The fix-up starts at $x$ and needs the parent of $x$, which is why `transplant` writes the parent pointer even into the sentinel, and why a rotation must not overwrite it.

Strux, like Introduction to Algorithms, moves the successor's node into the deleted node's place instead of copying its key. The shapes and colours come out the same.

> [!DEEPER] Going deeper: copying the key or moving the node
> Copying the successor's key into another node is short, but it changes which key a node holds. Code that keeps a pointer to the successor's node, such as an iterator in C++ or a structure that contains the node, would then find another key or freed memory. `std::map` promises that erasing one element leaves iterators to the other elements valid, and the Linux kernel embeds its tree nodes inside other structures, so both relink the successor's node into the deleted node's place. Java's `TreeMap` copies the successor's key and value, as the code of this chapter does.

## The delete fix-up {#delete-fixup}

Think of $x$ as carrying an extra black: counting $x$ twice would make every path count right again. The fix-up moves this extra black up the tree until a red node can absorb it or a rotation can hand it to the other side. A red node that receives it simply turns black, and the root can drop it, since every path then loses one black node together. Otherwise $x$ is "doubly black", and the work depends on its sibling $w$. The sibling holds a key: before the deletion, paths through $w$ met as many black nodes as paths through the black node that left, so there is more than a NIL below the parent on that side. The cases below take $x$ to be a left child, and the other side is mirrored (Figure 4).

1. **Case 1: $w$ is red.** Its children are then black. Colour $w$ black and the parent red, and rotate left at the parent. No path changes its black count, and $x$ now has a black sibling, one of $w$'s old children. Case 2, Case 3 or Case 4 follows.
2. **Case 2: $w$ is black and both its children are black.** Colour $w$ red. The paths on $w$'s side lose one black node too, so both sides of the parent are equally short, and the extra black moves up: the parent becomes the new $x$. If the parent is red, the loop ends and the parent turns black.
3. **Case 3: $w$ is black, its near child (the one closer to $x$) is red and its far child is black.** Exchange the colours of $w$ and its near child and rotate right at $w$. The near child becomes the new sibling, a black node with a red far child, which is Case 4.
4. **Case 4: $w$ is black and its far child is red.** Give $w$ the parent's colour, colour the parent and the far child black, and rotate left at the parent. The parent, now black, sits above $x$ and supplies the missing black node, while the paths on $w$'s side keep their count through the far child, now black. The extra black is gone and the loop ends.

![Four rows, each a small tree before and after one step. x carries the extra black, drawn as a double ring; p is its parent, w its sibling, n the near nephew and f the far nephew, and white nodes may have either colour. Case 1, red sibling: after a left rotation at p, the black w is on top and the red p holds x and n. Case 2, black sibling with black children: w turns red and the double ring moves to p. Case 3, near nephew red: after a right rotation at w, the black n is the sibling of x, with w red below it and f below w. Case 4, far nephew red: after a left rotation at p, w is on top with p and f black, and x has no double ring.](figures/delete-cases.svg)

*Figure 4. The four cases of the delete fix-up when x is a left child.*

Case 1 and Case 2 are the first part of the code:

```c id="delete-fixup"
void delete_fixup(struct node *x)
{
    while (x != root && x->color == BLACK) {
        if (x == x->parent->left) {
            struct node *w = x->parent->right;       /* the sibling */
            if (w->color == RED) {                   /* Case 1 */
                w->color = BLACK;
                x->parent->color = RED;
                rotate_left(x->parent);
                w = x->parent->right;
            }
            if (w->left->color == BLACK && w->right->color == BLACK) {
                w->color = RED;                      /* Case 2 */
                x = x->parent;
            } else {
                /* cases 3 and 4: w has a red child */
            }
        } else {
            /* the mirror image: left and right swapped */
        }
    }
    x->color = BLACK;
}
```

Case 3 and Case 4 fill the empty branch:

```c id="cases-3-4"
                if (w->right->color == BLACK) {      /* Case 3 */
                    w->left->color = BLACK;
                    w->color = RED;
                    rotate_right(w);
                    w = x->parent->right;
                }
                w->color = x->parent->color;         /* Case 4 */
                x->parent->color = BLACK;
                w->right->color = BLACK;
                rotate_left(x->parent);
                x = root;                            /* done */
```

Setting `x = root` ends the loop, and the last line keeps the root black. Case 2 can repeat up the tree, but it only recolours. Case 1 makes the parent red, so a Case 2 right after it ends the loop at once; otherwise Case 3 or Case 4 follows. Case 3 leads to Case 4, and Case 4 ends the loop. A deletion therefore makes at most three rotations, one each in Case 1, Case 3 and Case 4, and takes $\Theta(\log n)$ time in the worst case.

Case 3 shows why the rotations test for the sentinel. Deleting 10 from the tree built from 20, 10, 30 and 25 leaves $x$ as the sentinel with parent 20. The sibling 30 is black with the red near child 25, so Case 3 rotates right at 30, which moves a NIL to the left of 30. Without the test in the rotation, the sentinel's parent would become 30, and Case 4 would then treat 30 as the parent of $x$.

For an example of Case 1 and Case 2, the keys 90, 85, 20, 30, 60 and 10, inserted in this order, give the black root 85 with the red left child 30 and the black right child 90. Key 30 has the black children 20 and 60, and 20 has the red child 10. Deleting the black leaf 90 leaves $x$ as the NIL to the right of 85, so the mirrored cases apply. The sibling 30 is red. Case 1 colours 30 black and 85 red and rotates right at 85, which makes 30 the root. The new sibling of $x$ is 60, black with two NIL children, so Case 2 colours 60 red and moves the extra black up to 85. Key 85 is red, so the loop ends and 85 turns black. The tree now has the root 30 with the children 20 and 85, the red 10 under 20 and the red 60 under 85, and every path from the root again meets two black nodes below it.

<StruxReplay input="verify/strux/rb-delete-case1-2.json" label="Watch 90 deleted with cases 1 and 2 in Strux" />

<details><summary>Full program</summary>

The whole tree, with both mirror halves, run on the examples of this chapter and of the interview problems. Each line prints the height and the keys in preorder with their colours.

```c title="rb.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define RED 0
#define BLACK 1

struct node {
    int key;
    int color;                       /* RED or BLACK */
    struct node *left;
    struct node *right;
    struct node *parent;
};

/* one black sentinel stands for every empty child and for the root's parent */
struct node sentinel = {0, BLACK, NULL, NULL, NULL};
struct node *NIL = &sentinel;
struct node *root = &sentinel;

struct node *new_node(int key, int color)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->color = color;
    n->left = n->right = n->parent = NIL;
    return n;
}

/* x's right child y comes up; x goes down to the left */
void rotate_left(struct node *x)
{
    struct node *y = x->right;
    x->right = y->left;              /* 1: y's left subtree moves to x */
    if (y->left != NIL)
        y->left->parent = x;
    y->parent = x->parent;           /* 2: y takes x's place */
    if (x->parent == NIL)
        root = y;
    else if (x == x->parent->left)
        x->parent->left = y;
    else
        x->parent->right = y;
    y->left = x;                     /* 3: x goes below y */
    x->parent = y;
}

/* x's left child y comes up; x goes down to the right */
void rotate_right(struct node *x)
{
    struct node *y = x->left;
    x->left = y->right;
    if (y->right != NIL)
        y->right->parent = x;
    y->parent = x->parent;
    if (x->parent == NIL)
        root = y;
    else if (x == x->parent->right)
        x->parent->right = y;
    else
        x->parent->left = y;
    y->right = x;
    x->parent = y;
}

void insert_fixup(struct node *z);

/* a search-tree insert of a red node, then the repair */
bool insert(int key)
{
    struct node *y = NIL;            /* trails one step behind x */
    struct node *x = root;
    while (x != NIL) {
        if (key == x->key)
            return false;            /* already there: ignored */
        y = x;
        x = key < x->key ? x->left : x->right;
    }
    struct node *z = new_node(key, RED);
    z->parent = y;
    if (y == NIL)
        root = z;                    /* the tree was empty */
    else if (key < y->key)
        y->left = z;
    else
        y->right = z;
    insert_fixup(z);
    return true;
}

/* z is red; while its parent is red too, repair and move up */
void insert_fixup(struct node *z)
{
    while (z->parent->color == RED) {
        struct node *p = z->parent, *g = p->parent;
        struct node *u = p == g->left ? g->right : g->left;
        if (u->color == RED) {       /* Case 1: red uncle */
            p->color = BLACK;
            u->color = BLACK;
            g->color = RED;
            z = g;                   /* the problem moves up */
        } else if (p == g->left) {
            if (z == p->right) {     /* Case 2: inner grandchild */
                z = p;
                rotate_left(z);
                p = z->parent;
            }
            p->color = BLACK;        /* Case 3: outer grandchild */
            g->color = RED;
            rotate_right(g);
        } else {
            /* the mirror image: left and right swapped */
            if (z == p->left) {
                z = p;
                rotate_right(z);
                p = z->parent;
            }
            p->color = BLACK;
            g->color = RED;
            rotate_left(g);
        }
    }
    root->color = BLACK;
}

struct node *minimum(struct node *n)
{
    while (n->left != NIL)
        n = n->left;
    return n;
}

void delete_fixup(struct node *x);

/* put the subtree v where the subtree u was */
void transplant(struct node *u, struct node *v)
{
    if (u->parent == NIL)
        root = v;
    else if (u == u->parent->left)
        u->parent->left = v;
    else
        u->parent->right = v;
    v->parent = u->parent;           /* even when v is NIL */
}

/* remove node z from the tree */
void delete_node(struct node *z)
{
    if (z->left != NIL && z->right != NIL) {
        struct node *s = minimum(z->right);
        z->key = s->key;             /* two children: copy the successor */
        z = s;                       /* and remove the successor's node */
    }
    struct node *x = z->left != NIL ? z->left : z->right;
    transplant(z, x);
    if (z->color == BLACK)           /* a black node left the tree */
        delete_fixup(x);
    free(z);
}

/* x carries an extra black: move it up, or remove it */
void delete_fixup(struct node *x)
{
    while (x != root && x->color == BLACK) {
        if (x == x->parent->left) {
            struct node *w = x->parent->right;       /* the sibling */
            if (w->color == RED) {                   /* Case 1 */
                w->color = BLACK;
                x->parent->color = RED;
                rotate_left(x->parent);
                w = x->parent->right;
            }
            if (w->left->color == BLACK && w->right->color == BLACK) {
                w->color = RED;                      /* Case 2 */
                x = x->parent;
            } else {
                /* cases 3 and 4: w has a red child */
                if (w->right->color == BLACK) {      /* Case 3 */
                    w->left->color = BLACK;
                    w->color = RED;
                    rotate_right(w);
                    w = x->parent->right;
                }
                w->color = x->parent->color;         /* Case 4 */
                x->parent->color = BLACK;
                w->right->color = BLACK;
                rotate_left(x->parent);
                x = root;                            /* done */
            }
        } else {
            /* the mirror image: left and right swapped */
            struct node *w = x->parent->left;
            if (w->color == RED) {
                w->color = BLACK;
                x->parent->color = RED;
                rotate_right(x->parent);
                w = x->parent->left;
            }
            if (w->right->color == BLACK && w->left->color == BLACK) {
                w->color = RED;
                x = x->parent;
            } else {
                if (w->left->color == BLACK) {
                    w->right->color = BLACK;
                    w->color = RED;
                    rotate_left(w);
                    w = x->parent->left;
                }
                w->color = x->parent->color;
                x->parent->color = BLACK;
                w->left->color = BLACK;
                rotate_right(x->parent);
                x = root;
            }
        }
    }
    x->color = BLACK;
}

struct node *find(int key)
{
    struct node *n = root;
    while (n != NIL && n->key != key)
        n = key < n->key ? n->left : n->right;
    return n;
}

int height(const struct node *n)
{
    if (n == NIL)
        return 0;
    int hl = height(n->left), hr = height(n->right);
    return 1 + (hl > hr ? hl : hr);
}

void print_preorder(const struct node *n)
{
    if (n == NIL)
        return;
    printf(" %d%c", n->key, n->color == RED ? 'R' : 'B');
    print_preorder(n->left);
    print_preorder(n->right);
}

void free_tree(struct node *n)
{
    if (n == NIL)
        return;
    free_tree(n->left);
    free_tree(n->right);
    free(n);
}

void build(const int *keys, int n)
{
    free_tree(root);
    root = NIL;
    for (int i = 0; i < n; i++)
        insert(keys[i]);
}

void show(const char *what)
{
    printf("%-14s height %d:", what, height(root));
    print_preorder(root);
    printf("\n");
}

int main(void)
{
    int a[] = {50, 30, 70, 20, 40, 60};
    int b[] = {30, 20, 40, 10};
    int c[] = {90, 70, 80, 65, 55, 20, 5};
    int d[] = {90, 85, 20, 30, 60, 10};
    int e[] = {20, 10, 30, 25};
    int f[] = {1, 2, 3, 4, 5, 6};

    build(a, 6);
    show("built");
    insert(10);
    show("insert 10");

    build(b, 4);
    show("built");
    insert(5);
    show("insert 5");
    build(b, 4);
    insert(15);
    show("insert 15");

    build(c, 7);
    show("built");
    insert(45);
    show("insert 45");

    build(d, 6);
    show("built");
    delete_node(find(90));
    show("delete 90");

    build(e, 4);
    show("built");
    delete_node(find(10));
    show("delete 10");

    build(f, 6);
    show("insert 1..6");
    delete_node(find(2));
    show("delete 2");
    free_tree(root);
    return 0;
}
```

```text output-of="rb.c"
built          height 3: 50B 30B 20R 40R 70B 60R
insert 10      height 4: 50B 30R 20B 10R 40B 70B 60R
built          height 3: 30B 20B 10R 40B
insert 5       height 3: 30B 10B 5R 20R 40B
insert 15      height 3: 30B 15B 10R 20R 40B
built          height 4: 80B 65R 20B 5R 55R 70B 90B
insert 45      height 4: 65B 20R 5B 55B 45R 80R 70B 90B
built          height 4: 85B 30R 20B 10R 60B 90B
delete 90      height 3: 30B 20B 10R 85B 60R
built          height 3: 20B 10B 30B 25R
delete 10      height 2: 25B 20B 30B
insert 1..6    height 4: 2B 1B 4R 3B 5B 6R
delete 2       height 3: 3B 1B 5R 4B 6B
```

</details>

> [!STRUX] Practice in Strux
> - [Rotations with parent pointers](strux:topic/rb-rotate) numbers every pointer a rotation writes; play the preset in which β is NIL and watch which write is skipped.
> - [Red-black insertion beside AVL insertion](strux:compare/rb-insert,avl-insert) runs both trees on the same keys; type the keys 1 to 8 in increasing order and compare the rotations and the final heights.
> - [Red-black deletion beside AVL deletion](strux:compare/rb-delete,avl-delete) deletes the same key from both trees; predict the cases before each run.

<Quiz id="q5" />

<Quiz id="q6" />

## Testing an implementation {#testing}

As with AVL trees, a wrong colour or a stale parent pointer usually leaves a valid search tree behind, so every lookup still succeeds and the mistake goes unnoticed until the tree degrades or a later repair follows a bad pointer. A good test checks every rule after every operation. The function below returns the number of black nodes on each path from `n` down, the NIL not counted, or $-1$ if anything is wrong: the order of the keys, the parent pointers of the children, Rule 4, or Rule 5 through unequal counts on the two sides.

```c id="check"
/* black nodes on every path from n down (NIL not counted), or -1 if broken */
int check(const struct node *n, long lo, long hi)
{
    if (n == NIL)
        return 0;
    if (n->key <= lo || n->key >= hi)
        return -1;                               /* order broken */
    if ((n->left != NIL && n->left->parent != n) ||
        (n->right != NIL && n->right->parent != n))
        return -1;                               /* parent pointer wrong */
    if (n->color == RED && (n->left->color == RED || n->right->color == RED))
        return -1;                               /* red node, red child */
    int bl = check(n->left, lo, n->key);
    int br = check(n->right, n->key, hi);
    if (bl < 0 || br < 0 || bl != br)
        return -1;                               /* black counts differ */
    return bl + (n->color == BLACK);
}
```

For a black root the count it returns is the black height of the tree. The full program below makes 100,000 random update attempts on keys from 0 to 999, skipping the insertion of a key that is present and the deletion of a key that is absent. After every update it calls `check`, tests that the root and the sentinel are black and that the root's parent is the sentinel, compares the number of keys and the presence of the key just used with a Boolean array, and checks the height against $2 \log_2(n + 1)$. It also counts rotations and actual colour changes.

All checks pass. Of 25,141 insertions, 7,486 made a rotation and none made more than 2. Of 24,648 deletions, 6,165 made a rotation and none made more than 3. An update changed 1.29 colours on average and 16 at most. The final tree holds 493 keys with height 11, where the bound allows 17.9. Inserting the keys 1 to 1,000 in increasing order gives height 17, which is the largest height any red-black tree with 1,000 keys can have.

<details><summary>Full program</summary>

```c title="rb_test.c"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define KEYS 1000            /* keys are 0 .. KEYS - 1 */
#define OPS 100000

#define RED 0
#define BLACK 1

struct node {
    int key;
    int color;                       /* RED or BLACK */
    struct node *left;
    struct node *right;
    struct node *parent;
};

/* one black sentinel stands for every empty child and for the root's parent */
struct node sentinel = {0, BLACK, NULL, NULL, NULL};
struct node *NIL = &sentinel;
struct node *root = &sentinel;

static long rotations, recolours;   /* counted since last cleared */

/* set a colour, counting real changes */
static void paint(struct node *n, int color)
{
    recolours += n->color != color;
    n->color = color;
}

struct node *new_node(int key, int color)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->color = color;
    n->left = n->right = n->parent = NIL;
    return n;
}

/* x's right child y comes up; x goes down to the left */
void rotate_left(struct node *x)
{
    struct node *y = x->right;
    rotations++;
    x->right = y->left;              /* 1: y's left subtree moves to x */
    if (y->left != NIL)
        y->left->parent = x;
    y->parent = x->parent;           /* 2: y takes x's place */
    if (x->parent == NIL)
        root = y;
    else if (x == x->parent->left)
        x->parent->left = y;
    else
        x->parent->right = y;
    y->left = x;                     /* 3: x goes below y */
    x->parent = y;
}

/* x's left child y comes up; x goes down to the right */
void rotate_right(struct node *x)
{
    struct node *y = x->left;
    rotations++;
    x->left = y->right;
    if (y->right != NIL)
        y->right->parent = x;
    y->parent = x->parent;
    if (x->parent == NIL)
        root = y;
    else if (x == x->parent->right)
        x->parent->right = y;
    else
        x->parent->left = y;
    y->right = x;
    x->parent = y;
}

void insert_fixup(struct node *z);

/* a search-tree insert of a red node, then the repair */
bool insert(int key)
{
    struct node *y = NIL;            /* trails one step behind x */
    struct node *x = root;
    while (x != NIL) {
        if (key == x->key)
            return false;            /* already there: ignored */
        y = x;
        x = key < x->key ? x->left : x->right;
    }
    struct node *z = new_node(key, RED);
    z->parent = y;
    if (y == NIL)
        root = z;                    /* the tree was empty */
    else if (key < y->key)
        y->left = z;
    else
        y->right = z;
    insert_fixup(z);
    return true;
}

/* z is red; while its parent is red too, repair and move up */
void insert_fixup(struct node *z)
{
    while (z->parent->color == RED) {
        struct node *p = z->parent, *g = p->parent;
        struct node *u = p == g->left ? g->right : g->left;
        if (u->color == RED) {       /* Case 1: red uncle */
            paint(p, BLACK);
            paint(u, BLACK);
            paint(g, RED);
            z = g;                   /* the problem moves up */
        } else if (p == g->left) {
            if (z == p->right) {     /* Case 2: inner grandchild */
                z = p;
                rotate_left(z);
                p = z->parent;
            }
            paint(p, BLACK);        /* Case 3: outer grandchild */
            paint(g, RED);
            rotate_right(g);
        } else {
            /* the mirror image: left and right swapped */
            if (z == p->left) {
                z = p;
                rotate_right(z);
                p = z->parent;
            }
            paint(p, BLACK);
            paint(g, RED);
            rotate_left(g);
        }
    }
    paint(root, BLACK);
}

struct node *minimum(struct node *n)
{
    while (n->left != NIL)
        n = n->left;
    return n;
}

void delete_fixup(struct node *x);

/* put the subtree v where the subtree u was */
void transplant(struct node *u, struct node *v)
{
    if (u->parent == NIL)
        root = v;
    else if (u == u->parent->left)
        u->parent->left = v;
    else
        u->parent->right = v;
    v->parent = u->parent;           /* even when v is NIL */
}

/* remove node z from the tree */
void delete_node(struct node *z)
{
    if (z->left != NIL && z->right != NIL) {
        struct node *s = minimum(z->right);
        z->key = s->key;             /* two children: copy the successor */
        z = s;                       /* and remove the successor's node */
    }
    struct node *x = z->left != NIL ? z->left : z->right;
    transplant(z, x);
    if (z->color == BLACK)           /* a black node left the tree */
        delete_fixup(x);
    free(z);
}

/* x carries an extra black: move it up, or remove it */
void delete_fixup(struct node *x)
{
    while (x != root && x->color == BLACK) {
        if (x == x->parent->left) {
            struct node *w = x->parent->right;       /* the sibling */
            if (w->color == RED) {                   /* Case 1 */
                paint(w, BLACK);
                paint(x->parent, RED);
                rotate_left(x->parent);
                w = x->parent->right;
            }
            if (w->left->color == BLACK && w->right->color == BLACK) {
                paint(w, RED);                      /* Case 2 */
                x = x->parent;
            } else {
                /* cases 3 and 4: w has a red child */
                if (w->right->color == BLACK) {      /* Case 3 */
                    paint(w->left, BLACK);
                    paint(w, RED);
                    rotate_right(w);
                    w = x->parent->right;
                }
                paint(w, x->parent->color);         /* Case 4 */
                paint(x->parent, BLACK);
                paint(w->right, BLACK);
                rotate_left(x->parent);
                x = root;                            /* done */
            }
        } else {
            /* the mirror image: left and right swapped */
            struct node *w = x->parent->left;
            if (w->color == RED) {
                paint(w, BLACK);
                paint(x->parent, RED);
                rotate_right(x->parent);
                w = x->parent->left;
            }
            if (w->right->color == BLACK && w->left->color == BLACK) {
                paint(w, RED);
                x = x->parent;
            } else {
                if (w->left->color == BLACK) {
                    paint(w->right, BLACK);
                    paint(w, RED);
                    rotate_left(w);
                    w = x->parent->left;
                }
                paint(w, x->parent->color);
                paint(x->parent, BLACK);
                paint(w->left, BLACK);
                rotate_right(x->parent);
                x = root;
            }
        }
    }
    paint(x, BLACK);
}

struct node *find(int key)
{
    struct node *n = root;
    while (n != NIL && n->key != key)
        n = key < n->key ? n->left : n->right;
    return n;
}

/* black nodes on every path from n down (NIL not counted), or -1 if broken */
int check(const struct node *n, long lo, long hi)
{
    if (n == NIL)
        return 0;
    if (n->key <= lo || n->key >= hi)
        return -1;                               /* order broken */
    if ((n->left != NIL && n->left->parent != n) ||
        (n->right != NIL && n->right->parent != n))
        return -1;                               /* parent pointer wrong */
    if (n->color == RED && (n->left->color == RED || n->right->color == RED))
        return -1;                               /* red node, red child */
    int bl = check(n->left, lo, n->key);
    int br = check(n->right, n->key, hi);
    if (bl < 0 || br < 0 || bl != br)
        return -1;                               /* black counts differ */
    return bl + (n->color == BLACK);
}

bool contains(int key)
{
    return find(key) != NIL;
}

int count(const struct node *n)
{
    return n == NIL ? 0 : 1 + count(n->left) + count(n->right);
}

int height(const struct node *n)
{
    if (n == NIL)
        return 0;
    int hl = height(n->left), hr = height(n->right);
    return 1 + (hl > hr ? hl : hr);
}

void free_tree(struct node *n)
{
    if (n == NIL)
        return;
    free_tree(n->left);
    free_tree(n->right);
    free(n);
}

/* the whole tree is a correct red-black tree holding size keys */
bool valid(int size)
{
    return check(root, -1, KEYS) >= 0 && root->color == BLACK &&
           root->parent == NIL && NIL->color == BLACK && count(root) == size &&
           height(root) <= 2 * log2(size + 1.0);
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
    int size = 0, ins = 0, del = 0, ins_rot = 0, del_rot = 0;
    long ins_max = 0, del_max = 0, paint_max = 0, paint_sum = 0, ops = 0;

    for (int op = 0; op < OPS; op++) {
        int key = (int)(next_random() % KEYS);
        bool add = next_random() % 2 == 0;
        rotations = recolours = 0;
        if (add && !present[key]) {
            insert(key);
            present[key] = true;
            size++, ins++;
            ins_rot += rotations > 0;
            ins_max = rotations > ins_max ? rotations : ins_max;
        } else if (!add && present[key]) {
            delete_node(find(key));
            present[key] = false;
            size--, del++;
            del_rot += rotations > 0;
            del_max = rotations > del_max ? rotations : del_max;
        } else {
            continue;                        /* nothing to insert or delete */
        }
        ops++;
        paint_sum += recolours;
        paint_max = recolours > paint_max ? recolours : paint_max;
        bool same = contains(key) == present[key];
        for (int k = 0; op % 1000 == 0 && k < KEYS; k++)
            same = same && contains(k) == present[k];
        if (!valid(size) || !same) {
            printf("operation %d (%s %d): check failed\n", op, add ? "insert" : "delete", key);
            return 1;
        }
    }
    printf("%d random operations on keys 0..%d: every check passed\n", OPS, KEYS - 1);
    printf("inserts: %d, with a rotation: %d, most rotations in one: %ld\n", ins, ins_rot, ins_max);
    printf("deletes: %d, with a rotation: %d, most rotations in one: %ld\n", del, del_rot, del_max);
    printf("colour changes per update: %.2f on average, %ld at most\n",
           (double)paint_sum / ops, paint_max);
    printf("final tree: %d keys, height %d, bound %.1f\n", size, height(root), 2 * log2(size + 1.0));
    free_tree(root);

    root = NIL;
    for (int key = 1; key <= KEYS; key++)
        insert(key);
    printf("keys 1..%d in increasing order: height %d\n", KEYS, height(root));
    free_tree(root);
    return 0;
}
```

```text output-of="rb_test.c"
100000 random operations on keys 0..999: every check passed
inserts: 25141, with a rotation: 7486, most rotations in one: 2
deletes: 24648, with a rotation: 6165, most rotations in one: 3
colour changes per update: 1.29 on average, 16 at most
final tree: 493 keys, height 11, bound 17.9
keys 1..1000 in increasing order: height 17
```

</details>

## Red-black trees or AVL trees? {#rb-vs-avl}

The [AVL chapter](/avl-trees#avl-vs-rb) gave a first look at this choice. Both trees guarantee $\Theta(\log n)$ time for search, insertion and deletion in the worst case. They differ in their constants.

| | AVL tree | Red-black tree |
|---|---|---|
| largest height for $n$ keys | about $1.44 \log_2(n + 1)$ | $2 \log_2(n + 1)$ |
| balance data per node | a height | one bit |
| rotations per insertion | at most 2 | at most 2 |
| rotations per deletion | up to one rebalance per level | at most 3 |

The AVL tree is shorter, so a search compares fewer keys, which suits data that is read much more often than it changes. The red-black tree does less work per update. Its rotations are bounded by a constant, and its colour changes, though they can run up a whole path, average a constant number per update over any sequence of updates that starts from an empty tree; the test above measured 1.29. A rotation writes six pointers spread over up to four nodes, while a colour change writes one field of one node, so bounding the rotations bounds how many pointers a single update rewrites; the rest of the work is colour changes, a constant number on average. A general-purpose library cannot know whether its users read or write more, and most such libraries choose the red-black tree.

The heights show the other side of the trade. On random keys both kinds of tree stay far below their bounds; the test ended with height 11 for 493 keys. On the increasing keys 1 to 1,000 the red-black tree reached 17, its largest possible height, while the AVL tree of the [previous chapter](/avl-trees#testing) stays at 10, the smallest possible.

<Quiz id="q7" />

## The 2-3-4 tree view {#two-three-four}

A red-black tree is a binary way of storing a 2-3-4 tree, a search tree whose nodes hold one, two or three keys and whose leaves all lie at the same depth. Merge every black node with its red children, and each group becomes one node of the 2-3-4 tree (Figure 5). Rule 4 keeps each group to at most three keys, and Rule 5 says that every path from the root passes through the same number of groups, so all the leaves of the 2-3-4 tree are at one depth, and the height of the 2-3-4 tree, counted in nodes as everywhere in this series, equals the black height of the root.

![Top: the red-black tree of Figure 1, root 50 with the red child 30 and the black child 70; 30 has the black children 20 and 40; 20 has a red child 10 and 70 a red child 60. Bottom: the 2-3-4 tree it stands for. The root node holds 30 and 50, and its three children hold 10 and 20, then 40, then 60 and 70, all at the same depth.](figures/two-three-four.svg)

*Figure 5. The tree of Figure 1 as a 2-3-4 tree. Each black node and its red children form one node.*

> [!DEEPER] Going deeper: the fix-up cases in 2-3-4 terms
> Inserting a red node adds a key to an existing 2-3-4 node. Case 2 and Case 3 meet a node that had two keys and now has three, and the rotations only arrange it so that the middle key is the black one. Case 1 meets a node that already had three keys, a black node with two red children. The recolouring splits it into two nodes and sends the middle key $g$ up into the parent node, which may overflow in turn: this is the [node split](/b-trees#insert) of a [B-tree](/b-trees) of minimum degree 2. In deletion, an extra black means that a node of the 2-3-4 tree has lost its only key. Case 4 borrows a key from the sibling node through the parent, Case 3 rearranges the sibling node so that the borrow can happen, Case 2 merges the empty node with its sibling and pulls a key down from the parent, and Case 1 changes only which key of a two-key parent node is black, so that the real sibling node becomes the binary sibling. The B-tree chapter works these moves out as [borrow and merge](/b-trees#delete). Sedgewick's left-leaning red-black trees (2008) allow a red node only as a left child, which makes the tree a binary form of a 2-3 tree and shortens the code considerably.

<Quiz id="q8" />

## Red-black trees in libraries {#libraries}

Red-black trees are the usual choice when a library needs an ordered map or set. The C++ standard requires `std::map` and `std::set` to search, insert and erase in logarithmic time, and the GNU and LLVM standard libraries meet this with red-black trees. The Linux kernel has one red-black tree implementation shared by many subsystems; its fair [CPU scheduler](/process-scheduling), for example, keeps the runnable tasks in a red-black tree ordered by time. A kernel tree node holds no key. It is embedded in the structure it orders, and the code that uses the tree writes its own search and insertion loops, calling the library only for the fix-up.

> [!DEEPER] In Java's library
> `TreeMap` and `TreeSet` are red-black trees; their documentation says that the algorithms are adaptations of those in Cormen, Leiserson and Rivest's Introduction to Algorithms. `HashMap` turns one bucket into a red-black tree when a bucket that already holds 8 entries receives another, provided the table has at least 64 buckets, so a bucket full of colliding keys costs $O(\log n)$ to search instead of $O(n)$, as long as their hash codes differ or the keys are `Comparable`; keys with equal hash codes that cannot be compared still need a linear search. The [collections chapter](/collections-in-java#hashmap-internals) has the details.

> [!DEEPER] Going deeper: hiding the colour in a pointer
> A colour needs one bit, and the Linux kernel stores it at no cost. Its tree nodes are aligned to the size of a `long`, so the lowest bit of any pointer to a node is 0. The kernel keeps the parent pointer and the colour in one word, `__rb_parent_color`, and masks the bit off before following the parent. It also uses null pointers for empty children instead of a shared sentinel, so no write ever goes to a node that several trees share.

## Classic interview questions {#interview}

Red-black questions in interviews ask for the rules and why they bound the height, which the first two sections answer, for hand simulations, and for the comparison with AVL trees.

**Problem 1.** Insert the keys 1 to 6, in increasing order, into an empty red-black tree. What is the final tree, and is it an AVL tree?

> [!SOLUTION] Show solution
>
> 1. Key 1 becomes the root and is painted black. Key 2 becomes its red right child; the parent is black, so nothing else happens.
> 2. Key 3 becomes the right child of 2. Its parent is red and its uncle, the left child of 1, is a NIL, and 3 is an outer grandchild: Case 3 colours 2 black and 1 red and rotates left at 1. Now 2 is the root with the red children 1 and 3.
> 3. Key 4 becomes the right child of 3, and its uncle 1 is red: Case 1 colours 1 and 3 black and 2 red. Key 2 is the root, so the last line paints it black again, and the black height of the tree grows from 1 to 2.
> 4. Key 5 becomes the right child of 4 with a NIL uncle, an outer grandchild: Case 3 rotates left at 3, so 4 is black with the red children 3 and 5.
> 5. Key 6 becomes the right child of 5, and its uncle 3 is red: Case 1 colours 3 and 5 black and 4 red. The parent of 4 is the black root, so the loop stops.
> 6. The final tree has the black root 2, the black left child 1 and the red right child 4; 4 has the black children 3 and 5, and 5 has the red right child 6. Its height is 4.
> 7. The root's left subtree has height 1 and its right subtree height 3, a difference of 2, so the tree is not an AVL tree. An AVL tree with these six keys has height 3. The other direction holds: every AVL tree can be coloured so that it obeys the five rules.

**Problem 2.** The keys 90, 70, 80, 65, 55, 20 and 5, inserted in this order, give a red-black tree with the black root 80. Its left child 65 is red with the black children 20 and 70, 20 has the red children 5 and 55, and the right child of the root is the black 90. Insert 45. Which cases run, and what is the result?

> [!SOLUTION] Show solution
>
> 1. Key 45 is compared with 80, 65, 20 and 55 and becomes the red left child of 55.
> 2. The parent 55 is red and the uncle 5 is red: Case 1 colours 5 and 55 black and 20 red, and $z$ moves up to 20.
> 3. Now 20 is red with the red parent 65, whose sibling 90 is black. Key 20 is the left child of 65, which is the left child of 80, so 20 is an outer grandchild: Case 3 colours 65 black and 80 red and rotates right at 80.
> 4. The result has the black root 65 with the red children 20 and 80. Key 20 has the black children 5 and 55, with 45 red under 55, and 80 has the black children 70 and 90. One rotation was made, the height stays 4, and every path from the root meets two black nodes below it.

**Problem 3.** Why do Java's `TreeMap` and the usual `std::map` use red-black trees and not AVL trees?

> [!SOLUTION] Show solution
>
> 1. Both trees give $\Theta(\log n)$ worst-case search, insertion and deletion, so the choice is about constants.
> 2. A red-black update makes at most 2 rotations for an insertion and 3 for a deletion, and a constant number of colour changes on average over any sequence of updates. An AVL deletion can rotate at every level of the path.
> 3. The balance information is one bit, which can even hide in a pointer, while an AVL node stores a height or a balance factor.
> 4. The price is height: up to $2 \log_2(n + 1)$ against about $1.44 \log_2(n + 1)$, so a worst-case search can visit more nodes. On typical data both trees stay well below their bounds.
> 5. A library must serve every mix of reads and writes, and cheap, predictable updates are the safer choice. A program that builds a table once and then only searches it may do better with an AVL tree or a sorted array.

Red-black trees and AVL trees keep one key per node, so a search visits about $\log_2 n$ nodes at best. The next chapter, [B-trees](/b-trees), takes the 2-3-4 view further: nodes with hundreds of keys, each sized to fill one disk block, so that a search in a billion keys reads only a handful of blocks.
