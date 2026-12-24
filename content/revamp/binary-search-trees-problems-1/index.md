---
title: "Binary Search Trees 1: Searching a Search Tree, Balanced Tree from a Sorted Array and More"
slug: "binary-search-trees-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four easy problems on binary search trees: find a key, build a balanced tree from sorted keys, add up the keys in a range, and find two keys with a given sum. Each is solved by using the order of the keys, with a brute force, a trace and the cost worked out."
tags: [data-structures, algorithms, interview-problems, binary-search-trees, c]
series: "Data Structures and Algorithms"
series_order: 85
teaches: [lc700-search-in-a-binary-search-tree, lc108-convert-sorted-array-to-binary-search-tree, lc938-range-sum-of-bst, lc653-two-sum-iv-input-is-a-bst]
mentions: [bst-property, bst-search, bst-insert, bst-delete-three-cases]
prerequisites: [binary-search-trees]
merged_from: []
---

A [binary search tree](/binary-search-trees#bst-property) keeps the smaller keys of every node in its left subtree and the larger keys in its right subtree. Because of this order, [searching, inserting and deleting](/binary-search-trees#search) each follow a single path from the root, and the cost is the height of the tree. The four problems in this chapter use the same order in four ways: to drop a whole subtree after one comparison, to choose the root of a balanced tree, to skip subtrees outside a range, and to read the keys out in sorted order.

All four problems use one tree, built by inserting the keys 45, 20, 70, 10, 30, 60, 90, 25, 35 and 65 into an empty tree in this order. The root holds 45 and has the children 20 and 70. The key 20 has the children 10 and 30, and 30 has the children 25 and 35. The key 70 has the children 60 and 90, and 60 has the single child 65 on its right. The tree has 10 nodes and height 4, and its keys in sorted order are 10, 20, 25, 30, 35, 45, 60, 65, 70 and 90.

## How to recognise this pattern {#recognise}

A problem belongs here when the input is a search tree, or a sorted collection of keys that is to become one, and the question is about one key, a position in sorted order, or a range of keys. The words "left smaller, right bigger" in a statement are the strongest signal. The reasoning to say aloud is that the order is given, so no question needs a look at the whole tree: each comparison throws a subtree away.

Two look-alikes call for a different approach. A binary tree without the order property can only be searched by visiting every node, which is the subject of the [binary tree problems](/binary-trees-problems-1). A question about the sum or the depth of all nodes visits everything as well, and the order does not help. When the keys sit in an unsorted array, sorting them or hashing them comes first.

The chapter solves four problems in turn: finding a key, building a balanced tree from sorted keys, summing the keys in a range, and finding two keys with a given sum.

## Is this key in the tree? {#lc700}

Practise it on LeetCode: 700. Search in a Binary Search Tree.

A binary search tree holds distinct int keys. Given its root and a key, return the node that holds the key, or `NULL` when no node does. On our tree, searching for 30 finds a node whose subtree consists of 30, 25 and 35 in preorder, and searching for 62 finds nothing. Before reading on, try to guess how many nodes each search has to look at.

### Brute force {#lc700-brute}

The brute force ignores the order. It compares the key with the current node, then searches the left subtree, then the right subtree, until the key turns up. It is correct for any binary tree, and in the worst case it looks at all $n$ nodes. For a tree of 10000 nodes that is 10000 comparisons, although the tree was kept in order precisely so that this would not be needed. On our tree, the search for 30 visits 45, 20, 10 and 30 and stops after 4 nodes, while the search for 62 has to visit all 10 nodes before it can say that 62 is absent.

<details><summary>Brute force program</summary>

```c title="bst_find_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: ignores the order and looks at
   every node, so it is correct for any binary
   tree. Its own node type, so a tester can
   include it next to the solution. */
struct bnode {
    int key;
    struct bnode *left;
    struct bnode *right;
};

struct bnode *bnew_node(int key)
{
    struct bnode *n = malloc(sizeof *n);
    if (n == NULL)
        exit(1);
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct bnode *binsert(struct bnode *node, int key)
{
    if (node == NULL)
        return bnew_node(key);
    if (key < node->key)
        node->left = binsert(node->left, key);
    else if (key > node->key)
        node->right = binsert(node->right, key);
    return node;
}

struct bnode *bfind_key(struct bnode *node, int key)
{
    struct bnode *r;
    if (node == NULL)
        return NULL;
    if (node->key == key)
        return node;
    r = bfind_key(node->left, key);
    if (r != NULL)
        return r;
    return bfind_key(node->right, key);
}

void bprint_preorder(const struct bnode *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    bprint_preorder(t->left);
    bprint_preorder(t->right);
}

void bfree_tree(struct bnode *t)
{
    if (t == NULL)
        return;
    bfree_tree(t->left);
    bfree_tree(t->right);
    free(t);
}

int main(void)
{
    int keys[] = {45, 20, 70, 10, 30, 60, 90, 25, 35, 65};
    int want[] = {30, 62};
    struct bnode *root = NULL, *hit;
    int i;

    for (i = 0; i < 10; i++)
        root = binsert(root, keys[i]);
    for (i = 0; i < 2; i++) {
        hit = bfind_key(root, want[i]);
        if (hit != NULL) {
            printf("key %d found, subtree:", want[i]);
            bprint_preorder(hit);
            printf("\n");
        } else {
            printf("key %d not found\n", want[i]);
        }
    }
    bfree_tree(root);
    return 0;
}
```

```text output-of="bst_find_brute.c"
key 30 found, subtree: 30 25 35
key 62 not found
```

</details>

### The key observation {#lc700-idea}

Suppose the key is smaller than the key at the current node. Every key in the right subtree is larger than the node, so none of them can equal the key, and one comparison has ruled out the node together with its entire right subtree. If the key is larger, the left subtree is ruled out in the same way. Each step therefore moves one level down, and the search looks at no more nodes than the height of the tree.

A loop invariant states this precisely: if the key is anywhere in the tree, it lies in the subtree rooted at `cur`. The invariant holds at the start, since `cur` is the root, and each step keeps it true. When `cur` becomes `NULL`, the subtree is empty and the key is absent. The empty link where the search stops is exactly the place where an insertion of that key would attach a new node.

### The solution in C {#lc700-code}

The function `find_key` below follows this idea with a loop. The local variable `cur` starts at the root. While it is not `NULL`, the first test returns the node when the keys are equal. Otherwise `cur` moves to the left child when the key is smaller and to the right child when it is larger. Falling out of the loop means the search ran into an empty link, so the function returns `NULL`. The recursive form, which returns `find_key(root->left, key)` or `find_key(root->right, key)`, does the same and needs stack space proportional to the height.

```c id="lc700-core"
/* The node holding key, or NULL. */
struct node *find_key(struct node *root,
                      int key)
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

<details><summary>Full program</summary>

```c title="bst_find.c"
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

/* The node holding key, or NULL. */
struct node *find_key(struct node *root,
                      int key)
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

int main(void)
{
    int keys[] = {45, 20, 70, 10, 30, 60, 90, 25, 35, 65};
    int want[] = {30, 62};
    struct node *root = NULL, *hit;
    int i;

    for (i = 0; i < 10; i++)
        root = insert(root, keys[i]);
    for (i = 0; i < 2; i++) {
        hit = find_key(root, want[i]);
        if (hit != NULL) {
            printf("key %d found, subtree:", want[i]);
            print_preorder(hit);
            printf("\n");
        } else {
            printf("key %d not found\n", want[i]);
        }
    }
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc700-out" output-of="bst_find.c"
key 30 found, subtree: 30 25 35
key 62 not found
```

### Trace on our example {#lc700-trace}

The trace records the value of `cur` and the comparison at each step. The search for 30 takes 3 steps. At 45 the key is smaller, so `cur` goes left to 20. At 20 the key is larger, so `cur` goes right to 30, where the keys are equal and the node is returned. Of the 10 nodes, only 3 were looked at.

The search for 62 takes 5 steps. At 45 the key is larger and `cur` goes right to 70. At 70 the key is smaller and `cur` goes left to 60. At 60 the key is larger and `cur` goes right to 65. At 65 the key is smaller and `cur` goes left, where there is no child, so `cur` becomes `NULL` and the function returns `NULL`. This search looked at 4 nodes, one for each level of the tree, and then reached the empty link in step 5.

<details><summary>Trace of the run</summary>

```text id="lc700-trace"
find 30
step 1: cur 45, key 30: key is smaller, cur goes left
step 2: cur 20, key 30: key is bigger, cur goes right
step 3: cur 30, key 30: equal, return this node
find 62
step 1: cur 45, key 62: key is bigger, cur goes right
step 2: cur 70, key 62: key is smaller, cur goes left
step 3: cur 60, key 62: key is bigger, cur goes right
step 4: cur 65, key 62: key is smaller, cur goes left
step 5: cur NULL, key 62: stop, return NULL
```

</details>

### Cost and edge cases {#lc700-cost}

Each step costs a constant amount of work and moves one level down, so the time is $O(h)$ for a tree of height $h$, and the space is $O(1)$ for the loop. The height depends on the shape. A balanced tree of 10000 nodes has height 14, so at most 14 nodes are looked at. A chain of 10000 nodes, which results from inserting sorted keys one after another, has height 10000 and the search degrades to the brute force. On our tree the height is 4, so no search looks at more than 4 nodes.

Edge cases: an empty tree returns `NULL` at once, because `cur` starts as `NULL`. A tree with one node answers in one comparison. Negative keys and the largest and smallest `int` values work, because the function only compares keys and does no arithmetic on them. A key absent from a chain still ends at an empty link after at most $n$ steps.

> [!NOTE] Interview corner
> **Say aloud.** "A binary search tree has smaller keys on the left and larger keys on the right. I compare the key with the current node, discard one subtree, and repeat. The cost is the height: $O(\log n)$ when the tree is balanced and $O(n)$ for a chain."
>
> **Usual follow-ups.** Write the recursive version and state its stack use. Say what changes when keys repeat: the search must keep going on the side where equal keys are stored. Explain what to do when the tree is not a search tree, where a full traversal is the only way and the cost is $O(n)$. Describe insertion, which is the same walk ending with a new node attached at the empty link.
>
> **Classic mistakes.** Going left when the key is larger. Forgetting to move `cur`, which loops forever. Searching both subtrees, which is correct but ignores the order. Assuming the tree is balanced without saying so.

<Quiz id="q1" />

## Build a balanced tree from sorted keys {#lc108}

Practise it on LeetCode: 108. Convert Sorted Array to Binary Search Tree.

Given an array of distinct ints in increasing order, build a binary search tree that holds exactly these keys and whose height is as small as possible, so that the two subtrees of every node differ in height by at most 1. Return the root. Our example array is 5, 10, 15, 20, 25, 30, 35, 40, which has 8 keys and therefore cannot make a perfect tree. The answer is not unique, and any tree that satisfies the conditions is accepted.

### Brute force {#lc108-brute}

The brute force inserts the keys one by one in the given order. The result is a valid search tree with the right keys, but since every key is larger than all the keys before it, each one becomes the right child of the previous node. The tree is a chain of height 8, with the preorder 5, 10, 15 and so on up to 40, and it is as slow to search as a linked list. Building it is slow as well: the $i$-th key is compared with all the $i - 1$ keys before it, which gives $0 + 1 + \dots + 7 = 28$ comparisons for 8 keys and about 50 million for 10000 keys.

<details><summary>Brute force program</summary>

```c title="sorted_to_bst_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: insert the keys one by one,
   in sorted order. Always a valid search tree
   with the right keys, but a chain. */
struct bnode {
    int key;
    struct bnode *left;
    struct bnode *right;
};

struct bnode *bnew_node(int key)
{
    struct bnode *n = malloc(sizeof *n);
    if (n == NULL)
        exit(1);
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct bnode *binsert(struct bnode *node, int key)
{
    if (node == NULL)
        return bnew_node(key);
    if (key < node->key)
        node->left = binsert(node->left, key);
    else if (key > node->key)
        node->right = binsert(node->right, key);
    return node;
}

struct bnode *brute_build(const int a[], int n)
{
    struct bnode *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = binsert(root, a[i]);
    return root;
}

int bheight(const struct bnode *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = bheight(t->left);
    hr = bheight(t->right);
    return 1 + (hl > hr ? hl : hr);
}

void bprint_preorder(const struct bnode *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    bprint_preorder(t->left);
    bprint_preorder(t->right);
}

void bfree_tree(struct bnode *t)
{
    if (t == NULL)
        return;
    bfree_tree(t->left);
    bfree_tree(t->right);
    free(t);
}

int main(void)
{
    int a[] = {5, 10, 15, 20, 25, 30, 35, 40};
    struct bnode *root = brute_build(a, 8);

    printf("preorder:");
    bprint_preorder(root);
    printf("\nheight %d\n", bheight(root));
    bfree_tree(root);
    return 0;
}
```

```text output-of="sorted_to_bst_brute.c"
preorder: 5 10 15 20 25 30 35 40
height 8
```

</details>

### The key observation {#lc108-idea}

Whatever key becomes the root, the keys smaller than it go to the left subtree and the larger ones to the right. To keep the height small, the two sides should hold about the same number of keys, so the root should be the middle key. The left half of the array then builds the left subtree and the right half builds the right subtree, by the same rule.

This produces a valid search tree because the array is sorted: every key in the left half is smaller than the middle key and every key in the right half is larger. The two subtrees differ in size by at most 1, so their heights differ by at most 1 as well. A tree of height $h$ holds at most $2^h - 1$ keys, and 3 levels hold only 7, so 8 keys need at least 4 levels. The recursive rule reaches that minimum.

### The solution in C {#lc108-code}

The function `from_sorted` builds the tree for the part `a[lo..hi]` of the array. When `lo > hi`, the part is empty and the function returns `NULL`. Otherwise it takes the middle index, creates a node for that key, and fills the left pointer from `a[lo..mid-1]` and the right pointer from `a[mid+1..hi]`. The middle is computed as `lo + (hi - lo) / 2` instead of `(lo + hi) / 2`, the same overflow-safe form that [binary search](/binary-search) uses: the sum `lo + hi` can exceed the range of `int` for huge arrays, while the difference cannot. For a part with an even number of keys, this rounds the middle down, so the left side is the smaller one.

```c id="lc108-core"
/* A balanced tree of a[lo..hi], a sorted. */
struct node *from_sorted(const int a[],
                         int lo, int hi)
{
    int mid;
    struct node *node;
    if (lo > hi)
        return NULL;
    mid = lo + (hi - lo) / 2;
    node = new_node(a[mid]);
    node->left =
        from_sorted(a, lo, mid - 1);
    node->right =
        from_sorted(a, mid + 1, hi);
    return node;
}
```

<details><summary>Full program</summary>

```c title="sorted_to_bst.c"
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

/* A balanced tree of a[lo..hi], a sorted. */
struct node *from_sorted(const int a[],
                         int lo, int hi)
{
    int mid;
    struct node *node;
    if (lo > hi)
        return NULL;
    mid = lo + (hi - lo) / 2;
    node = new_node(a[mid]);
    node->left =
        from_sorted(a, lo, mid - 1);
    node->right =
        from_sorted(a, mid + 1, hi);
    return node;
}

int height(const struct node *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = height(t->left);
    hr = height(t->right);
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

int main(void)
{
    int a[] = {5, 10, 15, 20, 25, 30, 35, 40};
    struct node *root = from_sorted(a, 0, 7);

    printf("preorder:");
    print_preorder(root);
    printf("\nheight %d\n", height(root));
    free_tree(root);
    return 0;
}
```

```text id="lc108-out" output-of="sorted_to_bst.c"
preorder: 20 10 5 15 30 25 35 40
height 4
```

</details>

### Trace on our example {#lc108-trace}

The first call covers indices 0 to 7. Its middle is index 3, so 20 becomes the root. The left call covers indices 0 to 2 with the middle index 1, so 10 becomes the left child, and its own calls make 5 its left child and 15 its right child. The right call covers indices 4 to 7 and has the middle index 5, so 30 becomes the right child of the root. Its left call, for index 4 alone, makes 25 the left child of 30. Its right call covers indices 6 and 7, picks index 6 and makes 35 the right child of 30. The last call, for index 7 alone, makes 40 the right child of 35, because the part `a[lo..mid-1]` is empty and the part `a[mid+1..hi]` holds the one key 40.

Read in preorder, the tree is 20, 10, 5, 15, 30, 25, 35 and 40, exactly the output of the program. The recursion made 17 calls: 8 of them created a node, one for each key, and the other 9 met an empty range and returned `NULL`. The tree has height 4, the minimum for 8 keys, where the brute force gave 8.

### Cost and edge cases {#lc108-cost}

Every key becomes one node, and each call does constant work besides its two recursive calls. A range of $n$ keys makes $n$ calls that create a node and $n + 1$ calls that meet an empty range, so $2n + 1$ calls in total and $\Theta(n)$ time, against $\Theta(n^2)$ for the brute force. For 8 keys this is $2 \cdot 8 + 1 = 17$ calls. Every call halves its range, so the recursion is as deep as the tree is high, $O(\log n)$, while the brute force recurses $n$ deep. The tree itself takes $\Theta(n)$ space in both cases.

Edge cases: an empty array gives `NULL`, a tree of height 0. One key gives one node. Two keys give the lower key as the root and the higher key as its right child, a tree of height 2. Extreme `int` keys are harmless, since only indices are added together.

> [!NOTE] Interview corner
> **Say aloud.** "The array is sorted, so the middle key is the root. I recurse on the left half and the right half, so both subtrees have almost the same size and the height is about $\log_2 n$. Every key is used once, so the time is linear."
>
> **Usual follow-ups.** The answer is not unique, because taking the upper middle also gives a valid tree. A sorted linked list instead of an array needs the middle found with a slow and a fast pointer, or an in-order construction that builds the tree bottom-up in linear time. A tree that has become a chain can be repaired by walking it in order into an array and calling this function. Duplicate keys need a policy first, or removal of the duplicates.
>
> **Classic mistakes.** The base case `lo >= hi` instead of `lo > hi`, which loses the last key. Passing `mid` instead of `mid - 1` or `mid + 1`, which recurses forever. Calling the function with `n` instead of `n - 1` as the last index. Overflow in `(lo + hi) / 2`.

<Quiz id="q2" />

## Sum of the keys between two limits {#lc938}

Practise it on LeetCode: 938. Range Sum of BST.

Given a binary search tree of distinct int keys and two limits `lo` and `hi`, return the sum of all keys $k$ with $lo \le k \le hi$, which is 0 when no key lies in the window. On our tree with the window from 26 to 66, the keys inside are 30, 35, 45, 60 and 65. Before reading on, try to find them yourself. The sum is assumed to fit in an `int`, and a large tree with large keys would need a wider type.

### Brute force {#lc938-brute}

The brute force visits every node and adds its key when it lies in the window. It needs $n$ visits whatever the window is, so a tree of 10000 nodes costs 10000 visits even when only 3 of its keys are inside. The brute force is correct for any binary tree, and our tree has 10 nodes, so it makes 10 visits.

<details><summary>Brute force program</summary>

```c title="range_sum_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: visit every node. */
struct bnode {
    int key;
    struct bnode *left;
    struct bnode *right;
};

struct bnode *bnew_node(int key)
{
    struct bnode *n = malloc(sizeof *n);
    if (n == NULL)
        exit(1);
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct bnode *binsert(struct bnode *node, int key)
{
    if (node == NULL)
        return bnew_node(key);
    if (key < node->key)
        node->left = binsert(node->left, key);
    else if (key > node->key)
        node->right = binsert(node->right, key);
    return node;
}

int brute_sum(const struct bnode *node, int lo, int hi)
{
    int sum = 0;
    if (node == NULL)
        return 0;
    if (lo <= node->key && node->key <= hi)
        sum += node->key;
    sum += brute_sum(node->left, lo, hi);
    sum += brute_sum(node->right, lo, hi);
    return sum;
}

void bfree_tree(struct bnode *t)
{
    if (t == NULL)
        return;
    bfree_tree(t->left);
    bfree_tree(t->right);
    free(t);
}

int main(void)
{
    int keys[] = {45, 20, 70, 10, 30, 60, 90, 25, 35, 65};
    struct bnode *root = NULL;
    int i;

    for (i = 0; i < 10; i++)
        root = binsert(root, keys[i]);
    printf("sum of keys in [26, 66]: %d\n",
           brute_sum(root, 26, 66));
    bfree_tree(root);
    return 0;
}
```

```text output-of="range_sum_brute.c"
sum of keys in [26, 66]: 235
```

</details>

### The key observation {#lc938-idea}

The order of the keys shows which subtrees cannot contribute. If the key at a node is not larger than `lo`, every key in its left subtree is smaller and therefore also below the window, so the left subtree can be skipped. If the key at a node is not smaller than `hi`, the whole right subtree lies above the window and can be skipped. In every other case the function continues into the subtree. The node itself is added when it lies inside the window, and it may lie outside the window while one of its subtrees is inside.

This is the [range query](/binary-search-trees#order-queries) on a search tree with a sum in place of a print. The nodes visited are the ones on the two paths that lead toward `lo` and toward `hi`, plus the nodes inside the window.

### The solution in C {#lc938-code}

The function `range_sum` has three decisions, and each one is a single `if`. The first, `lo < node->key`, decides whether the left subtree is searched. The second adds the key of the node when `lo <= node->key && node->key <= hi`. The third, `node->key < hi`, decides whether the right subtree is searched. The variable `sum` collects the three contributions and is returned.

```c id="lc938-core"
/* Sum of the keys k with lo <= k <= hi. */
int range_sum(const struct node *node,
              int lo, int hi)
{
    int sum = 0;
    if (node == NULL)
        return 0;
    if (lo < node->key)
        sum += range_sum(node->left,
                         lo, hi);
    if (lo <= node->key && node->key <= hi)
        sum += node->key;
    if (node->key < hi)
        sum += range_sum(node->right,
                         lo, hi);
    return sum;
}
```

<details><summary>Full program</summary>

```c title="range_sum.c"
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

/* Sum of the keys k with lo <= k <= hi. */
int range_sum(const struct node *node,
              int lo, int hi)
{
    int sum = 0;
    if (node == NULL)
        return 0;
    if (lo < node->key)
        sum += range_sum(node->left,
                         lo, hi);
    if (lo <= node->key && node->key <= hi)
        sum += node->key;
    if (node->key < hi)
        sum += range_sum(node->right,
                         lo, hi);
    return sum;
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
    int keys[] = {45, 20, 70, 10, 30, 60, 90, 25, 35, 65};
    struct node *root = build(keys, 10);

    printf("sum of keys in [26, 66]: %d\n",
           range_sum(root, 26, 66));
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc938-out" output-of="range_sum.c"
sum of keys in [26, 66]: 235
```

<SeeLink src="verify/see/range_sum.c" output="lc938-out" label="Step through this in See" />

### Trace on our example {#lc938-trace}

The call at the root 45 sees `lo` = 26 and `hi` = 66. Since 26 < 45, it goes left. Since 45 lies in the window, it is added. Since 45 < 66, it goes right.

The left call arrives at 20. Here 26 < 20 is false, so the left child 10 is skipped without a visit. The key 20 lies below the window and is not added, and the call continues to its right child 30. At 30 both subtrees are searched and 30 is added. Its left child 25 is below the window and is not added, and its right subtree is empty. Its right child 35 lies in the window and contributes 35. The call at 30 therefore returns 30 + 35 = 65, and the call at 20 returns the same 65.

The right call arrives at 70. Its left child 60 is searched, but 70 < 66 is false, so the right child 90 is skipped. The key 70 is above the window and is not added. At 60 the sum is 60 plus the 65 returned by its right child, which holds only the key 65, so 60 returns 125, and the call at 70 returns 125 as well.

The root adds its own 45 to the two returned values: 65 + 45 + 125 = 235. The function visited 8 of the 10 nodes, and only 10 and 90 were never looked at.

### Cost and edge cases {#lc938-cost}

The calls visit the nodes on the two search paths and the keys inside the window. With $m$ keys in the window and height $h$, the time is $O(h + m)$, against $\Theta(n)$ for the brute force. On our tree $m$ = 5, and 8 of 10 nodes were visited. The worst case is $O(n)$, when the window holds every key or the tree is a chain. The recursion needs $O(h)$ stack space.

Edge cases: an empty tree gives 0. A window with `lo` equal to `hi` picks out at most one key. A window above all keys, or one with `lo > hi`, gives 0, because no key passes the test. A window that covers every key gives the sum of the whole tree. Negative keys work in the same way. For large trees with large keys the sum can overflow an `int`, and a `long` is the safer return type.

> [!NOTE] Interview corner
> **Say aloud.** "It is an in-order walk with pruning. If the node is not above `lo`, the left subtree is below the window. If the node is not below `hi`, the right subtree is above it. Otherwise I go on and add the node when it is in the window."
>
> **Usual follow-ups.** Collect the keys instead of adding them, which is the same walk. Count the keys in a range quickly, which needs the size of every subtree stored at its node. Write the walk with an explicit stack. For many queries on keys that never change, prefix sums over a sorted array answer each one with two binary searches. For a tree that is not a search tree, the walk has to visit every node.
>
> **Classic mistakes.** Visiting both subtrees every time, which is correct and takes $O(n)$. Pruning with the wrong comparison, so that a key equal to `lo` or `hi` is lost. Forgetting that a node outside the window can still have a subtree inside it. Pruning the wrong side. Keeping a global total that is not reset between calls.

<Quiz id="q3" />

## 2 keys with a given sum {#lc653}

Practise it on LeetCode: 653. Two Sum IV - Input is a BST.

Given a binary search tree of distinct int keys and a number `target`, decide whether two different nodes have keys that add up to `target`, and report such a pair. The same node may not be used twice. On our tree the target 95 can be reached with 25 + 70, with 30 + 65 and with 35 + 60, and any of them is accepted. The target 58 cannot be reached. The sum of two keys is assumed to fit in an `int`.

### Brute force {#lc653-brute}

The brute force collects all the keys in an array, in any order, and tries every pair of two different nodes. For $n$ keys there are $n(n-1)/2$ pairs, so the time is $O(n^2)$: 45 pairs for our 10 keys and about 50 million for 10000 keys. It ignores the order, so it works on any binary tree. It collects the keys in preorder and finds 30 + 65 first, which is a different valid pair from the one the solution reports.

<details><summary>Brute force program</summary>

```c title="two_sum_bst_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: every pair of nodes, ignoring the
   order, so it is correct for any binary tree.
   Its own node type, so a tester can include it
   next to the solution. */
struct bnode {
    int key;
    struct bnode *left;
    struct bnode *right;
};

struct bnode *bnew_node(int key)
{
    struct bnode *n = malloc(sizeof *n);
    if (n == NULL)
        exit(1);
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

struct bnode *binsert(struct bnode *node, int key)
{
    if (node == NULL)
        return bnew_node(key);
    if (key < node->key)
        node->left = binsert(node->left, key);
    else if (key > node->key)
        node->right = binsert(node->right, key);
    return node;
}

#define BMAXN 64

/* all keys in preorder (any order would do) */
static int bcollect(const struct bnode *t,
                    int a[], int n)
{
    if (t == NULL)
        return n;
    a[n++] = t->key;
    n = bcollect(t->left, a, n);
    return bcollect(t->right, a, n);
}

/* Brute force: try every pair of 2 different
   nodes; n(n-1)/2 pairs. */
int brute_two_sum(const struct bnode *root,
                  int target, int *x, int *y)
{
    int a[BMAXN];
    int n = bcollect(root, a, 0), i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (a[i] + a[j] == target) {
                *x = a[i];
                *y = a[j];
                return 1;
            }
    return 0;
}

void bfree_tree(struct bnode *t)
{
    if (t == NULL)
        return;
    bfree_tree(t->left);
    bfree_tree(t->right);
    free(t);
}

int main(void)
{
    int keys[] = {45, 20, 70, 10, 30, 60, 90, 25, 35, 65};
    int targets[] = {95, 58};
    struct bnode *root = NULL;
    int i, x, y;

    for (i = 0; i < 10; i++)
        root = binsert(root, keys[i]);
    for (i = 0; i < 2; i++) {
        if (brute_two_sum(root, targets[i], &x, &y))
            printf("target %d: %d + %d\n",
                   targets[i], x, y);
        else
            printf("target %d: no pair\n", targets[i]);
    }
    bfree_tree(root);
    return 0;
}
```

```text output-of="two_sum_bst_brute.c"
target 95: 30 + 65
target 58: no pair
```

</details>

### The key observation {#lc653-idea}

Two facts combine here. An in-order walk of a search tree visits the keys in increasing order, in $O(n)$ time, so it turns the tree into a sorted array. And a sorted array with a target is the problem solved by two pointers in the [two-pointer problems](/two-pointers-problems-1): put `lo` at the smallest key and `hi` at the largest. If the sum is too small, move `lo` up, and if it is too large, move `hi` down.

The two pointers never miss a pair. If `a[lo] + a[hi]` is smaller than the target, then `a[lo]` cannot pair with any key that is at most `a[hi]`, and every other candidate is at most `a[hi]`, so `a[lo]` is out and `lo` can move. The argument for moving `hi` is symmetric. Every step removes one key, so there are at most $n - 1$ steps, and the loop condition `lo < hi` guarantees that a node is never paired with itself.

### The solution in C {#lc653-code}

The function `inorder_fill` walks the left subtree, appends the key of the node to the array, and walks the right subtree, so the array comes out sorted and the function returns how many keys it stored. The function `two_sum_bst` calls it, sets `lo` to 0 and `hi` to the last index, and loops while `lo < hi`. It computes the sum `s` of the two keys. When `s` equals the target, it stores the two keys in `*x` and `*y` and returns 1. When `s` is smaller, it increases `lo`, and otherwise it decreases `hi`. Falling out of the loop returns 0. The array has room for 64 keys, which is enough for the examples.

```c id="lc653-core"
/* In-order walk that appends the keys to a[],
   so a[] comes out sorted. Returns the count. */
static int inorder_fill(const struct node *t,
                        int a[], int n)
{
    if (t == NULL)
        return n;
    n = inorder_fill(t->left, a, n);
    a[n++] = t->key;
    return inorder_fill(t->right, a, n);
}
```

The second function does the two-pointer search on the sorted array.

```c id="lc653-core2"
/* 1 if 2 different keys of the tree add up to
   target (they are stored in *x and *y), else 0. */
int two_sum_bst(const struct node *root,
                int target, int *x, int *y)
{
    int a[MAXN];
    int n = inorder_fill(root, a, 0);
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        int s = a[lo] + a[hi];
        if (s == target) {
            *x = a[lo];
            *y = a[hi];
            return 1;
        }
        if (s < target)
            lo++;
        else
            hi--;
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="two_sum_bst.c"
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

#define MAXN 64

/* In-order walk that appends the keys to a[],
   so a[] comes out sorted. Returns the count. */
static int inorder_fill(const struct node *t,
                        int a[], int n)
{
    if (t == NULL)
        return n;
    n = inorder_fill(t->left, a, n);
    a[n++] = t->key;
    return inorder_fill(t->right, a, n);
}

/* 1 if 2 different keys of the tree add up to
   target (they are stored in *x and *y), else 0. */
int two_sum_bst(const struct node *root,
                int target, int *x, int *y)
{
    int a[MAXN];
    int n = inorder_fill(root, a, 0);
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        int s = a[lo] + a[hi];
        if (s == target) {
            *x = a[lo];
            *y = a[hi];
            return 1;
        }
        if (s < target)
            lo++;
        else
            hi--;
    }
    return 0;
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
    int keys[] = {45, 20, 70, 10, 30, 60, 90, 25, 35, 65};
    int targets[] = {95, 58};
    struct node *root = build(keys, 10);
    int i, x, y;

    for (i = 0; i < 2; i++) {
        if (two_sum_bst(root, targets[i], &x, &y))
            printf("target %d: %d + %d\n",
                   targets[i], x, y);
        else
            printf("target %d: no pair\n", targets[i]);
    }
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc653-out" output-of="two_sum_bst.c"
target 95: 25 + 70
target 58: no pair
```

<SeeLink src="verify/see/two_sum_bst.c" output="lc653-out" label="Step through this in See" />

### Trace on our example {#lc653-trace}

The in-order walk fills the array with 10, 20, 25, 30, 35, 45, 60, 65, 70 and 90, so $n$ = 10.

For the target 95, `lo` = 0 and `hi` = 9 give 10 + 90 = 100, which is larger than 95, so `hi` moves down. Then 10 + 70 = 80 is smaller, so `lo` moves up. Next 20 + 70 = 90 is smaller, so `lo` moves up again, and 25 + 70 = 95 equals the target. The search found the pair 25 + 70 in 4 steps.

For the target 58, the first four sums are 100, 80, 75 and 70, all larger than 58, so `hi` moves down four times, from index 9 to index 5. The sum 10 + 45 = 55 is smaller, so `lo` moves up. Then 20 + 45 = 65 is larger and `hi` moves down, 20 + 35 = 55 is smaller and `lo` moves up, 25 + 35 = 60 is larger and `hi` moves down, and 25 + 30 = 55 is smaller and `lo` moves up. Now `lo` and `hi` both point at index 3, the loop condition `lo < hi` is false, and the function returns 0. The search took 9 steps and found no pair.

### Cost and edge cases {#lc653-cost}

The in-order walk visits every node once, which is $O(n)$. Each step of the loop moves a pointer, the pointers start $n - 1$ apart, so there are at most $n - 1$ steps, again $O(n)$. The total is $O(n)$ time and $O(n)$ extra space for the array, plus $O(h)$ for the recursion. The brute force needs $O(n^2)$ time.

A second method needs no array. For each node, search the tree for `target - key`, and skip the case in which that key belongs to the node itself. It costs $O(nh)$ time, which is $O(n \log n)$ for a balanced tree, and $O(h)$ extra space. It trades time for memory.

Edge cases: an empty tree and a tree with one node have no pair. When the target is exactly twice a key, that key alone must not be accepted: with the target 20 on our tree, 10 + 10 is not allowed, and the condition `lo < hi` prevents it. No two different keys give 20, since the two smallest keys add up to 30. Negative keys and a negative target work in the same way. If the sum of two keys could overflow an `int`, compute it in a `long`.

> [!NOTE] Interview corner
> **Say aloud.** "The in-order walk of a search tree is sorted, so I copy it into an array in $O(n)$ and use two pointers from both ends. Each step discards one key, so the whole thing is linear in time and uses linear extra space."
>
> **Usual follow-ups.** Do it with $O(h)$ extra space, by searching for `target - key` from every node, or by running two iterators, one forward and one backward, instead of the array. Return the indices or all pairs instead of one. Handle a tree that is not a search tree with a hash set of the keys seen so far, which also works in $O(n)$.
>
> **Classic mistakes.** Using the same node twice when the target is twice a key. Writing `lo <= hi` in the loop. Building the array in preorder, which is not sorted. Forgetting the case of an empty tree.

<Quiz id="q4" />

## What the four problems have in common {#shared-idea}

The four problems rest on one fact: the order of the keys tells which part of the tree can be ignored. The search discards a subtree at every comparison and costs the height. The balanced build uses the middle of a sorted array as the root and halves the problem at every call. The range sum discards the subtrees that lie entirely outside the window. The two-key problem goes the other way and uses the tree's in-order walk as a sorted array, which lets the two pointers finish in linear time.

Each time, the brute force ignores the order and pays $n$ visits or $n^2$ comparisons, and the answer improves exactly where the order is used. The same step, using the order to decide what to skip, applies to every question about a search tree.

<Quiz id="q5" />
