---
title: "Binary Search Trees 3: Ancestor in a Search Tree and Deleting a Node"
slug: "binary-search-trees-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two search-tree problems solved with one path from the root: the lowest common ancestor of two keys, and deleting a key while keeping the tree ordered. Each is derived from a brute force, traced on one tree, and analysed."
tags: [data-structures, algorithms, interview-problems, binary-search-trees, c]
series: "Data Structures and Algorithms"
series_order: 87
teaches: [lc235-lowest-common-ancestor-of-a-binary-search-tree, lc450-delete-node-in-a-bst]
mentions: [bst-property, bst-search, bst-insert, bst-delete-three-cases]
prerequisites: [binary-search-trees, binary-search-trees-problems-2]
merged_from: []
---

A binary search tree keeps every smaller key in the left subtree of a node and every larger key in the right subtree. One comparison at a node therefore rules out a whole side, and the [search, insert and delete operations](/binary-search-trees#delete) each follow a single path from the root, so each costs about the height $h$ of the tree. This chapter solves two medium problems with that idea. The first finds the place where the paths to two keys part ways, which is their lowest common ancestor. The second removes a key from the tree and leaves a tree that is still ordered.

## Where do two keys part ways? {#lc235}

Practise it on LeetCode: 235. Lowest Common Ancestor of a Binary Search Tree.

A node is an ancestor of another node if the other node lies in its subtree, and a node counts as an ancestor of itself. The **lowest common ancestor** of two keys $p$ and $q$ is the deepest node that is an ancestor of both. The task is to return it, given the root of a search tree and two keys that are both in the tree.

Our tree holds 13 distinct keys, inserted in this order: 50, 25, 75, 10, 35, 60, 90, 5, 15, 30, 40, 55, 65. It has 4 levels. The root is 50, its children are 25 and 75, and the leaves are 5, 15, 30, 40, 55 and 65. For $p = 5$ and $q = 40$ the answer is 25: the key 5 lies below 10 on the left of 25, the key 40 lies on the right of 25, and no deeper node has both of them below it. Other pairs show the variety of answers. The pair 30 and 35 has the answer 35, because 30 is the left child of 35 and a node is its own ancestor. The pair 15 and 65 has the answer 50, the root, and the pair 55 and 90 has the answer 75.

### Brute force {#lc235-brute}

Without using the order, write down the path from the root to $p$ and the path from the root to $q$. The two paths start together at the root, then split. The last node they share is the lowest common ancestor. For 5 and 40 the paths are 50, 25, 10, 5 and 50, 25, 35, 40, and the last shared node is 25. The program below finds each path by an ordinary search through the whole tree, which may visit every node, so the cost is $O(n)$ for $n$ keys. It also reports the number of edges between the two keys, 4 here, which the follow-ups below use.

<details><summary>Brute force program</summary>

```c title="lca_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: write down the path from the
   root to p and the path from the root to q
   (a plain search of the whole tree, no use of
   the order), and take the last node the two
   paths share. */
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

/* fills path[0..] with the nodes from the root
   down to key and returns their number, or 0 */
static int find_path(struct bnode *node, int key,
                     struct bnode *path[], int len)
{
    int r;
    if (node == NULL)
        return 0;
    path[len] = node;
    if (node->key == key)
        return len + 1;
    r = find_path(node->left, key, path, len + 1);
    if (r > 0)
        return r;
    return find_path(node->right, key, path, len + 1);
}

/* the lca node, or NULL; *dist gets the edges
   between p and q (or -1) */
struct bnode *brute_lca(struct bnode *root, int p, int q, int *dist)
{
    struct bnode *pp[1000], *pq[1000];
    int lp = find_path(root, p, pp, 0), lq = find_path(root, q, pq, 0);
    int c = 0;
    if (lp == 0 || lq == 0) {
        *dist = -1;
        return NULL;
    }
    while (c < lp && c < lq && pp[c] == pq[c])
        c++;
    *dist = (lp - c) + (lq - c);
    return pp[c - 1];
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
    int keys[] = {50, 25, 75, 10, 35, 60, 90, 5, 15, 30, 40, 55, 65};
    struct bnode *root = NULL, *a;
    int i, d;

    for (i = 0; i < 13; i++)
        root = binsert(root, keys[i]);
    a = brute_lca(root, 5, 40, &d);
    printf("brute force: lca of 5 and 40 is %d, %d edges apart\n", a->key, d);
    bfree_tree(root);
    return 0;
}
```

```text output-of="lca_brute.c"
brute force: lca of 5 and 40 is 25, 4 edges apart
```

</details>

### The key observation {#lc235-idea}

The brute force does not need the tree to be ordered, which is why it is slow. Look at the 5 and 40 example again. At the root 50, both keys are smaller than 50, so both lie in the left subtree, and the answer cannot be 50 or anything in the right subtree. At 25 the key 5 is smaller and the key 40 is larger. They lie on different sides, so no child of 25 contains both, and 25 is the deepest node that does.

This gives a rule for the node `cur` that we are looking at, where $p$ and $q$ lie somewhere in its subtree:

1. If both keys are smaller than the key of `cur`, both are in the left subtree. The answer is in the left subtree, so move left.
2. If both keys are larger, move right in the same way.
3. Otherwise one key is at most the key of `cur` and the other is at least as large. Either they lie on different sides, or one of them is `cur` itself. No child contains both, so `cur` is the answer.

Each step moves one level down, and the answer is reached on a single path from the root. In a plain binary tree without order, the same question needs a search of both subtrees at every node, which costs $O(n)$. The order of the search tree reduces it to one path.

<Quiz id="q1" />

### The solution in C {#lc235-code}

The function `lca` is a loop that follows exactly the three rules. It starts with `cur` at the root. While `cur` is not `NULL`, the first test asks whether both keys are smaller than `cur->key` and moves to the left child if so. The second test asks whether both are larger and moves to the right child. If neither test holds, the function returns `cur`. The tests use strict comparisons, so a key that equals `cur->key` makes both tests fail and the function returns that node, which is the right answer when one key is the ancestor of the other. The full program also contains a recursive version, a version for plain binary trees, a check that both keys are present, and the distance function. The snippet below is the helper that builds our tree by inserting the keys in order.

```c id="lc235-core"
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

```c title="lca.c"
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

/* Lowest common ancestor of the keys p and
   q, which are both in the BST. A node is
   its own ancestor. */
struct node *lca(struct node *root,
                 int p, int q)
{
    struct node *cur = root;
    while (cur != NULL) {
        if (p < cur->key && q < cur->key)
            cur = cur->left;
        else if (p > cur->key && q > cur->key)
            cur = cur->right;
        else
            return cur;
    }
    return NULL;
}

/* The same idea, recursive. */
struct node *lca_rec(struct node *node,
                     int p, int q)
{
    if (node == NULL)
        return NULL;
    if (p < node->key && q < node->key)
        return lca_rec(node->left, p, q);
    if (p > node->key && q > node->key)
        return lca_rec(node->right, p, q);
    return node;
}

/* Recall of the plain binary tree version
   (no order used): look in both subtrees. */
struct node *lca_general(struct node *node,
                         int p, int q)
{
    struct node *l, *r;
    if (node == NULL)
        return NULL;
    if (node->key == p || node->key == q)
        return node;
    l = lca_general(node->left, p, q);
    r = lca_general(node->right, p, q);
    if (l != NULL && r != NULL)
        return node;
    return l != NULL ? l : r;
}

/* Follow-up: 1 if key is in the tree. */
int contains(const struct node *root, int key)
{
    while (root != NULL && root->key != key) {
        if (key < root->key)
            root = root->left;
        else
            root = root->right;
    }
    return root != NULL;
}

/* Follow-up: the LCA, or NULL if p or q
   is missing. */
struct node *lca_safe(struct node *root,
                      int p, int q)
{
    if (!contains(root, p) || !contains(root, q))
        return NULL;
    return lca(root, p, q);
}

/* edges on the way down from a node to key */
static int steps_to(const struct node *from,
                    int key)
{
    int d = 0;
    while (from->key != key) {
        if (key < from->key)
            from = from->left;
        else
            from = from->right;
        d++;
    }
    return d;
}

/* Follow-up: the number of edges on the
   path between p and q, or -1. */
int distance(struct node *root, int p, int q)
{
    struct node *a = lca_safe(root, p, q);
    if (a == NULL)
        return -1;
    return steps_to(a, p) + steps_to(a, q);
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
    int keys[] = {50, 25, 75, 10, 35, 60, 90, 5, 15, 30, 40, 55, 65};
    int pairs[][2] = {{5, 40}, {30, 35}, {15, 65}, {55, 90}, {10, 10}};
    struct node *root = build(keys, 13);
    struct node *a = lca(root, 5, 40);
    int i;

    printf("lca of 5 and 40: %d\n", a->key);
    for (i = 1; i < 5; i++) {
        a = lca(root, pairs[i][0], pairs[i][1]);
        printf("lca of %d and %d: %d\n",
               pairs[i][0], pairs[i][1], a->key);
    }
    printf("distance between 5 and 40: %d\n",
           distance(root, 5, 40));
    a = lca_safe(root, 5, 41);
    printf("lca of 5 and 41: %s\n",
           a == NULL ? "none, 41 is missing" : "found");
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc235-out" output-of="lca.c"
lca of 5 and 40: 25
lca of 30 and 35: 35
lca of 15 and 65: 50
lca of 55 and 90: 75
lca of 10 and 10: 10
distance between 5 and 40: 4
lca of 5 and 41: none, 41 is missing
```

<SeeLink src="verify/see/lca.c" output="lc235-out" label="Step through this in See" />

### Trace on our example {#lc235-trace}

Take $p = 5$ and $q = 40$. The loop starts at 50. Both 5 and 40 are smaller than 50, so `cur` moves to 25 (step 1). At 25, the key 5 is smaller and the key 40 is larger, so neither test holds and the function returns 25 (step 2). Two nodes were examined.

For $p = 30$ and $q = 35$ the path is longer. At 50 both keys are smaller, so `cur` goes left to 25. At 25 both keys are larger, so `cur` goes right to 35. At 35 the key 30 is smaller but 35 is not smaller than itself, so the first test fails, the second fails too, and the function returns 35 after 3 steps. At 50 the pair 15 and 65 splits at once, and the answer is 50 after 1 step. For 55 and 90 the root sends `cur` right to 75, where 55 is smaller and 90 is larger, and the answer is 75 after 2 steps.

<details><summary>Trace of the run</summary>

```text id="lc235-trace" output-of="lca_trace.c"
lca of 5 and 40
step 1: cur 50, p 5, q 40: both smaller, cur goes left
step 2: cur 25, p 5, q 40: they split here (or one is cur): answer 25
lca of 30 and 35
step 1: cur 50, p 30, q 35: both smaller, cur goes left
step 2: cur 25, p 30, q 35: both bigger, cur goes right
step 3: cur 35, p 30, q 35: they split here (or one is cur): answer 35
lca of 15 and 65
step 1: cur 50, p 15, q 65: they split here (or one is cur): answer 50
lca of 55 and 90
step 1: cur 50, p 55, q 90: both bigger, cur goes right
step 2: cur 75, p 55, q 90: they split here (or one is cur): answer 75
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc235-cost}

**Time.** Every pass through the loop either returns or moves `cur` to a child, so the depth of `cur` grows by 1 per step. The depth never exceeds the height of the tree, so there are at most $h$ passes, and each does a constant amount of work. The time is $O(h)$. In a balanced tree $h$ is about $\log_2 n$, so a tree of a million keys needs about 20 steps. A tree built from sorted input is a chain, with $h = n$, and then the search takes $O(n)$ like the brute force.

**Space.** The loop keeps one pointer, so the extra space is $O(1)$. The recursive version needs one stack frame per level, which is $O(h)$.

**Edge cases.**
- Equal keys, $p = q$: the answer is the node itself. For 10 and 10 the loop goes left twice and then returns 10, because neither key is smaller than 10.
- One key above the other: the answer is the upper key, as 35 was for 30 and 35.
- A missing key: the loop still returns some node, and it is not meaningful. If the keys may be missing, first check both with a plain search (the function `contains` in the full program) and answer `NULL` when one is absent. The pair 5 and 41 gives "none, 41 is missing".
- An empty tree: `cur` starts as `NULL`, the loop does not run and the function returns `NULL`.
- Negative keys and keys at the ends of the `int` range cause no trouble, because the code only compares keys and never adds or subtracts them.

> [!NOTE] Interview corner
> **Say aloud.** "It is a search tree, so the order tells me on which side each key lies. If both keys are smaller I go left, if both are larger I go right, and otherwise the current node is the split point and the answer. That is $O(h)$ time and $O(1)$ space."
>
> **Usual follow-ups.** What if the tree is a plain binary tree? Then look in both subtrees and combine the answers, which costs $O(n)$. What if a key may be missing? Check both with `contains` first. What is the distance between two keys? Find the lowest common ancestor, then count the steps down to each key: for 5 and 40 that is 2 + 2 = 4 edges.
>
> **Classic mistakes.** Using `<=` in the test for moving left, which walks past the answer when a key equals `cur->key`; comparing only one of the two keys with `cur->key`; and searching both subtrees as if the tree were unordered.

<Quiz id="q3" />

## Taking a key out of a search tree {#lc450}

Practise it on LeetCode: 450. Delete Node in a BST.

Given the root of a binary search tree with distinct `int` keys and a key, remove the node that holds the key, if there is one, and return the root of the resulting tree. Every other key must stay, and the in-order walk must still list the keys in increasing order. If the key is not in the tree, the tree stays as it is.

We use the 13-key tree of the first problem and remove four keys one after the other: 5, then 10, then 50, then 99. The key 5 is a leaf. After it is gone, the key 10 has the single child 15. The key 50 is the root and has two children. The key 99 is not in the tree. After the removal of 50, which key do you expect at the root? The answer is 55, and the reason is the idea of this chapter.

### Brute force {#lc450-brute}

One way to remove a node is to cut it out together with its two subtrees, collect all keys of those subtrees and insert them again, one by one, at the place where the node was. The result is a correct search tree, because insertion keeps the ordering rule. The program counts the keys it puts back: 0 for the key 5, 1 for the key 10 and 10 for the root 50.

The cost is high. A node whose subtrees hold $s$ keys causes $s$ insertions, and for the root that is nearly all $n$ keys. The collected keys come out of an in-order walk, so they are sorted, and inserting sorted keys into a search tree builds a chain. The $i$-th insertion walks down $i - 1$ nodes, so the insertions together cost $1 + 2 + \dots + (n - 2)$ comparisons, which is $\Theta(n^2)$, and the rebuilt tree is as tall as it can be. Even a cleverer rebuild touches $\Theta(n)$ nodes for the root, whereas the method below touches at most about $2h$.

<details><summary>Brute force program</summary>

```c title="delete_key_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: cut the node out of the tree
   and put its orphans back. Every key of its
   two subtrees is collected, the subtrees are
   freed, and the keys are inserted again one
   by one at the place where the node was.
   Deleting the root touches every node. */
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

void bfree_tree(struct bnode *t)
{
    if (t == NULL)
        return;
    bfree_tree(t->left);
    bfree_tree(t->right);
    free(t);
}

/* in-order keys of the subtree into out[n..];
   returns the new count */
static int collect(const struct bnode *t, int out[], int n)
{
    if (t == NULL)
        return n;
    n = collect(t->left, out, n);
    out[n++] = t->key;
    return collect(t->right, out, n);
}

static int put_back;    /* how many keys the last call re-inserted */

/* the node that holds the key: collect the keys
   of both subtrees, free the node and both
   subtrees, then insert the keys again, one by
   one; returns the new subtree */
static struct bnode *rebuild(struct bnode *node)
{
    int keys[1000], n, i;
    struct bnode *fresh = NULL;
    n = collect(node->left, keys, 0);
    n = collect(node->right, keys, n);
    bfree_tree(node);
    for (i = 0; i < n; i++)
        fresh = binsert(fresh, keys[i]);
    put_back = n;
    return fresh;
}

/* removes key from the subtree at node;
   returns the subtree's new root */
struct bnode *brute_delete(struct bnode *node,
                           int key)
{
    if (node == NULL)
        return NULL;           /* key absent */
    if (key < node->key)
        node->left = brute_delete(node->left, key);
    else if (key > node->key)
        node->right = brute_delete(node->right, key);
    else
        return rebuild(node);
    return node;
}

static void bprint_inorder(const struct bnode *t)
{
    if (t == NULL)
        return;
    bprint_inorder(t->left);
    printf(" %d", t->key);
    bprint_inorder(t->right);
}

int main(void)
{
    int keys[] = {50, 25, 75, 10, 35, 60, 90, 5, 15, 30, 40, 55, 65};
    int victims[] = {5, 10, 50, 99};
    struct bnode *root = NULL;
    int i, v;

    for (i = 0; i < 13; i++)
        root = binsert(root, keys[i]);
    for (v = 0; v < 4; v++) {
        put_back = 0;
        root = brute_delete(root, victims[v]);
        printf("brute force: delete %d, %d keys put back, in order", victims[v], put_back);
        bprint_inorder(root);
        printf("\n");
    }
    bfree_tree(root);
    return 0;
}
```

```text output-of="delete_key_brute.c"
brute force: delete 5, 0 keys put back, in order 10 15 25 30 35 40 50 55 60 65 75 90
brute force: delete 10, 1 keys put back, in order 15 25 30 35 40 50 55 60 65 75 90
brute force: delete 50, 10 keys put back, in order 15 25 30 35 40 55 60 65 75 90
brute force: delete 99, 0 keys put back, in order 15 25 30 35 40 55 60 65 75 90
```

</details>

### The key observation {#lc450-idea}

Only one key has to move. The idea is to find the node like an ordinary search and then count its children. There are three cases.

1. **No children.** The node is a leaf. Free it and set the link from its parent to `NULL`. This is what happens to 5.
2. **One child.** The child takes the place of the node, so the link from the parent now points to the child, together with the child's whole subtree. The order is kept, because everything in that subtree already lay on the same side of every ancestor as the deleted node did. This is what happens to 10, whose child 15 moves up.
3. **Two children.** The node cannot simply be unlinked, because its parent has only one link for two subtrees. Instead, copy into the node the key of its **in-order successor**, which is the smallest key of its right subtree. That key is larger than everything in the left subtree and smaller than everything else in the right subtree, so the ordering rule still holds. Then delete the successor node from the right subtree. This second deletion is easy: the smallest key of a subtree has no left child, so it falls under case 1 or case 2. For 50 the right subtree starts at 75, whose left child is 60, whose left child is 55, and 55 has no left child, so the successor is 55. The largest key of the left subtree, the predecessor, works in the mirror-image way.

The whole operation follows one path down to the node and, in case 3, one more path down to the successor, so its cost is $O(h)$.

<Quiz id="q4" />

### The solution in C {#lc450-code}

The function `delete_key` removes the key from the subtree at `node` and returns the new root of that subtree. The caller stores the result back into the link it came from, so the parent always points to the right node.

The first test handles a missing key: reaching `NULL` means the key is absent and there is nothing to do. The next two branches search downwards as insertion does, and each stores the returned root into `node->left` or `node->right`. This assignment is what rewires a parent when its child is removed. The remaining branch is reached when the key is found. If the node has at most one child, `child` is that child or `NULL` for a leaf, the node is freed and `child` is returned, so cases 1 and 2 share one branch. Otherwise the node has two children: `min_node` follows left links from the right child to the successor, the key is copied, and the successor is deleted from the right subtree by a recursive call with the successor's key. At the end the function returns `node`, so the link above keeps it. The full program also has a loop version, `delete_iter`, that keeps a pointer to the link that holds the node. The snippet below builds our tree.

```c id="lc450-core"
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

```c title="delete_key.c"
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

/* smallest key of a non-empty subtree */
struct node *min_node(struct node *node)
{
    while (node->left != NULL)
        node = node->left;
    return node;
}

/* remove key from the subtree at node;
   return the subtree's new root */
struct node *delete_key(struct node *node,
                        int key)
{
    struct node *child, *succ;
    if (node == NULL)
        return NULL;       /* key absent */
    if (key < node->key)
        node->left = delete_key(node->left, key);
    else if (key > node->key)
        node->right = delete_key(node->right, key);
    else if (node->left == NULL
             || node->right == NULL) {
        child = node->left != NULL ?
                node->left : node->right;
        free(node);        /* cases 1 and 2 */
        return child;
    } else {               /* two children */
        succ = min_node(node->right);
        node->key = succ->key;
        node->right =
            delete_key(node->right, succ->key);
    }
    return node;
}

/* Follow-up: the same deletion with a loop.
   link is the pointer that holds the node
   we look at (the root pointer at first). */
struct node *delete_iter(struct node *root,
                         int key)
{
    struct node **link = &root, *node, *succ;
    while (*link != NULL && (*link)->key != key)
        link = key < (*link)->key ?
               &(*link)->left : &(*link)->right;
    node = *link;
    if (node == NULL)
        return root;       /* key absent */
    if (node->left == NULL || node->right == NULL) {
        *link = node->left != NULL ?
                node->left : node->right;
        free(node);
        return root;
    }
    link = &node->right;   /* two children */
    while ((*link)->left != NULL)
        link = &(*link)->left;
    succ = *link;
    node->key = succ->key;
    *link = succ->right;   /* unhook the successor */
    free(succ);
    return root;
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
    int keys[] = {50, 25, 75, 10, 35, 60, 90, 5, 15, 30, 40, 55, 65};
    int victims[] = {5, 10, 50, 99};
    struct node *root = build(keys, 13);
    int v;

    for (v = 0; v < 4; v++) {
        root = delete_key(root, victims[v]);
        printf("delete %d: in order", victims[v]);
        print_inorder(root);
        printf("\n           preorder");
        print_preorder(root);
        printf("\n");
    }
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc450-out" output-of="delete_key.c"
delete 5: in order 10 15 25 30 35 40 50 55 60 65 75 90
           preorder 50 25 10 15 35 30 40 75 60 55 65 90
delete 10: in order 15 25 30 35 40 50 55 60 65 75 90
           preorder 50 25 15 35 30 40 75 60 55 65 90
delete 50: in order 15 25 30 35 40 55 60 65 75 90
           preorder 55 25 15 35 30 40 75 60 65 90
delete 99: in order 15 25 30 35 40 55 60 65 75 90
           preorder 55 25 15 35 30 40 75 60 65 90
```

<SeeLink src="verify/see/delete_key.c" output="lc450-out" label="Step through this in See" />

### Trace on our example {#lc450-trace}

For the key 5 the search goes left at 50 (step 1), left at 25 (step 2) and left at 10 (step 3). At step 4 the search finds the key 5. It is a leaf, so it is freed and the link in 10 becomes `NULL`. The in-order walk of the result starts 10, 15, 25 and the root is still 50.

For the key 10 the search goes left at 50 and at 25 and finds 10 at step 3. Now 10 has only the child 15, so 10 is freed and the left link of 25 points to 15. The in-order walk now begins with 15.

For the key 50 the node is found at once (step 1). It has the children 25 and 75. The successor is found by going right to 75, then left to 60, then left to 55, which has no left child. The key 55 is copied into the root. The remaining work is to delete 55 from the right subtree: the search goes left at 75 (step 2) and left at 60 (step 3) and finds a leaf at step 4, which is freed. The root is now 55 and the preorder walk starts 55, 25, 15.

For the key 99 the search goes right at 55, 75 and 90 and arrives at `NULL` after examining 3 nodes. Nothing changes, and the tree after the fourth line is the same as after the third.

<details><summary>Trace of the run</summary>

```text id="lc450-trace" output-of="delete_key_trace.c"
delete 5
  step 1: node 50, key 5: smaller, go left
  step 2: node 25, key 5: smaller, go left
  step 3: node 10, key 5: smaller, go left
  step 4: node 5, key 5: found, a leaf: free it, the link becomes NULL
  root 50, in order 10 15 25 30 35 40 50 55 60 65 75 90
  preorder 50 25 10 15 35 30 40 75 60 55 65 90
delete 10
  step 1: node 50, key 10: smaller, go left
  step 2: node 25, key 10: smaller, go left
  step 3: node 10, key 10: found, one child 15: free it, the link now points to 15
  root 50, in order 15 25 30 35 40 50 55 60 65 75 90
  preorder 50 25 15 35 30 40 75 60 55 65 90
delete 50
  step 1: node 50, key 50: found, two children 25 and 75
  successor: the smallest key of the right subtree: 75, 60, 55 has no left child, so the successor is 55
  copy 55 into the node, then delete 55 from the right subtree
  step 2: node 75, key 55: smaller, go left
  step 3: node 60, key 55: smaller, go left
  step 4: node 55, key 55: found, a leaf: free it, the link becomes NULL
  root 55, in order 15 25 30 35 40 55 60 65 75 90
  preorder 55 25 15 35 30 40 75 60 65 90
delete 99
  step 1: node 55, key 99: bigger, go right
  step 2: node 75, key 99: bigger, go right
  step 3: node 90, key 99: bigger, go right
  step 4: node NULL, key 99: not in the tree, nothing changes
  root 55, in order 15 25 30 35 40 55 60 65 75 90
  preorder 55 25 15 35 30 40 75 60 65 90
```

</details>

<Quiz id="q5" />

### Cost and edge cases {#lc450-cost}

**Time.** The search for the node examines at most $h$ nodes. In case 3 the successor lies further down from the right child, and the recursive call that deletes it walks down the same path again, so all the work together looks at at most $h + h$ nodes with constant work at each. The time is $O(h)$, against $\Theta(n)$ for the brute force and $\Theta(n^2)$ for the root. In a balanced tree of a million keys that is about 40 node visits.

**Space.** The recursion is as deep as the path to the node plus the path to the successor, so it uses $O(h)$ stack. The loop version `delete_iter` keeps only a few pointers and uses $O(1)$ extra space. A tree built from sorted input is a chain with $h = n$, so deletion can cost $O(n)$ there. A self-balancing tree keeps $h$ near $\log_2 n$.

**Edge cases.**
- An empty tree: the first test returns `NULL`.
- A tree with one key, deleted: the node has no children, it is freed and the function returns `NULL`, so the tree becomes empty.
- A missing key, like 99: the tree is unchanged.
- A chain, deleting the root: the root has one child, and that child becomes the new root.
- A successor with a right child: in the tree built from 30, 50, 60, 65, 70, 80, deleting 50 selects the successor 60, and 60 has the right child 65. The deletion of 60 is a case 2 deletion, so 65 takes its place.
- Negative keys and keys at the ends of the `int` range: only comparisons are used, so they behave like any other keys.

> [!NOTE] Interview corner
> **Say aloud.** "I search for the node like an ordinary lookup and then count its children. With no children I unlink it. With one child that child takes its place. With two children I copy the in-order successor, the smallest key of the right subtree, into the node and delete the successor from the right subtree, where it has at most one child. That is $O(h)$ time."
>
> **Usual follow-ups.** Can the predecessor be used instead? Yes, the largest key of the left subtree works in the mirror-image way. How would you avoid recursion? Keep a pointer to the link that holds the node, as `delete_iter` does. What if the tree is a chain? Then $h = n$ and the deletion is $O(n)$, which is why balanced trees matter.
>
> **Classic mistakes.** Forgetting to store the returned root back into the link, as in `node->left = delete_key(node->left, key)`; copying the successor's key but then deleting the wrong node; freeing the node before reading its child; and treating a missing key as an error.

<Quiz id="q6" />

## One path down, and one key that moves {#wrap-up}

Both problems rest on the same fact about a search tree: one comparison at a node tells which side to continue on, so an answer comes from a single path from the root. For the lowest common ancestor the path continues while both keys lie on the same side, and the first node where they separate, or where one of them sits, is the answer. For deletion the path leads to the node, and only one key has to move: nothing for a leaf, a child moved up for a single child, and a copied successor key for two children. Both run in $O(h)$ time, which is $O(\log n)$ in a balanced tree and $O(n)$ in a chain.

When you meet a new tree problem, ask which side of the current node each key belongs to, and whether a plain search from the root already holds the answer.
