---
title: "Binary Trees, Round 2, 9: Nodes at Distance K and Spread Time from a Starting Node"
slug: "binary-trees-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two questions that start at a node in the middle of a binary tree: list the nodes exactly k steps from a target node, and find how long a message takes to reach every node. Both are solved in one pass by letting each call report its distance to the start node upward and by looking at the other child's subtree on the way back."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 265
teaches: [lc863-all-nodes-distance-k-in-binary-tree, lc2385-amount-of-time-for-binary-tree-to-be-infected]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-8]
merged_from: []
---

The [recursive pattern for trees](/binary-tree-problems#pattern) answers a question about a tree by asking it of the two subtrees and combining the two answers at the node. The questions of the earlier chapters all began at the root. In the [lowest common ancestor](/binary-trees-problems-7#lc236) a call also began to hand something useful to its caller: it reported what it had found below it.

This chapter has two problems that begin at a node somewhere in the middle of the tree and measure distances from it. Going down from a node is easy, because a subtree is reached through the child pointers. Going up is harder, because a node has no pointer to its parent. Both solutions get around this the same way. A recursive function returns how far below it the start node lies, or -1 when the start node is not below it. Every ancestor of the start node then learns its own distance from the start node on the way back, and can look into its other child's subtree.

The first problem lists the nodes exactly k steps away from a given node. The second asks how long a message needs to reach every node. Both use the same tree, which is given as a list in level order: the root first, then the children of every node from left to right, and -1 for an empty place. An empty place has no children listed. The list `10, 4, 15, 2, 7, 12, 18, -1, -1,` followed by `5, 9, -1, -1, -1, 20` describes this tree with ten nodes.

```text
            10
          /    \
        4        15
       / \      /  \
      2   7    12   18
         / \          \
        5   9          20
```

The keys are distinct, so a node can be named by its key. The distance between two nodes is the number of edges on the path between them, and the path may go up through parents and down through children. The height of a tree is counted in nodes, as in the earlier chapters, so a single node has height 1 and the empty tree has height 0.

## Nodes exactly k steps away {#lc863}

Practise it on LeetCode: 863. All Nodes Distance K in Binary Tree.

Given a tree, the key of one of its nodes (the target) and a number k, report the keys of all nodes whose distance from the target is exactly k, in any order. For k equal to 0 the answer is the target itself, and when no node is that far away the answer is empty.

In our tree take the target 4 and k = 2. Two steps below 4 are the nodes 5 and 9, reached through 7. Going up one step from 4 reaches 10, and one step down from 10 reaches 15, so 15 is also two steps from 4. The answer is 5, 9 and 15. The nodes below the target come from a plain recursion on depth, but 15 lies on a path that first goes up, and nothing in a node says where its parent is.

### Brute force {#lc863-brute}

The distance between two nodes can be computed from their paths from the root. Write down the keys on the path from the root to the target and the keys on the path from the root to another node v. The two paths share a first part that ends at their lowest common ancestor. If the paths have lengths `la` and `lb` in nodes and share `c` nodes, the distance is `la + lb - 2 * c`. For the nodes 4 and 15 of our tree the paths are 10, 4 and 10, 15. Each has length 2 and they share one node, so the distance is 2 + 2 - 2 = 2.

The brute force computes this for every node v and keeps the keys with distance k. Each distance needs two walks down the tree, and a walk can visit every node, so one distance costs O(n) and all n nodes cost O(n squared). With 100,000 nodes that is about 10 billion steps, which a C program needs many seconds to finish.

<details><summary>Brute force program</summary>

```c title="distance_k_brute.c"
/* Brute force for "nodes exactly k steps away": the path from the root to every node is written down; the distance
   between two nodes is the sum of their two path lengths minus twice the part they share (down to the lowest common
   ancestor). One path walk per node: O(n) each, O(n squared) in all. No prelude and no main: compiled inside the
   tester after distance_k.c. */

/* the keys from the root down to key, into path[]; returns the length, 0 when key is not in the tree */
static int dk_path(const struct node *t, int key, int path[], int len)
{
    int got;
    if (t == NULL)
        return 0;
    path[len] = t->key;
    if (t->key == key)
        return len + 1;
    got = dk_path(t->left, key, path, len + 1);
    if (got > 0)
        return got;
    return dk_path(t->right, key, path, len + 1);
}

static void dk_keys(const struct node *t, int keys[], int *n)
{
    if (t == NULL)
        return;
    keys[(*n)++] = t->key;
    dk_keys(t->left, keys, n);
    dk_keys(t->right, keys, n);
}

/* distance between the nodes with keys a and b (both present) */
static int dk_dist(const struct node *root,
                   int a, int b, int pa[], int pb[])
{
    int la = dk_path(root, a, pa, 0);
    int lb = dk_path(root, b, pb, 0);
    int c = 0;
    while (c < la && c < lb && pa[c] == pb[c])
        c++;
    return la + lb - 2 * c;
}

int distance_k_brute(const struct node *root,
                     int target, int k, int out[],
                     int keys[], int pa[], int pb[])
{
    int n = 0, i, m = 0;
    dk_keys(root, keys, &n);
    for (i = 0; i < n; i++)
        if (dk_dist(root, target, keys[i], pa, pb) == k)
            out[m++] = keys[i];
    return m;
}
```

</details>

### The key observation {#lc863-idea}

A node at distance k from the target lies in one of two places. It is k steps straight down from the target, or the path from the target first goes up d steps to an ancestor A, with d between 1 and k, and then goes down k - d steps through A's other child, the one that does not lead back to the target. For d equal to k the node is A itself.

This gives the plan to say aloud. Write a function `find(t)` that returns the distance from t down to the target, or -1 if the target is not in the subtree of t. When `find` reaches the target it collects every node k steps below it and returns 0. Each ancestor receives the distance from its child, adds 1 for the edge to that child, and now knows its own distance d from the target. If d equals k, the ancestor is an answer. If d is smaller than k, the ancestor looks into its other child. That child is at distance d + 1 from the target, so the nodes k - d - 1 steps below it are exactly the nodes at distance k that pass through this ancestor. The step from the ancestor to its other child is one of the k steps, which is where the extra 1 comes from.

<Quiz id="q1" />

### The solution in C {#lc863-code}

Two functions do the work. The helper `down` collects every key exactly d steps below a node, where d = 0 means the node itself:

```c id="lc863-down"
/* every key exactly d steps BELOW t
   (d = 0 means t itself) */
void down(const struct node *t, int d,
          int out[], int *m)
{
    if (t == NULL)
        return;
    if (d == 0) {
        out[(*m)++] = t->key;
        return;
    }
    down(t->left, d - 1, out, m);
    down(t->right, d - 1, out, m);
}
```

Then `find` does the search and the collecting. The first block covers the cases where the call stops: the empty tree, the target itself, and a target that is in neither subtree.

The call `find(t->left, ...)` goes first. Only when it returns -1 is the right subtree searched, and `other` always names the child that was not searched successfully. Because the keys are distinct, the target is in at most one of the two subtrees.

```c id="lc863-core"
/* returns the distance from t down to the
   target, or -1 when the target is not under
   t; on the way back up every ancestor adds
   the nodes k steps away that pass through it */
int find(const struct node *t, int target, int k,
         int out[], int *m)
{
    int d;
    const struct node *other;
    if (t == NULL)
        return -1;
    if (t->key == target) {
        down(t, k, out, m);
        return 0;
    }
    d = find(t->left, target, k, out, m);
    other = t->right;
    if (d < 0) {
        d = find(t->right, target, k, out, m);
        other = t->left;
    }
    if (d < 0)
        return -1;
```

Here d is the distance from the child, so `d = d + 1` makes it the distance from `t`. Either `t` itself is exactly k steps away, or `down` collects in the other child's subtree with the depth `k - d - 1`. A call returns d to its parent even when d is already larger than k, so the parent keeps counting and never calls `down` again. The function `distance_k` creates the counter `m`, calls `find` once on the root and returns `m`; the whole program is in the box below.

```c id="lc863-rest"
    d = d + 1;
    if (d == k)
        out[(*m)++] = t->key;
    else if (d < k)
        down(other, k - d - 1, out, m);
    return d;
}
```

The full program in the box below prints these lines on our tree, with the keys in the order the program finds them:


<details><summary>Full program</summary>

```c title="distance_k.c"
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

/* every key exactly d steps BELOW t
   (d = 0 means t itself) */
void down(const struct node *t, int d,
          int out[], int *m)
{
    if (t == NULL)
        return;
    if (d == 0) {
        out[(*m)++] = t->key;
        return;
    }
    down(t->left, d - 1, out, m);
    down(t->right, d - 1, out, m);
}

/* returns the distance from t down to the
   target, or -1 when the target is not under
   t; on the way back up every ancestor adds
   the nodes k steps away that pass through it */
int find(const struct node *t, int target, int k,
         int out[], int *m)
{
    int d;
    const struct node *other;
    if (t == NULL)
        return -1;
    if (t->key == target) {
        down(t, k, out, m);
        return 0;
    }
    d = find(t->left, target, k, out, m);
    other = t->right;
    if (d < 0) {
        d = find(t->right, target, k, out, m);
        other = t->left;
    }
    if (d < 0)
        return -1;
    d = d + 1;
    if (d == k)
        out[(*m)++] = t->key;
    else if (d < k)
        down(other, k - d - 1, out, m);
    return d;
}

/* all keys at distance k from the node with
   key target; returns how many were written */
int distance_k(const struct node *root,
               int target, int k, int out[])
{
    int m = 0;
    find(root, target, k, out, &m);
    return m;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, 18, -1, -1,
               5, 9, -1, -1, -1, 20};
    struct node *t = BUILD(a);
    int out[16];
    int k, m, i;

    for (k = 2; k <= 3; k++) {
        m = distance_k(t, 4, k, out);
        printf("%d steps from 4:", k);
        for (i = 0; i < m; i++)
            printf(" %d", out[i]);
        printf("\n");
    }
    m = distance_k(t, 20, 4, out);
    printf("4 steps from 20:");
    for (i = 0; i < m; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc863-out" output-of="distance_k.c"
2 steps from 4: 5 9 15
3 steps from 4: 12 18
4 steps from 20: 4
```

<SeeLink src="verify/see/distance_k.c" output="lc863-out" label="Step through this in See" />

### Trace on our example {#lc863-trace}

The trace is for the target 4 and k = 2, with one line per call.

The call `find(10)` first looks into its left subtree. The call `find(4)` finds the target and collects the nodes 2 steps below it by calling `down(4, 2)`. That call goes to the child 2 with depth 1, and both children of 2 are empty, so nothing is collected there. It then goes to the child 7 with depth 1, and the calls `down(5, 0)` and `down(9, 0)` reach depth 0, so 5 and 9 are written to the result. The call `find(4)` returns 0.

Back in `find(10)` the distance becomes d = 1. Since 1 is smaller than k = 2, the node with key 10 collects on its other side, which is the right child 15, with depth k - d - 1 = 0. The call `down(15, 0)` writes 15, and `find(10)` returns 1 to its caller, the top level. The result is 5, 9 and 15.

The other two lines of the program output follow the same steps. For k = 3 the node with key 10 calls `down` on 15 with depth 1 and finds 12 and 18, while 5 and 9 are now too close to count, and 4 steps away from the leaf 20 the only node is 4. There the answer comes from the ancestors: `find` returns 1 at 18, 2 at 15 and 3 at 10, and at 10 the call `down(4, 0)` collects 4.

<details><summary>Trace of the run</summary>

```text id="lc863-trace" output-of="distance_k_trace.c"
target 4, k = 2
find(10): look left
  find(4): the target, collect 2 steps below it
    down(4, 2): go 2 deeper
      down(2, 1): go 1 deeper
        down(NULL, 0): nothing
        down(NULL, 0): nothing
      down(7, 1): go 1 deeper
        down(5, 0): 5 is k steps away, out = [5]
        down(9, 0): 9 is k steps away, out = [5 9]
  find(4) returns 0
find(10): d = 1 < k, collect 0 steps down the right side
  down(15, 0): 15 is k steps away, out = [5 9 15]
find(10) returns 1
answer: out = [5 9 15]
```

</details>

### Cost and edge cases {#lc863-cost}

**Time.** The search in `find` is a depth-first walk that stops looking into other subtrees as soon as the target is found. A subtree without the target is walked once and answers -1, and the ancestors of the target are visited once each. The calls to `down` start at the target and at the other children of the ancestors. These subtrees are disjoint, so no node is reached by two of them. Every node is therefore visited at most twice and the time is O(n), against O(n squared) for the brute force.

**Space.** The only extra memory is the recursion stack, O(h) for a tree of height h, which is about log n for a balanced tree and n for a chain, plus the result list.

**Edge cases.**

- k = 0 gives the target itself, because `find` calls `down(t, 0)` at the target.
- k = 1 gives the neighbours: the parent and the children.
- A target that is the root has no ancestors, so the answer is the nodes at depth k below it. A target that is a leaf has only the way up.
- A k that is larger than every distance gives no keys. In our tree the target 4 with k = 9 gives nothing.
- A tree with one node and k = 1 gives nothing, and a chain gives one node on each side of the target, or fewer near its ends.
- The target may be missing from the tree. Then `find` returns -1 at the root and the result stays empty.

> [!NOTE] Interview corner
> **Say aloud.** "The brute force computes the distance from the target to every node from two root paths, which is n squared. A node at distance k is either k steps below the target or up d steps to an ancestor and then k - d steps down on the other side of that ancestor. My `find` returns the distance of the target below each node, or -1. On the way back every ancestor collects on its other side. That is O(n) time and O(h) stack."
>
> **Follow-ups.**
> - *Use a different method.* Treat the tree as a graph. One walk stores the parent of every node in an array or table, then a level-by-level search from the target stops after k levels, and the nodes of the last level are the answer. It is also O(n) time but needs O(n) extra memory for the parents. The recursion needs none.
> - *Keys that repeat.* The target must then be given as a pointer to a node, and `find` compares `t == target` in place of the keys. Nothing else changes.
> - *All nodes within distance k.* Let `down` collect at every depth up to its limit, and let every ancestor with d at most k add itself.
> - *A very large k.* The walk still visits each node at most twice, and `down` stops at empty subtrees, so no special case is needed.
>
> **Classic mistakes.**
> - Collecting only below the target and forgetting the nodes reached through a parent, which loses 15 in our example.
> - Collecting at an ancestor on the side that contains the target, which counts nodes twice and with the wrong distance. Always use the other child.
> - An off-by-one: `k - d` in place of `k - d - 1` on the other side, or comparing d with k before adding 1.
> - Returning the child's d without adding 1.
> - Continuing to search both subtrees after the target was found on the left.

<Quiz id="q2" />

## Time to reach every node {#lc2385}

Practise it on LeetCode: 2385. Amount of Time for Binary Tree to Be Infected.

The same kind of tree. At minute 0 one node, the start, receives a message. In every minute each node that has the message passes it to all its neighbours: its parent and its children. After how many minutes does every node have the message? That is the largest distance from the start node to any node.

On our tree with the start node with key 7, the message reaches 4, 5 and 9 after 1 minute, then 2 and 10 after 2 minutes, then 15 after 3 minutes, then 12 and 18 after 4 minutes and finally 20 after 5 minutes. The answer is 5. The farthest node with key 20 is not below 7, and it is not the deepest leaf below any node on the way. The path goes up two steps, through 4 to 10, and then down three steps, through 15 and 18 to 20.

### Brute force {#lc2385-brute}

The brute force is the same as before: compute the distance from the start to every node from the two root paths, `la + lb - 2 * c`, and keep the largest. That is n squared in total. A level-by-level search from the start node over the tree as a graph, with a table of parents, is O(n) but needs the table; the box at the end of the problem gives it again.

<details><summary>Brute force program</summary>

```c title="spread_time_brute.c"
/* Brute force for "time for a signal to reach every node": the distance from the start to EVERY node, each by
   comparing the two root paths (sum of lengths minus twice the shared part); the answer is the largest. O(n) per
   node, O(n squared) in all. No prelude and no main: compiled inside the tester after spread_time.c. */

static int st_path(const struct node *t, int key, int path[], int len)
{
    int got;
    if (t == NULL)
        return 0;
    path[len] = t->key;
    if (t->key == key)
        return len + 1;
    got = st_path(t->left, key, path, len + 1);
    if (got > 0)
        return got;
    return st_path(t->right, key, path, len + 1);
}

static void st_keys(const struct node *t, int keys[], int *n)
{
    if (t == NULL)
        return;
    keys[(*n)++] = t->key;
    st_keys(t->left, keys, n);
    st_keys(t->right, keys, n);
}

int spread_time_brute(const struct node *root,
                      int start, int keys[],
                      int pa[], int pb[])
{
    int n = 0, i, c, la, lb, d, best = 0;
    st_keys(root, keys, &n);
    la = st_path(root, start, pa, 0);
    for (i = 0; i < n; i++) {
        lb = st_path(root, keys[i], pb, 0);
        c = 0;
        while (c < la && c < lb && pa[c] == pb[c])
            c++;
        d = la + lb - 2 * c;
        if (d > best)
            best = d;
    }
    return best;
}
```

</details>

### The key observation {#lc2385-idea}

Look at where the farthest node can be. Either it is below the start node, or the path to it goes up d steps to an ancestor A and then down into A's other subtree.

For the first case the farthest node below the start is `height(start) - 1` steps away, because the height counts nodes on the longest chain and a chain of h nodes has h - 1 edges. For the second case the distance is `d + height(other)`, where `other` is the child of A that does not lead to the start. One step goes from A to that child, and the longest chain below the child has `height(other) - 1` more steps, so together the distance is d + height(other). The number to keep is the largest of all these candidates.

The recursion is the same as in the first problem. A function `spread(t)` returns the distance from t down to the start, or -1. At the start it records `height(t) - 1`. At every ancestor, after adding 1 to the child's distance, it records `d + height(other)`. Check this on our tree with the start 7: at the node with key 4, d = 1 and the other child is 2 with height 1, so the candidate is 1 + 1 = 2. At the node with key 10, d = 2 and the other child is 15 with height 3, so the candidate is 2 + 3 = 5.

<Quiz id="q3" />

### The solution in C {#lc2385-code}

Here `height` is the function from the [recursive pattern](/binary-tree-problems#pattern), the number of nodes on the longest chain down from a node. The function `spread` has the same shape as `find`, and the variable `best` collects the largest candidate. The first block ends when the call has stopped, found the start or still looks for it:

```c id="lc2385-core"
/* returns the distance from t down to the start
   node, or -1 when start is not under t; *best
   keeps the farthest distance seen so far */
int spread(const struct node *t, int start,
           int *best)
{
    int d, far;
    const struct node *other;
    if (t == NULL)
        return -1;
    if (t->key == start) {
        far = height(t) - 1;
        if (far > *best)
            *best = far;
        return 0;
    }
    d = spread(t->left, start, best);
    other = t->right;
    if (d < 0) {
        d = spread(t->right, start, best);
        other = t->left;
    }
    if (d < 0)
        return -1;
```

For an ancestor, d is again the distance from the child, and the rest of the function adds the step to `t` and tries the longest way down on the other side:

```c id="lc2385-rest"
    d = d + 1;
    far = d + height(other);
    if (far > *best)
        *best = far;
    return d;
}
```


<details><summary>Full program</summary>

```c title="spread_time.c"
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

/* nodes on the longest chain from t down;
   the empty tree has 0 (the height from d31) */
int height(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height(t->left);
    r = height(t->right);
    return 1 + (l > r ? l : r);
}

/* returns the distance from t down to the start
   node, or -1 when start is not under t; *best
   keeps the farthest distance seen so far */
int spread(const struct node *t, int start,
           int *best)
{
    int d, far;
    const struct node *other;
    if (t == NULL)
        return -1;
    if (t->key == start) {
        far = height(t) - 1;
        if (far > *best)
            *best = far;
        return 0;
    }
    d = spread(t->left, start, best);
    other = t->right;
    if (d < 0) {
        d = spread(t->right, start, best);
        other = t->left;
    }
    if (d < 0)
        return -1;
    d = d + 1;
    far = d + height(other);
    if (far > *best)
        *best = far;
    return d;
}

/* minutes until every node is reached, when
   the start node is reached at minute 0 and
   each minute every reached node reaches its
   neighbours (parent and children) */
int spread_time(const struct node *root, int start)
{
    int best = 0;
    spread(root, start, &best);
    return best;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, 18, -1, -1,
               5, 9, -1, -1, -1, 20};
    struct node *t = BUILD(a);

    printf("start 7: %d minutes\n", spread_time(t, 7));
    printf("start 10 (the root): %d minutes\n",
           spread_time(t, 10));
    printf("start 20 (a leaf): %d minutes\n",
           spread_time(t, 20));
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc2385-out" output-of="spread_time.c"
start 7: 5 minutes
start 10 (the root): 3 minutes
start 20 (a leaf): 6 minutes
```

<SeeLink src="verify/see/spread_time.c" output="lc2385-out" label="Step through this in See" />

### Trace on our example {#lc2385-trace}

The trace starts at the root with the start node with key 7. The call `spread(10)` looks left, `spread(4)` looks left, and `spread(2)` looks into both of its empty children, which report -1, so it returns -1 as well: the start is not below 2. The call `spread(4)` therefore looks right.

The call `spread(7)` is the start node. The height of 7 is 2, so the farthest node below it is 1 step away, and `best` becomes 1. It returns 0.

In `spread(4)` the distance becomes d = 1. The other child is 2 with height 1, so the farthest node through 4 is 1 + 1 = 2 steps away, and `best` becomes 2. It returns 1.

In `spread(10)` the distance becomes d = 2. The other child is 15 and its longest chain is 15, 18, 20, so its height is 3. The farthest node through 10 is 2 + 3 = 5 steps away, and `best` becomes 5. The answer is 5 minutes, and the path is 7, 4, 10, 15, 18, 20.

The other two lines of the program output agree with this. Starting at the root, the only candidate is `height(10) - 1`, which is 3. Starting at the leaf 20, every ancestor adds its candidate, and the largest is the one at 4, with distance 6 to the node with key 5 along the chain 20, 18, 15, 10, 4, 7, 5.

<details><summary>Trace of the run</summary>

```text id="lc2385-trace" output-of="spread_time_trace.c"
start 7
spread(10): look left
  spread(4): look left
    spread(2): look left
      spread(NULL): -1, not here
    spread(2): not on the left, look right
      spread(NULL): -1, not here
    spread(2) returns -1, start not under 2
  spread(4): not on the left, look right
    spread(7): the start; height(7) = 2, so the farthest node below is 1 away, best = 1
    spread(7) returns 0
  spread(4): d = 1, height of the left side = 1, farthest through 4 = 1 + 1 = 2, best = 2
  spread(4) returns 1
spread(10): d = 2, height of the right side = 3, farthest through 10 = 2 + 3 = 5, best = 5
spread(10) returns 2
answer: 5 minutes
```

</details>

### Cost and edge cases {#lc2385-cost}

**Time.** The function `spread` is a depth-first walk that visits every node at most once. The calls to `height` start at the start node and at the other child of each ancestor. These subtrees are disjoint, so all `height` calls together touch every node at most once, and the time is O(n). The space is the recursion stack, O(h). A solution that calls `height` on the whole tree in every call, or that calls it before the start was found, would take O(n squared) on a chain.

**Edge cases.**

- A start node that is the root gives `height(root) - 1`, which is 3 in our tree.
- A tree with one node gives 0, because the message is already everywhere.
- A start at the end of a chain gives the length of the chain minus 1. In our tree the start 20 gives 6.
- A start in the middle of a chain gives the longer of the two sides.
- A leaf of a perfect tree with 7 nodes goes up two steps to the root and down two steps, so it takes 4 minutes.

> [!NOTE] Interview corner
> **Say aloud.** "I need the largest distance from the start node to any node. The brute force takes the distance to every node and is n squared. The farthest node is either below the start, at `height - 1` steps, or reached by going up d steps to an ancestor and down into its other subtree, at d + height of that subtree. `spread` returns the distance to the start, or -1, every ancestor tries its candidate, and the answer is the largest. The `height` calls are on disjoint subtrees, so the total is O(n) time and O(h) stack."
>
> **Follow-ups.**
> - *Level by level.* Store the parent of every node in a table, then search outwards from the start one level per minute. The number of levels minus 1 is the answer. This is O(n) time and O(n) memory.
> - *One recursion without a second function.* Return the height when the start is not in the subtree and the negative of its depth when it is. It does the same work and is harder to read.
> - *Which node is reached last.* Remember the node along with `best`.
> - *Several start nodes at the same time.* Put all of them into the level-by-level search at minute 0. The recursion does not extend to this case.
> - *Edges with weights.* Add the weight in place of 1 in `d = d + 1`, and use the weighted height.
>
> **Classic mistakes.**
> - Using `d + height(other) - 1`. The step from the ancestor to its other child counts, so the trace gives 2 + 3 = 5 and not 4.
> - Taking the height of the whole tree, or only the depth of the deepest leaf below the start.
> - Calling `height` in every call of `spread`.
> - Keeping `best` in a global that is not reset between calls.
> - Comparing keys when keys repeat; compare node pointers.

<Quiz id="q4" />

## What the two problems share {#shared}

Both questions ask for the distance from a node that is not the root, and both are solved by the same single walk. The recursive function `find` or `spread` reports the distance from the current node down to the start node, or -1. The start node uses what is below it, and every ancestor adds 1 to the distance reported by its child and then looks at its other child's subtree. The first problem collects the nodes at exactly k steps with `down`, and the second keeps the maximum of `d + height(other)`.

The two solutions are O(n) in time and O(h) in stack space, because the subtrees that `down` and `height` explore are disjoint. The off-by-one is the same in both: the step from an ancestor to its other child has already been taken, so `down` gets k - d - 1, and the height of a chain counts nodes while the distance counts edges. A follow-up that fits both is the level-by-level search with a table of parents. It is easy to explain and needs O(n) memory, while the recursion needs none.

<Quiz id="q5" />
