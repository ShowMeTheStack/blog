---
title: "Binary Trees, Round 2, 12: Best Path Sum with Bends"
slug: "binary-trees-problems-12"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the biggest sum of keys along any path in a binary tree, where the path may bend at a node and keys may be negative. One postorder walk returns the best downward arm and updates the answer at every bend."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 268
teaches: [lc124-binary-tree-maximum-path-sum]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-11]
merged_from: []
---

A recursive tree function asks its two children a question, combines the two answers and returns one answer to its parent. The [diameter](/binary-tree-problems#diameter) is the model for this chapter: the function returns the longest arm that goes down from a node, and on the side it updates a global best with the path that bends at that node, made of the left arm and the right arm together. This chapter applies the same recursion to keys that can be negative, which decides which arms are worth taking. There is one problem, the hardest of the pattern: the path with the biggest sum.

## Biggest path sum in a tree {#lc124}

Practise it on LeetCode: 124. Binary Tree Maximum Path Sum.

A binary tree holds integer keys, some of them negative. A path is a list of nodes in which each node is joined to the next by an edge and no node repeats. A path may start and end anywhere, and it may climb up and then come down again, which we call a bend. A single node is a path too. The sum of a path is the sum of its keys, and we want the biggest sum over all paths. The tree has at least one node, and each key lies between -1000 and 1000.

Our example is given in level order, where the children of the entry at position $i$ sit at positions $2i+1$ and $2i+2$, and a missing node is marked. It describes this tree.

```text
            -30
           /    \
          4      10
         / \    /  \
        7  -2  8    6
                     \
                      5
```

The answer is 29, the path 8, 10, 6, 5. It bends at 10: it comes up from 8 to 10 and goes down again through 6 to 5. It skips the root, because the root key -30 would cost more than the left side brings back, and it leaves out the leaf -2, which would only lower the sum.

### Brute force {#lc124-brute}

The direct method lists every node together with its parent and its depth. Then it tries every pair of end nodes, including a node paired with itself, and adds up the keys on the path between the two. To add up one path, it climbs from the deeper end until both ends are at the same depth, then climbs both ends together until they meet, and finally adds the meeting node once.

For $n$ nodes there are $n(n+1)/2$ pairs. Our example has 8 nodes, so it has 36 pairs. Each pair costs a climb of up to the height $h$ of the tree, so the total is $O(n^2 h)$. A tree of 30000 nodes gives about 450 million pairs, each with its own climb, which is far too slow. The brute force also needs parent links or a node list, which the tree itself does not provide.

<details><summary>Brute force program</summary>

```c title="best_path_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
/* keys stay between -1000 and 1000, so this
   value can mark an empty place in the list */
#define NIL (-9999)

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

#define MAXB 256

/* Lists the nodes: key, parent's index (-1 for
   the root) and depth, in preorder. Returns the
   count. */
static int collect_b(const struct node *t,
                     int key[], int par[], int dep[],
                     int p, int d, int k)
{
    if (t == NULL)
        return k;
    key[k] = t->key;
    par[k] = p;
    dep[k] = d;
    p = k;
    k = collect_b(t->left, key, par, dep, p,
                  d + 1, k + 1);
    return collect_b(t->right, key, par, dep, p,
                     d + 1, k);
}

/* Sum of the keys on the path from node u to node
   v: climb from the deeper one until both meet. */
static int path_sum_b(const int key[],
                      const int par[],
                      const int dep[], int u, int v)
{
    int sum = 0;
    while (dep[u] > dep[v]) {
        sum += key[u];
        u = par[u];
    }
    while (dep[v] > dep[u]) {
        sum += key[v];
        v = par[v];
    }
    while (u != v) {
        sum += key[u] + key[v];
        u = par[u];
        v = par[v];
    }
    return sum + key[u];
}

/* Tries every pair of end nodes (a node paired
   with itself too) and keeps the biggest sum. */
int best_path_brute(const struct node *t)
{
    static int key[MAXB], par[MAXB], dep[MAXB];
    int n, u, v, s, best;
    if (t == NULL)
        return 0;
    n = collect_b(t, key, par, dep, -1, 0, 0);
    best = key[0];
    for (u = 0; u < n; u++)
        for (v = u; v < n; v++) {
            s = path_sum_b(key, par, dep, u, v);
            if (s > best)
                best = s;
        }
    return best;
}

int main(void)
{
    int a[] = {-30, 4, 10, 7, -2, 8, 6, NIL, NIL,
               NIL, NIL, NIL, NIL, NIL, 5};
    struct node *t = build(a, 15, 0);

    printf("best path sum: %d\n", best_path_brute(t));
    free_tree(t);
    return 0;
}
```

```text output-of="best_path_brute.c"
best path sum: 29
```

</details>

### The key observation {#lc124-idea}

Every path has exactly one highest node, and we call it the bend. At the bend the path consists of a downward arm into the left subtree, the node itself, and a downward arm into the right subtree. Either arm may be empty. If every node knew the best downward arm starting at each of its children, the best path that bends at this node would have the sum $\text{key} + \text{left arm} + \text{right arm}$, and the answer would be the largest of these values over all nodes.

The best downward arm that starts at a node is its key plus the better of the arms of its two children. A negative arm is worth nothing, because the path can simply stop before it, so an arm that would be below zero is replaced by 0, which means "do not go that way". The two roles differ in what they send upward. The sum $\text{key} + l + r$ is recorded as a candidate answer but is never returned, since a path that went down both sides of a node could not continue upward without visiting the node twice. Only the single better arm is returned to the parent.

At the root of our example the left arm is 11 (the keys 4 and 7), the right arm is 21 (the keys 10, 6 and 5) and the key is -30. The path through the root has sum 2, so the root loses to the bend at 10. The arm that the root would offer to a parent is $-30 + 21 = -9$, which is clipped to 0.

<Quiz id="q1" />

### The solution in C {#lc124-code}

The helper `arm` returns the best downward sum from a node, never below 0, and updates `*best` on the side. The function `best_path_sum` below starts `best` at the key of the root instead of 0, because a tree whose keys are all negative has a negative answer, the biggest single key. It then calls `arm` once on the root. The full program, with the tree-building code and `main`, is in the box.

```c id="lc124-core"
/* Biggest sum of the keys on any path between
   two nodes (a single node is a path too). */
int best_path_sum(const struct node *t)
{
    int best;
    if (t == NULL)
        return 0;
    best = t->key;
    arm(t, &best);
    return best;
}
```

<details><summary>Full program</summary>

```c title="best_path.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef TREE_DEFS
#define TREE_DEFS
/* keys stay between -1000 and 1000, so this
   value can mark an empty place in the list */
#define NIL (-9999)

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

/* Best sum of a path that starts at t and only
   goes down (0 when no such path helps).
   *best grows to the best path seen so far,
   bent at the node where it is updated. */
static int arm(const struct node *t, int *best)
{
    int l, r, through, up;
    if (t == NULL)
        return 0;
    l = arm(t->left, best);
    r = arm(t->right, best);
    through = t->key + l + r;
    if (through > *best)
        *best = through;
    up = t->key + (l > r ? l : r);
    return up > 0 ? up : 0;
}

/* Biggest sum of the keys on any path between
   two nodes (a single node is a path too). */
int best_path_sum(const struct node *t)
{
    int best;
    if (t == NULL)
        return 0;
    best = t->key;
    arm(t, &best);
    return best;
}

int main(void)
{
    int a[] = {-30, 4, 10, 7, -2, 8, 6, NIL, NIL,
               NIL, NIL, NIL, NIL, NIL, 5};
    struct node *t = build(a, 15, 0);

    printf("best path sum: %d\n", best_path_sum(t));
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc124-out" output-of="best_path.c"
best path sum: 29
```

<SeeLink src="verify/see/best_path.c" output="lc124-out" label="Step through this in See" />

### Trace on our example {#lc124-trace}

The trace prints a line when a node is entered and a line when it is left, with the values of the two child arms `l` and `r`. The run starts with `best` equal to -30, the key of the root. The tree is entered through -30, then 4, then 7.

1. The node with key 7 is a leaf, so both arms are 0 and the path through it has sum 7. This beats -30, so `best` becomes 7, and 7 is returned as its arm.
2. The node with key -2 is also a leaf. Its sum is -2, which does not improve `best`. Its arm would be -2, so it returns 0.
3. The node with key 4 has `l` = 7 and `r` = 0, so the path through it has sum 11 and `best` becomes 11. It returns $4 + 7 = 11$.
4. The walk moves to the right subtree. The node with key 8 is a leaf with sum 8, which is below 11, so `best` stays. It returns 8.
5. The node with key 5 is a leaf below 6 and returns 5. The node with key 6 then has `l` = 0 and `r` = 5, so its path sum is 11 and `best` stays at 11. It returns $6 + 5 = 11$.
6. The node with key 10 has `l` = 8 and `r` = 11. The path through it has sum $10 + 8 + 11 = 29$, so `best` becomes 29. This is the path 8, 10, 6, 5. The node with key 10 returns the better single arm, $10 + 11 = 21$.
7. The root has `l` = 11 and `r` = 21. Its path sum is $-30 + 11 + 21 = 2$, which does not beat 29. Its arm would be $-30 + 21 = -9$, so it returns 0.

There are 8 nodes, so 8 visits, and the final answer is 29, the same as the brute force gives.

<details><summary>Trace of the run</summary>

```text id="lc124-trace" output-of="best_path_trace.c"
best starts at the root key -30
enter -30
  enter 4
    enter 7
    leave 7: l=0 r=0 through=7 best -30 -> 7, up=7 return 7
    enter -2
    leave -2: l=0 r=0 through=-2 best 7 -> 7, up=-2 return 0
  leave 4: l=7 r=0 through=11 best 7 -> 11, up=11 return 11
  enter 10
    enter 8
    leave 8: l=0 r=0 through=8 best 11 -> 11, up=8 return 8
    enter 6
      enter 5
      leave 5: l=0 r=0 through=5 best 11 -> 11, up=5 return 5
    leave 6: l=0 r=5 through=11 best 11 -> 11, up=11 return 11
  leave 10: l=8 r=11 through=29 best 11 -> 29, up=21 return 21
leave -30: l=11 r=21 through=2 best 29 -> 29, up=-9 return 0
best path sum: 29
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc124-cost}

Every node is entered once and left once, and each visit does a fixed number of additions and comparisons. The running time is therefore $\Theta(n)$, compared with $O(n^2 h)$ for the brute force. The only extra memory is the call stack, which holds one path from the root down to the current node. That is $\Theta(h)$ space, which is about $\log n$ for a bushy tree and $n$ for a chain. For overflow, 30000 keys of at most 1000 add up to at most 30 million, which fits easily in an `int`.

The edge cases follow from the two decisions in the code. A tree written as `key(left,right)` with a dot for an empty place is used below.

- **One node**, such as 5 or -7. The node is the path, and the answer is its key, negative or not. This works because `best` starts at the root key.
- **All keys negative**, such as -3 with children -5 and -1. Every arm is clipped to 0, the path through each node is just its key, and the answer is -1, the biggest key.
- **A negative root**, such as -5 with children 4 and 6. The path 4, -5, 6 has sum 5, which loses to the single key 6, so the answer is 6.
- **A chain**, such as 1, then 2, then 3 going down. There is no bend, and the whole chain gives 6.
- **Zeros and equal keys.** Zeros give 0. The biggest keys, 1000 with two children of 1000, give 3000 with the bend at the root. A tree of all 2s with five nodes gives 8, from the path 2, 2, 2, 2 that uses the longest branch.
- **An empty tree.** The function returns 0. The problem promises at least one node, so this only keeps the function safe.

> [!NOTE] Interview corner
> **What to say aloud.** "Every path has one highest node, its bend, and at the bend the path is a left arm, the node and a right arm. The function `arm` returns the best downward sum from a node and never returns less than zero. On the side it updates the global best with the key plus the left arm plus the right arm. It is one postorder walk, so $\Theta(n)$ time and $\Theta(h)$ stack. The best starts at the key of the root, so a tree of negative keys gives its biggest key."
>
> **Usual follow-ups.** Return the path itself instead of the sum: remember the bend node, then rebuild the two arms by following the better child each time. Allow only root-to-leaf paths: then nothing is clipped at 0 and the bend is always the root. Allow only downward paths: the answer is the biggest value of the one-sided arm. Handle a node with many children: the two biggest child arms form the bend. Do it without recursion with a postorder walk and an explicit stack.
>
> **Classic mistakes.** Returning the sum with both arms to the parent, so a path appears to bend twice. Forgetting to clip a negative arm at 0. Starting `best` at 0, which is wrong when all keys are negative. Reusing the diameter recursion and adding keys only at the end. Forgetting that a single node is a path.

<Quiz id="q3" />
<Quiz id="q4" />

## One bend, two arms, and no negative arm {#wrap}

The biggest path sum is found by choosing, for every node, the path that bends there, and keeping the best of those. Each node needs only the best downward arm of each child. Arms below zero are dropped by clipping them to 0, a node reports one arm to its parent and uses both arms for its own candidate, and the answer starts at the root key to cover trees with only negative keys. One postorder walk does this in $\Theta(n)$ time with $\Theta(h)$ stack, where the pair-by-pair method needs $O(n^2 h)$.

