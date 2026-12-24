---
title: "Binary Search Trees, Round 2, 4: Balanced Tree from a Sorted List and Iterator over a Search Tree"
slug: "binary-search-trees-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems on search trees that both rest on the in-order walk. A sorted linked list becomes a balanced search tree in one pass, and a search tree gives out its keys one at a time using only as much memory as the tree is tall."
tags: [data-structures, algorithms, interview-problems, binary-search-trees, c]
series: "Data Structures and Algorithms"
series_order: 270
teaches: [lc109-convert-sorted-list-to-binary-search-tree, lc173-binary-search-tree-iterator]
mentions: [bst-search, skewed-bst-from-sorted-input, bst-from-sorted-array, bst-vs-sorted-array]
prerequisites: [binary-search-trees, binary-search-trees-problems-3]
merged_from: []
---

A [binary search tree](/binary-search-trees#bst-property) keeps every key of the left subtree smaller than the node and every key of the right subtree larger. Two facts follow from that rule and carry this whole chapter. A walk that visits the left subtree, then the node, then the right subtree (an in-order walk) produces the keys in sorted order. And search, insert and delete follow one path from the root, so they cost the height $h$ of the tree, about $\log_2 n$ when the tree is balanced ([the cost of every operation](/binary-search-trees#cost)). The [previous chapter](/binary-search-trees-problems-3) used the order to find an ancestor and to delete a node. This chapter uses the in-order fact in both directions: sorted keys become a tree, and a tree gives its sorted keys back one at a time.

## How to recognise this pattern {#recognise}

Look for these signals in a problem statement.

- The input is a search tree, or a sorted sequence that has to become one.
- The question asks for keys in order, for the next key, the k-th key, a range of keys, or for a tree that is balanced.

The reasoning to say aloud is that the order is given, so there is no reason to look at the whole tree when one path will do, and that the in-order walk is sorted order, so any question about sorted keys is an in-order walk that is run completely or paused part of the way.

This pattern does not apply to an ordinary binary tree with no order between the keys, which is the subject of the binary tree chapters, and it does not apply to an unsorted array, which has to be sorted or hashed first.

The first problem builds a balanced search tree from a sorted linked list. The second gives out the keys of a search tree one at a time, using only as much memory as the tree is tall.

## Search tree from a sorted list {#lc109}

Practise it on LeetCode: 109. Convert Sorted List to Binary Search Tree.

A singly linked list holds keys in increasing order. Build a height balanced binary search tree that holds exactly these keys. Height balanced means that at every node the heights of the left and right subtrees differ by at most 1. The list cannot be indexed: the only things available are the head and the `next` pointers.

Our list is 3, 7, 10, 15, 22, 30, which has 6 keys. A balanced tree is needed in the first place because a search tree built by inserting sorted keys one after another is a chain ([sorted input builds a chain](/binary-search-trees#sorted-input)), and every operation on a chain costs $n$ steps. The array version of this problem, where the middle element is found by index, is the one in [building a balanced tree from a sorted array](/binary-search-trees#from-sorted). Here the middle cannot be reached in one step.

Several balanced trees exist for 6 keys, because either 10 or 15 can be the root. We fix one rule and keep it in every recursive call: of an even count, the left middle is the root. With that rule the answer is a tree with root 10. Its left child is 3, which has 7 as its right child. Its right child is 22, which has 15 and 30 as children. Reading it in order gives back 3, 7, 10, 15, 22, 30, and it is 3 levels tall.

### Brute force {#lc109-brute}

Do what the array version does, but on the list. The root of a part with `count` nodes is the node $(\text{count}-1)/2$ links after the start of that part. Walk there with a loop over `next`, make that node the root, build the left subtree from the nodes before it and the right subtree from the nodes after it, and repeat in each part.

For our list the first call walks 2 links from 3 to reach 10, which splits the list into 3, 7 and 15, 22, 30. The walk costs time. In one level of the recursion the walks of all the parts together cover about $n/2$ links, and the tree has about $\log_2 n$ levels, so the total is $O(n \log n)$. A second easy road is to copy the list into an array first and use the array version: that takes $\Theta(n)$ time but also $\Theta(n)$ extra memory. The program below walks, and prints the same tree as the solution further down.

<details><summary>Brute force program</summary>

```c title="list_to_bst_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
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

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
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

int height(const struct node *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = height(t->left);
    hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
}
#endif

#ifndef LIST_DEFS
#define LIST_DEFS
/* a singly linked list of the sorted keys */
struct lnode {
    int data;
    struct lnode *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct lnode *build_list(const int v[], int n)
{
    struct lnode *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const struct lnode *p)
{
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct lnode *p)
{
    struct lnode *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

int list_length(const struct lnode *p)
{
    int n = 0;
    for (; p != NULL; p = p->next)
        n++;
    return n;
}
#endif

/* The array idea done on a list: the middle of
   the count nodes from head is the root, but
   reaching it means walking (count - 1) / 2
   links, at every call. */
static struct node *grow_b(struct lnode *head,
                           int count)
{
    struct lnode *mid = head;
    struct node *root;
    int i, nleft;
    if (count == 0)
        return NULL;
    nleft = (count - 1) / 2;
    for (i = 0; i < nleft; i++)
        mid = mid->next;      /* the walk */
    root = new_node(mid->data);
    root->left = grow_b(head, nleft);
    root->right = grow_b(mid->next,
                         count - 1 - nleft);
    return root;
}

struct node *list_to_bst_brute(struct lnode *head)
{
    return grow_b(head, list_length(head));
}

int main(void)
{
    int v[] = {3, 7, 10, 15, 22, 30};
    struct lnode *list = build_list(v, 6);
    struct node *root;

    printf("list:");
    print_list(list);
    root = list_to_bst_brute(list);
    printf("preorder:");
    print_preorder(root);
    printf("\ninorder:");
    print_inorder(root);
    printf("\nheight %d\n", height(root));
    free_tree(root);
    free_list(list);
    return 0;
}
```

```text output-of="list_to_bst_brute.c"
list: 3 7 10 15 22 30
preorder: 10 3 7 22 15 30
inorder: 3 7 10 15 22 30
height 3
```

</details>

### The key observation {#lc109-idea}

The in-order walk of the finished tree is exactly the list. That sentence removes the need to walk to the middle. If the tree is built in the order of an in-order walk, the keys arrive in the order of the list, and a cursor that moves forward through the list supplies them.

So the recursion takes only a count. To build a tree of `count` nodes, it first builds the left subtree from the first $(\text{count}-1)/2$ nodes, which consumes that many keys from the cursor. Then the node under the cursor becomes the root and the cursor moves one step. Then it builds the right subtree from the remaining nodes. The counts alone decide the shape of the tree, and the cursor decides the keys. The cursor moves once per node, so no node is visited twice, and the work is $\Theta(n)$ after one pass that counts the list.

<Quiz id="q1" />

### The solution in C {#lc109-code}

The function `grow` builds a tree from the next `count` nodes of the list. The cursor is a pointer to a pointer, `struct lnode **cur`, so that all recursive calls move the same cursor; with a plain pointer, each call would move only its own copy.

If `count` is 0 the tree is empty and the function returns `NULL`. Otherwise `nleft` is $(\text{count}-1)/2$ and `nright` is what is left after the root, `count - 1 - nleft`, so the two always add up to `count - 1`. The left subtree is built first, which uses up `nleft` list nodes. Only then is the root created from `(*cur)->data`, and the cursor moves on with `*cur = (*cur)->next`. The order of these two actions matters: creating the root before the left subtree would give the root the key that belongs to the smallest node.

```c id="lc109-core"
/* Builds the balanced tree of the next count
   list nodes, in the order of the list: first
   the left part, then the node at *cur becomes
   the root and *cur moves on, then the right
   part. The tree's in-order IS the list. */
static struct node *grow(struct lnode **cur,
                         int count)
{
    struct node *left, *root;
    int nleft, nright;
    if (count == 0)
        return NULL;
    nleft = (count - 1) / 2;
    nright = count - 1 - nleft;
    left = grow(cur, nleft);
    root = new_node((*cur)->data);
    *cur = (*cur)->next;
    root->left = left;
    root->right = grow(cur, nright);
    return root;
}
```

The wrapper `list_to_bst` counts the list with `list_length`, starts a cursor at the head and calls `grow` with the full count.

```c id="lc109-core2"
/* A height balanced search tree holding the
   keys of a sorted list, in one pass. */
struct node *list_to_bst(struct lnode *head)
{
    struct lnode *cur = head;
    return grow(&cur, list_length(head));
}
```

<details><summary>Full program</summary>

```c title="list_to_bst.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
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

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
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

int height(const struct node *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = height(t->left);
    hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
}
#endif

#ifndef LIST_DEFS
#define LIST_DEFS
/* a singly linked list of the sorted keys */
struct lnode {
    int data;
    struct lnode *next;
};

/* a chain holding v[0], v[1], ..., v[n-1] */
struct lnode *build_list(const int v[], int n)
{
    struct lnode *head = NULL, *p;
    int i;
    for (i = n - 1; i >= 0; i--) {
        p = malloc(sizeof *p);
        if (p == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        p->data = v[i];
        p->next = head;
        head = p;
    }
    return head;
}

void print_list(const struct lnode *p)
{
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

void free_list(struct lnode *p)
{
    struct lnode *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

int list_length(const struct lnode *p)
{
    int n = 0;
    for (; p != NULL; p = p->next)
        n++;
    return n;
}
#endif

/* Builds the balanced tree of the next count
   list nodes, in the order of the list: first
   the left part, then the node at *cur becomes
   the root and *cur moves on, then the right
   part. The tree's in-order IS the list. */
static struct node *grow(struct lnode **cur,
                         int count)
{
    struct node *left, *root;
    int nleft, nright;
    if (count == 0)
        return NULL;
    nleft = (count - 1) / 2;
    nright = count - 1 - nleft;
    left = grow(cur, nleft);
    root = new_node((*cur)->data);
    *cur = (*cur)->next;
    root->left = left;
    root->right = grow(cur, nright);
    return root;
}

/* A height balanced search tree holding the
   keys of a sorted list, in one pass. */
struct node *list_to_bst(struct lnode *head)
{
    struct lnode *cur = head;
    return grow(&cur, list_length(head));
}

int main(void)
{
    int v[] = {3, 7, 10, 15, 22, 30};
    struct lnode *list = build_list(v, 6);
    struct node *root;

    printf("list:");
    print_list(list);
    root = list_to_bst(list);
    printf("preorder:");
    print_preorder(root);
    printf("\ninorder:");
    print_inorder(root);
    printf("\nheight %d\n", height(root));
    free_tree(root);
    free_list(list);
    return 0;
}
```

</details>

```text id="lc109-out" output-of="list_to_bst.c"
list: 3 7 10 15 22 30
preorder: 10 3 7 22 15 30
inorder: 3 7 10 15 22 30
height 3
```

<SeeLink src="verify/see/list_to_bst.c" output="lc109-out" label="Step through this in See" />

### Trace on our example {#lc109-trace}

The trace below shows every call of `grow`, indented by the depth of the recursion.

The first call is `grow(6)`. With 6 nodes, `nleft` is 2 and `nright` is 3, and the cursor stands at 3. It calls `grow(2)` for the left part. That call has `nleft` 0 and `nright` 1, so its left subtree is empty (`grow(0)`), its root is 3 and the cursor moves to 7. The right subtree of 3 comes from `grow(1)`, which has two empty parts around the root 7, and the cursor moves to 10. The call `grow(2)` returns the tree 3 with 7 on its right.

Back in `grow(6)`, the left part is complete and the cursor is at 10, so 10 becomes the root and the cursor moves to 15. The right part has 3 nodes: `grow(3)` has `nleft` 1 and `nright` 1. Its left subtree is the single key 15. Its root is the next key, 22, and its right subtree is the single key 30, after which the cursor reaches `NULL`. The call `grow(3)` returns 22 with children 15 and 30.

The roots were created in the order 3, 7, 10, 15, 22, 30, which is the order of the list. The final tree is the one described at the start of the section, with 3 levels.

<details><summary>Trace of the run</summary>

```text id="lc109-trace" output-of="list_to_bst_trace.c"
list: 3 7 10 15 22 30
length 6
grow(6): nleft=2 nright=3, cursor at 3
  grow(2): nleft=0 nright=1, cursor at 3
    grow(0): empty
  root = 3, cursor moves to 7
    grow(1): nleft=0 nright=0, cursor at 7
      grow(0): empty
    root = 7, cursor moves to 10
      grow(0): empty
    grow(1) returns 7
  grow(2) returns 3(.,7)
root = 10, cursor moves to 15
  grow(3): nleft=1 nright=1, cursor at 15
    grow(1): nleft=0 nright=0, cursor at 15
      grow(0): empty
    root = 15, cursor moves to 22
      grow(0): empty
    grow(1) returns 15
  root = 22, cursor moves to 30
    grow(1): nleft=0 nright=0, cursor at 30
      grow(0): empty
    root = 30, cursor moves to NULL
      grow(0): empty
    grow(1) returns 30
  grow(3) returns 22(15,30)
grow(6) returns 10(3(.,7),22(15,30))
preorder: 10 3 7 22 15 30
inorder: 3 7 10 15 22 30
height 3
```

</details>

### Cost and edge cases {#lc109-cost}

**Time.** `list_length` follows the $n$ links once. `grow` is called once for each of the $n$ nodes and once for each empty place, and there are $n + 1$ empty places in a binary tree with $n$ nodes. In our run that is 6 calls with a node and 7 calls on an empty part, 13 calls in all. Each call does a fixed amount of work and the cursor moves at most one step in it, so the total is $\Theta(n)$. The brute force needed $O(n \log n)$ because of its repeated walks.

**Space.** Apart from the output tree, the memory used is the recursion stack. Its depth is the height of the tree being built. At every call the two parts differ by at most 1 node, so the subtree heights differ by at most 1, the tree is height balanced, and its height is $\lfloor \log_2 n \rfloor + 1$, which is 3 for $n = 6$. The stack therefore takes $\Theta(\log n)$ space.

**Edge cases.**

- An empty list has length 0, so `grow` returns `NULL` at once and the tree is empty.
- A list with one key gives a single node.
- With 2 keys, the left middle rule makes the first key the root and puts the second key on its right: for 1 and 2 the tree is 1 with right child 2.
- With 3 keys the tree is perfect, for example 2 with children 1 and 3.
- Repeated keys such as 2, 2, 2, 2 are copied in list order and the in-order walk of the result is still the list. Such a tree no longer has strictly smaller keys on the left, which is a property of the input and not of the algorithm.
- Negative keys need no special care, because the keys are never compared.

> [!NOTE] Interview corner
> **What to say aloud.** The in-order walk of the answer is the list, so I build in in-order: the left part first, then the node under the cursor as the root, then the right part. The counts fix the shape and the cursor supplies the keys. The cursor moves once per node, so the time is $\Theta(n)$ and the stack is $\Theta(\log n)$. Of an even count I take the left middle, and I keep that rule in every call.
>
> **Usual follow-ups.** Why not walk to the middle each time? That costs $O(n \log n)$, which is fine for small inputs and is a natural first answer: state its cost, then improve it. Why not copy the list into an array? It takes $\Theta(n)$ extra memory, and this version needs only the stack. Is the result unique? No, taking the right middle also gives a balanced tree, and any balanced tree is accepted. What if the input is an array or a doubly linked list? Then the recursion on a low and high index from the array chapter applies directly. Why a pointer to a pointer? So that all recursive calls move one shared cursor.
>
> **Classic mistakes.** Creating the root before building the left subtree, which hands the wrong keys to the root. Forgetting to move the cursor after taking a root. Mixing the middle rule between calls (left middle in one call, right middle in another): the tree is still balanced but no longer matches the one on the whiteboard. Cutting `next` pointers to split the list and losing nodes. Computing `nleft` and `nright` so that they do not add up to `count - 1`.

<Quiz id="q2" />

## The next key over a search tree {#lc173}

Practise it on LeetCode: 173. Binary Search Tree Iterator.

Design an iterator over a binary search tree with three operations: `init(root)`, `has_next()`, which tells whether a key has not been given out yet, and `next()`, which returns the smallest key not given out yet. The calls of `next` must take $O(1)$ time on average, and the iterator may keep only $O(h)$ memory, where $h$ is the height of the tree. Keeping a copy of all $n$ keys is not allowed.

Our tree is built by inserting 50, 25, 75, 15, 35, 60, 90 and 30 in this order. The root 50 has children 25 and 75. The key 25 has children 15 and 35, and 35 has 30 as its left child. The key 75 has children 60 and 90. The tree has 8 keys and 4 levels, and repeated calls of `next` must give 15, 25, 30, 35, 50, 60, 75, 90.

Before reading on, ask which nodes the iterator has to remember so that it can give out 15 and then 25. The answer is the path from the root down to 15, which is 50, 25, 15.

### Brute force {#lc173-brute}

At initialisation, walk the whole tree in order into an array of $n$ keys. Then `has_next` asks whether the index is below $n$, and `next` returns `keys[i++]`. Every call of `next` is $O(1)$, so the answer is correct, but `init` costs $\Theta(n)$ before the first key is available and the array takes $\Theta(n)$ memory. The problem forbids exactly that. For a tree of a million keys, a user who wants only the 3 smallest would still pay for all of them.

<details><summary>Brute force program</summary>

```c title="bst_iter_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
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

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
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

int height(const struct node *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = height(t->left);
    hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
}
#endif

#ifndef BST_DEFS
#define BST_DEFS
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

struct node *build_bst(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}
#endif

#define MAXB 256

/* The brute force iterator: walk the whole tree
   in order ONCE at init into an array (n ints,
   n steps before the first key is given out),
   then hand the keys out one by one. */
struct iter_b {
    int keys[MAXB];
    int n, i;
};

static void fill_b(struct iter_b *it,
                   const struct node *t)
{
    if (t == NULL)
        return;
    fill_b(it, t->left);
    it->keys[it->n++] = t->key;
    fill_b(it, t->right);
}

void iter_b_init(struct iter_b *it,
                 const struct node *root)
{
    it->n = 0;
    it->i = 0;
    fill_b(it, root);
}

int iter_b_has_next(const struct iter_b *it)
{
    return it->i < it->n;
}

int iter_b_next(struct iter_b *it)
{
    return it->keys[it->i++];
}

int main(void)
{
    int keys[] = {50, 25, 75, 15, 35, 60, 90, 30};
    struct node *root = build_bst(keys, 8);
    static struct iter_b it;

    iter_b_init(&it, root);
    printf("array after init: %d keys\n", it.n);
    printf("next gives:");
    while (iter_b_has_next(&it))
        printf(" %d", iter_b_next(&it));
    printf("\nhas_next now: %d\n", iter_b_has_next(&it));
    free_tree(root);
    return 0;
}
```

```text output-of="bst_iter_brute.c"
array after init: 8 keys
next gives: 15 25 30 35 50 60 75 90
has_next now: 0
```

</details>

### The key observation {#lc173-idea}

A recursive in-order walk uses the call stack to remember where to continue. The iterator can pause the walk by keeping that stack itself.

The stack holds the path to the next key. From the root, go left as far as possible and push every node on the way. The node on top is the smallest key. To give out a key, pop the top node, then push the right child of the popped node together with everything down its left side, because that part of the tree holds the keys that come right after the popped one. `has_next` is the question whether the stack is empty.

Each node is pushed exactly once and popped exactly once during the whole run, so $n$ calls of `next` make $2n$ stack moves, which is 2 per call on average, even though a single call can push up to $h$ nodes. The stack never holds more than one path from the root downwards, so the memory is $O(h)$.

<Quiz id="q3" />

### The solution in C {#lc173-code}

The iterator is a fixed array of node pointers and a count `top`. The first block shows the structure and `push_left`, which pushes a node and then everything down its left side. The constant `MAXH` bounds the stack to 64 pointers, which is enough for any balanced tree. A tree shaped like a long chain to the left would need as many entries as it has nodes.

```c id="lc173-core"
#define MAXH 64

/* The iterator: a stack of the nodes still to
   be given out on the path to the next key,
   the next key itself on top. */
struct iter {
    const struct node *stack[MAXH];
    int top;
};

/* pushes t and then everything down its left */
static void push_left(struct iter *it,
                      const struct node *t)
{
    while (t != NULL) {
        it->stack[it->top++] = t;
        t = t->left;
    }
}
```

The second block has the three operations. `iter_init` empties the stack and pushes the left side of the whole tree. `iter_has_next` checks that the stack is not empty. `iter_next` pops the top node, pushes the left side starting from its right child (when there is no right child, `push_left` does nothing) and returns the key of the popped node. The next key is on top of the stack after that call.

```c id="lc173-core2"
void iter_init(struct iter *it,
               const struct node *root)
{
    it->top = 0;
    push_left(it, root);
}

int iter_has_next(const struct iter *it)
{
    return it->top > 0;
}

/* the smallest key not given out yet */
int iter_next(struct iter *it)
{
    const struct node *t = it->stack[--it->top];
    push_left(it, t->right);
    return t->key;
}
```

<details><summary>Full program</summary>

```c title="bst_iter.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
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

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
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

int height(const struct node *t)
{
    int hl, hr;
    if (t == NULL)
        return 0;
    hl = height(t->left);
    hr = height(t->right);
    return 1 + (hl > hr ? hl : hr);
}
#endif

#ifndef BST_DEFS
#define BST_DEFS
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

struct node *build_bst(const int a[], int n)
{
    struct node *root = NULL;
    int i;
    for (i = 0; i < n; i++)
        root = insert(root, a[i]);
    return root;
}
#endif

#define MAXH 64

/* The iterator: a stack of the nodes still to
   be given out on the path to the next key,
   the next key itself on top. */
struct iter {
    const struct node *stack[MAXH];
    int top;
};

/* pushes t and then everything down its left */
static void push_left(struct iter *it,
                      const struct node *t)
{
    while (t != NULL) {
        it->stack[it->top++] = t;
        t = t->left;
    }
}

void iter_init(struct iter *it,
               const struct node *root)
{
    it->top = 0;
    push_left(it, root);
}

int iter_has_next(const struct iter *it)
{
    return it->top > 0;
}

/* the smallest key not given out yet */
int iter_next(struct iter *it)
{
    const struct node *t = it->stack[--it->top];
    push_left(it, t->right);
    return t->key;
}

int main(void)
{
    int keys[] = {50, 25, 75, 15, 35, 60, 90, 30};
    struct node *root = build_bst(keys, 8);
    struct iter it;

    iter_init(&it, root);
    printf("stack after init: %d nodes\n", it.top);
    printf("next gives:");
    while (iter_has_next(&it))
        printf(" %d", iter_next(&it));
    printf("\nhas_next now: %d\n", iter_has_next(&it));
    free_tree(root);
    return 0;
}
```

</details>

```text id="lc173-out" output-of="bst_iter.c"
stack after init: 3 nodes
next gives: 15 25 30 35 50 60 75 90
has_next now: 0
```

<SeeLink src="verify/see/bst_iter.c" output="lc173-out" label="Step through this in See" />

### Trace on our example {#lc173-trace}

After `iter_init` on our tree, the stack holds 50, 25 and 15 with 15 on top, so the iterator remembers 3 nodes while the brute force holds 8 keys. Each line of the trace is one call of `next`, with the stack written from bottom to top.

- The first call pops 15, which has no right child, so nothing is pushed. It gives 15, and 50, 25 remain.
- The second call pops 25. Its right child is 35, so 35 is pushed and then 30, the left child of 35. It gives 25, and the stack is 50, 35, 30.
- The next two calls pop 30 and then 35. Neither has a right child, so they give 30 and 35 and the stack shrinks to 50.
- The call that pops 50 pushes its right child 75 and then 60, the left child of 75. It gives 50 and leaves 75, 60.
- The next call pops 60 and gives 60. Then 75 is popped, its right child 90 is pushed, and 75 is given out. The last call pops 90 and the stack is empty, so `has_next` answers 0.

The keys come out as 15, 25, 30, 35, 50, 60, 75, 90, in sorted order, and the stack never held more than 3 nodes.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc173-trace" output-of="bst_iter_trace.c"
init: push 50 push 25 push 15 stack [50 25 15]
next: pop 15, no right child -> 15, stack [50 25]
next: pop 25, right child 35: push 35 push 30 -> 25, stack [50 35 30]
next: pop 30, no right child -> 30, stack [50 35]
next: pop 35, no right child -> 35, stack [50]
next: pop 50, right child 75: push 75 push 60 -> 50, stack [75 60]
next: pop 60, no right child -> 60, stack [75]
next: pop 75, right child 90: push 90 -> 75, stack [90]
next: pop 90, no right child -> 90, stack []
has_next: 0 after 8 keys
```

</details>

### Cost and edge cases {#lc173-cost}

**Time.** Count the stack moves over the whole run. Each node is pushed once, either by `init` or when its parent was popped, and popped once. For our 8 keys that is 8 pushes and 8 pops, 16 moves for 8 calls, so 2 per call. In general $n$ calls cost $2n$ moves, which is $O(1)$ amortized per call. A single call can be slower: after popping a node whose right subtree is tall, it pushes up to $h$ nodes. `has_next` is one comparison. The brute force pays $\Theta(n)$ at `init`, while this iterator pays one left side at `init` and the same total over all calls, so a user who asks for only a few keys pays only for those.

**Space.** The stack holds a part of one path from the root, so at most $h$ pointers: at most 3 in our run, and about $\log_2 n$ for a balanced tree. The brute force keeps $n$ keys.

**Edge cases.**

- An empty tree pushes nothing, and `has_next` is 0 at once.
- A tree with one node gives that key and then is finished.
- In a chain of left children, `init` pushes all the nodes, so the stack grows to $h = n$. The height is the cost, as for every search tree operation.
- In a chain of right children, `init` pushes only the root and each call pushes one node, so the stack never holds more than 1 node although the height is $n$.
- With the fixed array of `MAXH` entries, a tree taller than that overflows the stack; a larger array or a stack that grows covers that case.

> [!NOTE] Interview corner
> **What to say aloud.** I pause an in-order walk by keeping its stack myself: the left side of the tree from the root, with the smallest key on top. `next` pops the top and pushes the popped node's right child together with its left side. `has_next` asks whether the stack is empty. Every node is pushed once and popped once, so `next` is $O(1)$ amortized, and the memory is $O(h)$.
>
> **Usual follow-ups.** A `previous()` as well? Keep a second stack for the right side, or use parent pointers. Without a stack, when nodes have parent pointers? Then `next` is the in-order successor of the current node ([successor and predecessor](/binary-search-trees#successor)), which needs $O(1)$ extra memory. Keys inserted during the iteration? This design does not allow it, because the stack holds pointers into the tree that an insertion can leave out of date. Why is a single call not $O(1)$ in the worst case? It may push a long left side. Only the 3 smallest of a million keys? This design pays for 3 pops and one left side.
>
> **Classic mistakes.** Filling an array in `init` when the interviewer asked for $O(h)$ memory. Pushing the right child without its left side, which skips keys. Pushing the left child during `next` and not at `init`. Saying "$O(1)$ per call" without the amortized argument: say that each node is pushed once and popped once.

<Quiz id="q5" />

## What to remember {#remember}

Both problems rest on one fact: the in-order walk of a search tree is its keys in sorted order. Going from a sorted list to a tree, the recursion builds the left subtree, takes the key under a cursor for the root and builds the right subtree, so a cursor that moves once per node replaces the walk to the middle and the time drops from $O(n \log n)$ to $\Theta(n)$. Going from a tree to its keys one at a time, an explicit stack holds the path to the next key; every node is pushed and popped once, which gives $O(1)$ amortized time per call and $O(h)$ memory.

When a question about a search tree mentions order, "next", "k-th" or "balanced", ask first whether an in-order walk, complete or paused, answers it.
