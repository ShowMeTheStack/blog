---
title: "Binary Search Trees 2: Checking Search Tree Validity and Kth Smallest by Inorder"
slug: "binary-search-trees-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two checks on a binary search tree: whether a given tree really is one, and which key is the k-th smallest."
tags: [data-structures, algorithms, interview-problems, binary-search-trees, c]
series: "Data Structures and Algorithms"
series_order: 86
teaches: [lc98-validate-binary-search-tree, lc230-kth-smallest-element-in-a-bst]
mentions: [bst-property, bst-search, bst-insert, bst-delete-three-cases]
prerequisites: [binary-search-trees, binary-search-trees-problems-1]
merged_from: []
---

A binary search tree keeps, for every node, all smaller keys in its left subtree and all larger keys in its right subtree (see [the search-tree property](/binary-search-trees#bst-property)). The rule speaks about whole subtrees, which has two consequences used in this chapter. Every key must lie in a window set by all of its ancestors, and an in-order walk of the tree visits the keys in strictly increasing order.

The first problem uses both facts to decide whether a tree is a search tree. The second uses the second fact to find the k-th smallest key without looking at every node.

## Is this tree a valid search tree? {#lc98}

Practise it on LeetCode: 98. Validate Binary Search Tree.

We are given the root of a binary tree of int keys and must answer 1 if it is a binary search tree and 0 otherwise. Equal keys are not allowed: for every node, each key in its left subtree must be smaller and each key in its right subtree must be larger.

Our example starts from the perfect tree of height 3 built by inserting 40, 20, 60, 10, 30, 50, 70. Then the key 30 is changed into 45 and no link is touched. The tree now has 40 with children 20 and 60, key 20 with children 10 and 45, and key 60 with children 50 and 70. Every node passes the test against its own parent: 45 is a right child of 20 and 45 is larger than 20. Yet 45 lies in the left subtree of 40 and is larger than 40, so a search for 45 would go right at the root and never find it. The answer for this tree is not valid, and the unchanged tree is valid.

### Brute force {#lc98-brute}

The definition can be checked as it is written. For every node, look at every key of its left subtree to see that all are smaller, and at every key of its right subtree to see that all are larger. A node costs as many key looks as its subtree has nodes, and the total over all nodes is the sum of the subtree sizes. On a chain of 8 nodes the subtree sizes are 8, 7, down to 1, which is 28 key looks, and in general a chain of $n$ nodes costs $n(n-1)/2$ looks, which is $O(n^2)$. The program is in the box below.

<details><summary>Brute force program</summary>

```c title="validate_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: straight from the definition.
   For every node, look at every key of its left
   subtree and of its right subtree. */
struct vnode {
    int key;
    struct vnode *left;
    struct vnode *right;
};

struct vnode *vnew_node(int key)
{
    struct vnode *n = malloc(sizeof *n);
    if (n == NULL)
        exit(1);
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* 1 if every key in t is < x (side 0) or > x (side 1) */
static int all_on_side(const struct vnode *t, int x, int side)
{
    if (t == NULL)
        return 1;
    if (side == 0 && t->key >= x)
        return 0;
    if (side == 1 && t->key <= x)
        return 0;
    return all_on_side(t->left, x, side)
        && all_on_side(t->right, x, side);
}

int brute_valid(const struct vnode *t)
{
    if (t == NULL)
        return 1;
    return all_on_side(t->left, t->key, 0)
        && all_on_side(t->right, t->key, 1)
        && brute_valid(t->left)
        && brute_valid(t->right);
}

void vfree_tree(struct vnode *t)
{
    if (t == NULL)
        return;
    vfree_tree(t->left);
    vfree_tree(t->right);
    free(t);
}

int main(void)
{
    struct vnode *root = vnew_node(40);

    root->left = vnew_node(20);
    root->right = vnew_node(60);
    root->left->left = vnew_node(10);
    root->left->right = vnew_node(45);
    printf("brute force on the trap tree says %s\n",
           brute_valid(root) ? "valid" : "not valid");
    vfree_tree(root);
    return 0;
}
```

```text output-of="validate_brute.c"
brute force on the trap tree says not valid
```

</details>

### The key observation {#lc98-idea}

Comparing a node with its two children is not enough, as the changed tree shows. A node must be larger than everything on its left, so it has to sit inside a window $(lo, hi)$ made by its ancestors. Going left from a node makes that node the new upper limit, because everything below on the left must be smaller than it. Going right makes that node the new lower limit. The root has no limits. Each node is then compared once, with the two limits it inherited.

The window of 45 in our example is $(20, 40)$: 20 is its parent, which set the lower limit when we went right, and 40 is the root, which set the upper limit when we went left from it. Since 45 is not smaller than 40, the check fails.

The second fact gives another method. An in-order walk of a search tree produces strictly increasing keys, so it is enough to remember the node visited just before and to fail when the next key is not larger.

### The solution in C {#lc98-code}

The limits are passed as nodes, with `NULL` meaning no limit. Using `INT_MIN` and `INT_MAX` as stand-in limits fails for a tree whose only key is `INT_MAX`, because the test is strict and `INT_MAX` is not smaller than the upper limit `INT_MAX`. With node pointers there is no such key value to collide with.

In `valid`, an empty subtree is valid. Otherwise the key is compared with the lower limit (if there is one) and with the upper limit (if there is one), and a key that is equal to a limit fails because of the `<=` and `>=`. The two recursive calls then differ only in which limit changes: the left call replaces the upper limit by this node, and the right call replaces the lower limit. The `&&` stops as soon as one side answers 0.

`valid_inorder` is the second method. It visits the left subtree, compares the node with `*prev`, the node visited just before, then records the node as the new previous one and goes right. The pointer `prev` is passed by address so that all the calls share one variable. The `main` function runs both on the two trees and prints the answers below. The helper `build` in the listing inserts the keys one by one and is the same insertion as in the theory chapter.

```c id="lc98-core"
struct node *build(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}
```

<details><summary>Full program</summary>

```c title="validate.c"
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
    if (n == NULL)
        exit(1);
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

/* 1 if every key in the subtree lies
   strictly between the keys of lo and hi.
   A NULL limit means no limit. */
int valid(const struct node *node,
          const struct node *lo,
          const struct node *hi)
{
    if (node == NULL)
        return 1;
    if (lo != NULL && node->key <= lo->key)
        return 0;
    if (hi != NULL && node->key >= hi->key)
        return 0;
    return valid(node->left, lo, node)
        && valid(node->right, node, hi);
}

/* The same answer by an in-order walk: the
   keys must come out strictly increasing.
   *prev is the node visited just before. */
int valid_inorder(const struct node *node,
                  const struct node **prev)
{
    if (node == NULL)
        return 1;
    if (!valid_inorder(node->left, prev))
        return 0;
    if (*prev != NULL
        && node->key <= (*prev)->key)
        return 0;
    *prev = node;
    return valid_inorder(node->right, prev);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

struct node *build(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}

int main(void)
{
    int keys[] = {40, 20, 60, 10, 30, 50, 70};
    struct node *root = build(keys, 7);
    const struct node *prev = NULL;

    printf("tree A: %s\n",
           valid(root, NULL, NULL) ? "valid" : "not valid");
    root->left->right->key = 45;    /* 30 becomes 45 */
    printf("tree B: %s\n",
           valid(root, NULL, NULL) ? "valid" : "not valid");
    printf("tree B, in-order check: %s\n",
           valid_inorder(root, &prev) ? "valid" : "not valid");
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc98-out" output-of="validate.c"
tree A: valid
tree B: not valid
tree B, in-order check: not valid
```

<SeeLink src="verify/see/validate.c" output="lc98-out" label="Step through this in See" />

### Trace on our example {#lc98-trace}

The trace below follows `valid` on the changed tree. Call 1 is the root 40, which has no limits and so passes. Call 2 goes to key 20 with upper limit 40, and call 3 goes to key 10 with upper limit 20. The key 10 passes, and its two empty children are calls 4 and 5, each returning 1. Back at key 20, the right child is key 45, call 6, which has the window $(20, 40)$. The test `45 >= 40` is true, so call 6 returns 0.

The 0 travels up. Key 20 returns `1 && 0`, which is 0, and key 40 returns 0 as well. The right subtree of 40, with 60, 50 and 70, is never visited, since `&&` does not evaluate its second operand when the first one is 0. The in-order method gives the same answer on the sequence 10, 20, 45, 40, 50, 60, 70, where it stops at 40 because 40 is not larger than the previous key 45.

<details><summary>Trace of the run</summary>

```text id="lc98-trace" output-of="validate_trace.c"
call 1: node 40, lo none, hi none: inside the window, check the subtrees
call 2: node 20, lo none, hi 40: inside the window, check the subtrees
call 3: node 10, lo none, hi 20: inside the window, check the subtrees
call 4: node NULL, return 1
call 5: node NULL, return 1
call 6: node 45, lo 20, hi 40: 45 >= 40, return 0
result 0
```

</details>

### Cost and edge cases {#lc98-cost}

Each node is visited at most once and does a constant amount of work, so the time is $O(n)$, against $O(nh)$ for the brute force, where $h$ is the height. The recursion goes as deep as the tree, so the extra space is $O(h)$, which is $n$ on a chain.

Edge cases, with the answers from the program:

- The empty tree is valid. A single node is valid, even when its key is `INT_MAX`.
- An equal key as a child makes the tree invalid, on either side. The tree 5 with left child 5 is not valid.
- A deep key can break an ancestor's rule. In the tree 5 with left child 3 whose right child is 7, the key 7 is larger than the parent 3 and larger than 5, so the tree is not valid.
- A chain that leans left, with 3 at the top, 2 as its left child and 1 as the left child of 2, is valid. If the bottom key is 4 instead of 1, the tree is not valid, because 4 is in the left subtree of 3 and is larger than 3.

> [!NOTE] Interview corner
> **Say aloud.** "Checking each node against its children is wrong, because a key must be inside the window set by all of its ancestors. I pass a lower and an upper limit down the tree: going left replaces the upper limit, going right replaces the lower limit. It is one visit per node, so $O(n)$ time and $O(h)$ stack. Equal keys are invalid because the statement asks for strict order." If asked for another method, give the in-order walk with a previous key.
>
> **Follow-ups.** An iterative in-order walk with a stack that stops at the first bad pair. What to do if duplicates are allowed on one side (ask which side, then use a non-strict test on that side only). Checking in $O(1)$ extra space with a Morris traversal. Finding the largest search tree hidden inside a binary tree, which needs the minimum, maximum and size of each subtree.
>
> **Classic mistakes.** Comparing only parent and child. Using `INT_MIN` and `INT_MAX` as limits when keys may equal them. Writing `<` where `<=` is needed, so equal keys pass. Updating the wrong limit when going left or right. In the in-order version, keeping the previous key in a global variable that is not reset between calls. Returning the result of the left call and forgetting the right one.

<Quiz id="q1" />

<Quiz id="q2" />

## The k-th smallest key {#lc230}

Practise it on LeetCode: 230. Kth Smallest Element in a BST.

We are given the root of a search tree with distinct int keys and an integer k, and must return the k-th smallest key, where k = 1 is the smallest. Our function returns the node, or `NULL` when k is smaller than 1 or larger than the number of keys.

Our example is the tree built by inserting 40, 20, 60, 10, 30, 50, 70, 25, 35. It has 9 keys. Key 40 has children 20 and 60, key 20 has children 10 and 30, key 30 has children 25 and 35, and key 60 has children 50 and 70. In order the keys are 10, 20, 25, 30, 35, 40, 50, 60, 70. For k = 4 the answer is 30.

### Brute force {#lc230-brute}

Collect every key of the tree into an array in any order, sort the array, and take the element at position $k - 1$. The sort costs $O(n \log n)$ time and the array takes $O(n)$ space. The method works for any binary tree and ignores the order that a search tree already has. The program is in the box below.

<details><summary>Brute force program</summary>

```c title="kth_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: collect every key, sort them,
   take the k-th. Needs no order in the tree. */
struct knode {
    int key;
    struct knode *left;
    struct knode *right;
};

struct knode *knew_node(int key)
{
    struct knode *n = malloc(sizeof *n);
    if (n == NULL)
        exit(1);
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct knode *kinsert(struct knode *node, int key)
{
    if (node == NULL)
        return knew_node(key);
    if (key < node->key)
        node->left = kinsert(node->left, key);
    else if (key > node->key)
        node->right = kinsert(node->right, key);
    return node;
}

static int collect(const struct knode *t, int a[], int n)
{
    if (t == NULL)
        return n;
    a[n++] = t->key;
    n = collect(t->left, a, n);
    return collect(t->right, a, n);
}

static int cmp_int(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

/* 1 and the key in *out, or 0 if k is out of range */
int brute_kth(const struct knode *root, int k, int *out)
{
    int a[1000], n = collect(root, a, 0);
    if (k < 1 || k > n)
        return 0;
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    *out = a[k - 1];
    return 1;
}

void kfree_tree(struct knode *t)
{
    if (t == NULL)
        return;
    kfree_tree(t->left);
    kfree_tree(t->right);
    free(t);
}

int main(void)
{
    int keys[] = {40, 20, 60, 10, 30, 50, 70, 25, 35};
    struct knode *root = NULL;
    int i, out;

    for (i = 0; i < 9; i++)
        root = kinsert(root, keys[i]);
    if (brute_kth(root, 4, &out))
        printf("brute force: 4th smallest is %d\n", out);
    kfree_tree(root);
    return 0;
}
```

```text output-of="kth_brute.c"
brute force: 4th smallest is 30
```

</details>

### The key observation {#lc230-idea}

An in-order walk visits the keys from smallest to largest, so the k-th smallest key is the k-th node the walk visits. Nothing else needs to be recorded. A counter starts at k, goes down by one at every visited node, and the node at which it reaches 0 is the answer. The walk can stop at that moment, so the nodes after it are never looked at.

### The solution in C {#lc230-code}

The count is passed by address so that all the recursive calls share it. The function first searches the left subtree. If that search has found the answer it is returned at once, which is the check `found != NULL`. Otherwise the current node is the next one in order: the counter goes down by one, and when it reaches 0 this node is the answer. If not, the search continues in the right subtree. The decrement sits between the two recursive calls, which is what makes the walk in order.

```c id="lc230-core"
struct node *build(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}
```

<details><summary>Full program</summary>

```c title="kth.c"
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
    if (n == NULL)
        exit(1);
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

/* The k-th smallest key (k = 1 is the
   smallest), or NULL if k is out of range.
   *k counts down the keys still to pass. */
struct node *kth_smallest(struct node *node,
                          int *k)
{
    struct node *found;
    if (node == NULL)
        return NULL;
    found = kth_smallest(node->left, k);
    if (found != NULL)
        return found;
    (*k)--;           /* pass this key */
    if (*k == 0)
        return node;
    return kth_smallest(node->right, k);
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

struct node *build(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}

int main(void)
{
    int keys[] = {40, 20, 60, 10, 30, 50, 70, 25, 35};
    struct node *root = build(keys, 9);
    struct node *hit;
    int k = 4;

    hit = kth_smallest(root, &k);
    if (hit != NULL)
        printf("4th smallest key: %d\n", hit->key);
    else
        printf("fewer than 4 keys\n");
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc230-out" output-of="kth.c"
4th smallest key: 30
```

<SeeLink src="verify/see/kth.c" output="lc230-out" label="Step through this in See" />

### Trace on our example {#lc230-trace}

The trace shows 5 of the 9 nodes being entered. The walk goes from 40 to 20 to 10, and 10 has no left subtree, so it is the first key passed: the counter goes from 4 to 3. Back at key 20, its left subtree is done, so 20 is the second key passed and the counter becomes 2. Then the walk enters the right subtree of 20, key 30, and goes left to key 25, which has no left child. Key 25 is the third key passed and the counter becomes 1. Back at key 30, its left subtree gave nothing, so 30 is the fourth key passed, and the counter becomes 0. That is the answer, 30. The nodes 35, 60, 50 and 70 are never visited.

<details><summary>Trace of the run</summary>

```text id="lc230-trace" output-of="kth_trace.c"
enter 40: k 4
enter 20: k 4
enter 10: k 4
pass 10: k becomes 3
pass 20: k becomes 2
enter 30: k 2
enter 25: k 2
pass 25: k becomes 1
pass 30: k becomes 0
k is 0: answer 30
```

</details>

### Cost and edge cases {#lc230-cost}

To reach the smallest key the walk goes down at most $h$ levels, where $h$ is the height. After that it passes $k$ keys, and each pass costs a constant number of steps amortised over the walk, so the time is $O(h + k)$. It is $O(n)$ when $k = n$. The recursion needs $O(h)$ space. For a balanced tree of 1,000,000 keys the height is about 20, so asking for k = 3 takes about 23 steps, where sorting would touch a million keys.

Edge cases, as the program answers them:

- An empty tree has no k-th key, and neither has any tree when k is 0 or larger than the number of keys. The function returns `NULL`; a tree with the single key 7 returns 7 for k = 1 and `NULL` for k = 2.
- Negative keys behave like any other keys. For the keys -5, -9, -1, -7 the first smallest is -9 and the fourth is -1.
- For k equal to the number of keys the answer is the largest key; in our tree k = 9 gives 70, and k = 10 gives `NULL`.
- A chain 1, 2, 3, 4, 5 gives 3 for k = 3, after walking down the whole chain.

If the tree changes often and many queries come in, store in each node the number of nodes in its subtree. Let $s$ be the size of the left subtree of the current node. If $k \le s$ the answer lies on the left. If $k = s + 1$ the current node is the answer. Otherwise go right and look for the key number $k - s - 1$ there. On our tree with k = 4 the root has $s = 5$, so we go left; key 20 has $s = 1$, and 4 is larger than 2, so we go right with k = 2; key 30 has $s = 1$ and k = 2 equals $s + 1$, so the answer is 30. Each step goes one level down, so a query costs $O(h)$.

> [!NOTE] Interview corner
> **Say aloud.** "An in-order walk gives the keys in sorted order, so I walk in order, count down from k at each visited node and stop when the count reaches 0. That is $O(h + k)$ time and $O(h)$ stack, and it does not sort anything." If the interviewer asks about repeated queries on a changing tree, describe the subtree sizes and the $O(h)$ query.
>
> **Follow-ups.** The k-th largest key (walk the right subtree first, or ask for the $(n - k + 1)$-th smallest). An iterative version with a stack that stops after k pops. The rank of a given key, which is the inverse question and uses the same subtree sizes. The case where the tree is not a search tree, which needs all keys collected, or a heap of size k for $O(n \log k)$ time.
>
> **Classic mistakes.** Counting from 0 instead of 1. Decrementing the counter before the left subtree, which makes the walk pre-order. Computing the answer in an inner call and not passing it back up, so that the outer calls go on counting. A global counter that is not reset between queries. Continuing to walk after the answer has been found.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## What both problems read from the tree {#shared}

Both checks use the fact that the layout of a search tree is a sorted list folded into a tree. The validity check can be phrased as a statement about that list, that it is increasing, or as a statement about windows, that each key lies between the two ancestors that bound it. The k-th key is a position in the same list, reached by walking the tree in the list's order and stopping early.

As an exercise, change `kth_smallest` so that it returns the k-th largest key. The walk has to visit the right subtree first. After that, decide what the decrement and the early return look like in the mirrored function.
