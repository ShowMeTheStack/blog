---
title: "Binary Trees, Round 2, 7: Lowest Common Ancestor and Common Ancestor Using Parent Links"
slug: "binary-trees-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two lowest common ancestor problems on a binary tree: one solved by recursion when nodes know only their children, one solved by climbing when every node knows its parent."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 263
teaches: [lc236-lowest-common-ancestor-of-a-binary-tree, lc1650-lowest-common-ancestor-of-a-binary-tree-iii]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-6]
merged_from: []
---

Many tree problems in this group follow the [recursive pattern](/binary-tree-problems#pattern): each call solves its two subtrees and combines what they report. The [lowest common ancestor](/binary-tree-problems#lca) is a clean example. Each call reports whether it found one of the two keys, and a node that hears a report from both sides is the answer. The previous chapter ended with [paths that add up to a target](/binary-trees-problems-6), where the information also travelled in two directions: values passed down and results passed up.

This chapter has two problems about the lowest common ancestor. The first gives only the root and child pointers, and the answer comes from recursive reports. The second gives two nodes that also know their parents and does not give the root, so the answer comes from climbing upwards with no recursion at all.

## The lowest common boss of two nodes {#lc236}

Practise it on LeetCode: 236. Lowest Common Ancestor of a Binary Tree.

Two keys, `p` and `q`, are stored in a binary tree. The tree is not ordered like a search tree, so a key says nothing about where it sits. All keys are different and both `p` and `q` are in the tree. The task is to find the lowest node that has both keys somewhere in its subtree. A node counts as lying in its own subtree, so when `q` is below `p` the answer is `p` itself.

The example tree has the root 4 with the children 9 and 2. The key 9 has the children 7 and 1, and 1 has the leaves 3 and 5. The key 2 has the leaves 8 and 6. The program stores it as the level-order list `{4, 9, 2, 7, 1, 8, 6, NIL, NIL, 3, 5}`, where the two `NIL` entries show that 7 has no children. For the keys 3 and 5 the answer is 1, because 1 is their parent. For 3 and 8 the answer is the root 4, since the two keys are in different halves of the tree. For 9 and 5 the answer is 9, because 5 lies below 9.

### Brute force {#lc236-brute}

The direct method looks at every node and asks two questions: does this subtree contain `p`, and does it contain `q`? Each question is a full walk of the subtree. The nodes that answer yes twice are the common ancestors, and they all lie on one line from the root downwards. The lowest of them is the one with the smallest subtree, so the program measures the subtree size of each candidate and keeps the smallest.

For the keys 3 and 5 on our tree, the nodes 4, 9 and 1 answer yes twice, and 1 has the smallest subtree. The cost is a walk of up to $n$ nodes for each of $n$ nodes, which is $O(n^2)$. A chain of 1000 nodes needs about a million steps, and almost all of them repeat walks that were already made for the node just above.

<details><summary>Brute force program</summary>

```c title="lca_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
#define NIL (-1)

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

/* Builds a tree from a list in level order:
   the children of a[i] are a[2i+1] and a[2i+2],
   and NIL means there is no node at that place. */
struct node *build(const int a[], int n, int i)
{
    struct node *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}
#endif

static int contains(const struct node *t, int key)
{
    if (t == NULL)
        return 0;
    return t->key == key || contains(t->left, key) ||
           contains(t->right, key);
}

static int size_of(const struct node *t)
{
    return t == NULL ? 0 : 1 + size_of(t->left) + size_of(t->right);
}

/* Brute force: every node that has both p and q below it (or is one of them) is a common ancestor.
   They lie on one line from the root down, and the lowest one has the smallest subtree.
   *best is the smallest size seen so far, *found the node with that size. */
static void scan(const struct node *t,
                 int p, int q, int *best,
                 const struct node **found)
{
    int s;
    if (t == NULL)
        return;
    if (contains(t, p) && contains(t, q)) {
        s = size_of(t);
        if (s < *best) {
            *best = s;
            *found = t;
        }
    }
    scan(t->left, p, q, best, found);
    scan(t->right, p, q, best, found);
}

const struct node *lca_brute(const struct node *t,
                             int p, int q)
{
    int best = 1000000;
    const struct node *found = NULL;
    scan(t, p, q, &best, &found);
    return found;
}

int main(void)
{
    int a[] = {4, 9, 2, 7, 1, 8, 6, NIL, NIL, 3, 5};
    struct node *t = build(a, 11, 0);

    printf("lca of 3 and 5: %d\n", lca_brute(t, 3, 5)->key);
    printf("lca of 3 and 8: %d\n", lca_brute(t, 3, 8)->key);
    free_tree(t);
    return 0;
}
```

```text output-of="lca_brute.c"
lca of 3 and 5: 1
lca of 3 and 8: 4
```

</details>

### The key observation {#lc236-idea}

Suppose every call reports what its subtree contains. It returns the node it found, which is `p`, `q` or the answer, or `NULL` when neither key is there. A call can then follow four rules.

1. An empty subtree reports `NULL`.
2. A node that is `p` or `q` reports itself at once. If the other key lies below it, this node is the answer anyway. If it does not, the other key is somewhere else and this node is the only thing found here.
3. Otherwise the node asks both children. If both report something, then one key is on the left and the other on the right, so this node is the lowest common ancestor.
4. If only one child reports something, the node passes that report up unchanged. It is either the answer found lower down or a single key that still has to meet the other.

Say aloud that the argument depends on both keys being in the tree. That is the assumption in the problem, and the follow-up questions test it.

### The solution in C {#lc236-code}

The function follows the four rules in the same order. The first `if` handles rules 1 and 2, the two recursive calls ask the children, and the last two lines handle rules 3 and 4.

```c id="lc236-core"
/* Keys p and q are both in the tree, all keys
   differ. Returns the lowest node with p and q
   in its subtree (a node is in its own). */
const struct node *lca(const struct node *t,
                       int p, int q)
{
    const struct node *l, *r;
    if (t == NULL || t->key == p || t->key == q)
        return t;
    l = lca(t->left, p, q);
    r = lca(t->right, p, q);
    if (l != NULL && r != NULL)
        return t;
    return l != NULL ? l : r;
}
```

<details><summary>Full program</summary>

```c title="lca.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
#define NIL (-1)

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

/* Builds a tree from a list in level order:
   the children of a[i] are a[2i+1] and a[2i+2],
   and NIL means there is no node at that place. */
struct node *build(const int a[], int n, int i)
{
    struct node *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_node(a[i]);
    t->left = build(a, n, 2 * i + 1);
    t->right = build(a, n, 2 * i + 2);
    return t;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}
#endif

/* Keys p and q are both in the tree, all keys
   differ. Returns the lowest node with p and q
   in its subtree (a node is in its own). */
const struct node *lca(const struct node *t,
                       int p, int q)
{
    const struct node *l, *r;
    if (t == NULL || t->key == p || t->key == q)
        return t;
    l = lca(t->left, p, q);
    r = lca(t->right, p, q);
    if (l != NULL && r != NULL)
        return t;
    return l != NULL ? l : r;
}

int main(void)
{
    int a[] = {4, 9, 2, 7, 1, 8, 6, NIL, NIL, 3, 5};
    struct node *t = build(a, 11, 0);
    int ps[] = {3, 3, 9, 7};
    int qs[] = {5, 8, 5, 8};
    int i;

    for (i = 0; i < 4; i++)
        printf("lca of %d and %d: %d\n", ps[i], qs[i],
               lca(t, ps[i], qs[i])->key);
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc236-out" output-of="lca.c"
lca of 3 and 5: 1
lca of 3 and 8: 4
lca of 9 and 5: 9
lca of 7 and 8: 4
```

<SeeLink src="verify/see/lca.c" output="lc236-out" label="Step through this in See" />

### Trace on our example {#lc236-trace}

The program prints the answers for four pairs of keys. The function is a plain post-order walk, so the best way to see it is to follow the call for the keys 3 and 5. The trace below prints one line for every call and indents it by the depth of the recursion.

The root 4 asks its left child 9, and 9 asks its left child 7. The key 7 has two empty children, both report `NULL`, and 7 passes `NULL` up. Then 9 asks its right child 1. The key 1 asks its left child, which is 3. That is `p`, so it returns itself at once. Then 1 asks its right child, which is 5. That is `q`, so it returns itself too. Now 1 holds two reports, one from each side, and returns itself as the answer. The key 9 receives `NULL` from the left and the key 1 from the right, so it passes 1 up. The root 4 receives that node from the left, then searches the right subtree through 2, 8 and 6 and finds nothing there. It passes up what it has, and the answer is 1.

For the keys 9 and 5 the first call below the root reaches 9, which is `p`, and returns it immediately. The subtree below 9, with 7, 1, 3 and 5, is never visited, so the key 5 is not found by any call. The right side reports `NULL`, the left side reports 9, and 9 is passed up. The answer 9 is right because 5 is in the subtree of 9, even though the code never saw it.

<Quiz id="q1" />

<details><summary>Trace of the run</summary>

```text id="lc236-trace" output-of="lca_trace.c"
== p=3 q=5
t=4, look left
  t=9, look left
    t=7, look left
      t=NULL -> NULL
    t=7 left gave NULL, look right
      t=NULL -> NULL
    t=7 left=NULL right=NULL -> pass up right
  t=9 left gave NULL, look right
    t=1, look left
      t=3 is p -> return it
    t=1 left gave a node, look right
      t=5 is q -> return it
    t=1 left=3 right=5 both found -> t is the answer
  t=9 left=NULL right=node -> pass up right
t=4 left gave a node, look right
  t=2, look left
    t=8, look left
      t=NULL -> NULL
    t=8 left gave NULL, look right
      t=NULL -> NULL
    t=8 left=NULL right=NULL -> pass up right
  t=2 left gave NULL, look right
    t=6, look left
      t=NULL -> NULL
    t=6 left gave NULL, look right
      t=NULL -> NULL
    t=6 left=NULL right=NULL -> pass up right
  t=2 left=NULL right=NULL -> pass up right
t=4 left=node right=NULL -> pass up left
answer 1
== p=9 q=5
t=4, look left
  t=9 is p -> return it
t=4 left gave a node, look right
  t=2, look left
    t=8, look left
      t=NULL -> NULL
    t=8 left gave NULL, look right
      t=NULL -> NULL
    t=8 left=NULL right=NULL -> pass up right
  t=2 left gave NULL, look right
    t=6, look left
      t=NULL -> NULL
    t=6 left gave NULL, look right
      t=NULL -> NULL
    t=6 left=NULL right=NULL -> pass up right
  t=2 left=NULL right=NULL -> pass up right
t=4 left=node right=NULL -> pass up left
answer 9
```

</details>

### Cost and edge cases {#lc236-cost}

Every node is visited at most once and each visit does a constant amount of work, so the time is $O(n)$. The brute force asked $n$ nodes for a walk of their own, and the single pass removes that factor. The space is the depth of the recursion, which is the height $h$ of the tree: about $\log n$ for a balanced tree and $n$ for a chain.

The edge cases follow from the first lines of the function.

- If `p` and `q` are the same key, the first call that reaches the node returns it, and that node is the answer.
- If one key is an ancestor of the other, the ancestor returns at once, as the keys 9 and 5 showed.
- A chain makes the recursion as deep as the tree, so a very long chain can exhaust the stack. A solution with an explicit stack avoids that.
- An empty tree returns `NULL`.
- If one of the keys is missing, the code does not notice. With only `p` present it returns the node `p`, which is wrong because there is no common ancestor. To handle that case, first count how many of the two keys the search found, and answer only when the count is 2.
- Repeated keys break the assumption. The function would stop at the first node with a matching key, so the problem states that keys are different.

> [!NOTE] Interview corner
> **What to say aloud.** "Each call reports what its subtree contains. A node that is `p` or `q` returns itself, an empty tree returns null, and a node whose two children both report something is the lowest common ancestor. Otherwise it passes up whichever report is not null. That is one pass, $O(n)$ time and $O(h)$ stack."
>
> **Usual follow-ups.** What if a key may be missing: count the keys found and accept the answer only when both were seen. What if the tree is a search tree: walk down from the root, going left when both keys are smaller than the node and right when both are larger, and stop at the first node that splits them. What if many queries come on the same tree: record each node's depth and parent once, then answer each query by climbing, which is the second problem in this chapter. Why the answer can be one of the two keys: a node is allowed to be its own descendant.
>
> **Classic mistakes.** Looking for the lowest node whose key lies between `p` and `q`, which only works in a search tree. Requiring both children to report even when the node itself is `p` or `q`. Forgetting that the answer may be `p` or `q` themselves.

<Quiz id="q2" />

## Common ancestor when every node knows its parent {#lc1650}

Practise it on LeetCode: 1650. Lowest Common Ancestor of a Binary Tree III.

Now every node also knows its parent. The task gives two nodes `p` and `q` of one tree, and the root is not given. Starting from the nodes alone, find their lowest common ancestor. As before, a node counts as its own ancestor, and all keys are different.

The tree is the same as before, with a parent pointer added to each node, and the root has a null parent. For the nodes 3 and 5 the answer is 1, for 3 and 8 it is 4, for 9 and 5 it is 9, and for 7 and 8 it is 4. Since the root is unknown, the recursive method of the first problem cannot even start. It needs a tree to search, and here there is only a way to climb.

### Brute force {#lc1650-brute}

The first idea is to write down every ancestor of `p`, starting with `p` itself and ending at the root. Then climb from `q` and, at each step, scan the list for the current node. The first node of `q`'s climb that appears in the list is the answer.

If the height is $h$, the list has at most $h + 1$ entries, and each of the at most $h + 1$ steps of `q` scans it, so the time is $O(h^2)$ and the extra memory is $O(h)$. The program keeps the list in a fixed array of 256 entries, which is another weakness, because a deeper tree would overflow it. A chain of 1000 nodes needs a list of 1000 entries and about half a million comparisons.

<details><summary>Brute force program</summary>

```c title="parent_lca_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef PTREE_DEFS
#define PTREE_DEFS
#ifndef NIL
#define NIL (-1)
#endif

/* A node that also knows its parent. */
struct pnode {
    int key;
    struct pnode *left;
    struct pnode *right;
    struct pnode *parent;
};

struct pnode *new_pnode(int key, struct pnode *parent)
{
    struct pnode *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    n->parent = parent;
    return n;
}

/* The same level order list as build: the
   children of a[i] are a[2i+1] and a[2i+2], NIL
   is no node; every node also gets its parent. */
struct pnode *build_p(const int a[], int n, int i,
                      struct pnode *parent)
{
    struct pnode *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_pnode(a[i], parent);
    t->left = build_p(a, n, 2 * i + 1, t);
    t->right = build_p(a, n, 2 * i + 2, t);
    return t;
}

/* the node with this key (keys are different) */
struct pnode *find_p(struct pnode *t, int key)
{
    struct pnode *f;
    if (t == NULL || t->key == key)
        return t;
    f = find_p(t->left, key);
    return f != NULL ? f : find_p(t->right, key);
}

void free_ptree(struct pnode *t)
{
    if (t == NULL)
        return;
    free_ptree(t->left);
    free_ptree(t->right);
    free(t);
}
#endif

#define MAXH 256

/* Brute force: write down every ancestor of p (p itself first), then climb
   from q and return the first node that is in that list. */
const struct pnode *parent_lca_brute(
    const struct pnode *p, const struct pnode *q)
{
    const struct pnode *anc[MAXH];
    int n = 0, i;
    for (; p != NULL; p = p->parent)
        anc[n++] = p;
    for (; q != NULL; q = q->parent)
        for (i = 0; i < n; i++)
            if (anc[i] == q)
                return q;
    return NULL;
}

int main(void)
{
    int a[] = {4, 9, 2, 7, 1, 8, 6, NIL, NIL, 3, 5};
    struct pnode *t = build_p(a, 11, 0, NULL);

    printf("lca of 3 and 5: %d\n",
           parent_lca_brute(find_p(t, 3), find_p(t, 5))->key);
    printf("lca of 3 and 8: %d\n",
           parent_lca_brute(find_p(t, 3), find_p(t, 8))->key);
    free_ptree(t);
    return 0;
}
```

```text output-of="parent_lca_brute.c"
lca of 3 and 5: 1
lca of 3 and 8: 4
```

</details>

### The key observation {#lc1650-idea}

Every climb from a node ends at the root, and the two climbs share a common tail: all the nodes from the answer up to the root. The two nodes differ only in how far they are from the answer. If they were the same distance from it, climbing both one step at a time would make them meet exactly there.

So the whole problem is to equalise the two distances. There are two ways to do it.

The first way measures the depth of each node, which is the number of steps up to the root. It lifts the deeper node until both depths are equal and then climbs both together until the nodes are the same. This takes $O(h)$ time and $O(1)$ extra space, and it is in the full program as `parent_lca`.

The second way avoids the measuring. Let one walker start at `p` and another at `q`, and climb both at the same speed. When a walker would move past the root, it restarts at the other node. The first walker walks the whole way up from `p` and then the whole way up from `q` to the answer. The second walker does the same in the other order. Both walkers cover the same total distance, so they arrive at the answer at the same step. In one tree the root is always a common ancestor, so the meeting always happens.

### The solution in C {#lc1650-code}

The function shown is the second way. Each of the two walkers `a` and `b` moves to its parent, and a walker with no parent moves to the start of the other one. The loop ends when the two walkers stand on the same node.

```c id="lc1650-core"
/* The switching trick: a walker that passes the
   root restarts at the OTHER start. Both walk
   the same total distance, so they meet at the
   lowest common ancestor. */
const struct pnode *parent_lca_switch(
    const struct pnode *p, const struct pnode *q)
{
    const struct pnode *a = p, *b = q;
    while (a != b) {
        a = a->parent != NULL ? a->parent : q;
        b = b->parent != NULL ? b->parent : p;
    }
    return a;
}
```

<details><summary>Full program</summary>

```c title="parent_lca.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef PTREE_DEFS
#define PTREE_DEFS
#ifndef NIL
#define NIL (-1)
#endif

/* A node that also knows its parent. */
struct pnode {
    int key;
    struct pnode *left;
    struct pnode *right;
    struct pnode *parent;
};

struct pnode *new_pnode(int key, struct pnode *parent)
{
    struct pnode *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    n->parent = parent;
    return n;
}

/* The same level order list as build: the
   children of a[i] are a[2i+1] and a[2i+2], NIL
   is no node; every node also gets its parent. */
struct pnode *build_p(const int a[], int n, int i,
                      struct pnode *parent)
{
    struct pnode *t;
    if (i >= n || a[i] == NIL)
        return NULL;
    t = new_pnode(a[i], parent);
    t->left = build_p(a, n, 2 * i + 1, t);
    t->right = build_p(a, n, 2 * i + 2, t);
    return t;
}

/* the node with this key (keys are different) */
struct pnode *find_p(struct pnode *t, int key)
{
    struct pnode *f;
    if (t == NULL || t->key == key)
        return t;
    f = find_p(t->left, key);
    return f != NULL ? f : find_p(t->right, key);
}

void free_ptree(struct pnode *t)
{
    if (t == NULL)
        return;
    free_ptree(t->left);
    free_ptree(t->right);
    free(t);
}
#endif

/* steps from t up to the root */
static int depth(const struct pnode *t)
{
    int d = 0;
    while (t->parent != NULL) {
        t = t->parent;
        d++;
    }
    return d;
}

/* p and q are nodes of one tree and know their
   parents; the root is not given. Lift the deeper
   one to the depth of the other, then climb both
   together until they are the same node. */
const struct pnode *parent_lca(const struct pnode *p,
                               const struct pnode *q)
{
    int dp = depth(p), dq = depth(q);
    while (dp > dq) {
        p = p->parent;
        dp--;
    }
    while (dq > dp) {
        q = q->parent;
        dq--;
    }
    while (p != q) {
        p = p->parent;
        q = q->parent;
    }
    return p;
}

/* The switching trick: a walker that passes the
   root restarts at the OTHER start. Both walk
   the same total distance, so they meet at the
   lowest common ancestor. */
const struct pnode *parent_lca_switch(
    const struct pnode *p, const struct pnode *q)
{
    const struct pnode *a = p, *b = q;
    while (a != b) {
        a = a->parent != NULL ? a->parent : q;
        b = b->parent != NULL ? b->parent : p;
    }
    return a;
}

int main(void)
{
    int a[] = {4, 9, 2, 7, 1, 8, 6, NIL, NIL, 3, 5};
    struct pnode *t = build_p(a, 11, 0, NULL);
    int ps[] = {3, 3, 9, 7};
    int qs[] = {5, 8, 5, 8};
    int i;

    for (i = 0; i < 4; i++) {
        struct pnode *p = find_p(t, ps[i]);
        struct pnode *q = find_p(t, qs[i]);
        printf("lca of %d and %d: %d, by switching: %d\n",
               ps[i], qs[i], parent_lca(p, q)->key,
               parent_lca_switch(p, q)->key);
    }
    free_ptree(t);
    return 0;
}
```

</details>

```text id="lc1650-out" output-of="parent_lca.c"
lca of 3 and 5: 1, by switching: 1
lca of 3 and 8: 4, by switching: 4
lca of 9 and 5: 9, by switching: 9
lca of 7 and 8: 4, by switching: 4
```

<SeeLink src="verify/see/parent_lca.c" output="lc1650-out" label="Step through this in See" />

### Trace on our example {#lc1650-trace}

The trace of the run shows both methods on the keys 3 and 8 and on 9 and 5.

For lift and climb with 3 and 8, the depth of 3 is 3 and the depth of 8 is 2, because 3 is reached by 4, 9, 1, 3 and 8 by 4, 2, 8. The deeper key 3 is lifted once, to 1, and both depths are now 2. The two nodes 1 and 8 differ, so both climb: 1 goes to 9 and 8 goes to 2. They still differ, so both climb again, and both arrive at 4, which is the answer.

For lift and climb with 9 and 5, the depth of 9 is 1 and the depth of 5 is 3. The deeper key 5 is lifted twice, first to 1 and then to 9. Now both nodes are 9, so the answer is 9 without any joint climbing.

For the switching trick with 3 and 8, the walkers go as follows. Walker `a` starts at 3 and walker `b` at 8. After step 1 they are at 1 and 2, after step 2 at 9 and 4, and after step 3 `a` is at 4 while `b`, which stood at the root 4 after step 2, has restarted at 3. After step 4 `a` has restarted at 8 and `b` is at 1. After step 5 they are at 2 and 9, and after step 6 both stand on 4. That is 6 steps. Each walker has made one switch, and the switch itself is one step of the loop.

For the keys 9 and 5 the walkers meet after 4 steps, at 9. When the two depths differ, the count can be predicted. A walker that starts at `p` takes depth of `p` steps to reach the root and one step to restart at `q`. It then needs the depth of `q` minus the depth of the answer to climb to the answer. For the keys 9 and 5 that is $1 + 1 + (3 - 1) = 4$ steps, where the depth of the answer 9 is 1. For the keys 3 and 8 it is $3 + 1 + (2 - 0) = 6$ steps. The other walker gives the same sum with the roles swapped, which is why they meet. When the two depths are equal, the walkers are always at the same height, so they meet at the answer before either has reached the root, and no restart happens.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc1650-trace" output-of="parent_lca_trace.c"
== lift and climb, p=3 q=8
depth of 3 is 3, depth of 8 is 2
lift p: 3 -> 1 (dp 3 -> 2)
p=1 q=8 differ, climb both: p -> 9, q -> 2
p=9 q=2 differ, climb both: p -> 4, q -> 4
p == q -> answer 4
== lift and climb, p=9 q=5
depth of 9 is 1, depth of 5 is 3
lift q: 5 -> 1 (dq 3 -> 2)
lift q: 1 -> 9 (dq 2 -> 1)
p == q -> answer 9
== switching trick, p=3 q=8
a=3 b=8
step 1: a=1 b=2
step 2: a=9 b=4
step 3: a=4 b=3
step 4: a=8 b=1
step 5: a=2 b=9
step 6: a=4 b=4
a == b -> answer 4 after 6 steps
== switching trick, p=9 q=5
a=9 b=5
step 1: a=4 b=1
step 2: a=5 b=9
step 3: a=1 b=4
step 4: a=9 b=9
a == b -> answer 9 after 4 steps
```

</details>

### Cost and edge cases {#lc1650-cost}

The brute force is quadratic in the height. The lift and climb method takes two measurements of depth, which are $h$ steps each, followed by one joint climb of at most $h$ steps, so it needs $O(h)$ time and constant space. The switching version needs at most about $2h$ steps and also constant space. The height $h$ can be $n$ for a chain, but is about $\log n$ for a balanced tree.

The edge cases are as follows.

- If `p` and `q` are the same node, the loop of the switching version does not run and the function returns `p`.
- If one node is the ancestor of the other, the answer is that node. Lift and climb reaches it while lifting. The switching version reaches it after the walkers have swapped once.
- If one of the nodes is the root, the answer is the root.
- The two nodes must belong to the same tree. With nodes from different trees the switching version never ends, because the walkers keep swapping and never stand on the same node.
- Keys may repeat, because the code compares nodes by address and never looks at the keys. The example uses different keys only to make the trace easy to read.

> [!NOTE] Interview corner
> **What to say aloud.** "The two climbs to the root share a tail, and the answer is where the tails start. I make the two distances equal. Either I measure both depths, lift the deeper node and climb together, or two walkers swap starting points when they pass the root. Both are $O(h)$ time and $O(1)$ space, and the brute force with a list of ancestors is $O(h^2)$ or needs a set."
>
> **Usual follow-ups.** Using a hash set of visited nodes: climb from one node recording every ancestor, then climb from the other until a recorded node appears. It runs in $O(h)$ time and $O(h)$ space. This is the same intersection problem as finding where two linked lists meet, because the parent links form two lists that join at the answer. What if the nodes may be in different trees: climb from each node to its root first and compare the two roots, and report that there is no common ancestor when they differ. What if the root is given: the recursive solution of the first problem works and needs no parent pointers.
>
> **Classic mistakes.** Restarting at the wrong node, for example restarting a walker at its own start, which makes the loop run forever. Stopping a walker at the root instead of one step later, so that the restart is skipped and the two walkers have different lengths. Dereferencing `parent` of a null walker. Comparing keys when the problem asks for node identity.

## What both problems share {#summary}

Both problems ask for the node where two paths meet, and the two solutions suit the two kinds of tree. When a node knows only its children, a recursive call reports what it found below and the first node with reports from both sides is the answer. That takes one pass, $O(n)$ time. When nodes know their parents, the answer is where two climbs to the root begin to coincide, so the task becomes making the two distances equal, by lifting the deeper node or by letting two walkers swap starts. That takes $O(h)$ time and constant space.

If a question names two nodes in a tree and asks for the lowest node above both, start by asking which pointers exist and whether the root is given. The answer to that question decides which of the two methods applies.

<Quiz id="q4" />
