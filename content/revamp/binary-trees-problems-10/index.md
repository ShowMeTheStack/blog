---
title: "Binary Trees, Round 2, 10: Flattening a Tree into a Chain and Widest Level of a Tree"
slug: "binary-trees-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems about the shape of a binary tree: straightening a tree in place into a chain that follows preorder, and measuring the widest level when the empty places between nodes count. Both are solved in one pass with very little extra bookkeeping."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 266
teaches: [lc114-flatten-binary-tree-to-linked-list, lc662-maximum-width-of-binary-tree]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-9]
merged_from: []
---

A binary tree can be walked in preorder, which visits a node before its two subtrees ([Binary tree traversals](/binary-tree-traversals#depth-first)), and it can be walked level by level with a queue ([Level order with a queue](/binary-tree-traversals#level-order)). Most tree problems are solved by one of these walks or by a recursive function that combines the answers of the two subtrees ([Binary tree problems](/binary-tree-problems)). The previous chapter, [Binary Trees, Round 2, 9](/binary-trees-problems-9), measured distances from a node in the middle of a tree.

This chapter has two problems about the shape of a tree. The first rearranges the pointers of a tree, with no new nodes and no extra array, so that it becomes a chain that follows preorder. The second finds the widest level of a tree when the empty places between the nodes of a level are counted too, and it needs a queue that carries a position along with every node.

Trees in this chapter are written as a level-order list: the root first, then the children of each real node from left to right, with -1 for an empty place. An empty place has no children listed. In the text a node is named by its key, so key 6 means the node that holds 6.

## Straighten a tree into a chain {#lc114}

Practise it on LeetCode: 114. Flatten Binary Tree to Linked List.

Rearrange a binary tree in place, that is, with the same nodes and only their left and right pointers changed, so that the tree becomes a chain hanging to the right. Every node's left pointer must be empty, and following the right pointers from the root must visit the nodes in the preorder of the original tree: a node, then its left subtree, then its right subtree.

Our example is the list 6, 3, 8, 1, 4, 7, 9, -1, 2. The root is 6 with children 3 and 8. Key 3 has children 1 and 4, key 8 has children 7 and 9, and key 1 has only a right child, 2. Its preorder is 6 3 1 2 4 8 7 9, so the finished chain must be 6, 3, 1, 2, 4, 8, 7, 9 with every left pointer empty.

### Brute force {#lc114-brute}

Walk the tree in preorder and store every node pointer in an array, then link the entries one after another: entry $i$ gets entry $i + 1$ as its right child and an empty left child. This is correct and takes $O(n)$ time for $n$ nodes. It also needs an array of $n$ pointers, and for a tree of 100,000 nodes that is 100,000 extra pointers. The usual follow-up from an interviewer is to do it in place, without memory that grows with the tree.

<details><summary>Brute force program</summary>

```c title="flatten_chain_brute.c"
/* Brute force for "straighten the tree into a right chain": write the nodes down in preorder into an array of
   pointers, then relink them one after the other. O(n) time but O(n) extra memory for the array (the solution
   uses none). No prelude and no main: compiled inside the tester after flatten_chain.c. */

static void fb_collect(struct node *t,
                       struct node *v[], int *n)
{
    if (t == NULL)
        return;
    v[(*n)++] = t;
    fb_collect(t->left, v, n);
    fb_collect(t->right, v, n);
}

void flatten_brute(struct node *root,
                   struct node *v[])
{
    int n = 0, i;
    fb_collect(root, v, &n);
    for (i = 0; i < n; i++) {
        v[i]->left = NULL;
        v[i]->right = (i + 1 < n) ? v[i + 1] : NULL;
    }
}
```

</details>

### The key observation {#lc114-idea}

In preorder, the whole left subtree comes right after a node, and the right subtree comes right after the left subtree. So at a node that has a left subtree, the right subtree must be placed directly after the last node of the left subtree in preorder. The last node in preorder of a subtree is found by starting at its root and following right pointers as long as there are any, because a node's right child is visited after everything under its left child.

That gives a rule for one node. Find the last node of the left subtree, hang the right subtree under that node's right pointer, move the left subtree over to the right pointer, and set the left pointer to empty. After this the node's right pointer leads to the rest of the preorder, so the walk steps to the right and repeats the rule at the next node. A node without a left subtree needs no change.

<Quiz id="q1" />

### The solution in C {#lc114-code}

The function keeps two pointers. `cur` is the node being treated and `last` is used to find the end of the left subtree.

The `while` loop ends when `cur` falls off the end of the chain. Inside it, the test on `cur->left` skips nodes that have no left subtree. For the others, the inner loop walks `last` down the right pointers of the left subtree until it reaches a node with no right child. Then three assignments do the splice, and their order matters: first `last->right = cur->right` saves the old right subtree under the last node, then `cur->right = cur->left` moves the left subtree to the right, and only then `cur->left = NULL` clears the old pointer. Finally `cur = cur->right` steps along the chain that is being built.

```c id="lc114-core"
/* straighten the tree, in place, into a
   chain hanging to the right, in preorder:
   at every node, hang the right subtree
   under the LAST (rightmost) node of the
   left subtree, then move the whole left
   subtree over to the right */
void flatten(struct node *root)
{
    struct node *cur = root;
    struct node *last;
    while (cur != NULL) {
        if (cur->left != NULL) {
            last = cur->left;
            while (last->right != NULL)
                last = last->right;
            last->right = cur->right;
            cur->right = cur->left;
            cur->left = NULL;
        }
        cur = cur->right;
    }
}
```

<details><summary>Full program</summary>

```c title="flatten_chain.c"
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
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* build a tree from its keys in level order;
   -1 marks an empty place, and an empty place
   has no children listed */
struct node *from_level(const int a[], int n)
{
    struct node **queue;
    struct node *root;
    struct node *p;
    int head = 0, tail = 0;
    int i;
    if (n == 0 || a[0] == -1)
        return NULL;
    queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    root = new_node(a[0]);
    queue[tail++] = root;
    for (i = 1; i < n && head < tail; i += 2) {
        p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right
                = new_node(a[i + 1]);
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

#define BUILD(a) from_level(a, \
    (int)(sizeof a / sizeof a[0]))

/* straighten the tree, in place, into a
   chain hanging to the right, in preorder:
   at every node, hang the right subtree
   under the LAST (rightmost) node of the
   left subtree, then move the whole left
   subtree over to the right */
void flatten(struct node *root)
{
    struct node *cur = root;
    struct node *last;
    while (cur != NULL) {
        if (cur->left != NULL) {
            last = cur->left;
            while (last->right != NULL)
                last = last->right;
            last->right = cur->right;
            cur->right = cur->left;
            cur->left = NULL;
        }
        cur = cur->right;
    }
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
    int a[] = {6, 3, 8, 1, 4, 7, 9, -1, 2};
    struct node *t = BUILD(a);
    const struct node *p;
    int lefts = 0;

    printf("preorder before:");
    print_preorder(t);
    flatten(t);
    printf("\nchain after:    ");
    for (p = t; p != NULL; p = p->right) {
        printf(" %d", p->key);
        if (p->left != NULL)
            lefts++;
    }
    printf("\nleft pointers still set: %d\n", lefts);
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc114-out" output-of="flatten_chain.c"
preorder before: 6 3 1 2 4 8 7 9
chain after:     6 3 1 2 4 8 7 9
left pointers still set: 0
```

<SeeLink src="verify/see/flatten_chain.c" output="lc114-out" label="Step through this in See" />

### Trace on our example {#lc114-trace}

Running the program on this tree prints the preorder before the change, the chain after it, which lists the same eight keys in the same order, and 0 left pointers still set. The trace shows what happens at each node.

- At key 6, the left subtree starts at 3, and following right pointers from 3 gives 4 as its last node. The right subtree of 6, which starts at 8, is hung under 4. Then 3 becomes the right child of 6 and the left pointer is cleared. Following right pointers from the root now gives 6 3 4 8 9, while key 1 and its child 2 still hang on the left of 3.
- The walk steps right to 3. Its left subtree starts at 1, and the last node found by going right from 1 is 2. The old right subtree of 3, which starts at 4, is hung under 2, and 1 becomes the right child of 3. The chain from the root is now 6 3 1 2 4 8 9.
- Nodes 1, 2 and 4 have no left subtree, so the walk passes through them without any change.
- At key 8, the left subtree is the single key 7, so 7 is also the last node. The old right subtree of 8, which is key 9, goes under 7, and 7 becomes the right child of 8. The chain is 6 3 1 2 4 8 7 9.
- Nodes 7 and 9 have no left subtree, and the walk ends when the right pointer of 9 is empty.

Only three nodes, 6, 3 and 8, had a left subtree, so there were three splices.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc114-trace" output-of="flatten_chain_trace.c"
cur = 6: left subtree starts at 3, its last node is 4
  4.right = 8 (the old right subtree of 6)
  6.right = 3, 6.left = NULL
  right chain from the root now: 6 3 4 8 9
move right to 3
cur = 3: left subtree starts at 1, its last node is 2
  2.right = 4 (the old right subtree of 3)
  3.right = 1, 3.left = NULL
  right chain from the root now: 6 3 1 2 4 8 9
move right to 1
cur = 1: no left subtree, nothing to do
move right to 2
cur = 2: no left subtree, nothing to do
move right to 4
cur = 4: no left subtree, nothing to do
move right to 8
cur = 8: left subtree starts at 7, its last node is 7
  7.right = 9 (the old right subtree of 8)
  8.right = 7, 8.left = NULL
  right chain from the root now: 6 3 1 2 4 8 7 9
move right to 7
cur = 7: no left subtree, nothing to do
move right to 9
cur = 9: no left subtree, nothing to do
move right: NULL, done
chain: 6 3 1 2 4 8 7 9
```

</details>

### Cost and edge cases {#lc114-cost}

**Time.** The outer loop follows right pointers along the chain, and each step moves `cur` to a node that it has not treated yet, so it makes at most $n$ steps for $n$ nodes. The inner loop looks like a risk, because it walks inside a loop. The nodes it walks over are the right spine of a left subtree. Directly after the splice, those nodes are part of the chain to the right of `cur`, and `cur->left` is cleared. A node that was walked over by the inner loop is therefore never again part of a left subtree, so no later splice can walk over it. Each node is walked over by the inner loop at most once in the whole run. All inner walks together take at most $n$ steps, and the total is $O(n)$.

**Space.** Two pointers, so $O(1)$ extra memory. The brute force uses $O(n)$ for its array.

**Edge cases.**

- An empty tree: `cur` is empty at the start, the loop does not run, and nothing happens.
- A single node: there is no left subtree, so nothing changes.
- A tree that is already a right chain: no splice, and the walk takes $n$ steps.
- A left chain: every node splices once, and the chain flips to the right. The inner walk is one step each time.
- Equal keys: the function never compares keys, so duplicates are harmless.

> [!NOTE] Interview corner
> **Say aloud.** "The chain is the preorder, so I could collect the preorder in an array and relink it, which costs $O(n)$ memory. In place, at a node with a left subtree the right subtree belongs after the last node of the left subtree, which is found by going right from the left child. I hang it there, move the left subtree to the right, clear left and step right. Each node is treated once and the searches for the last node add up to at most $n$ steps, so the time is $O(n)$ and the memory is $O(1)$."
>
> **Follow-ups.**
> - A recursive version: visit the right child first, then the left child, then the node itself, and keep a pointer `prev` to the node handled just before. At the node, set its right pointer to `prev`, its left pointer to empty, and `prev` to the node. This builds the chain from its end. The pointer `prev` must live across the calls, so it is a global, a static or passed by address. The stack depth is the height of the tree.
> - Why is the inner loop not quadratic? The nodes it walks over end up on the right chain and are never in a left subtree again, so each node is walked over at most once.
> - The same idea appears in Morris traversal ([Threaded trees and Morris traversal](/binary-tree-traversals#threaded)): find the rightmost node of the left subtree and use its empty right pointer.
>
> **Classic mistakes.**
> - Hanging the right subtree under the left child instead of under the last node of the left subtree. Then 8 would come before 4 in the chain.
> - Forgetting `cur->left = NULL`. The right pointers look correct, but the tree still has left edges.
> - Saving the old right child and stepping to it, which skips the whole left subtree that was just moved.
> - Using a local `prev` in the recursive version, so that it is lost between calls.

## Widest level, gaps included {#lc662}

Practise it on LeetCode: 662. Maximum Width of Binary Tree.

Draw the tree inside a perfect tree of the same height, so that every node sits in its slot, and leave the other slots empty. The width of a level is the number of slots from the first real node of that level to the last real node, counting the empty slots between them. Report the largest width over all levels.

Our example is the list 8, 3, 10, 1, 6, -1, 14, -1, 2, -1, -1, 13. The root is 8 with children 3 and 10. Key 3 has children 1 and 6, key 10 has only a right child, 14, key 1 has only a right child, 2, and key 14 has only a left child, 13. Level 1 holds the root and has width 1. Level 2 holds 3 and 10, with width 2. On level 3 the nodes 1, 6 and 14 sit in slots 0, 1 and 3 of 4, because slot 2 is empty, so the width is 4. Level 4 has 8 slots. Key 2 is in slot 1 and key 13 is in slot 6, so the width is 6, and four empty slots lie between them. The answer is 6.

Counting only the real nodes of a level would give 2 for level 4, which is the wrong answer.

### Brute force {#lc662-brute}

Give every node its slot number. Number the slots of each level from 0 at the left, so the root is in slot 0 and the children of the node in slot $x$ are in slots $2x$ and $2x + 1$ of the next level. Then the width of a level is its last slot minus its first slot plus 1. One walk of the tree collects this, and the time is $O(n)$.

The problem is the size of the numbers. The slots double at each level, so at depth 31 they pass $2^{31}$, which no 32-bit int can hold. A tree that is a single chain of 40 nodes has the answer 1, yet the slot of its last node is $2^{39}$ or more, and a chain of 20,000 nodes would need $2^{19999}$. The brute force below keeps the slots in doubles, which are exact up to $2^{53}$, and it only serves to test the real solution.

<details><summary>Brute force program</summary>

```c title="widest_level_brute.c"
/* Brute force for "widest level, gaps included": give every node its position in the full (complete) tree of the
   same height, children of position p at 2p and 2p + 1, as a double so that even a chain of 50 does not overflow;
   then per level the width is last position minus first position plus 1. O(n) time but it needs the exact
   positions, which is what breaks for deep trees with int (2 to the power 31). No prelude and no main: compiled
   inside the tester after widest_level.c. */
#define WB_MAXD 64

static double wb_lo[WB_MAXD], wb_hi[WB_MAXD];
static int wb_seen[WB_MAXD], wb_depth;

static void wb_walk(const struct node *t, int d,
                    double pos)
{
    if (t == NULL || d >= WB_MAXD)
        return;
    if (!wb_seen[d]) {
        wb_lo[d] = wb_hi[d] = pos;
        wb_seen[d] = 1;
    } else {
        if (pos < wb_lo[d])
            wb_lo[d] = pos;
        if (pos > wb_hi[d])
            wb_hi[d] = pos;
    }
    if (d + 1 > wb_depth)
        wb_depth = d + 1;
    wb_walk(t->left, d + 1, 2 * pos);
    wb_walk(t->right, d + 1, 2 * pos + 1);
}

int widest_level_brute(const struct node *root)
{
    int d, best = 0;
    double w;
    for (d = 0; d < WB_MAXD; d++)
        wb_seen[d] = 0;
    wb_depth = 0;
    wb_walk(root, 0, 0.0);
    for (d = 0; d < wb_depth; d++) {
        w = wb_hi[d] - wb_lo[d] + 1;
        if (w > best)
            best = (int)w;
    }
    return best;
}
```

</details>

### The key observation {#lc662-idea}

The width of a level uses only the difference between two slots of the same level. The slots of the children are $2x$ and $2x + 1$, where $x$ is the slot of the parent. If every slot of a level is reduced by the first slot of that level before the children are numbered, all slots of the level shift by the same amount, so the differences, and with them the widths, stay exactly the same. After the shift the leftmost node of every level has slot 0, and the numbers never grow beyond twice the width of the level above.

So walk the tree level by level with a queue, as in [Level order with a queue](/binary-tree-traversals#level-order), and store a position next to each queued node. For each level, read the first and last positions, compute the width as last minus first plus 1, and keep the largest. Then give each child the position $2x$ or $2x + 1$, where $x$ is the position of its parent minus the first position of the level.

<Quiz id="q3" />

### The solution in C {#lc662-code}

The function first calls `count` to learn the number of nodes, so that two arrays of that size are enough for the queue of node pointers and the queue of positions. The first block below is the setup, with the root in position 0.

```c id="lc662-core"
/* the widest level, the empty places between
   the first and the last node of a level
   included: positions as in a heap array
   (children of position x at 2x and 2x + 1),
   counted from the first node of each level,
   so they stay small however deep the tree */
int widest_level(const struct node *root)
{
    const struct node **q;
    const struct node *p;
    int *pos;
    int head = 0, tail = 0, best = 0;
    int end, first, w, x, n;
    if (root == NULL)
        return 0;
    n = count(root);
    q = malloc(n * sizeof *q);
    pos = malloc(n * sizeof *pos);
    if (q == NULL || pos == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    q[tail] = root;
    pos[tail++] = 0;
```

The outer loop handles one level per round. At its start `end` marks the end of the level in the queue, `first` is the position of its first node, and the width is the position of the last node minus `first`, plus 1. The inner loop takes the nodes of the level one by one, computes `x` as the position minus `first`, and appends the children with positions `2 * x` and `2 * x + 1`. These are the positions for the next level, measured from the first node of the level above, which is the shift of the key observation. After the loop the two arrays are freed and `best` is returned.

```c id="lc662-core-loop"
    while (head < tail) {
        end = tail;             /* one level */
        first = pos[head];
        w = pos[end - 1] - first + 1;
        if (w > best)
            best = w;
        while (head < end) {
            p = q[head];
            x = pos[head] - first;
            head++;
            if (p->left != NULL) {
                q[tail] = p->left;
                pos[tail++] = 2 * x;
            }
            if (p->right != NULL) {
                q[tail] = p->right;
                pos[tail++] = 2 * x + 1;
            }
        }
    }
    free(q);
    free(pos);
    return best;
}
```

<details><summary>Full program</summary>

```c title="widest_level.c"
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
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* build a tree from its keys in level order;
   -1 marks an empty place, and an empty place
   has no children listed */
struct node *from_level(const int a[], int n)
{
    struct node **queue;
    struct node *root;
    struct node *p;
    int head = 0, tail = 0;
    int i;
    if (n == 0 || a[0] == -1)
        return NULL;
    queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    root = new_node(a[0]);
    queue[tail++] = root;
    for (i = 1; i < n && head < tail; i += 2) {
        p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right
                = new_node(a[i + 1]);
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

#define BUILD(a) from_level(a, \
    (int)(sizeof a / sizeof a[0]))

int count(const struct node *t)
{
    return t == NULL ? 0
        : 1 + count(t->left) + count(t->right);
}

/* the widest level, the empty places between
   the first and the last node of a level
   included: positions as in a heap array
   (children of position x at 2x and 2x + 1),
   counted from the first node of each level,
   so they stay small however deep the tree */
int widest_level(const struct node *root)
{
    const struct node **q;
    const struct node *p;
    int *pos;
    int head = 0, tail = 0, best = 0;
    int end, first, w, x, n;
    if (root == NULL)
        return 0;
    n = count(root);
    q = malloc(n * sizeof *q);
    pos = malloc(n * sizeof *pos);
    if (q == NULL || pos == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    q[tail] = root;
    pos[tail++] = 0;
    while (head < tail) {
        end = tail;             /* one level */
        first = pos[head];
        w = pos[end - 1] - first + 1;
        if (w > best)
            best = w;
        while (head < end) {
            p = q[head];
            x = pos[head] - first;
            head++;
            if (p->left != NULL) {
                q[tail] = p->left;
                pos[tail++] = 2 * x;
            }
            if (p->right != NULL) {
                q[tail] = p->right;
                pos[tail++] = 2 * x + 1;
            }
        }
    }
    free(q);
    free(pos);
    return best;
}

int main(void)
{
    int a[] = {8, 3, 10, 1, 6, -1, 14, -1, 2,
               -1, -1, 13};
    int b[] = {1, 2, 3, 4, -1, -1, 7};
    struct node *t = BUILD(a);
    struct node *u = BUILD(b);

    printf("widest level of the example: %d\n",
           widest_level(t));
    printf("two far apart leaves: %d\n",
           widest_level(u));
    printf("empty tree: %d\n", widest_level(NULL));
    free_tree(t);
    free_tree(u);
    return 0;
}
```

</details>

```text id="lc662-out" output-of="widest_level.c"
widest level of the example: 6
two far apart leaves: 4
empty tree: 0
```

<SeeLink src="verify/see/widest_level.c" output="lc662-out" label="Step through this in See" />

### Trace on our example {#lc662-trace}

The three printed lines give the width 6 for our tree, 4 for the second tree and 0 for the empty tree. In the trace, each level shows the positions of its nodes as they were stored, then the width, then the positions handed to the children.

- Level 1 has only 8, at position 0. The width is $0 - 0 + 1 = 1$. Its children get $2x = 0$ for 3 and $2x + 1 = 1$ for 10.
- Level 2 has 3 at position 0 and 10 at position 1, so the width is $1 - 0 + 1 = 2$. Key 3 gives 1 position 0 and 6 position 1. Key 10 has only a right child, which is 14, and it gets $2 \cdot 1 + 1 = 3$.
- Level 3 has 1, 6 and 14 at positions 0, 1 and 3. The width is $3 - 0 + 1 = 4$, which counts the empty slot 2. Key 1 passes position 1 to its child 2. Key 14, with $x = 3$, passes position $2x = 6$ to its left child 13.
- Level 4 has 2 at position 1 and 13 at position 6. The first position is 1, so the width is $6 - 1 + 1 = 6$, and best becomes 6. The children of this level would be numbered from $x = 0$ for key 2 and $x = 5$ for key 13, but both are leaves.

The answer is 6. The second tree is the list 1, 2, 3, 4, -1, -1, 7. On its last level key 4 is at position 0 and key 7 at position 3, so the width is 4 with two empty slots. The empty tree has width 0.

<details><summary>Trace of the run</summary>

```text id="lc662-trace" output-of="widest_level_trace.c"
level 1: 8 at 0; width = 0 - 0 + 1 = 1, best = 1
  8: x = 0 - 0 = 0; left child 3 gets 2x = 0; right child 10 gets 2x + 1 = 1
level 2: 3 at 0, 10 at 1; width = 1 - 0 + 1 = 2, best = 2
  3: x = 0 - 0 = 0; left child 1 gets 2x = 0; right child 6 gets 2x + 1 = 1
  10: x = 1 - 0 = 1; no left child; right child 14 gets 2x + 1 = 3
level 3: 1 at 0, 6 at 1, 14 at 3; width = 3 - 0 + 1 = 4, best = 4
  1: x = 0 - 0 = 0; no left child; right child 2 gets 2x + 1 = 1
  6: x = 1 - 0 = 1; no left child; no right child
  14: x = 3 - 0 = 3; left child 13 gets 2x = 6; no right child
level 4: 2 at 1, 13 at 6; width = 6 - 1 + 1 = 6, best = 6
  2: x = 1 - 1 = 0; no left child; no right child
  13: x = 6 - 1 = 5; no left child; no right child
answer: 6
```

</details>

### Cost and edge cases {#lc662-cost}

**Time.** Every node enters the queue once and leaves it once, with a constant amount of work in between, so the time is $O(n)$.

**Space.** The two arrays hold at most $n$ entries, which gives $O(n)$.

**Overflow.** The positions on a level lie between 0 and about twice the width of the level above, and every width is at most the answer, which the problem guarantees to fit in an int. Without the subtraction a position at depth 31 would be at least $2^{31}$.

**Edge cases.**

- An empty tree: the function returns 0 before allocating anything.
- A single node: the width is 1.
- Any chain, whichever way it bends: every level has one node, so the answer is 1, even for a chain of 20,000 nodes whose unshifted slot numbers would be astronomically large.
- A perfect tree of 7 nodes: the last level is full, so the answer is 4.
- Two leaves far apart: in our second tree the empty slots between them count, so the answer is 4 and not 2.
- Equal keys do not matter, since only positions are used.

> [!NOTE] Interview corner
> **Say aloud.** "I walk level by level with a queue, and each entry carries its slot in the perfect tree, with the children of slot $x$ at $2x$ and $2x + 1$. The width of a level is last slot minus first slot plus 1. The slots double at every level, so before numbering the children I subtract the first slot of the level. Differences do not change, and the numbers stay small. The time is $O(n)$ and the queue takes $O(n)$ memory."
>
> **Follow-ups.**
> - Why not a wider integer type? Slots at depth 64 overflow even 64 bits, so a wider type only moves the problem. The subtraction removes it.
> - A depth-first version: carry the depth and the slot, and keep in an array the slot of the first node seen at each depth. Going left first, the first visit of a depth is its leftmost node. The width is the slot minus that stored slot, plus 1, and the same subtraction is needed.
> - Counting only the real nodes of each level needs no positions at all, only the size of the level in the queue.
> - To report which level is widest, save the level number whenever `best` changes.
>
> **Classic mistakes.**
> - Counting the nodes of each level and ignoring the holes, which gives 2 for the last level of our example instead of 6.
> - Keeping absolute slots in an int, which overflows on a chain of 32 nodes although the answer is 1.
> - Computing the width as last minus first, which is one too small. A level with one node has width 1.
> - Using the relative $x$ for one child and the absolute position for the other.

<Quiz id="q4" />

## Two ways to look at a tree's shape {#shape}

Both problems use a rule that is local to a node and a simple count over the whole tree. For the chain, the rule says that the right subtree of a node belongs after the last node of its left subtree. Three pointer assignments per node apply it, and the total work is linear because each node is walked over by the search for a last node at most once. No array is needed, so the extra memory is constant.

For the widest level, a level's width is the difference of two slots plus 1, so a queue that carries a slot with every node is enough. Subtracting the first slot of a level keeps the numbers small, and the answer does not change. The method costs $O(n)$ time and $O(n)$ memory.

As a last exercise, change the first problem so that it produces a chain in in-order instead of preorder, and ask what happens to the splice rule when the node itself must come after the last node of its left subtree.
