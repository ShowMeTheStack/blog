---
title: "Binary Search Trees"
slug: "binary-search-trees"
date: "2026-12-14"
updated: "2026-12-14"
description: "A binary search tree keeps keys in linked nodes so that every comparison discards a whole subtree. This chapter builds search, insert, delete and the order queries in C, shows why every operation costs the height of the tree, and explains when that height stays small."
tags: [data-structures, trees, binary-search-tree, bst, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 29
teaches: [bst-property, bst-search, bst-insert, bst-delete-three-cases, min-max, inorder-successor-predecessor, floor-ceiling, kth-smallest, range-query-bst, bst-cost-equals-height, skewed-bst-from-sorted-input, duplicate-key-policy, validate-bst, bst-from-sorted-array, bst-vs-sorted-array, expected-height-random-insertion]
mentions: [binary-tree, height-depth-level, inorder, binary-search, binary-tree-min-height, linked-representation, loop-invariant, lowest-common-ancestor, iterative-inorder-with-stack, average-case-analysis, quick-sort, avl-invariant, red-black-trees-in-libraries, randomized-bst-expected-depth]
prerequisites: [introduction-to-trees, binary-tree-traversals, binary-search]
merged_from: []
---

[Binary search](/binary-search) finds a key among n sorted values with about $\log_2 n$ comparisons, but inserting a new value into a sorted array means shifting every larger value one place to the right. A binary search tree stores the keys in linked nodes instead. A search still discards a large part of the keys at every comparison, and an insert or a delete changes only a few links. This chapter builds the standard operations in C, shows that each of them costs the height of the tree, and explains when that height stays small.

**Prerequisites:** [Trees and binary trees](/introduction-to-trees) for the linked node and for height, which this series counts in nodes (an empty tree has height 0 and a single node height 1), and [binary tree traversals](/binary-tree-traversals) for the in-order walk.

## The search-tree property {#bst-property}

> [!DEFINITION] Binary search tree
> A binary search tree (BST) is a binary tree with a key in every node such that, for every node $x$, every key in the left subtree of $x$ is smaller than the key of $x$, and every key in the right subtree of $x$ is larger.

The condition is about whole subtrees. Comparing a node with its two children is not enough, and the section on [checking a tree](#validate) shows a tree that passes the child test and is still broken. The definition also assumes that the keys are distinct; trees that must hold equal keys need a rule, which the section on [equal keys](#duplicates) gives.

The running example inserts the keys 50, 30, 70, 20, 40, 60 and 80, in that order, into an empty tree. The first key becomes the root. Every later key starts at the root and moves left when it is smaller and right when it is larger, until it finds an empty place. The result is the perfect tree of height 3 in Figure 1.

![A binary search tree with root 50. Its left child 30 has children 20 and 40, and its right child 70 has children 60 and 80. The search for 60 is drawn as a highlighted path from 50 to 70 to 60. The search for 45 goes from 50 to 30 to 40 and ends at the empty right child of 40, drawn as a dashed circle. Below the tree, the keys appear in sorted order, 20, 30, 40, 50, 60, 70, 80, with a mark between 40 and 50 where 45 would fit.](figures/bst-search.svg)

*Figure 1. The running tree. The search for 60 looks at three nodes; the search for 45 ends at an empty link, which corresponds to the gap between 40 and 50 in sorted order.*

The in-order walk of [the traversals chapter](/binary-tree-traversals) visits the left subtree, then the node, then the right subtree. On this tree it prints 20, 30, 40, 50, 60, 70, 80, which is the sorted order. This holds for every BST.

> [!THEOREM] In-order is sorted
> A binary tree with distinct keys is a binary search tree if and only if its in-order sequence is strictly increasing.

The forward direction is an induction on the number of nodes. The empty tree gives an empty sequence. For a non-empty tree with root key $r$, the in-order sequence is the sequence of the left subtree, then $r$, then the sequence of the right subtree. Both subtrees are BSTs, so by induction their sequences are increasing; every key of the first is smaller than $r$ and every key of the second is larger, so the whole sequence is increasing. For the converse, take any node $x$: in the in-order sequence, the keys of its left subtree come just before $x$ and the keys of its right subtree just after it, so in an increasing sequence they are smaller and larger than $x$.

The theorem gives two things used later: printing a BST in order sorts its keys in $\Theta(n)$ time, and checking that an in-order walk is increasing is one way to test whether a tree is a BST.

## Searching: one path from the root {#search}

A search compares the key with the root. If they are equal, the search is over. If the key is smaller, it can only be in the left subtree, because every key in the right subtree is larger than the root; the root and its whole right subtree are ruled out with one comparison. A larger key rules out the root and its left subtree in the same way.

The search for 60 in Figure 1 looks at 50 (60 is larger, go right), at 70 (smaller, go left) and finds 60 at the third node. The search for 45 looks at 50 (go left), 30 (go right) and 40 (go right), and then reaches the empty right link of 40. The key is not in the tree.

The node definition is the linked representation from the trees chapter, with the field named `key`:

```c id="search"
struct node {
    int key;
    struct node *left;
    struct node *right;
};

/* the node holding key, or NULL if key is not in the tree */
struct node *search(struct node *root, int key)
{
    struct node *cur = root;
    while (cur != NULL) {
        if (key == cur->key)
            return cur;
        if (key < cur->key)
            cur = cur->left;
        else
            cur = cur->right;
    }
    return NULL;
}
```

<StruxReplay input="verify/strux/bst-search-60.json" label="Watch the search for 60 in Strux" />

The loop keeps one invariant: if the key is anywhere in the tree, it is in the subtree rooted at `cur`. It holds at the start, when `cur` is the root, and each step keeps it, because the subtree left behind cannot contain the key. When `cur` becomes `NULL`, that subtree is empty, so the key is absent.

An unsuccessful search therefore stops at an empty link, which need not belong to a leaf. If 60 had a right child 65 and no left child, a search for 55 would stop at the empty left link of 60, although 60 is not a leaf. The empty link where a search stops is also the only place where the missing key could be added without breaking the order, which is exactly what insertion does.

Each comparison moves the search one level down, so a search looks at no more than $h$ nodes in a tree of height $h$. The loop uses $O(1)$ extra space. A recursive version, common in textbooks and interviews (LeetCode 700, Search in a Binary Search Tree), makes one call per level and so uses $O(h)$ stack space.

## Inserting a key {#insert}

Insertion walks down the path a search for the new key would take. When it reaches the empty link where that search would stop, it places a new node there. A new key therefore always becomes a leaf, and no existing node moves.

```c id="insert"
/* insert key into the subtree at node; return the subtree's root */
struct node *insert(struct node *node, int key)
{
    if (node == NULL)
        return new_node(key);
    if (key < node->key)
        node->left = insert(node->left, key);
    else if (key > node->key)
        node->right = insert(node->right, key);
    return node;            /* an equal key is already there: ignored */
}
```

Each call returns the root of its subtree, and its caller stores that pointer back into the link it followed. Only the last call, which receives `NULL`, creates a node; the other calls return the node they were given, so their assignments rewrite each link with the value it already had. This pattern lets one function handle the empty tree as well: `main` writes `root = insert(root, key)`, and the first insertion turns the `NULL` root into the new node. An iterative version walks down with a `parent` pointer and attaches the new node to it, which saves the $O(h)$ stack space of the recursion.

The shape of the tree depends on the order of insertion. The same seven keys inserted in increasing order make a chain of height 7, a case the section on [cost](#sorted-input) looks at closely.

<details><summary>Full program</summary>

```c title="bst_basic.c"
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

/* the node holding key, or NULL if key is not in the tree */
struct node *search(struct node *root, int key)
{
    struct node *cur = root;
    while (cur != NULL) {
        if (key == cur->key)
            return cur;
        if (key < cur->key)
            cur = cur->left;
        else
            cur = cur->right;
    }
    return NULL;
}

/* insert key into the subtree at node; return the subtree's root */
struct node *insert(struct node *node, int key)
{
    if (node == NULL)
        return new_node(key);
    if (key < node->key)
        node->left = insert(node->left, key);
    else if (key > node->key)
        node->right = insert(node->right, key);
    return node;            /* an equal key is already there: ignored */
}

struct node *tree_min(struct node *root)
{
    if (root == NULL)
        return NULL;
    while (root->left != NULL)
        root = root->left;
    return root;
}

struct node *tree_max(struct node *root)
{
    if (root == NULL)
        return NULL;
    while (root->right != NULL)
        root = root->right;
    return root;
}

void print_inorder(const struct node *t)
{
    if (t == NULL)
        return;
    print_inorder(t->left);
    printf(" %d", t->key);
    print_inorder(t->right);
}

int count(const struct node *t)
{
    return t == NULL ? 0 : 1 + count(t->left) + count(t->right);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

int main(void)
{
    int keys[] = {50, 30, 70, 20, 40, 60, 80, 40};
    int n = sizeof keys / sizeof keys[0];
    struct node *root = NULL;

    for (int i = 0; i < n; i++)
        root = insert(root, keys[i]);
    printf("%d inserts, %d nodes, in order:", n, count(root));
    print_inorder(root);
    printf("\n");
    printf("search 60: %s\n", search(root, 60) != NULL ? "found" : "not found");
    printf("search 45: %s\n", search(root, 45) != NULL ? "found" : "not found");
    printf("min %d, max %d\n", tree_min(root)->key, tree_max(root)->key);
    printf("one node takes %zu bytes, its key %zu\n", sizeof(struct node), sizeof(int));
    free_tree(root);
    return 0;
}
```

```text output-of="bst_basic.c"
8 inserts, 7 nodes, in order: 20 30 40 50 60 70 80
search 60: found
search 45: not found
min 20, max 80
one node takes 24 bytes, its key 4
```

</details>

### Equal keys {#duplicates}

The program inserts 40 twice and ends up with 7 nodes, because `insert` does nothing when it meets an equal key. That is one policy among three, and a BST implementation has to choose one and state it.

1. **Ignore or replace.** The tree holds a set: inserting a key that is present changes nothing, or, in a map from keys to values, replaces the stored value. The strict property of the definition holds.
2. **Count.** Each node gets a `count` field. Inserting an existing key increments it, and deleting decrements it and removes the node only when the count reaches zero. The tree holds a multiset and the strict property still holds.
3. **Allow equal keys on one side.** Equal keys go right, so the property becomes "left subtree smaller, right subtree greater or equal". A search must then keep going after the first match to find every copy, and the copies end up spread along a path instead of in one node.

The second policy is usually the simplest correct choice for a multiset. Whatever the choice, the search, the delete and the [validity check](#validate) must all follow the same rule.

> [!DEEPER] Going deeper: why "equal keys go right" is fragile
> With equal keys to the right, deletion has to use the successor. Deleting a node with two children by moving its predecessor up can break the rule: if the largest key $p$ of the left subtree occurs twice, one copy can stay in the left subtree, which must hold only keys smaller than the new key $p$ of the node. The successor has no such problem, because copies of the smallest key of the right subtree are allowed to stay on the right. Balanced trees add a second problem: their rotations move nodes from one side of a parent to the other, so an equal key can end up on the left. Libraries take one of two routes. Some keep keys unique, with a count or by pairing each key with a tie-breaker such as an insertion number. Others, such as C++'s `std::multiset`, store every copy as its own node and relax the rule to "nothing in the left subtree is larger, nothing in the right subtree is smaller". Rotations keep that rule because they keep the in-order sequence, and all copies of a key are found with two searches, one for the first copy and one for the position after the last.

### The smallest and the largest key {#min-max}

The smallest key is found by following left links from the root until a node has no left child. Each left step moves to keys that are smaller, and a node without a left child has nothing smaller in its own subtree, while everything outside its subtree on the path above is larger. In the running tree the walk visits 50, 30 and 20, and 20 is the minimum. The largest key is the mirror image: follow right links, and the walk ends at 80. Neither walk compares any keys, and each costs the length of one path, at most $h$ nodes. The full program above has both as `tree_min` and `tree_max`, which return `NULL` for an empty tree.

<Quiz id="q1" />

## Deleting a key: three cases {#delete}

Deletion first searches for the node that holds the key. What happens then depends on how many children that node has. Figure 2 uses the running tree with one more key, 65, which becomes the right child of 60.

![Four small trees in a two by two grid. Top left, before: root 50 with children 30 and 70; 30 has children 20 and 40; 70 has children 60 and 80; 60 has a right child 65. Top right, delete the leaf 20: 30 keeps only its right child 40. Bottom left, delete 60, which has one child: 65 takes its place as the left child of 70. Bottom right, delete the root 50, which has two children: its successor 60 is copied into the root, and 65 moves up to be the left child of 70.](figures/delete-cases.svg)

*Figure 2. The three cases of deletion on the same tree. Highlighted nodes are the ones whose position or key changed.*

1. **A leaf**, such as 20. The node is freed and the link that pointed to it becomes `NULL`.
2. **One child**, such as 60, whose only child is 65. The child takes the node's place: the link from 70 now points to 65. The order is kept, because the whole subtree of 60 lay on the same side of every ancestor as 60 itself did.
3. **Two children**, such as the root 50. Removing the node would leave two subtrees and only one link to hang them on. Instead the node takes the key of its **in-order successor**, the smallest key in its right subtree, here 60. That key is larger than everything in the left subtree, because it came from the right subtree, and smaller than everything left in the right subtree, because it was the smallest there, so the order is kept. The successor is the leftmost node of the right subtree, so it has no left child, and deleting it from the right subtree is case 1 or case 2. Here it is case 2: 65 moves up.

The **in-order predecessor**, the largest key in the left subtree (40 here), works the same way with left and right exchanged. This chapter and Strux use the successor.

```c id="delete"
/* remove key from the subtree at node; return the subtree's new root */
struct node *delete_key(struct node *node, int key)
{
    struct node *child, *succ;
    if (node == NULL)
        return NULL;                         /* key is not in the tree */
    if (key < node->key)
        node->left = delete_key(node->left, key);
    else if (key > node->key)
        node->right = delete_key(node->right, key);
    else if (node->left == NULL || node->right == NULL) {
        child = node->left != NULL ? node->left : node->right;
        free(node);                          /* cases 1 and 2 */
        return child;
    } else {                                 /* case 3: two children */
        succ = min_node(node->right);
        node->key = succ->key;
        node->right = delete_key(node->right, succ->key);
    }
    return node;
}
```

Cases 1 and 2 share one branch: `child` is the only child, or `NULL` for a leaf, and the caller stores it in the link it followed. The helper `min_node` is the left walk of the [previous section](#min-max). The work is one path down to the node and, in case 3, one more path down to the successor, which lies below it, so a delete costs $O(h)$ like a search.

<StruxReplay input="verify/strux/bst-delete-root.json" label="Watch the root being deleted in Strux" />

After the root is deleted, the in-order sequence is 20, 30, 40, 60, 65, 70, 80, which is the old sequence without 50. The full program prints each tree in preorder as well, which shows its shape.

<details><summary>Full program</summary>

```c title="bst_delete.c"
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

struct node *insert(struct node *node, int key)
{
    if (node == NULL)
        return new_node(key);
    if (key < node->key)
        node->left = insert(node->left, key);
    else if (key > node->key)
        node->right = insert(node->right, key);
    return node;
}

/* the node with the smallest key in a non-empty subtree */
struct node *min_node(struct node *node)
{
    while (node->left != NULL)
        node = node->left;
    return node;
}

/* remove key from the subtree at node; return the subtree's new root */
struct node *delete_key(struct node *node, int key)
{
    struct node *child, *succ;
    if (node == NULL)
        return NULL;                         /* key is not in the tree */
    if (key < node->key)
        node->left = delete_key(node->left, key);
    else if (key > node->key)
        node->right = delete_key(node->right, key);
    else if (node->left == NULL || node->right == NULL) {
        child = node->left != NULL ? node->left : node->right;
        free(node);                          /* cases 1 and 2 */
        return child;
    } else {                                 /* case 3: two children */
        succ = min_node(node->right);
        node->key = succ->key;
        node->right = delete_key(node->right, succ->key);
    }
    return node;
}

void print_preorder(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_preorder(t->left);
    print_preorder(t->right);
}

void print_inorder(const struct node *t)
{
    if (t == NULL)
        return;
    print_inorder(t->left);
    printf(" %d", t->key);
    print_inorder(t->right);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

int main(void)
{
    int keys[] = {50, 30, 70, 20, 40, 60, 80, 65};
    int victims[] = {20, 60, 50};

    for (int v = 0; v < 3; v++) {
        struct node *root = NULL;
        for (int i = 0; i < 8; i++)
            root = insert(root, keys[i]);
        root = delete_key(root, victims[v]);
        printf("delete %d: preorder", victims[v]);
        print_preorder(root);
        printf(", in order");
        print_inorder(root);
        printf("\n");
        free_tree(root);
    }
    return 0;
}
```

```text output-of="bst_delete.c"
delete 20: preorder 50 30 40 70 60 65 80, in order 30 40 50 60 65 70 80
delete 60: preorder 50 30 20 40 70 65 80, in order 20 30 40 50 65 70 80
delete 50: preorder 60 30 20 40 70 65 80, in order 20 30 40 60 65 70 80
```

</details>

> [!DEEPER] Going deeper: copying keys, and one-sided deletion
> Copying the successor's key into the node is simple, but it moves data from one node to another. When nodes carry more than a key, or when other code holds pointers to nodes (an iterator, or a handle returned by an insert), the moved record is a problem: a pointer that referred to the successor now refers to a freed node. Library trees therefore relink the successor node itself into the deleted node's place and leave every other node where it was.
>
> Always taking the successor also has a statistical cost. Eppinger's experiments (1983) on long runs of random insertions and deletions found that, in trees of a few hundred keys or more, deleting this way makes the average search cost drift above that of a freshly built random tree. The cause is the asymmetry: every deletion of a node with two children takes a key from its right subtree. Choosing the successor or the predecessor at random, or alternating between them, reduces the drift. Balanced trees do not have the problem at all.

<Quiz id="q2" />

## Successor and predecessor {#successor}

The in-order **successor** of a key is the next larger key in the tree, and the **predecessor** is the next smaller one. In the sorted strip under Figure 1 they are the right and left neighbours, but in the tree they can be far apart. For a key $x$ in the tree there are two cases.

1. **$x$ has a right subtree.** The successor is the smallest key there, the leftmost node of the right subtree. The successor of 50 is 60.
2. **$x$ has no right subtree.** Then $x$ is the largest key in the left subtree of some ancestor, and that ancestor comes next. It is the last node at which the path from the root to $x$ turned left. For 40 the path goes left at 50, right at 30 and reaches 40, so the successor is 50. If the path never turned left, $x$ is the largest key and has no successor, as for 80.

Without parent pointers, the second case is handled during the search: the function remembers every node where it turns left, and the last one remembered is the answer.

```c id="successor"
/* the node with the smallest key bigger than key; NULL if there is none */
struct node *successor(struct node *root, int key)
{
    struct node *cur = root, *succ = NULL;
    while (cur != NULL && cur->key != key) {
        if (key < cur->key) {
            succ = cur;              /* a left turn: cur is bigger */
            cur = cur->left;
        } else {
            cur = cur->right;
        }
    }
    if (cur != NULL && cur->right != NULL) {
        cur = cur->right;            /* leftmost node of the right subtree */
        while (cur->left != NULL)
            cur = cur->left;
        return cur;
    }
    return succ;
}
```

The function also works for a key that is not in the tree: the search then runs off the tree, and the last left turn is the smallest key larger than the one asked for. The predecessor is the mirror image, with every left and right exchanged and the comparison reversed; the predecessor of 60 is 50, the last node where the path to 60 turned right.

With a parent pointer in every node, the successor needs no search from the root. If $x$ has a right subtree, take its leftmost node as before. Otherwise climb from $x$ while the current node is the right child of its parent; the parent reached from a left child is the successor, and reaching the root from the right means there is none. Insert and delete must then keep every parent pointer correct, which costs a few extra assignments per operation; [red-black trees](/red-black-trees) keep these pointers for their own rebalancing. Both versions follow one path and cost $O(h)$.

> [!DEEPER] Going deeper: a whole walk by successor steps
> Starting at the minimum and calling the parent-pointer successor $n - 1$ times visits every key in order in $\Theta(n)$ total time, although a single call can cost $\Theta(h)$. Each step either goes down into a right subtree and then left, or climbs up, and over the whole walk every edge is walked down once and up once, so the total is at most $2(n - 1)$ edge steps. Tree iterators in libraries work this way, and the iterator problem in the [interview section](#interview) gets the same bound with a stack instead of parent pointers.

## Floor, ceiling, k-th smallest and ranges {#order-queries}

A hash table answers "is this key present?" in expected constant time, but it has no notion of order. A BST also answers questions about the position of a value among the keys, each by walking one or two paths.

The **floor** of a value $x$ is the largest key that is at most $x$, and the **ceiling** is the smallest key that is at least $x$; $x$ itself need not be in the tree. One downward pass finds both. At each node, an equal key is both answers. If $x$ is smaller than the node's key, the node is the best ceiling found so far and the search goes left to look for a smaller one; if $x$ is larger, the node is the best floor so far and the search goes right.

```c id="floor-ceil"
/* floor: the biggest key <= x; ceiling: the smallest key >= x (NULL if none) */
void floor_ceil(struct node *root, int x, struct node **fl, struct node **ce)
{
    struct node *cur = root;
    *fl = NULL;
    *ce = NULL;
    while (cur != NULL) {
        if (x == cur->key) {
            *fl = cur;
            *ce = cur;
            return;
        }
        if (x < cur->key) {
            *ce = cur;
            cur = cur->left;
        } else {
            *fl = cur;
            cur = cur->right;
        }
    }
}
```

For $x = 45$ the pass records 50 as the ceiling and goes left, records 30 as the floor and goes right, replaces the floor with 40 and goes right again, and stops at the empty link: the floor is 40 and the ceiling 50. For $x = 10$ the search only turns left, so there is no floor and the ceiling is 20. The function reports a missing answer as `NULL`. A made-up key such as -1 could be mistaken for real data, so the series signals a missing answer this way throughout.

The **k-th smallest** key follows from the theorem on in-order walks: walk in order, count the keys as they are visited, and stop at the k-th. For $k = 3$ in the running tree the walk visits 20, 30 and 40 and returns 40. A **range query** prints every key between `lo` and `hi`. It is an in-order walk that skips every subtree that cannot hold such a key: it goes left only if `lo` is smaller than the node's key, and right only if the key is smaller than `hi`.

```c id="kth-range"
/* the k-th smallest key (k = 1 is the smallest); *count: keys passed so far */
struct node *kth(struct node *node, int k, int *count)
{
    struct node *found;
    if (node == NULL)
        return NULL;
    found = kth(node->left, k, count);
    if (found != NULL)
        return found;
    (*count)++;
    if (*count == k)
        return node;
    return kth(node->right, k, count);
}

void print_range(struct node *node, int lo, int hi)
{
    if (node == NULL)
        return;
    if (lo < node->key)
        print_range(node->left, lo, hi);
    if (lo <= node->key && node->key <= hi)
        printf(" %d", node->key);
    if (node->key < hi)
        print_range(node->right, lo, hi);
}
```

For the range from 35 to 65, the walk prints 40, 50 and 60 and visits only 5 of the 7 nodes: at 30 it does not go left, so 20 is never looked at, and at 70 it does not go right, so 80 is skipped.

The cost of both queries has two parts. The k-th smallest walks down to the minimum, at most $h$ nodes, and then visits about $k$ more, so it costs $O(h + k)$. A range query visits the nodes on the two paths toward `lo` and `hi` and the nodes it reports, so it costs $O(h + m)$ for $m$ reported keys. A query that reports a few keys from a large balanced tree is therefore fast, whatever the size of the tree.

<details><summary>Full program</summary>

```c title="bst_order.c"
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

struct node *insert(struct node *node, int key)
{
    if (node == NULL)
        return new_node(key);
    if (key < node->key)
        node->left = insert(node->left, key);
    else if (key > node->key)
        node->right = insert(node->right, key);
    return node;
}

/* the node with the smallest key bigger than key; NULL if there is none */
struct node *successor(struct node *root, int key)
{
    struct node *cur = root, *succ = NULL;
    while (cur != NULL && cur->key != key) {
        if (key < cur->key) {
            succ = cur;              /* a left turn: cur is bigger */
            cur = cur->left;
        } else {
            cur = cur->right;
        }
    }
    if (cur != NULL && cur->right != NULL) {
        cur = cur->right;            /* leftmost node of the right subtree */
        while (cur->left != NULL)
            cur = cur->left;
        return cur;
    }
    return succ;
}

/* the mirror image: the node with the biggest key smaller than key */
struct node *predecessor(struct node *root, int key)
{
    struct node *cur = root, *pred = NULL;
    while (cur != NULL && cur->key != key) {
        if (key > cur->key) {
            pred = cur;
            cur = cur->right;
        } else {
            cur = cur->left;
        }
    }
    if (cur != NULL && cur->left != NULL) {
        cur = cur->left;
        while (cur->right != NULL)
            cur = cur->right;
        return cur;
    }
    return pred;
}

/* floor: the biggest key <= x; ceiling: the smallest key >= x (NULL if none) */
void floor_ceil(struct node *root, int x, struct node **fl, struct node **ce)
{
    struct node *cur = root;
    *fl = NULL;
    *ce = NULL;
    while (cur != NULL) {
        if (x == cur->key) {
            *fl = cur;
            *ce = cur;
            return;
        }
        if (x < cur->key) {
            *ce = cur;
            cur = cur->left;
        } else {
            *fl = cur;
            cur = cur->right;
        }
    }
}

/* the k-th smallest key (k = 1 is the smallest); *count: keys passed so far */
struct node *kth(struct node *node, int k, int *count)
{
    struct node *found;
    if (node == NULL)
        return NULL;
    found = kth(node->left, k, count);
    if (found != NULL)
        return found;
    (*count)++;
    if (*count == k)
        return node;
    return kth(node->right, k, count);
}

void print_range(struct node *node, int lo, int hi)
{
    if (node == NULL)
        return;
    if (lo < node->key)
        print_range(node->left, lo, hi);
    if (lo <= node->key && node->key <= hi)
        printf(" %d", node->key);
    if (node->key < hi)
        print_range(node->right, lo, hi);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

void show(const char *what, int x, const struct node *n)
{
    if (n != NULL)
        printf("%s of %d: %d\n", what, x, n->key);
    else
        printf("%s of %d: none\n", what, x);
}

int main(void)
{
    int keys[] = {50, 30, 70, 20, 40, 60, 80};
    struct node *root = NULL, *fl, *ce;
    int seen = 0;

    for (int i = 0; i < 7; i++)
        root = insert(root, keys[i]);
    show("successor", 40, successor(root, 40));
    show("successor", 50, successor(root, 50));
    show("successor", 80, successor(root, 80));
    show("predecessor", 60, predecessor(root, 60));
    floor_ceil(root, 45, &fl, &ce);
    show("floor", 45, fl);
    show("ceiling", 45, ce);
    floor_ceil(root, 10, &fl, &ce);
    show("floor", 10, fl);
    show("ceiling", 10, ce);
    fl = kth(root, 3, &seen);
    if (fl != NULL)
        printf("3rd smallest: %d\n", fl->key);
    printf("keys in [35, 65]:");
    print_range(root, 35, 65);
    printf("\n");
    free_tree(root);
    return 0;
}
```

```text output-of="bst_order.c"
successor of 40: 50
successor of 50: 60
successor of 80: none
predecessor of 60: 50
floor of 45: 40
ceiling of 45: 50
floor of 10: none
ceiling of 10: 20
3rd smallest: 40
keys in [35, 65]: 40 50 60
```

</details>

> [!DEEPER] Going deeper: the same queries in Java's library
> Java's `TreeMap` is a red-black tree, a balanced BST, and its methods are this section's queries under other names: `floorKey` and `ceilingKey` are floor and ceiling, `higherKey` and `lowerKey` are the successor and predecessor of a value that need not be present, and `subMap` returns a view of a key range. Its documentation guarantees $O(\log n)$ time for `get`, `put`, `containsKey` and `remove`, a worst-case bound that a plain BST cannot give. See [Collections in Java](/collections-in-java) for the rest of the library.

> [!STRUX] Practice in Strux
> - [In-order successor](strux:topic/bst-successor) has presets for both cases; click the successor before playing each one.
> - [Floor and ceiling](strux:topic/bst-floor-ceil) shows the two candidates closing in; try the presets with x below or above every key.
> - [The k-th smallest key](strux:topic/bst-kth) counts keys as the walk passes them; predict how many nodes the "Unbalanced" preset visits.
> - [Print the keys in a range](strux:topic/bst-range) greys out the subtrees it skips; the "Fifteen keys, a narrow range" preset shows how little it touches.

<Quiz id="q3" />

## Every operation costs the height {#cost}

Search, insert, delete, minimum, maximum, successor, predecessor, floor and ceiling all walk down from the root along one path, and delete adds a second walk further down the same path. Each spends constant time per node, so each costs $\Theta(h)$ in the worst case for a tree of height $h$, and the k-th smallest and range queries add the keys they pass or report. The whole cost question of a BST is therefore how tall the tree is.

The height of a tree with $n$ nodes lies between two limits. A binary tree of height $h$ has at most $2^h - 1$ nodes, so the height is at least $\lceil \log_2(n + 1) \rceil$, as shown in [the trees chapter](/introduction-to-trees). At the other end, a tree in which every node has one child has height $n$. Plain insertion does nothing to keep the tree near the lower limit: the shape is decided entirely by the order in which the keys arrive.

### Sorted input builds a chain {#sorted-input}

Suppose a system stores the user names Zara, Tim, Rob, Mia, Jan and Ava, inserted in that order and compared alphabetically. Each name is smaller than every name before it, so each insertion goes left at every node and the new node hangs below the previous one. The tree is a chain of height 6 (Figure 3, left). A search for Ava compares it with all 6 names, exactly as a linear search through a list would.

![Left: the six names inserted in the order Zara, Tim, Rob, Mia, Jan, Ava form a chain going down to the left, height 6. Right: the same six names arranged as a balanced tree with Mia at the root, Ava and Tim as its children, Jan as the right child of Ava, and Rob and Zara as the children of Tim, height 3.](figures/chain.svg)

*Figure 3. The same six names in two shapes. Insertion in descending order builds a chain; built from the sorted list, the tree has height 3.*

The same happens with numbers in increasing order. After 10, 20, 30, 40 and 50 the tree is a chain to the right, and inserting 60 compares it with all 5 keys before it finds the empty link at the bottom, one comparison per level. Here and below, a comparison means comparing the new key with one node's key; the C code may test it with both `<` and `>` at that node, which still counts as one three-way comparison. Strux runs the iterative insert, which walks down with a `parent` pointer instead of recursing; it compares the new key with the same nodes as the recursive version.

<StruxReplay input="verify/strux/bst-chain.json" label="Watch 60 inserted into a chain in Strux" />

Building a whole tree from sorted input costs a quadratic number of comparisons, because the $i$-th key is compared with the $i - 1$ keys already in the chain:

$$
\begin{aligned}
\sum_{i=1}^{n} (i - 1) &= \frac{n(n-1)}{2}.
\end{aligned}
$$

For $n = 1000$ that is 499,500 comparisons, against about 10 per key in a well-shaped tree. Sorted and nearly sorted input is common in practice (timestamps, increasing order numbers, a file that was already sorted), so this worst case is a realistic one.

<Quiz id="q4" />

### Random insertion orders {#random-order}

If the $n$ distinct keys arrive in a uniformly random order, so that every one of the $n!$ orders is equally likely, the tree is usually shallow. Two results describe it.

- The average number of nodes a successful search looks at, taken over all keys and all insertion orders, is $C_n = 2(1 + 1/n)H_n - 3$, where $H_n = 1 + 1/2 + \dots + 1/n$ is the $n$-th harmonic number. Since $H_n \approx \ln n$, this is about $2 \ln n \approx 1.39 \log_2 n$: a random tree is on average only 39% deeper than the best possible one.
- The expected **height** grows faster than the average depth. Devroye proved in 1986 that the height of a random BST divided by $\ln n$ approaches $4.311$ as $n$ grows, so for very large $n$ the height is about $2.99 \log_2 n$. The limit is approached slowly: Reed (2003) showed that the expected height falls short of $4.311 \ln n$ by a term that grows like $\ln \ln n$, and at $n = 1000$ the trees in the experiment below stay well under $4.311 \ln 1000 \approx 29.8$.

The program below checks both. It inserts the keys 0 to 999 in 100 random orders and measures each tree, and then inserts them in increasing order. The random trees have an average search cost of 12.00 nodes against 11.99 from the formula, and an average height of 22.2, between 19 and 27 in the 100 trees. The smallest possible height for 1000 keys is 10. The sorted order gives the chain: height 1000 and an average search cost of 500.5.

<details><summary>Full program</summary>

```c title="bst_random.c"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define N 1000
#define TRIALS 100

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

struct node *insert(struct node *node, int key)
{
    if (node == NULL)
        return new_node(key);
    if (key < node->key)
        node->left = insert(node->left, key);
    else if (key > node->key)
        node->right = insert(node->right, key);
    return node;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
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

/* adds the depth of every node (the root counts 1) to *sum; returns the height */
int measure(const struct node *t, int depth, long *sum)
{
    if (t == NULL)
        return 0;
    *sum += depth;
    int hl = measure(t->left, depth + 1, sum);
    int hr = measure(t->right, depth + 1, sum);
    return 1 + (hl > hr ? hl : hr);
}

/* builds a tree from a[0..n-1] in that order; reports its average search cost and height */
double build_and_measure(const int *a, int n, int *h)
{
    struct node *root = NULL;
    long sum = 0;
    for (int i = 0; i < n; i++)
        root = insert(root, a[i]);
    *h = measure(root, 1, &sum);
    free_tree(root);
    return (double)sum / n;
}

int main(void)
{
    static int a[N];
    double cost_sum = 0, height_sum = 0, harmonic = 0;
    int h, hmin = N, hmax = 0;

    for (int t = 0; t < TRIALS; t++) {
        for (int i = 0; i < N; i++)
            a[i] = i;
        for (int i = N - 1; i > 0; i--) {       /* Fisher-Yates shuffle */
            int j = (int)(next_random() % (uint64_t)(i + 1));
            int tmp = a[i];
            a[i] = a[j];
            a[j] = tmp;
        }
        cost_sum += build_and_measure(a, N, &h);
        height_sum += h;
        if (h < hmin)
            hmin = h;
        if (h > hmax)
            hmax = h;
    }
    for (int i = 1; i <= N; i++)
        harmonic += 1.0 / i;
    printf("random order, n = %d, %d trees:\n", N, TRIALS);
    printf("  average search cost %.2f nodes (formula %.2f)\n", cost_sum / TRIALS,
           2.0 * (1.0 + 1.0 / N) * harmonic - 3.0);
    printf("  average height %.1f (lowest %d, highest %d)\n", height_sum / TRIALS, hmin, hmax);

    for (int i = 0; i < N; i++)
        a[i] = i;
    double cost = build_and_measure(a, N, &h);
    printf("sorted order: average search cost %.1f nodes, height %d\n", cost, h);
    printf("smallest possible height: %d\n", (int)ceil(log2(N + 1.0)));
    return 0;
}
```

```text output-of="bst_random.c"
random order, n = 1000, 100 trees:
  average search cost 12.00 nodes (formula 11.99)
  average height 22.2 (lowest 19, highest 27)
sorted order: average search cost 500.5 nodes, height 1000
smallest possible height: 10
```

</details>

These are averages over insertion orders, and they promise nothing about one particular input. Sorted data, or an adversary who chooses the order, still produces a chain. A **balanced** search tree such as an [AVL tree](/avl-trees) or a [red-black tree](/red-black-trees) adds rotations that keep the height $O(\log n)$ for every sequence of operations, which turns the logarithmic cost into a worst-case guarantee. The two statements are different: "logarithmic on average for random orders" describes a plain BST, and "logarithmic in the worst case" describes a balanced one.

> [!DEEPER] Going deeper: where the formula for the average search cost comes from
> Build the tree from a random order and look at the first key inserted, the root. Every later key is compared with it, and it splits the rest into the smaller keys, which form the left subtree, and the larger ones, which form the right subtree, each again in random order. That is exactly how [quicksort](/quick-sort) partitions around a random pivot, and the comparisons made while building the tree are the comparisons quicksort makes. Quicksort's expected count is $2(n + 1)H_n - 4n$, so this is also the expected sum of the depths of all nodes, counting the root as depth 0. A successful search for a random key looks at its depth plus one nodes, which gives
>
> $$
> \begin{aligned}
> C_n &= 1 + \frac{2(n + 1)H_n - 4n}{n}\\
> &= 2\Bigl(1 + \frac{1}{n}\Bigr)H_n - 3.
> \end{aligned}
> $$
>
> Deletions complicate the picture. Random insertions mixed with deletions that always use the successor do not keep the tree random, which is the drift described in the deletion section; the clean formula holds for trees built by insertions only.

<Quiz id="q5" />

## Checking that a tree is a BST {#validate}

Given a binary tree, decide whether it is a BST. This is LeetCode 98, Validate Binary Search Tree, and the tempting answer is wrong: check at every node that the left child is smaller and the right child larger. Change 40 in the running tree into 55, keeping every link. The key 55 sits in the right child of 30 and is larger than 30, so every parent and child pair passes. But 55 lies in the left subtree of 50 and is larger than 50, so the tree is not a BST, and a search for 55 would go right at the root and never find it.

![The running tree with 40 changed into 55. Each node is labelled with the open interval its key must lie in: 50 with minus infinity to plus infinity, 30 with minus infinity to 50, 70 with 50 to plus infinity, 20 with minus infinity to 30, 55 with 30 to 50, 60 with 50 to 70 and 80 with 70 to plus infinity. The key 55 is marked as outside its interval, because 55 is not less than 50.](figures/validate-window.svg)

*Figure 4. The window check. Every node must lie inside the interval set by its ancestors; 55 is a correct right child of 30 but lies outside the interval from 30 to 50.*

The correct check passes a window down the tree. The root may hold any key. Going left from a node with key $x$ makes $x$ the new upper bound, and going right makes it the new lower bound, so each node's window is set by all of its ancestors. A node whose key lies outside its window breaks the property.

```c id="is-bst"
/* 1 if every key in the subtree lies strictly between lo and hi */
int is_bst(struct node *node, int lo, int hi)
{
    if (node == NULL)
        return 1;
    if (node->key <= lo || node->key >= hi)
        return 0;
    if (!is_bst(node->left, lo, node->key))
        return 0;
    return is_bst(node->right, node->key, hi);
}
```

The program starts with `is_bst(root, INT_MIN, INT_MAX)`. On the broken tree it accepts 50, 30 and 20, then finds 55 outside its window, the interval from 30 to 50, and stops.

<StruxReplay input="verify/strux/bst-validate-local.json" label="Watch the window check catch 55 in Strux" />

Each node is checked once, so the check costs $O(n)$ time and $O(h)$ stack space. The theorem on in-order walks gives a second correct method: walk the tree in order, remember the previous key, and fail as soon as a key is not larger than the one before it.

> [!DEEPER] Going deeper: the edges of the integer range
> Using `INT_MIN` and `INT_MAX` as the infinities has a flaw. The test is strict, so a tree that contains the key `INT_MAX` is rejected although it may be a perfectly good BST. This matters in LeetCode 98, whose constraints allow every key from $-2^{31}$ to $2^{31} - 1$. Two fixes are common: pass the bounds in a wider type such as `long long`, or pass pointers to the nodes that set the bounds, with `NULL` meaning "no bound". The in-order method has no bounds at all and avoids the problem.

<Quiz id="q6" />

## Building a balanced BST from a sorted array {#from-sorted}

A sorted array can be turned into a BST of the smallest possible height. The middle element becomes the root, the left half builds the left subtree and the right half the right subtree, by the same rule. For the array 10, 20, 30, 40, 50, 60, 70 the middle element is 40, the left half gives 20 with children 10 and 30, and the right half gives 60 with children 50 and 70: a perfect tree of height 3. The same rule built the balanced tree of names in Figure 3.

```c id="from-sorted"
/* a balanced tree holding a[lo..hi], which is in increasing order */
struct node *from_sorted(const int *a, int lo, int hi)
{
    int mid;
    struct node *node;
    if (lo > hi)
        return NULL;
    mid = (lo + hi) / 2;
    node = new_node(a[mid]);
    node->left = from_sorted(a, lo, mid - 1);
    node->right = from_sorted(a, mid + 1, hi);
    return node;
}
```

Every element becomes one node and every call does constant work besides its two recursive calls, so the build costs $\Theta(n)$ time, much less than the $\Theta(n \log n)$ of inserting the keys one by one into a balanced tree. The two halves differ in size by at most one, which makes the height exactly $\lceil \log_2(n + 1) \rceil$, the minimum. With 10 keys the height is 4. This is LeetCode 108, and it is also the cheapest way to repair a degenerate tree: an in-order walk copies the keys into an array in $\Theta(n)$ time, and this function rebuilds the tree from it in $\Theta(n)$ more.

<details><summary>Full program</summary>

```c title="bst_validate.c"
#include <limits.h>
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

struct node *insert(struct node *node, int key)
{
    if (node == NULL)
        return new_node(key);
    if (key < node->key)
        node->left = insert(node->left, key);
    else if (key > node->key)
        node->right = insert(node->right, key);
    return node;
}

/* 1 if every key in the subtree lies strictly between lo and hi */
int is_bst(struct node *node, int lo, int hi)
{
    if (node == NULL)
        return 1;
    if (node->key <= lo || node->key >= hi)
        return 0;
    if (!is_bst(node->left, lo, node->key))
        return 0;
    return is_bst(node->right, node->key, hi);
}

/* a balanced tree holding a[lo..hi], which is in increasing order */
struct node *from_sorted(const int *a, int lo, int hi)
{
    int mid;
    struct node *node;
    if (lo > hi)
        return NULL;
    mid = (lo + hi) / 2;
    node = new_node(a[mid]);
    node->left = from_sorted(a, lo, mid - 1);
    node->right = from_sorted(a, mid + 1, hi);
    return node;
}

int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int hl = height(t->left), hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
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

void report(const char *what, struct node *root)
{
    printf("%s: %s, height %d, preorder", what,
           is_bst(root, INT_MIN, INT_MAX) ? "a BST" : "not a BST", height(root));
    print_preorder(root);
    printf("\n");
}

int main(void)
{
    int keys[] = {50, 30, 70, 20, 40, 60, 80};
    int a[] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    struct node *root = NULL;

    for (int i = 0; i < 7; i++)
        root = insert(root, keys[i]);
    report("running tree", root);
    root->left->right->key = 55;           /* 40 becomes 55, links unchanged */
    report("40 changed to 55", root);
    free_tree(root);

    root = from_sorted(a, 0, 6);
    report("from 7 sorted keys", root);
    free_tree(root);
    root = from_sorted(a, 0, 9);
    report("from 10 sorted keys", root);
    free_tree(root);
    return 0;
}
```

```text output-of="bst_validate.c"
running tree: a BST, height 3, preorder 50 30 20 40 70 60 80
40 changed to 55: not a BST, height 3, preorder 50 30 20 55 70 60 80
from 7 sorted keys: a BST, height 3, preorder 40 20 10 30 60 50 70
from 10 sorted keys: a BST, height 4, preorder 50 20 10 30 40 80 60 70 90 100
```

</details>

> [!STRUX] Practice in Strux
> - [Binary search trees](strux:course/bst) goes through every operation of this chapter in order, with a note on what to watch at each step.
> - [Build from a sorted array](strux:topic/bst-from-sorted) builds the tree half by half; try the "Ten keys" preset and predict the height first.

<Quiz id="q7" />

## A BST or a sorted array? {#bst-vs-array}

A sorted array and a BST store the same information, and binary search on the array follows the same kind of path as a search in a perfectly balanced tree. They differ in what changes cost and in memory. In the table, $h$ is the height of the tree and $m$ the number of keys a range query reports.

| Operation | Sorted array | BST of height $h$ |
|---|---|---|
| Search | $\Theta(\log n)$ | $\Theta(h)$ |
| Insert or delete | $\Theta(n)$ (shifting) | $\Theta(h)$ |
| Minimum, maximum | $\Theta(1)$ | $\Theta(h)$ |
| k-th smallest | $\Theta(1)$ | $O(h + k)$ |
| Range query | $O(\log n + m)$ | $O(h + m)$ |
| Extra memory per key | none | two pointers |

All entries are worst cases. In a balanced tree $h = \Theta(\log n)$ and the BST matches the array everywhere except at the k-th smallest and the extremes, while insertions and deletions become far cheaper. In a plain BST $h$ can reach $n$.

Memory and locality favour the array. On a typical 64-bit machine one node of the running tree takes 24 bytes for a 4-byte key, before the allocator's own overhead, and the nodes are scattered over the heap, while an array's keys sit next to each other in the cache. The usual rule follows from the table: for data that is built once and then only searched, sort an array; for data that changes all the time and also needs ordered queries, use a balanced BST; for exact-match lookups without order, a [hash table](/hashing) is faster than both.

## Classic interview questions {#interview}

Most BST questions in interviews are the operations of this chapter: search (LeetCode 700), insert (701), delete (450), validate (98), the k-th smallest (230), building from a sorted array (108) and the sum of the keys in a range (938, the range query with a sum instead of printing). The in-order successor is LeetCode 285, which is available only with a Premium subscription. Three more need one extra idea each.

**Problem 1 (LeetCode 235).** Given a BST and two keys $p$ and $q$ that are both in it, find their lowest common ancestor, the deepest node that has both in its subtree (a node counts as its own ancestor). In the running tree, what is the answer for 20 and 40, and for 20 and 60?

> [!SOLUTION] Show solution
>
> 1. Start at the root. If both keys are smaller than the current key, both lie in the left subtree, and so does their lowest common ancestor: go left. If both are larger, go right.
> 2. Otherwise the keys are on different sides of the current node, or one of them is the current node. No node below can have both in its subtree, so the current node is the answer.
> 3. For 20 and 40: both are smaller than 50, so go left to 30; 20 is smaller and 40 larger than 30, so the answer is 30.
> 4. For 20 and 60: 20 is smaller and 60 larger than the root, so the answer is the root, 50.
> 5. The walk follows one path, so it costs $O(h)$ time and $O(1)$ space. In a general binary tree, without the order, the problem needs a search of both subtrees; that version is in [the tree problems chapter](/binary-tree-problems).

**Problem 2 (LeetCode 173).** Design an iterator over a BST with `next()`, which returns the next key in increasing order, and `hasNext()`. Each call should take $O(1)$ time on average and the iterator $O(h)$ memory.

> [!SOLUTION] Show solution
>
> 1. Keep a stack of nodes. To start, push the root and then its left child, its left child, and so on to the minimum. This is the path that an in-order walk has started but not finished, as in the [iterative in-order traversal](/binary-tree-traversals).
> 2. `next()` pops the top node, which holds the next key. If that node has a right subtree, push its right child and then that child's leftmost path. Return the popped key.
> 3. `hasNext()` reports whether the stack is non-empty.
> 4. The stack holds at most one path, so it uses $O(h)$ memory. Every node is pushed once and popped once over the whole iteration, so $n$ calls to `next()` cost $\Theta(n)$ in total, which is $O(1)$ per call on average, although a single call can push $h$ nodes.

**Problem 3 (a follow-up to LeetCode 230).** The tree changes often and the k-th smallest key is asked for often. How can a query cost $O(h)$ instead of $O(h + k)$?

> [!SOLUTION] Show solution
>
> 1. Store in every node the size of its subtree, the number of nodes in it. Insert adds one to the size of every node on its path, and delete subtracts one along its path, so both stay $O(h)$.
> 2. To find the k-th smallest in the subtree of a node, let $s$ be the size of its left subtree. If $k \le s$, the answer is the k-th smallest of the left subtree. If $k = s + 1$, it is the node itself. Otherwise it is the $(k - s - 1)$-th smallest of the right subtree.
> 3. In the running tree with $k = 3$: the root's left subtree has 3 nodes, so go left to 30; its left subtree has 1 node, and $3 > 1 + 1$, so go right with $k = 3 - 1 - 1 = 1$; at 40 the left subtree is empty and $k = 0 + 1$, so the answer is 40.
> 4. Each step goes one level down, so the query costs $O(h)$. A tree with sizes in its nodes is called an order-statistic tree; with a balanced tree underneath, every operation is $O(\log n)$.

<Quiz id="q8" />

The operations in this chapter are all fast when the tree is shallow and slow when it degenerates into a chain, and plain insertion cannot prevent that. The next chapter, [AVL trees](/avl-trees), keeps the heights of every node's two subtrees within one of each other by rotations, local changes of a few links that leave the in-order sequence unchanged, so that search, insert, delete and the other one-path operations of this chapter run in worst-case $\Theta(\log n)$.
