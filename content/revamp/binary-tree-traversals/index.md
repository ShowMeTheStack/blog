---
title: "Binary Tree Traversals, Expression Trees and Threaded Trees"
slug: "binary-tree-traversals"
date: "2026-12-14"
updated: "2026-12-14"
description: "A traversal visits every node of a tree once, in an order the program chooses. This chapter writes pre-order, in-order, post-order and level order in C, recursively and with an explicit stack or queue, and applies them to expression trees, threaded trees and Morris traversal."
tags: [data-structures, trees, binary-tree, tree-traversal, expression-tree, threaded-binary-tree, morris-traversal, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 27
teaches: [preorder, inorder, postorder, level-order, iterative-inorder-with-stack, iterative-preorder, two-stack-postorder, traversal-uses, expression-tree, build-expression-tree-from-postfix, evaluate-expression-tree, notations-from-traversals, threaded-binary-tree, morris-inorder-traversal]
mentions: [binary-tree, linked-representation, array-representation-index-math, height-depth-level, full-binary-tree, perfect-binary-tree, leaves-equal-internal-plus-one, recursion-stack-space, stack-adt, queue-adt, infix-prefix-postfix-notation, postfix-evaluation, shunting-yard-infix-to-postfix, bst-property, bfs, serialize-deserialize, reconstruct-from-inorder-preorder, right-side-view]
prerequisites: [introduction-to-trees, introduction-to-stacks, introduction-to-queues, infix-prefix-postfix-expressions]
merged_from: []
---

A linked list has one natural order: start at the head and follow the `next` links. A binary tree has none. Every node has two links, so a program that prints every key, copies a tree, frees it or adds up its keys must decide which node comes after which. An order that visits every node exactly once is called a **traversal**.

Traversals come in two families. The depth-first traversals (pre-order, in-order and post-order) go as deep as they can on one side before they come back for the other. The breadth-first traversal, level order, visits the nodes by their distance from the root. This chapter writes all four in C, first recursively and then with an explicit stack or queue, and shows what each one is used for. It then applies them to expression trees, whose three depth-first traversals are the prefix, infix and postfix forms of an expression, and ends with threaded trees and Morris traversal, which walk a tree in order with no stack at all.

**Prerequisites:** [Trees and binary trees](/introduction-to-trees) for the [linked node](/introduction-to-trees#linked) and for [height](/introduction-to-trees#height-depth), which this series counts in nodes (an empty tree has height 0 and a single node height 1); [stacks](/introduction-to-stacks), [queues](/introduction-to-queues) and [postfix notation](/infix-prefix-postfix-expressions#notations); and [recursion in C](/recursion-in-c#frames) for how calls pile up on the call stack.

## The running tree {#running-tree}

Every program in this chapter uses the node of the previous chapter: an `int` key and two links, `left` and `right`, either of which may be `NULL`. The running example is the tree in Figure 1. Its root is 8, with children 3 and 10. The children of 3 are 1 and 6, and the children of 6 are 4 and 7. The key 10 has only a right child, 14, and 14 has only a left child, 13. That makes 9 nodes and height 4. It is the tree of the [height program](/introduction-to-trees#height-code) with one more key, 13, below 14.

The programs build this tree from its [array representation](/introduction-to-trees#array), in which the children of index $i$ sit at indices $2i + 1$ and $2i + 2$ and $-1$ marks a position with no node. For the running tree the array is 8, 3, 10, 1, 6, -1, 14, -1, -1, 4, 7, -1, -1, 13.

The keys happen to form a binary search tree, which matters in exactly one place below. Figure 1 draws every node in a column of its own; the dashed path and the coloured dots are explained in the next section.

![The running tree: root 8 with children 3 and 10; 3 has children 1 and 6; 6 has children 4 and 7; 10 has a right child 14, whose left child is 13. A dashed path starts left of the root, runs around the outside of the tree and ends right of the root. Every node has a blue dot on its left side, a green dot underneath and an orange dot on its right side. Below the tree: pre-order (left side) 8 3 1 6 4 7 10 14 13; in-order (underneath) 1 3 4 6 7 8 10 13 14; post-order (right side) 1 4 7 6 3 13 14 10 8.](figures/walker.svg)

*Figure 1. The running tree and the walk around it. Each order lists the nodes as the walk passes one kind of dot.*

## Pre-order, in-order and post-order {#depth-first}

The three depth-first traversals share one recursive shape: to traverse a tree, traverse its left subtree and its right subtree, and visit the root at one of three moments.

- **Pre-order** visits the root first, then traverses the left subtree, then the right subtree (root, left, right).
- **In-order** traverses the left subtree, visits the root, then traverses the right subtree (left, root, right).
- **Post-order** traverses the left subtree, then the right subtree, and visits the root last (left, right, root).

To visit a node means to do whatever the program needs with it; here it prints the key. In C the three functions differ only in where the `printf` stands. The node type, `struct node`, has the fields `key`, `left` and `right`; the full program shows its declaration.

```c id="recursive"
void preorder(struct node *root)
{
    if (root == NULL)
        return;
    printf("%d ", root->key);
    preorder(root->left);
    preorder(root->right);
}

void inorder(struct node *root)
{
    if (root == NULL)
        return;
    inorder(root->left);
    printf("%d ", root->key);
    inorder(root->right);
}

void postorder(struct node *root)
{
    if (root == NULL)
        return;
    postorder(root->left);
    postorder(root->right);
    printf("%d ", root->key);
}
```

<details><summary>Full program</summary>

```c title="traverse.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    struct node *left, *right;
};

void preorder(struct node *root)
{
    if (root == NULL)
        return;
    printf("%d ", root->key);
    preorder(root->left);
    preorder(root->right);
}

void inorder(struct node *root)
{
    if (root == NULL)
        return;
    inorder(root->left);
    printf("%d ", root->key);
    inorder(root->right);
}

void postorder(struct node *root)
{
    if (root == NULL)
        return;
    postorder(root->left);
    postorder(root->right);
    printf("%d ", root->key);
}

static struct node *new_node(int key)
{
    struct node *t = malloc(sizeof *t);
    if (t == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(EXIT_FAILURE);
    }
    t->key = key;
    t->left = t->right = NULL;
    return t;
}

/* a[i] is a key, or -1 for no node; the children of index i are at 2i + 1 and 2i + 2 */
static struct node *build(const int *a, int n, int i)
{
    if (i >= n || a[i] == -1)
        return NULL;
    struct node *t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

/* post-order uses: a node's answer needs its children's answers first */
static int size(const struct node *t)
{
    return t == NULL ? 0 : 1 + size(t->left) + size(t->right);
}

static int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int hl = height(t->left), hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
}

static void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);                    /* both children are gone; now the node itself */
}

int main(void)
{
    const int a[] = {8, 3, 10, 1, 6, -1, 14, -1, -1, 4, 7, -1, -1, 13};
    struct node *root = build(a, (int)(sizeof a / sizeof a[0]), 0);

    printf("pre-order:  ");
    preorder(root);
    printf("\nin-order:   ");
    inorder(root);
    printf("\npost-order: ");
    postorder(root);
    printf("\n%d nodes, height %d\n", size(root), height(root));
    free_tree(root);
    return 0;
}
```

```text output-of="traverse.c"
pre-order:  8 3 1 6 4 7 10 14 13
in-order:   1 3 4 6 7 8 10 13 14
post-order: 1 4 7 6 3 13 14 10 8
9 nodes, height 4
```

</details>

For the running tree, pre-order gives 8 3 1 6 4 7 10 14 13, in-order gives 1 3 4 6 7 8 10 13 14, and post-order gives 1 4 7 6 3 13 14 10 8. It is worth working out one of them by hand. Pre-order prints 8 and then the whole left subtree before anything on the right. That subtree has root 3, so 3 comes next, then the left subtree of 3 (just 1), then the right subtree of 3 in pre-order (6, 4, 7). Only then does the right subtree of the root begin: 10, then its right subtree, which is 14 followed by its left child 13.

Three facts follow straight from the definitions. Pre-order always starts with the root, and post-order always ends with it. In-order starts with the leftmost node, the one reached by following left links from the root until there are none (1 here). In all three orders the left subtree comes before the right; swapping them gives three mirror orders, and one of them, root, right, left, is put to work later in the chapter.

### The walk around the tree {#walker}

There is a way to read all three orders off a drawing without running the recursion. Picture a walker who starts just to the left of the root and walks around the outside of the tree, close to the edges, first down the left side and finally back up the right side. The walker passes each node three times: on its left side on the way down, underneath it between its two subtrees, and on its right side on the way back up. A missing child changes nothing; the walker simply goes round underneath the node where the child would be.

Pre-order lists each node when the walker passes its left side, in-order when the walker passes underneath it, and post-order when the walker passes its right side. Figure 1 marks the three passes with blue, green and orange dots. The three passes are the three moments of the recursive call: the call arriving, the pause between its two recursive calls, and the call about to return. This is why the three functions make exactly the same calls in the same order. Only the line that prints moves.

Figure 1 places every node in its own column, ordered by in-order, so reading the keys from left to right across the drawing gives in-order. In the running tree those keys are also sorted, 1 3 4 6 7 8 10 13 14, because the tree is a [binary search tree](/binary-search-trees#bst-property): every key in a node's left subtree is smaller than the node's key and every key in its right subtree is larger. For a tree without that property, in-order is still the left-to-right reading of the drawing, but nothing makes it sorted.

<StruxReplay input="verify/strux/inorder-lopsided.json" label="Watch the in-order walk in Strux" />

<Quiz id="q1" />

### Cost: time and stack space {#dfs-cost}

Apart from its two recursive calls, each call does a constant amount of work, so the running time is proportional to the number of calls. There is one call for each node and one for each empty child. A tree of $n$ nodes has $2n$ child links, and every node except the root is the child of exactly one node, so $n - 1$ links are used and $n + 1$ are `NULL` (the [counting rule](/introduction-to-trees#leaves) of the previous chapter). The number of calls is therefore

$$
n + (n + 1) = 2n + 1.
$$

For the running tree that is 19 calls, 10 of them on empty subtrees. A depth-first traversal takes $\Theta(n)$ time on every tree, whatever its shape.

Space is a different matter. The calls that are active at any moment lie along one path from the root downward, one stack frame per node on the path, plus one for an empty child at the bottom. The [auxiliary space](/performance-of-algorithms#stack-space) is therefore $\Theta(h)$ for a tree of height $h$: 4 frames of nodes for the running tree. A balanced tree has height about $\log_2 n$, so the best case is $\Theta(\log n)$. A chain, in which every node has a single child, has height $n$, so the worst case is $\Theta(n)$. A recursive traversal of a chain of a million nodes needs a million frames at once, which can exceed the default size of the call stack and [crash the program](/recursion-in-c#stack-overflow). The iterative versions below keep their stack on the heap, where it can be as large as memory allows.

<Quiz id="q2" />

## What each order is for {#uses}

The order decides what is already known when a node is visited, and each order fits the problems that need that information.

**Pre-order** visits a node before anything below it. To copy a tree, a program can create the copy of each node when it reaches it and attach it straight away, because the copy of its parent already exists. For the same reason pre-order is the usual way to save a tree to a file and rebuild it later, as [the tree problems chapter](/binary-tree-problems#serialize) does with a marker for each empty child. Printing a folder hierarchy with every folder above its indented contents is a pre-order traversal of the folder tree.

**Post-order** visits a node after everything below it. It is the order for every computation in which a node's answer depends on its children's answers. The size of a tree is 1 plus the sizes of its two subtrees, and its height is 1 plus the larger of their heights; the full program above computes both in post-order. Freeing a tree is post-order too: `free_tree` frees the left subtree, then the right subtree, and only then the node itself. Freeing the node first would leave the program reading `t->left` from freed memory, which is undefined behaviour. Deleting a folder works the same way, since a folder can be removed only after its contents.

**In-order** visits a node between its two subtrees. On a binary search tree it lists the keys in increasing order, which is how a BST is printed sorted. On an expression tree it gives the infix form, as the [expression trees](#expression-trees) section shows.

**Level order** visits the nodes by depth, so it answers questions about levels: which nodes lie at depth 2, how wide the widest level is, which leaf is closest to the root, or which nodes can be seen from the [right side of the tree](/binary-tree-problems#top-down).

A single traversal does not determine a tree. The pre-order sequence 1 2 fits both a root 1 with left child 2 and a root 1 with right child 2. With distinct keys, in-order together with either pre-order or post-order does determine the tree: pre-order (or post-order) names the root, and the root's position in the in-order sequence splits the remaining keys into the left and the right subtree. [The tree problems chapter](/binary-tree-problems#rebuild) rebuilds trees this way. Pre-order and post-order together are not enough, because the two trees just described both have pre-order 1 2 and post-order 2 1.

## In-order with an explicit stack {#iterative-inorder}

A recursive traversal keeps its unfinished work on the call stack. An iterative version keeps the same information on a stack of its own, an [array stack](/introduction-to-stacks#array-stack) whose `top` starts at -1. That has two benefits: the depth of the tree is no longer limited by the size of the call stack, and the traversal can stop between two visits and continue later, which is how an iterator over a tree works (Problem 2 of [the BST chapter](/binary-search-trees#interview) builds one).

For in-order, the stack holds the nodes that are waiting for their turn, the ones whose left subtree is being traversed. The loop repeats three moves:

1. **Dive.** From the current node, push it and go to its left child, again and again until the link is `NULL`.
2. **Pop and visit.** The node on top of the stack has its left subtree finished, so pop it and visit it.
3. **Turn right.** Continue from its right child, which starts the next dive.

```c id="inorder-iter"
/* in-order without recursion: the stack holds the nodes still waiting
   for their turn, the ones whose left subtree is being printed */
void inorder_iter(struct node *root, struct node **stack)
{
    int top = -1;
    struct node *cur = root;
    while (cur != NULL || top >= 0) {
        while (cur != NULL) {           /* dive left, pushing every node */
            stack[++top] = cur;
            cur = cur->left;
        }
        cur = stack[top--];             /* its left subtree is done */
        printf("%d ", cur->key);
        cur = cur->right;               /* now the right subtree */
    }
}
```

The iterative functions take their stack from the caller, which counts the nodes and allocates room for $n$ pointers with `malloc`. That is always enough, because no node is pushed twice, so a deep tree cannot overflow a fixed-size array the way it would overflow a declaration such as `struct node *stack[100]`.

On the running tree the first dive pushes 8, 3 and 1. The table shows what the stack holds just after each pop, from bottom to top.

| visited | stack after the pop |
|---|---|
| 1 | 8 3 |
| 3 | 8 |
| 4 | 8 6 |
| 6 | 8 |
| 7 | 8 |
| 8 | empty |
| 10 | empty |
| 13 | 14 |
| 14 | empty |

After 3 is visited, the walk turns right to 6, whose dive pushes 6 and 4. After 8 is visited, the stack is empty, but the current node is 10, so the loop goes on until both the stack and the current node are exhausted.

The stack never holds more nodes than the height of the tree. Every node on the stack is waiting for its left subtree, and that subtree contains the current position, so all the nodes on the stack are ancestors of the current position and lie on one path from the root. A path has at most $h$ nodes. Here the stack holds at most 3 nodes (8, 3 and 1, and later 8, 6 and 4), below the height 4. The shape matters: in a chain of left children the first dive pushes every node, so the stack reaches $n$, while in a chain of right children it never holds more than one node. Each node is pushed once and popped once, so the time is $\Theta(n)$.

<StruxReplay input="verify/strux/inorder-stack-lopsided.json" label="Watch the stack in Strux" />

<Quiz id="q3" />

## Pre-order and post-order with explicit stacks {#iterative-pre-post}

Pre-order is easier than in-order without recursion, because a node is visited the moment it comes off the stack. Pop a node, visit it, and push its children. The right child goes in first, so that the left child comes out first and its whole subtree is finished before the right child reaches the top again.

```c id="preorder-iter"
/* pre-order without recursion: pop, print, push the children */
void preorder_iter(struct node *root, struct node **stack)
{
    int top = -1;
    if (root == NULL)
        return;
    stack[++top] = root;
    while (top >= 0) {
        struct node *cur = stack[top--];
        printf("%d ", cur->key);
        if (cur->right != NULL)         /* right first, so that left */
            stack[++top] = cur->right;  /* comes out first */
        if (cur->left != NULL)
            stack[++top] = cur->left;
    }
}
```

On the running tree, visiting 8 leaves 10 and 3 on the stack (3 on top), visiting 3 leaves 10, 6 and 1, and visiting 1 leaves 10 and 6. The stack never holds more than 3 nodes, and the output is 8 3 1 6 4 7 10 14 13, as with recursion.

Post-order is harder, because a node may be visited only after both of its subtrees, so the traversal meets it twice before it can visit it. The simplest iterative version starts from an observation about the definitions. Post-order (left, right, root) read backwards is root, right, left, which is pre-order with the two subtrees swapped. So run the pre-order loop with the pushes swapped (left first, so that right comes out first), and instead of printing each node, push it onto a second stack. Popping the second stack then produces root, right, left in reverse, which is post-order.

```c id="postorder-iter"
/* post-order without recursion: s1 yields root-right-left, and s2
   reverses that into left-right-root */
void postorder_iter(struct node *root, struct node **s1, struct node **s2)
{
    int top1 = -1, top2 = -1;
    if (root == NULL)
        return;
    s1[++top1] = root;
    while (top1 >= 0) {
        struct node *cur = s1[top1--];
        s2[++top2] = cur;
        if (cur->left != NULL)
            s1[++top1] = cur->left;
        if (cur->right != NULL)
            s1[++top1] = cur->right;
    }
    while (top2 >= 0)
        printf("%d ", s2[top2--]->key);
}
```

<details><summary>Full program</summary>

```c title="iterative.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    struct node *left, *right;
};

/* in-order without recursion: the stack holds the nodes still waiting
   for their turn, the ones whose left subtree is being printed */
void inorder_iter(struct node *root, struct node **stack)
{
    int top = -1;
    struct node *cur = root;
    while (cur != NULL || top >= 0) {
        while (cur != NULL) {           /* dive left, pushing every node */
            stack[++top] = cur;
            cur = cur->left;
        }
        cur = stack[top--];             /* its left subtree is done */
        printf("%d ", cur->key);
        cur = cur->right;               /* now the right subtree */
    }
}

/* pre-order without recursion: pop, print, push the children */
void preorder_iter(struct node *root, struct node **stack)
{
    int top = -1;
    if (root == NULL)
        return;
    stack[++top] = root;
    while (top >= 0) {
        struct node *cur = stack[top--];
        printf("%d ", cur->key);
        if (cur->right != NULL)         /* right first, so that left */
            stack[++top] = cur->right;  /* comes out first */
        if (cur->left != NULL)
            stack[++top] = cur->left;
    }
}

/* post-order without recursion: s1 yields root-right-left, and s2
   reverses that into left-right-root */
void postorder_iter(struct node *root, struct node **s1, struct node **s2)
{
    int top1 = -1, top2 = -1;
    if (root == NULL)
        return;
    s1[++top1] = root;
    while (top1 >= 0) {
        struct node *cur = s1[top1--];
        s2[++top2] = cur;
        if (cur->left != NULL)
            s1[++top1] = cur->left;
        if (cur->right != NULL)
            s1[++top1] = cur->right;
    }
    while (top2 >= 0)
        printf("%d ", s2[top2--]->key);
}

static struct node *new_node(int key)
{
    struct node *t = malloc(sizeof *t);
    if (t == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(EXIT_FAILURE);
    }
    t->key = key;
    t->left = t->right = NULL;
    return t;
}

/* a[i] is a key, or -1 for no node; the children of index i are at 2i + 1 and 2i + 2 */
static struct node *build(const int *a, int n, int i)
{
    if (i >= n || a[i] == -1)
        return NULL;
    struct node *t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

static int size(const struct node *t)
{
    return t == NULL ? 0 : 1 + size(t->left) + size(t->right);
}

static void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

int main(void)
{
    const int a[] = {8, 3, 10, 1, 6, -1, 14, -1, -1, 4, 7, -1, -1, 13};
    struct node *root = build(a, (int)(sizeof a / sizeof a[0]), 0);
    int n = size(root);

    /* room for n pointers is always enough; no fixed limit */
    struct node **s1 = malloc((size_t)(n > 0 ? n : 1) * sizeof *s1);
    struct node **s2 = malloc((size_t)(n > 0 ? n : 1) * sizeof *s2);
    if (s1 == NULL || s2 == NULL) {
        fprintf(stderr, "out of memory\n");
        return EXIT_FAILURE;
    }
    printf("pre-order:  ");
    preorder_iter(root, s1);
    printf("\nin-order:   ");
    inorder_iter(root, s1);
    printf("\npost-order: ");
    postorder_iter(root, s1, s2);
    printf("\n");
    free(s1);
    free(s2);
    free_tree(root);
    return 0;
}
```

```text output-of="iterative.c"
pre-order:  8 3 1 6 4 7 10 14 13
in-order:   1 3 4 6 7 8 10 13 14
post-order: 1 4 7 6 3 13 14 10 8
```

</details>

For the running tree the first stack produces 8 10 14 13 3 6 7 4 1, and the second stack turns that round into 1 4 7 6 3 13 14 10 8. The price is space. The second stack holds every node before the first one is printed, so this version needs $\Theta(n)$ auxiliary space on every tree, where the recursive post-order needs $\Theta(h)$.

> [!DEEPER] Going deeper: post-order with one stack
> A post-order with a single stack and $\Theta(h)$ space is a classic interview follow-up. Keep a pointer `last` to the node visited most recently. Dive left as in in-order, pushing every node. Then look at the top node without popping it. If it has a right child and that child is not `last`, its right subtree has not been traversed yet, so move to the right child and dive again. Otherwise both subtrees are finished: pop the node, visit it, and set `last` to it. The test against `last` is what separates the two arrivals at a node, the first from its left subtree and the second from its right subtree. The stack again holds only ancestors of the current position, so it never exceeds $h$.

> [!STRUX] Practice in Strux
> - [Pre-order, recursive and with a stack](strux:compare/bt-preorder,bt-preorder-iter) runs both side by side; type the running tree's array into both and check that the stack never holds more than three nodes.
> - [Post-order, recursive and with two stacks](strux:compare/bt-postorder,bt-postorder-iter) shows the second stack filling with every node before anything is printed.
> - [In-order with a stack](strux:topic/bt-inorder-iter) has a preset "Chain to the left"; predict the largest stack size before you play it.

<Quiz id="q4" />

## Level order with a queue {#level-order}

Level order visits the root, then every node at depth 1 from left to right, then every node at depth 2, and so on. For the running tree it gives 8, then 3 10, then 1 6 14, then 4 7 13. A stack cannot produce this order: the children of 3 must wait until 10, which was found at the same time as 3, has been visited. A [queue](/introduction-to-queues#queue-adt) gives exactly this behaviour, since nodes leave it in the order in which they were found. The loop takes a node from the front, visits it, and puts its children at the back.

To print the tree one level at a time, the loop uses one more fact. When the last node of a level has been taken from the queue and its children added, the queue holds the next level and nothing else. So at the start of each level the loop records how many nodes are waiting, `rear - front`, and takes exactly that many before it prints a separator.

```c id="level-order"
/* level order, one level per group; queue has room for every node */
void level_order(struct node *root, struct node **queue)
{
    int front = 0, rear = 0;
    if (root == NULL)
        return;
    queue[rear++] = root;
    while (front < rear) {
        int width = rear - front;       /* the nodes of one level */
        for (int i = 0; i < width; i++) {
            struct node *cur = queue[front++];
            printf("%d ", cur->key);
            if (cur->left != NULL)
                queue[rear++] = cur->left;
            if (cur->right != NULL)
                queue[rear++] = cur->right;
        }
        fputs(front < rear ? "| " : "\n", stdout);
    }
}
```

<details><summary>Full program</summary>

```c title="levels.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    struct node *left, *right;
};

/* level order, one level per group; queue has room for every node */
void level_order(struct node *root, struct node **queue)
{
    int front = 0, rear = 0;
    if (root == NULL)
        return;
    queue[rear++] = root;
    while (front < rear) {
        int width = rear - front;       /* the nodes of one level */
        for (int i = 0; i < width; i++) {
            struct node *cur = queue[front++];
            printf("%d ", cur->key);
            if (cur->left != NULL)
                queue[rear++] = cur->left;
            if (cur->right != NULL)
                queue[rear++] = cur->right;
        }
        fputs(front < rear ? "| " : "\n", stdout);
    }
}

static struct node *new_node(int key)
{
    struct node *t = malloc(sizeof *t);
    if (t == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(EXIT_FAILURE);
    }
    t->key = key;
    t->left = t->right = NULL;
    return t;
}

/* a[i] is a key, or -1 for no node; the children of index i are at 2i + 1 and 2i + 2 */
static struct node *build(const int *a, int n, int i)
{
    if (i >= n || a[i] == -1)
        return NULL;
    struct node *t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

static int size(const struct node *t)
{
    return t == NULL ? 0 : 1 + size(t->left) + size(t->right);
}

static void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

int main(void)
{
    const int a[] = {8, 3, 10, 1, 6, -1, 14, -1, -1, 4, 7, -1, -1, 13};
    struct node *root = build(a, (int)(sizeof a / sizeof a[0]), 0);
    int n = size(root);
    struct node **queue = malloc((size_t)(n > 0 ? n : 1) * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        return EXIT_FAILURE;
    }
    level_order(root, queue);
    free(queue);
    free_tree(root);
    return 0;
}
```

```text output-of="levels.c"
8 | 3 10 | 1 6 14 | 4 7 13
```

</details>

The program prints `8 | 3 10 | 1 6 14 | 4 7 13`. Figure 2 shows the queue at the start of each level, where it holds exactly that level. Every node enters and leaves the queue once, so the time is $\Theta(n)$. For the same reason a plain array of $n$ slots is enough: `front` and `rear` only move forward and never need to wrap around as in a [circular queue](/introduction-to-queues#circular-queue). The queue is a local variable of the call, so the function can be called again on the same tree or on another one.

![The running tree on four coloured bands, one per depth: depth 0 holds 8, depth 1 holds 3 and 10, depth 2 holds 1, 6 and 14, depth 3 holds 4, 7 and 13. Below, four rows show the queue at the start of each level, front on the left: 8 (width 1); 3, 10 (width 2); 1, 6, 14 (width 3); 4, 7, 13 (width 3).](figures/levels.svg)

*Figure 2. Level order on the running tree. When a level starts, the queue holds that level and nothing else.*

The queue's length is what level order costs in space. Between the starts of two levels, the queue holds the rest of one level and the part of the next level found so far. If the widest level has $w$ nodes, the queue holds all $w$ of them when that level starts and never more than $2w$, so the space is $\Theta(w)$. On the running tree it never exceeds 3. A perfect tree of height $h$ has $2^{h-1}$ nodes on its bottom level, which is $(n + 1)/2$ when $n = 2^h - 1$, so level order needs $\Theta(n)$ space there, while a depth-first traversal of the same tree needs only $\Theta(h) = \Theta(\log n)$. On a chain the situation is reversed: the queue never holds more than one node, while a depth-first traversal needs $\Theta(n)$. Which family is cheaper in memory depends on whether the tree is wide or deep.

Level order is breadth-first search on a tree. [Graph traversal](/graph-traversal#bfs) uses the same queue on graphs, where a node can be reached along several paths and must be marked the first time it is found.

<StruxReplay input="verify/strux/levelorder-lopsided.json" label="Watch the queue in Strux" />

> [!STRUX] Practice in Strux
> - [Level order against pre-order with a stack](strux:compare/bt-levelorder,bt-preorder-iter) runs a queue and a stack on the same tree; type in a full tree of seven nodes and compare how full each one gets.
> - [Binary trees](strux:course/trees) is a guided course through every traversal of this chapter, with a note on what to watch at each step.

<Quiz id="q5" />

## Expression trees {#expression-trees}

An arithmetic expression built from binary operators has the shape of a tree. Each operator is an internal node whose two children are its operands, and the numbers are the leaves. The expression $(3 + 4) \times (5 - 2)$ has $\times$ at the root, because it is applied last. Its left subtree is the tree of $3 + 4$ and its right subtree the tree of $5 - 2$ (bottom of Figure 3). Brackets do not appear in the tree, because its shape already records which operator applies to which operands.

Every internal node has exactly two children, so the tree of an expression with binary operators is a full binary tree. A full binary tree has one more leaf than it has internal nodes ([trees and binary trees](/introduction-to-trees#leaves) proves this), so an expression with $k$ operands has $k - 1$ operators and $2k - 1$ nodes. The example has 4 operands, 3 operators and 7 nodes.

The three depth-first traversals read the tree out in the three notations of [the expressions chapter](/infix-prefix-postfix-expressions#notations):

- pre-order gives the prefix form `* + 3 4 - 5 2`;
- post-order gives the postfix form `3 4 + 5 2 - *`;
- in-order gives the infix form, but only once brackets are added.

Prefix and postfix need no brackets: every operator takes exactly two operands, so a scan with a stack always finds where each operand ends, and the next section rebuilds the tree from postfix in exactly this way. Bare in-order loses the grouping. For the tree of the postfix string `2 3 + 4 *`, which computes $(2 + 3) \times 4 = 20$, bare in-order prints `2 + 3 * 4`, and with the usual precedence that string means $2 + 12 = 14$. For the running example bare in-order prints `3 + 4 * 5 - 2`, a different expression that by coincidence also has the value 21. The fix is to print a bracket pair around every operator node: an opening bracket, the left subtree, the operator, the right subtree and a closing bracket. That gives `((3 + 4) * (5 - 2))`, with more brackets than needed but never a wrong grouping. Printing only the necessary brackets requires comparing each operator's precedence and associativity with its parent's.

### Building the tree from postfix {#build-postfix}

A postfix string turns into its tree with one stack of pointers to subtrees. The procedure is the stack evaluation of [postfix expressions](/infix-prefix-postfix-expressions#postfix-evaluation), except that it combines subtrees where the evaluation combines values. It scans the string from left to right:

1. An operand becomes a tree of one node, which is pushed.
2. An operator pops two trees. The first one popped is its right operand and the second its left operand. A new node holding the operator gets them as children and is pushed.
3. At the end exactly one tree must be left on the stack, and it is the whole expression.

Figure 3 traces `3 4 + 5 2 - *`. The operands 3 and 4 are pushed; `+` pops 4 and then 3 and pushes the tree of $3 + 4$; 5 and 2 are pushed; `-` pops 2 and then 5 and pushes the tree of $5 - 2$; finally `*` pops both and pushes the whole tree.

![Seven columns, one per token of 3 4 + 5 2 − ×, each showing the stack after that token, top at the top: [3]; [3, 4]; [3+4]; [3+4, 5]; [3+4, 5, 2]; [3+4, 5−2]; and a single entry (3+4)×(5−2). Below, the finished tree: × at the root, + on the left with leaves 3 and 4, − on the right with leaves 5 and 2.](figures/expr-build.svg)

*Figure 3. Building the tree of the postfix string 3 4 + 5 2 − ×. Each stack entry is a pointer to a subtree, labelled with the expression it holds.*

```c id="build-postfix"
/* Build the tree of a postfix string of one-digit operands and + - * /.
   Returns NULL if the string is malformed. stack: room for strlen(s) nodes. */
struct enode *build(const char *s, struct enode **stack)
{
    int top = -1;
    for (; *s != '\0'; s++) {
        if (*s == ' ')
            continue;
        bool digit = isdigit((unsigned char)*s);
        if (!digit && (strchr("+-*/", *s) == NULL || top < 1))
            break;                      /* bad character, or too few operands */
        struct enode *t = new_enode(*s);
        if (!digit) {
            t->right = stack[top--];    /* popped first: the right operand */
            t->left = stack[top--];
        }
        stack[++top] = t;
    }
    if (*s == '\0' && top == 0)
        return stack[0];
    while (top >= 0)                    /* malformed: free what was built */
        free_tree(stack[top--]);
    return NULL;
}
```

The node type `struct enode` holds a `char op`, a digit or an operator, and the two links. The function rejects a malformed string instead of reading past the bottom of the stack. An operator that finds fewer than two trees, such as the `-` in `34+-`, stops the scan; so does any character that is neither a digit, an operator nor a space. A string that leaves more than one tree, such as `345+`, which leaves 3 and the tree of $4 + 5$, is rejected at the end. In every failure the trees built so far are freed and the function returns `NULL`. The order of the two pops matters for `-` and `/`: in `8 2 /` the first tree popped is 2, so it becomes the right operand and the tree computes $8 / 2 = 4$.

Each token costs constant time, so a string of $m$ characters takes $\Theta(m)$ time, and the stack never holds more than one entry per character. A prefix string is built the same way scanning from right to left, with one change: the first tree popped is now the left operand. An infix string is first converted to postfix with the operator stack of the [shunting-yard algorithm](/infix-prefix-postfix-expressions#infix-to-postfix), or both stacks run together and the conversion builds nodes instead of printing operators.

### Evaluating the tree {#evaluate}

An operator can be applied only when both of its operands are known, so evaluation is a post-order traversal: evaluate the left subtree, evaluate the right subtree, then apply the operator at the root. Division by zero is reported through the return value and the result travels through a pointer, so no special number has to be reserved to signal the error.

```c id="evaluate"
/* Evaluate by post-order: both operands first, then the operator.
   Returns false on division by zero. */
bool eval(const struct enode *t, int *out)
{
    if (isdigit((unsigned char)t->op)) {
        *out = t->op - '0';
        return true;
    }
    int a, b;
    if (!eval(t->left, &a) || !eval(t->right, &b))
        return false;
    switch (t->op) {
    case '+': *out = a + b; return true;
    case '-': *out = a - b; return true;
    case '*': *out = a * b; return true;
    default:                            /* '/' */
        if (b == 0)
            return false;
        *out = a / b;
        return true;
    }
}
```

For the running expression the `+` node returns 7, the `-` node returns 3, and the root returns $7 \times 3 = 21$. The full program below builds and evaluates several strings and prints each tree in all three notations.

<SeeLink src="verify/see/exprtree.c" label="Step through the expression tree in See" />

<details><summary>Full program</summary>

```c title="exprtree.c"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct enode {
    char op;                            /* a digit, or one of + - * / */
    struct enode *left, *right;
};

static struct enode *new_enode(char op)
{
    struct enode *t = malloc(sizeof *t);
    if (t == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(EXIT_FAILURE);
    }
    t->op = op;
    t->left = t->right = NULL;
    return t;
}

static void free_tree(struct enode *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* Build the tree of a postfix string of one-digit operands and + - * /.
   Returns NULL if the string is malformed. stack: room for strlen(s) nodes. */
struct enode *build(const char *s, struct enode **stack)
{
    int top = -1;
    for (; *s != '\0'; s++) {
        if (*s == ' ')
            continue;
        bool digit = isdigit((unsigned char)*s);
        if (!digit && (strchr("+-*/", *s) == NULL || top < 1))
            break;                      /* bad character, or too few operands */
        struct enode *t = new_enode(*s);
        if (!digit) {
            t->right = stack[top--];    /* popped first: the right operand */
            t->left = stack[top--];
        }
        stack[++top] = t;
    }
    if (*s == '\0' && top == 0)
        return stack[0];
    while (top >= 0)                    /* malformed: free what was built */
        free_tree(stack[top--]);
    return NULL;
}

/* Evaluate by post-order: both operands first, then the operator.
   Returns false on division by zero. */
bool eval(const struct enode *t, int *out)
{
    if (isdigit((unsigned char)t->op)) {
        *out = t->op - '0';
        return true;
    }
    int a, b;
    if (!eval(t->left, &a) || !eval(t->right, &b))
        return false;
    switch (t->op) {
    case '+': *out = a + b; return true;
    case '-': *out = a - b; return true;
    case '*': *out = a * b; return true;
    default:                            /* '/' */
        if (b == 0)
            return false;
        *out = a / b;
        return true;
    }
}

static void prefix(const struct enode *t)      /* pre-order */
{
    if (t == NULL)
        return;
    printf(" %c", t->op);
    prefix(t->left);
    prefix(t->right);
}

static void postfix(const struct enode *t)     /* post-order */
{
    if (t == NULL)
        return;
    postfix(t->left);
    postfix(t->right);
    printf(" %c", t->op);
}

static void infix(const struct enode *t)       /* in-order, with brackets */
{
    if (t->left == NULL) {
        printf("%c", t->op);
        return;
    }
    printf("(");
    infix(t->left);
    printf(" %c ", t->op);
    infix(t->right);
    printf(")");
}

static void show(const char *s)
{
    struct enode **stack = malloc((strlen(s) + 1) * sizeof *stack);
    if (stack == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(EXIT_FAILURE);
    }
    struct enode *root = build(s, stack);
    free(stack);
    printf("%s:", s);
    if (root == NULL) {
        printf(" malformed\n");
        return;
    }
    printf("\n  prefix: ");
    prefix(root);
    printf("\n  infix:   ");
    infix(root);
    printf("\n  postfix:");
    postfix(root);
    int v;
    if (eval(root, &v))
        printf("\n  value:   %d\n", v);
    else
        printf("\n  value:   division by zero\n");
    free_tree(root);
}

int main(void)
{
    show("34+52-*");
    show("234*+5-");
    show("34+-");
    show("345+");
    show("82/");
    show("84-22-/");
    return 0;
}
```

```text output-of="exprtree.c"
34+52-*:
  prefix:  * + 3 4 - 5 2
  infix:   ((3 + 4) * (5 - 2))
  postfix: 3 4 + 5 2 - *
  value:   21
234*+5-:
  prefix:  - + 2 * 3 4 5
  infix:   ((2 + (3 * 4)) - 5)
  postfix: 2 3 4 * + 5 -
  value:   9
34+-: malformed
345+: malformed
82/:
  prefix:  / 8 2
  infix:   (8 / 2)
  postfix: 8 2 /
  value:   4
84-22-/:
  prefix:  / - 8 4 - 2 2
  infix:   ((8 - 4) / (2 - 2))
  postfix: 8 4 - 2 2 - /
  value:   division by zero
```

</details>

Evaluating a postfix string with a value stack, as [the expressions chapter](/infix-prefix-postfix-expressions#postfix-evaluation) does, performs the same post-order computation without ever building the tree: at each moment the value stack holds exactly the values that the subtrees on the tree-building stack would return. The tree is worth building when the expression is used more than once, for example evaluated for many values of a variable, simplified, differentiated, or translated into machine instructions. A compiler's parser builds such a tree for every expression in a program, and the later stages of the compiler work on the tree.

<Quiz id="q6" />

## Threaded trees and Morris traversal {#threaded}

A tree of $n$ nodes has $n + 1$ `NULL` links, more than half of its $2n$ links. A **threaded binary tree** puts them to use. In a right-threaded (or single-threaded) tree, every `NULL` right link is replaced by a **thread**, a pointer to the node's in-order successor. In a double-threaded tree, every `NULL` left link also becomes a thread, to the in-order predecessor. Since a thread and a child link are both pointers, each node needs a flag for each threaded link to tell the two apart. Figure 4 shows the right threads of the running tree: 1 to 3, 4 to 6, 7 to 8 and 13 to 14. The key 14 comes last in in-order, so its right link stays `NULL`.

![The running tree with its right threads as dashed purple arrows: from 1 to 3, from 4 to 6, from 7 up to the root 8, and from 13 to 14. The last key in in-order, 14, keeps a NULL right link.](figures/threads.svg)

*Figure 4. A right-threaded tree. Every missing right child becomes a thread to the in-order successor.*

With the threads in place, in-order traversal needs neither recursion nor a stack. Start at the leftmost node. After visiting a node, follow its right link if it is a thread, because that leads straight to the successor. Otherwise go to its right child and then left as far as possible. The traversal takes $\Theta(n)$ time and $O(1)$ extra space. What threading saves is the stack. It does not save memory overall: every node grows by a flag, and insertion and deletion must keep the threads correct.

**Morris traversal** reaches the same $O(1)$ extra space on an ordinary tree by making the threads only while it needs them. Before it descends into a node's left subtree, it finds the node's in-order predecessor, the rightmost node of the left subtree, whose right link is `NULL`, and points that link back at the node. When the walk later arrives back through this thread, it removes the thread, visits the node and moves on to its right subtree. On the running tree the threads it makes are exactly the four of Figure 4, and when it finishes the tree is as it was before. The box below gives the code and the argument for its running time.

<StruxReplay input="verify/strux/morris-lopsided.json" label="Watch Morris traversal in Strux" />

> [!DEEPER] Going deeper: Morris traversal in C, its cost, and threads made permanent
> The function is the version Strux animates, with `pre` declared where it is first used. The test `pre->right != cur` is how Morris tells a thread from a child without a flag: a right link that points back to `cur` can only be the thread made on the way down.
>
> ```c id="morris"
> /* in-order with no stack and no recursion: borrow the empty right
>    pointers of the tree as temporary threads back up */
> void morris(struct node *root)
> {
>     struct node *cur = root;
>     while (cur != NULL) {
>         if (cur->left == NULL) {
>             printf("%d ", cur->key);
>             cur = cur->right;
>         } else {
>             struct node *pre = cur->left;   /* find cur's predecessor */
>             while (pre->right != NULL && pre->right != cur)
>                 pre = pre->right;
>             if (pre->right == NULL) {       /* first visit: make a thread */
>                 pre->right = cur;
>                 cur = cur->left;
>             } else {                        /* back by the thread: cut it */
>                 pre->right = NULL;
>                 printf("%d ", cur->key);
>                 cur = cur->right;
>             }
>         }
>     }
> }
> ```
>
> **Why the time is $\Theta(n)$.** The inner loop looks expensive, but for each node with a left child it walks the right spine of that left subtree exactly twice, once to make the thread and once to find and cut it. Different nodes have different left subtrees, and the right spine of a left subtree belongs to that subtree only, so every edge of the tree lies on at most one such spine. Each edge is therefore walked a constant number of times in total: by the walk itself, and by at most two spine scans.
>
> **What it costs.** Morris traversal writes to the tree while it runs. Another thread of the program reading the tree at the same time sees cycles, the tree cannot be in read-only memory, and a loop that stops early, for example a search that returns as soon as it finds a key, leaves threads behind in the tree. Changing the moment of the visit gives Morris pre-order: print a node when its thread is made (or when it has no left child), instead of when the thread is cut.
>
> **Permanent threads.** Threaded trees were introduced by A. J. Perlis and C. Thornton in 1960, and the stack-free traversal with temporary threads by J. M. Morris in 1979. The program below makes the right threads of Figure 4 permanently, by an in-order walk that remembers the previously visited node and threads its empty right link to the current one, and then traverses the tree with the flag. An empty tree prints nothing. Freeing a threaded tree must not follow a thread, since a thread is not a child.
>
> <details><summary>Full program</summary>
>
> ```c title="threaded.c"
> #include <stdbool.h>
> #include <stdio.h>
> #include <stdlib.h>
>
> /* a right-threaded node: when rthread is true, right is a thread to the
>    in-order successor instead of a child */
> struct tnode {
>     int key;
>     struct tnode *left, *right;
>     bool rthread;
> };
>
> static struct tnode *new_tnode(int key)
> {
>     struct tnode *t = malloc(sizeof *t);
>     if (t == NULL) {
>         fprintf(stderr, "out of memory\n");
>         exit(EXIT_FAILURE);
>     }
>     t->key = key;
>     t->left = t->right = NULL;
>     t->rthread = false;
>     return t;
> }
>
> /* a[i] is a key, or -1 for no node; the children of index i are at 2i + 1 and 2i + 2 */
> static struct tnode *build(const int *a, int n, int i)
> {
>     if (i >= n || a[i] == -1)
>         return NULL;
>     struct tnode *t = new_tnode(a[i]);
>     t->left = build(a, n, 2 * i + 1);
>     t->right = build(a, n, 2 * i + 2);
>     return t;
> }
>
> /* Make the threads: walk in-order, remembering the node visited before.
>    If that node has no right child, its right pointer becomes a thread here. */
> static void add_threads(struct tnode *t, struct tnode **prev)
> {
>     if (t == NULL)
>         return;
>     add_threads(t->left, prev);
>     if (*prev != NULL && (*prev)->right == NULL) {
>         (*prev)->right = t;
>         (*prev)->rthread = true;
>         printf(" %d->%d", (*prev)->key, t->key);
>     }
>     *prev = t;
>     add_threads(t->right, prev);
> }
>
> static struct tnode *leftmost(struct tnode *t)
> {
>     while (t != NULL && t->left != NULL)
>         t = t->left;
>     return t;
> }
>
> /* In-order with neither a stack nor recursion; an empty tree prints nothing. */
> void threaded_inorder(struct tnode *root)
> {
>     struct tnode *cur = leftmost(root);
>     while (cur != NULL) {
>         printf("%d ", cur->key);
>         if (cur->rthread)
>             cur = cur->right;           /* the thread leads to the successor */
>         else
>             cur = leftmost(cur->right); /* first node of the right subtree */
>     }
> }
>
> static void free_tree(struct tnode *t)
> {
>     if (t == NULL)
>         return;
>     free_tree(t->left);
>     if (!t->rthread)                    /* a thread is not a child */
>         free_tree(t->right);
>     free(t);
> }
>
> int main(void)
> {
>     const int a[] = {8, 3, 10, 1, 6, -1, 14, -1, -1, 4, 7, -1, -1, 13};
>     struct tnode *root = build(a, (int)(sizeof a / sizeof a[0]), 0);
>     struct tnode *prev = NULL;
>
>     printf("threads:");
>     add_threads(root, &prev);
>     printf("\nin-order: ");
>     threaded_inorder(root);
>     printf("\nempty tree: ");
>     threaded_inorder(NULL);
>     printf("(nothing)\n");
>     free_tree(root);
>     return 0;
> }
> ```
>
> ```text output-of="threaded.c"
> threads: 1->3 4->6 7->8 13->14
> in-order: 1 3 4 6 7 8 10 13 14
> empty tree: (nothing)
> ```
>
> </details>

<Quiz id="q7" />

## Classic interview questions {#interview}

The four traversals are LeetCode 94 (in-order), 144 (pre-order), 145 (post-order) and 102 (level order). Each is usually asked recursively first and then without recursion, which means the stack versions of this chapter, and the strongest answer to "with $O(1)$ extra space" is Morris traversal. Two variants of level order need one more idea each.

**Problem 1 (LeetCode 107).** Return the levels of a tree from the bottom level up, each level still from left to right. For the running tree the answer is 4 7 13, then 1 6 14, then 3 10, then 8.

> [!SOLUTION] Show solution
>
> 1. Run the level-by-level loop of this chapter and collect each level as a list instead of printing it.
> 2. Reverse the list of levels, keeping every level's own order: the levels 8 | 3 10 | 1 6 14 | 4 7 13 become 4 7 13 | 1 6 14 | 3 10 | 8.
> 3. Reversing the whole sequence of keys instead would give 13 7 4 14 6 1 10 3 8, with every level backwards. That is the usual mistake.
> 4. The time is $\Theta(n)$ and the extra space $\Theta(n)$ for the output, plus the queue.

**Problem 2 (LeetCode 103).** Print the levels in zigzag order: the first level from left to right, the next from right to left, and so on. For the running tree the answer is 8, then 10 3, then 1 6 14, then 13 7 4.

> [!SOLUTION] Show solution
>
> 1. Keep the queue exactly as in level order, so that every level still enters it from left to right. Changing the order in which children are added would scramble the next level.
> 2. Collect each level in an array of `width` slots. At even depths (0, 2, ...) write the $i$-th node taken from the queue into slot $i$; at odd depths write it into slot `width - 1 - i`. Then print the array.
> 3. On the running tree, depth 1 is taken as 3, 10 and written as 10 3, and depth 3 is taken as 4, 7, 13 and written as 13 7 4.
> 4. Every node is still enqueued and dequeued once, so the time stays $\Theta(n)$. A version with two stacks, one per direction, works too, but the children must then be pushed left first on one stack and right first on the other.

**Problem 3 (a follow-up to LeetCode 230, the [k-th smallest key](/binary-search-trees#order-queries) of a BST).** Find the $k$-th node in in-order with $O(1)$ extra space. What must the Morris version do differently from a recursive search that simply returns when it has counted $k$ nodes?

> [!SOLUTION] Show solution
>
> 1. Run Morris traversal and count the visits. When the count reaches $k$, remember the node.
> 2. Do not return at that point. Some threads may still be in the tree: every node whose left subtree contains the current position has its predecessor pointing back at it. Returning would leave the tree with cycles.
> 3. Either continue the walk to the end without visiting (it removes every thread it made), or follow the remaining threads back and cut each one.
> 4. Continuing costs $\Theta(n)$ time in every case, against $O(h + k)$ for the stack version, which is the price of the $O(1)$ space.

The next chapter, [recursive tree problems](/binary-tree-problems), builds on these four orders. Most of its problems are post-order computations that combine the answers of the two subtrees, such as the [diameter](/binary-tree-problems#diameter) and the [balance check](/binary-tree-problems#balanced), and level order returns there as the [view of a tree from its right side](/binary-tree-problems#top-down).
