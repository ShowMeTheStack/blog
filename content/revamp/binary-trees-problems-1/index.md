---
title: "Binary Trees 1: Height by Recursion, Depth of the Nearest Leaf and More"
slug: "binary-trees-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four binary tree problems solved with recursion and an explicit stack: the depth of a tree, the shortest way down to a leaf, the in-order list of keys, and the mirror image of a tree. Each has a brute force, a traced example, its running time and the interview points."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 80
teaches: [lc104-maximum-depth-of-binary-tree, lc111-minimum-depth-of-binary-tree, lc94-binary-tree-inorder-traversal, lc226-invert-binary-tree]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems]
merged_from: []
---

A binary tree is either empty or a node with two smaller binary trees below it. The recipe from [recursive tree problems](/binary-tree-problems#pattern) follows from that definition: write the answer for the empty tree, trust the recursive calls on the left and the right subtree, and combine their answers with the data of the node. A function written this way makes one call for each node and one call for each empty link, so a tree of $n$ nodes causes $2n + 1$ calls. The second tool is the [in-order traversal](/binary-tree-traversals#depth-first), which visits the left subtree, then the node, then the right subtree, and which can run on an explicit stack instead of the call stack.

Every tree in this chapter is given as a list of keys in level order, the format LeetCode uses: the root first, then the children of each node from left to right, with -1 for an empty place. An empty place gets no children in the list. Depth and height count nodes, as in [height, depth and level](/introduction-to-trees#height-depth), so a single node has depth 1 and the empty tree has depth 0.

## How to recognise this pattern {#recognise}

Three signals point to this family of problems.

- The answer for a tree can be built from the answers for its two subtrees. Depth, size, the number of leaves and the shortest way to a leaf all have this form. Start by deciding what the empty tree answers, then decide how a node combines its two subtree answers.
- The question asks for the nodes in a given order, possibly without recursion. That calls for a traversal, with an explicit stack when recursion is not allowed or the tree may be very deep.
- The question asks to rearrange the shape of the tree, for example by swapping children. The work happens at each node, and the recursion only has to reach every node once.

The chapter solves four problems of this kind: the depth of a tree, the shortest way down to a leaf, the list of keys in in-order, and the mirror image of a tree.

## How deep is the tree {#lc104}

Practise it on LeetCode: 104. Maximum Depth of Binary Tree.

A binary tree is given as a level-order list. Report how many nodes lie on the longest chain that starts at the root and goes down to a node at the very bottom. The empty tree gives 0.

Our example is the list 6, 2, 8, 1, 4, -1, 9, -1, -1, 3. The root 6 has the children 2 and 8. The node with key 2 has the children 1 and 4, the node with key 8 has only a right child 9, and the node with key 4 has only a left child 3. The chain 6, 2, 4, 3 has 4 nodes and is the longest, because the chain 6, 8, 9 has only 3. The answer is 4.

### Brute force {#lc104-brute}

For each node, search for it from the root and note how deep it sits, and keep the largest depth found. One search may have to look at every node, so $n$ searches cost up to $n^2$ steps. For the 7 nodes of the example that is at most 49 steps. For a tree of 100000 nodes it is about $10^{10}$ steps, which takes several seconds in C, while a method that touches each node once needs only 100000 steps.

<details><summary>Brute force program</summary>

```c title="tree_depth_brute.c"
/* brute force: for every node, search for it
   from the root to learn its depth; the
   answer is the largest depth found */
static int find_depth(const struct node *t,
                      const struct node *x)
{
    int d;
    if (t == NULL)
        return 0;
    if (t == x)
        return 1;
    d = find_depth(t->left, x);
    if (d > 0)
        return d + 1;
    d = find_depth(t->right, x);
    return d > 0 ? d + 1 : 0;
}

static int depth_brute_walk(const struct node *root,
                            const struct node *t)
{
    int best, d;
    if (t == NULL)
        return 0;
    best = find_depth(root, t);
    d = depth_brute_walk(root, t->left);
    if (d > best)
        best = d;
    d = depth_brute_walk(root, t->right);
    return d > best ? d : best;
}

int depth_brute(const struct node *root)
{
    return depth_brute_walk(root, root);
}
```

</details>

### The key observation {#lc104-idea}

Say the definition aloud: the depth of a tree is 1 for the root plus the larger of the depths of its two subtrees, and the depth of the empty tree is 0. The recursive calls are trusted to return the right depth for the smaller trees, so the function only needs a base case and a combining step. No search from the root is needed, because every node gets the depth of its own subtree from its children.

### The solution in C {#lc104-code}

The function follows the definition. If `t` is `NULL`, it returns 0. Otherwise it stores the depth of the left subtree in `l` and of the right subtree in `r`, and returns 1 plus the larger of the two. The `l > r ? l : r` expression is evaluated once on the stored values, which matters for the running time (see the interview box). The program also prints the answer for a tree of one node and for the empty tree.

```c id="lc104-core"
/* nodes on the longest path from the root
   down to a leaf; the empty tree has 0 */
int depth(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = depth(t->left);
    r = depth(t->right);
    return 1 + (l > r ? l : r);
}
```

<details><summary>Full program</summary>

```c title="tree_depth.c"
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

/* nodes on the longest path from the root
   down to a leaf; the empty tree has 0 */
int depth(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = depth(t->left);
    r = depth(t->right);
    return 1 + (l > r ? l : r);
}

int main(void)
{
    int a[] = {6, 2, 8, 1, 4, -1, 9, -1, -1, 3};
    int one[] = {5};
    struct node *t = BUILD(a);
    struct node *s = BUILD(one);

    printf("depth of the example: %d\n", depth(t));
    printf("one node: %d\n", depth(s));
    printf("empty tree: %d\n", depth(NULL));
    free_tree(t);
    free_tree(s);
    return 0;
}
```

</details>

```text id="lc104-out" output-of="tree_depth.c"
depth of the example: 4
one node: 1
empty tree: 0
```

<SeeLink src="verify/see/tree_depth.c" output="lc104-out" label="Step through this in See" />

### Trace on our example {#lc104-trace}

The trace shows every call and every return. The call `depth(6)` first asks for the left subtree, so `depth(2)` and then `depth(1)` run. The node with key 1 has two empty children, each returning 0, so at 1 the values are $l = 0$ and $r = 0$ and the function returns 1. Back at the node with key 2, the right child 4 is measured next. The node with key 4 asks `depth(3)`, which returns 1 in the same way, and its right side is empty and returns 0, so at 4 the function returns $1 + \max(1, 0) = 2$. The node with key 2 now has $l = 1$ and $r = 2$ and returns 3.

The right subtree of the root is shorter. The node with key 8 has an empty left side, which returns 0, and the right child 9 returns 1, so 8 returns 2. The root sees $l = 3$ and $r = 2$ and returns $1 + 3 = 4$. Counting the lines of the form `depth(...)`, there are 7 calls for real nodes and 8 for empty links, 15 in all, which equals $2 \times 7 + 1$.

<details><summary>Trace of the run</summary>

```text id="lc104-trace" output-of="tree_depth_trace.c"
depth(6)
  depth(2)
    depth(1)
      depth(NULL) returns 0
      depth(NULL) returns 0
    at 1: l = 0, r = 0, returns 1
    depth(4)
      depth(3)
        depth(NULL) returns 0
        depth(NULL) returns 0
      at 3: l = 0, r = 0, returns 1
      depth(NULL) returns 0
    at 4: l = 1, r = 0, returns 2
  at 2: l = 1, r = 2, returns 3
  depth(8)
    depth(NULL) returns 0
    depth(9)
      depth(NULL) returns 0
      depth(NULL) returns 0
    at 9: l = 0, r = 0, returns 1
  at 8: l = 0, r = 1, returns 2
at 6: l = 3, r = 2, returns 4
answer 4
```

</details>

### Cost and edge cases {#lc104-cost}

Each call does a constant amount of work, and there are $n$ calls for the nodes and $n + 1$ calls for the empty links, because a tree of $n$ nodes has $n + 1$ empty places. The running time is therefore proportional to $2n + 1$, which is $\Theta(n)$. The extra space is the call stack, whose depth equals the depth of the tree. That is about $\log_2 n$ frames for a balanced tree and $n$ frames for a chain, and a chain of 100000 nodes can overflow the stack. Counting levels with a queue, as in [level order](/binary-tree-traversals#level-order), avoids that risk.

Edge cases. The empty tree returns 0 and a single node returns 1, as the program prints. A left chain of 5 nodes and a right chain of 5 nodes both give 5, and the perfect tree with 7 nodes gives 3. The keys play no role, so a tree whose 7 keys are all equal also gives 3. Only counting is involved, so nothing can overflow.

> [!NOTE] Interview corner
> **What to say aloud.** "I count depth in nodes, so a single node has depth 1 and the empty tree has depth 0; with edges, subtract 1. The depth of a tree is 1 plus the larger depth of its two subtrees. The brute force searches for every node and is quadratic. The recursive version makes $2n + 1$ calls, so it is linear, and it uses stack space equal to the depth."
>
> **Usual follow-ups.** Do it without recursion, by counting levels with a queue or by keeping a stack of node and depth pairs. Ask what happens for a chain of a million nodes (the recursion is too deep, so iterate). Extend it to a tree where a node has many children, where the answer is 1 plus the maximum over all children. Return the longest chain itself instead of its length.
>
> **Classic mistakes.** Returning $l + r + 1$, which is the number of nodes. Forgetting the `NULL` base case. An off-by-one error between nodes and edges. Calling `depth` on the same child twice, once in the comparison and once for the returned value, which takes $2^h$ steps on a tree of depth $h$.

<Quiz id="q1" />

## Shortest way down to a leaf {#lc111}

Practise it on LeetCode: 111. Minimum Depth of Binary Tree.

Report how many nodes lie on the shortest chain from the root down to a leaf. A leaf is a node with no children at all, and the empty tree gives 0. A node with one child is not a leaf, so the chain may not stop there.

Our example is the list 4, 2, 7, -1, 3, 5, 8. The root 4 has the children 2 and 7. The node with key 2 has no left child and the right child 3, and the node with key 7 has the children 5 and 8. The leaves are 3, 5 and 8, and each lies 3 nodes below the top, so the answer is 3. A second example is the root 1 with the single left child 2, written 1, 2. Its only leaf is 2, so the answer is 2.

### Brute force {#lc111-brute}

For every leaf, search for it from the root to learn its depth, and keep the smallest. Each search can cost $n$ steps and a tree can have close to $n/2$ leaves, so this takes on the order of $n^2$ steps in the worst case, the same as the brute force for the previous problem.

<details><summary>Brute force program</summary>

```c title="nearest_leaf_brute.c"
/* brute force: the depth of every leaf, found
   by searching for it from the root; take the
   smallest */
static int nl_find(const struct node *t,
                   const struct node *x)
{
    int d;
    if (t == NULL)
        return 0;
    if (t == x)
        return 1;
    d = nl_find(t->left, x);
    if (d > 0)
        return d + 1;
    d = nl_find(t->right, x);
    return d > 0 ? d + 1 : 0;
}

static void nl_walk(const struct node *root,
                    const struct node *t, int *best)
{
    int d;
    if (t == NULL)
        return;
    if (t->left == NULL && t->right == NULL) {
        d = nl_find(root, t);
        if (*best == 0 || d < *best)
            *best = d;
    }
    nl_walk(root, t->left, best);
    nl_walk(root, t->right, best);
}

int min_depth_brute(const struct node *root)
{
    int best = 0;
    nl_walk(root, root, &best);
    return best;
}
```

</details>

### The key observation {#lc111-idea}

The tempting solution copies the depth function and changes the larger of the two values to the smaller. It is wrong. When a node has only one child, the empty side returns 0 and wins the minimum, although an empty side is not a leaf. On the example the copy gives 2, because at the node with key 2 it computes $1 + \min(0, 1) = 1$, and the root then gets $1 + \min(1, 2) = 2$. On the tree 1, 2 it gives 1 instead of 2.

The correct rule treats a missing child separately. If the left child is missing, the answer is 1 plus the answer for the right subtree, and the other way round if the right child is missing. Only when both children exist does the node take the smaller of the two answers. There is also a second solution by levels: a queue visits the tree one level at a time, and the first leaf it meets is a nearest leaf, so the search can stop there without visiting the rest of the tree.

### The solution in C {#lc111-code}

The block below is the level-by-level version. The queue holds the nodes of the current level followed by the children found so far, and `level` counts the levels. At the start of each level `end = tail` marks where the current level stops in the queue. The inner loop removes a node, and if it has no left child and no right child it records the current level in `found`, which also ends both loops. Otherwise the children are added to the queue. The queue needs room for every node, which the helper `count` supplies in the full program. The recursive version with the one-child rule sits in the full program as well, and the trace follows it.

```c id="lc111-setup"
/* level by level: stop at the first leaf */
int min_depth_bfs(struct node *root)
{
    struct node **queue;
    struct node *p;
    int head = 0, tail = 0, level = 0;
    int end, found = 0;
    if (root == NULL)
        return 0;
    queue = malloc(count(root) * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    queue[tail++] = root;
```

The second part is the loop over the levels, which stops at the first node without children.

```c id="lc111-loop"
    while (found == 0) {
        level++;
        end = tail;
        while (head < end && found == 0) {
            p = queue[head++];
            if (p->left == NULL && p->right == NULL)
                found = level;
            if (p->left != NULL)
                queue[tail++] = p->left;
            if (p->right != NULL)
                queue[tail++] = p->right;
        }
    }
    free(queue);
    return found;
}
```

<details><summary>Full program</summary>

```c title="nearest_leaf.c"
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

/* nodes on the shortest path from the root
   down to a LEAF; the empty tree has 0 */
int min_depth(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    if (t->left == NULL)
        return 1 + min_depth(t->right);
    if (t->right == NULL)
        return 1 + min_depth(t->left);
    l = min_depth(t->left);
    r = min_depth(t->right);
    return 1 + (l < r ? l : r);
}

/* the tempting wrong copy of depth(): an empty
   side answers 0 and wins the minimum */
int min_depth_wrong(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = min_depth_wrong(t->left);
    r = min_depth_wrong(t->right);
    return 1 + (l < r ? l : r);
}

int count(const struct node *t)
{
    return t == NULL ? 0
        : 1 + count(t->left) + count(t->right);
}

/* level by level: stop at the first leaf */
int min_depth_bfs(struct node *root)
{
    struct node **queue;
    struct node *p;
    int head = 0, tail = 0, level = 0;
    int end, found = 0;
    if (root == NULL)
        return 0;
    queue = malloc(count(root) * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    queue[tail++] = root;
    while (found == 0) {
        level++;
        end = tail;
        while (head < end && found == 0) {
            p = queue[head++];
            if (p->left == NULL && p->right == NULL)
                found = level;
            if (p->left != NULL)
                queue[tail++] = p->left;
            if (p->right != NULL)
                queue[tail++] = p->right;
        }
    }
    free(queue);
    return found;
}

int main(void)
{
    int a[] = {4, 2, 7, -1, 3, 5, 8};
    int two[] = {1, 2};
    struct node *t = BUILD(a);
    struct node *u = BUILD(two);
    int d, b, w;

    d = min_depth(t);
    b = min_depth_bfs(t);
    w = min_depth_wrong(t);
    printf("example: min depth %d, bfs %d, "
           "wrong copy %d\n", d, b, w);
    d = min_depth(u);
    w = min_depth_wrong(u);
    printf("root 1 with left child 2: min depth "
           "%d, wrong copy %d\n", d, w);
    printf("empty tree: %d\n", min_depth(NULL));
    free_tree(t);
    free_tree(u);
    return 0;
}
```

</details>

```text id="lc111-out" output-of="nearest_leaf.c"
example: min depth 3, bfs 3, wrong copy 2
root 1 with left child 2: min depth 2, wrong copy 1
empty tree: 0
```

<SeeLink src="verify/see/nearest_leaf.c" output="lc111-out" label="Step through this in See" />

### Trace on our example {#lc111-trace}

The trace follows the recursive rule. At the root, `min_depth(4)` calls `min_depth(2)`. The node with key 2 has no left child, so it follows its right child 3, and the node with key 3 also has no left child, so it follows its right side, which is empty and returns 0. A leaf always goes through this branch and returns $1 + 0 = 1$, so 3 returns 1 and 2 returns 2. The node with key 7 has two children. Its left child 5 returns 1 and its right child 8 returns 1, so 7 returns $1 + \min(1, 1) = 2$. At the root, $l = 2$ and $r = 2$, and the answer is $1 + 2 = 3$.

The level-by-level version gives the same answer by a shorter route. Level 1 holds only the root 4, which is not a leaf. Level 2 holds 2 and 7, and neither is a leaf. Level 3 starts with 3, which is a leaf, so the search stops after removing 4, 2, 7 and 3 from the queue, 4 of the 6 nodes.

<details><summary>Trace of the run</summary>

```text id="lc111-trace" output-of="nearest_leaf_trace.c"
min_depth(4)
  min_depth(2)
    2 has no left child: follow right
    min_depth(3)
      3 has no left child: follow right
      min_depth(NULL) returns 0
    at 3: returns 1
  at 2: returns 2
  min_depth(7)
    min_depth(5)
      5 has no left child: follow right
      min_depth(NULL) returns 0
    at 5: returns 1
    min_depth(8)
      8 has no left child: follow right
      min_depth(NULL) returns 0
    at 8: returns 1
  at 7: l = 1, r = 1, returns 2
at 4: l = 2, r = 2, returns 3
answer 3
```

</details>

### Cost and edge cases {#lc111-cost}

The recursive version visits every node once, so its time is $\Theta(n)$, and its stack depth equals the depth of the tree, so its space is $O(h)$. It cannot do better in the worst case, because the nearest leaf could be anywhere. The level-by-level version is also $O(n)$ in the worst case, uses a queue as wide as the widest level, and often stops early.

Edge cases. The empty tree gives 0 and a single node gives 1. A chain of 5 nodes, where every node has one child, gives 5, and the copy of the depth function gives 1 there. The root with one child, 1, 2, gives 2 as shown above, and the perfect tree with 7 nodes gives 3. Keys do not matter. The program prints all three answers for the example and the one-child tree.

> [!NOTE] Interview corner
> **What to say aloud.** "A leaf has no children at all, and an empty child is not a leaf. If one child is missing I must follow the other one. Only when both children exist do I take the smaller of the two answers. That is one visit per node, so $\Theta(n)$ time, and $O(h)$ stack space."
>
> **Usual follow-ups.** Solve it by levels and explain why the first leaf found is a nearest one and why the search can stop early. Compare the minimum with the maximum on the same tree, where the plain maximum is correct because an empty side can never win. Do it iteratively with a stack of node and depth pairs.
>
> **Classic mistakes.** Using the minimum of both sides without the one-child rule, which returns 1 on a chain of any length. Treating a node with one child as a leaf. Returning 0 for a root that has a single child. Mixing nodes and edges.

<Quiz id="q2" />

## Keys in left to right order {#lc94}

Practise it on LeetCode: 94. Binary Tree Inorder Traversal.

List the keys of a binary tree in in-order: the whole left subtree first, then the node itself, then the whole right subtree. The solution should work with an explicit stack instead of recursion, and the chapter also shows how to do it with no extra space.

Our example is the list 4, 9, 2, 7, 5, -1, 8. The root 4 has the children 9 and 2. The node with key 9 has the children 7 and 5, and the node with key 2 has only a right child 8. The in-order list is 7, 9, 5, 4, 2, 8. This list is not sorted. In-order gives sorted keys only for a binary search tree, and this tree is not one.

### Brute force {#lc94-brute}

Ask for the node at position $k$ of the in-order list, for $k = 0, 1, 2$ and so on. To answer, start at the root and count the nodes of its left subtree. If $k$ is smaller than that count, continue in the left subtree. If it is equal, the root is the answer. Otherwise continue in the right subtree with a smaller $k$. Every step recounts a subtree, which can cost on the order of $n$, and there are $n$ questions, so the total is at least on the order of $n^2$ steps.

<details><summary>Brute force program</summary>

```c title="inorder_list_brute.c"
/* brute force: ask for the k-th node in order,
   for k = 0, 1, 2 ..., recounting subtree sizes
   at every step */
static int il_size(const struct node *t)
{
    return t == NULL ? 0
        : 1 + il_size(t->left) + il_size(t->right);
}

static int il_kth(const struct node *t, int k)
{
    int ls = il_size(t->left);
    if (k < ls)
        return il_kth(t->left, k);
    if (k == ls)
        return t->key;
    return il_kth(t->right, k - ls - 1);
}

int inorder_brute(const struct node *root, int out[])
{
    int n = il_size(root);
    int k;
    for (k = 0; k < n; k++)
        out[k] = il_kth(root, k);
    return n;
}
```

</details>

### The key observation {#lc94-idea}

The in-order rule says that a node is visited after its left subtree and before its right subtree. A stack of pending nodes does this with three moves repeated until nothing is left. Dive left, pushing every node on the way. Pop the top node and visit it. Then turn to its right child and dive left again from there. The stack holds only ancestors that are waiting for their turn, so it never holds more nodes than the depth of the tree.

### The solution in C {#lc94-code}

The function `inorder_iter` writes the keys into the array `out` and returns how many it wrote. The variable `cur` is the node being looked at, and `top` is the index of the top of the stack, with -1 meaning that it is empty. The outer loop runs while `cur` is not `NULL` or the stack is not empty. The condition needs both parts. When `cur` is `NULL` there may still be pending nodes on the stack, and when the stack is empty `cur` may still point to a right child that has not been visited. The inner loop pushes `cur` and moves to its left child. After it, the top of the stack is popped into `cur`, its key is stored, and `cur` moves to the right child.

The full program also contains the recursive version, `inorder_rec`, which is five lines long, and `inorder_morris`, which needs no stack and no recursion. Morris temporarily links the last node of the left subtree back to the current node, uses the link to return, and removes it again, so the tree is restored at the end. The [threaded trees section](/binary-tree-traversals#threaded) explains the idea. The three versions print the same list.

```c id="lc94-core"
/* in-order with an explicit stack: dive left,
   pop and visit, turn right. Returns how many
   keys were written to out[]. */
int inorder_iter(struct node *root,
                 struct node **stack, int out[])
{
    int top = -1, n = 0;
    struct node *cur = root;
    while (cur != NULL || top >= 0) {
        while (cur != NULL) {
            stack[++top] = cur;
            cur = cur->left;
        }
        cur = stack[top--];
        out[n++] = cur->key;
        cur = cur->right;
    }
    return n;
}
```

<details><summary>Full program</summary>

```c title="inorder_list.c"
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

/* in-order with an explicit stack: dive left,
   pop and visit, turn right. Returns how many
   keys were written to out[]. */
int inorder_iter(struct node *root,
                 struct node **stack, int out[])
{
    int top = -1, n = 0;
    struct node *cur = root;
    while (cur != NULL || top >= 0) {
        while (cur != NULL) {
            stack[++top] = cur;
            cur = cur->left;
        }
        cur = stack[top--];
        out[n++] = cur->key;
        cur = cur->right;
    }
    return n;
}

/* the same list with recursion */
void inorder_rec(const struct node *t,
                 int out[], int *n)
{
    if (t == NULL)
        return;
    inorder_rec(t->left, out, n);
    out[(*n)++] = t->key;
    inorder_rec(t->right, out, n);
}

/* Morris: no stack, no recursion; threads are
   made and cut again, so the tree is restored */
int inorder_morris(struct node *root, int out[])
{
    struct node *cur = root;
    struct node *pre;
    int n = 0;
    while (cur != NULL) {
        if (cur->left == NULL) {
            out[n++] = cur->key;
            cur = cur->right;
        } else {
            pre = cur->left;
            while (pre->right != NULL
                   && pre->right != cur)
                pre = pre->right;
            if (pre->right == NULL) {
                pre->right = cur;
                cur = cur->left;
            } else {
                pre->right = NULL;
                out[n++] = cur->key;
                cur = cur->right;
            }
        }
    }
    return n;
}

int count(const struct node *t)
{
    return t == NULL ? 0
        : 1 + count(t->left) + count(t->right);
}

void show(const char *name, const int out[], int n)
{
    int i;
    printf("%s:", name);
    for (i = 0; i < n; i++)
        printf(" %d", out[i]);
    printf("\n");
}

int main(void)
{
    int a[] = {4, 9, 2, 7, 5, -1, 8};
    struct node *t = BUILD(a);
    struct node **stack;
    int *out;
    int n, k;

    n = count(t);
    stack = malloc(n * sizeof *stack);
    out = malloc(n * sizeof *out);
    if (stack == NULL || out == NULL)
        return 1;
    k = inorder_iter(t, stack, out);
    show("stack", out, k);
    k = 0;
    inorder_rec(t, out, &k);
    show("recursion", out, k);
    k = inorder_morris(t, out);
    show("morris", out, k);
    free(stack);
    free(out);
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc94-out" output-of="inorder_list.c"
stack: 7 9 5 4 2 8
recursion: 7 9 5 4 2 8
morris: 7 9 5 4 2 8
```

### Trace on our example {#lc94-trace}

The trace prints one line for every push and pop. The first dive pushes 4, then 9, then 7, and the stack is 4, 9, 7 from bottom to top. The node with key 7 has no left child, so the dive stops. The node with key 7 is popped and visited, so the output starts with 7. Its right side is empty, so the next pop gives 9, and the output is 7, 9. The node with key 9 has the right child 5, so the loop turns right and pushes 5, which has no left child. The node with key 5 is popped and visited, and the output is 7, 9, 5. Its right side is empty, so the next pop gives 4, and the output is 7, 9, 5, 4.

The node with key 4 has the right child 2, which is pushed. It has no left child, so it is popped and visited at once, and the output grows to 7, 9, 5, 4, 2. Its right child 8 is pushed and popped in the same way. After 8 is visited, the stack is empty and `cur` is `NULL`, so the loop ends with 6 keys. The stack held 3 nodes at most, which is the depth of this tree.

<details><summary>Trace of the run</summary>

```text id="lc94-trace" output-of="inorder_list_trace.c"
push 4, stack [4]
push 9, stack [4 9]
push 7, stack [4 9 7]
  left is NULL, stop diving
pop 7, visit it, out = 7, stack [4 9]
  right is NULL, next pop
pop 9, visit it, out = 7 9, stack [4]
  go right to 5
push 5, stack [4 5]
  left is NULL, stop diving
pop 5, visit it, out = 7 9 5, stack [4]
  right is NULL, next pop
pop 4, visit it, out = 7 9 5 4, stack []
  go right to 2
push 2, stack [2]
  left is NULL, stop diving
pop 2, visit it, out = 7 9 5 4 2, stack []
  go right to 8
push 8, stack [8]
  left is NULL, stop diving
pop 8, visit it, out = 7 9 5 4 2 8, stack []
  right is NULL, next pop
6 keys
```

</details>

### Cost and edge cases {#lc94-cost}

Every node is pushed once and popped once, and each push or pop takes constant time. For the 6 nodes of the example that is 6 pushes and 6 pops. The running time is $\Theta(n)$. The stack holds at most as many nodes as the depth of the tree, so the extra space is about $\log_2 n$ for a balanced tree and $n$ for a left chain, where the first dive pushes every node. For a right chain it is 1. The recursive version makes $2n + 1$ calls, which is 13 for this tree, and uses the same stack space in the call stack. Morris makes the traversal in $\Theta(n)$ time with $\Theta(1)$ extra space, but it changes the tree while it runs.

Edge cases. The empty tree gives an empty list, and the loop never starts. A single node gives that key. A left chain 5, 4, 3, 2, 1 from the list 1, 2, -1, 3, -1, 4, -1, 5 gives 5, 4, 3, 2, 1, and all 5 nodes are on the stack at once. A right chain gives the keys from top to bottom and the stack never holds more than 1 node. When all keys are equal, the list contains that key once for every node. The caller supplies a stack array with room for $n$ pointers, which is always enough.

> [!NOTE] Interview corner
> **What to say aloud.** "In-order is left subtree, node, right subtree. The recursion is five lines. To avoid deep recursion I replace the call stack by my own: dive left pushing, pop and visit, then go right. Each node is pushed and popped once, so it is $\Theta(n)$ time and the stack holds at most as many nodes as the depth. If I must use constant space I can use Morris traversal."
>
> **Usual follow-ups.** Do pre-order and post-order with an explicit stack. Wrap the traversal in an iterator with `hasNext` and `next` for a binary search tree. Find the $k$-th smallest key by stopping after $k$ visits. With Morris, do not return early, because the temporary links would stay in the tree.
>
> **Classic mistakes.** Looping with `while (cur != NULL)` alone, which skips the pops. Forgetting `cur = cur->right` after the visit, which makes the loop run forever. Pushing both children, which gives pre-order. Using a fixed stack that is too small for a deep tree.

<Quiz id="q3" />

## Flip the tree left to right {#lc226}

Practise it on LeetCode: 226. Invert Binary Tree.

Turn a binary tree into its mirror image, in place and without creating nodes. At every node the left and the right child trade places, all the way down.

Our example is the list 5, 3, 8, 1, 4, 7, -1, -1, 2. The root 5 has the children 3 and 8. The node with key 3 has the children 1 and 4, the node with key 8 has only a left child 7, and the node with key 1 has only a right child 2. Its pre-order list is 5, 3, 1, 2, 4, 8, 7. After the flip, 8 has only a right child 7, 1 has only a left child 2, and 3 has the children 4 and 1, so the pre-order list becomes 5, 8, 7, 3, 4, 1, 2.

### Brute force {#lc226-brute}

Write down every node together with its path from the root, a string of L and R letters. Then build a new tree and put each key at the path with every L changed to R and every R to L. Each of the $n$ paths can be as long as the depth of the tree, so the work is on the order of $n$ times the depth, which is $n^2$ on a chain. The method also creates $n$ new nodes, and the request asked for the change to be made in place.

<details><summary>Brute force program</summary>

```c title="mirror_tree_brute.c"
#include <string.h>
/* brute force: write down every node with its
   path from the root (L or R at each step),
   then build a NEW tree that puts each key at
   the path with every L and R swapped */
static void mb_collect(const struct node *t,
                       char *path, int len,
                       char **paths, int *keys,
                       int *n)
{
    if (t == NULL)
        return;
    path[len] = '\0';
    paths[*n] = malloc(len + 1);
    if (paths[*n] == NULL)
        exit(1);
    strcpy(paths[*n], path);
    keys[*n] = t->key;
    (*n)++;
    path[len] = 'L';
    mb_collect(t->left, path, len + 1, paths, keys, n);
    path[len] = 'R';
    mb_collect(t->right, path, len + 1, paths, keys, n);
}

/* needs <string.h>; nodes are collected parent
   first, so the parent always exists */
struct node *mirror_brute(const struct node *root,
                          int count)
{
    char *path = malloc(count + 2);
    char **paths = malloc((count + 1) * sizeof *paths);
    int *keys = malloc((count + 1) * sizeof *keys);
    struct node *copy = NULL;
    struct node *p;
    int n = 0, i, j, len;
    if (path == NULL || paths == NULL || keys == NULL)
        exit(1);
    mb_collect(root, path, 0, paths, keys, &n);
    for (i = 0; i < n; i++) {
        len = (int)strlen(paths[i]);
        if (len == 0) {
            copy = new_node(keys[i]);
            continue;
        }
        p = copy;
        for (j = 0; j < len - 1; j++)
            p = paths[i][j] == 'L' ? p->right : p->left;
        if (paths[i][len - 1] == 'L')
            p->right = new_node(keys[i]);
        else
            p->left = new_node(keys[i]);
    }
    for (i = 0; i < n; i++)
        free(paths[i]);
    free(paths);
    free(keys);
    free(path);
    return copy;
}
```

</details>

### The key observation {#lc226-idea}

The mirror image of a tree is the tree whose root has its two children swapped and in which both children are themselves mirrored. So at every node, swap the two child pointers and then flip both subtrees. The order does not matter, as long as every node is swapped exactly once. Swap the pointers and leave the keys where they are, because swapping keys would leave the shape of the tree unchanged.

### The solution in C {#lc226-code}

The function `mirror` swaps the two children of every node. If `root` is `NULL` there is nothing to do. Otherwise `tmp` saves the left pointer, the left pointer is set to the right one, and the right pointer is set to `tmp`. The temporary variable is needed because the first assignment overwrites the left pointer. After the swap, `mirror` is called on both children. The full program also has `mirror_iter`, which keeps a stack of nodes whose children are still to be swapped and gives the same result. The program prints the tree before, after one flip, after a second flip and after the stack version.

```c id="lc226-core"
/* swap the two children of every node */
void mirror(struct node *root)
{
    struct node *tmp;
    if (root == NULL)
        return;
    tmp = root->left;
    root->left = root->right;
    root->right = tmp;
    mirror(root->left);
    mirror(root->right);
}

```

<details><summary>Full program</summary>

```c title="mirror_tree.c"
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

/* swap the two children of every node */
void mirror(struct node *root)
{
    struct node *tmp;
    if (root == NULL)
        return;
    tmp = root->left;
    root->left = root->right;
    root->right = tmp;
    mirror(root->left);
    mirror(root->right);
}

/* the same without recursion: a stack of the
   nodes whose children are still to be swapped */
void mirror_iter(struct node *root,
                 struct node **stack)
{
    struct node *cur, *tmp;
    int top = -1;
    if (root == NULL)
        return;
    stack[++top] = root;
    while (top >= 0) {
        cur = stack[top--];
        tmp = cur->left;
        cur->left = cur->right;
        cur->right = tmp;
        if (cur->left != NULL)
            stack[++top] = cur->left;
        if (cur->right != NULL)
            stack[++top] = cur->right;
    }
}

int count(const struct node *t)
{
    return t == NULL ? 0
        : 1 + count(t->left) + count(t->right);
}

void print_pre(const struct node *t)
{
    if (t == NULL)
        return;
    printf(" %d", t->key);
    print_pre(t->left);
    print_pre(t->right);
}

int main(void)
{
    int a[] = {5, 3, 8, 1, 4, 7, -1, -1, 2};
    struct node *t = BUILD(a);
    struct node **stack;

    stack = malloc(count(t) * sizeof *stack);
    if (stack == NULL)
        return 1;
    printf("before:");
    print_pre(t);
    mirror(t);
    printf("\nafter: ");
    print_pre(t);
    mirror(t);
    printf("\ntwice: ");
    print_pre(t);
    mirror_iter(t, stack);
    printf("\nstack: ");
    print_pre(t);
    printf("\n");
    free(stack);
    free_tree(t);
    return 0;
}
```

```text id="lc226-out" output-of="mirror_tree.c"
before: 5 3 1 2 4 8 7
after:  5 8 7 3 4 1 2
twice:  5 3 1 2 4 8 7
stack:  5 8 7 3 4 1 2
```

</details>

### Trace on our example {#lc226-trace}

The trace prints the children of each node before and after its swap. At `mirror(5)` the left child is 3 and the right child is 8, and after the swap the left child is 8 and the right child is 3. The call then goes into the new left child. The node with key 8 has the left child 7 and no right child, so after the swap its left side is empty and its right child is 7. The node with key 7 is a leaf and its two empty sides are swapped, which changes nothing. The calls on `NULL` return at once.

Then the call goes into the new right child 3, which has the children 1 and 4. After the swap its left child is 4 and its right child is 1. The node with key 4 is a leaf. The node with key 1 has no left child and the right child 2, so after the swap it has the left child 2. Each of the 7 nodes is swapped once. The pre-order list after the flip is 5, 8, 7, 3, 4, 1, 2, and flipping again gives back 5, 3, 1, 2, 4, 8, 7, as the program shows in its third line.

<details><summary>Trace of the run</summary>

```text id="lc226-trace" output-of="mirror_tree_trace.c"
before: 5 3 1 2 4 8 7
mirror(5): left 3, right 8 -> after swap left 8, right 3
  mirror(8): left 7, right NULL -> after swap left NULL, right 7
    mirror(NULL): nothing to do
    mirror(7): left NULL, right NULL -> after swap left NULL, right NULL
      mirror(NULL): nothing to do
      mirror(NULL): nothing to do
  mirror(3): left 1, right 4 -> after swap left 4, right 1
    mirror(4): left NULL, right NULL -> after swap left NULL, right NULL
      mirror(NULL): nothing to do
      mirror(NULL): nothing to do
    mirror(1): left NULL, right 2 -> after swap left 2, right NULL
      mirror(2): left NULL, right NULL -> after swap left NULL, right NULL
        mirror(NULL): nothing to do
        mirror(NULL): nothing to do
      mirror(NULL): nothing to do
after:  5 8 7 3 4 1 2
```

</details>

### Cost and edge cases {#lc226-cost}

The function is called once for every node and once for every empty link, which is $2n + 1$ calls, and each call moves a constant number of pointers, so the time is $\Theta(n)$. No node is allocated. The extra space is the call stack, as deep as the tree, so $O(h)$.

Edge cases. The empty tree returns at once. A single node is unchanged. A left chain of 5 nodes becomes a right chain of 5 nodes, and the other way round. A tree with all keys equal changes shape although the list of keys looks the same, so a test must compare shapes and not keys. Mirroring twice restores the original tree.

> [!NOTE] Interview corner
> **What to say aloud.** "I swap the two child pointers at every node and recurse on both children. The base case is `NULL`. Each node is swapped once, so $\Theta(n)$ time, and the stack is as deep as the tree. Mirroring twice gives back the original."
>
> **Usual follow-ups.** Do it iteratively with a stack or a queue, since any visiting order works when each node is swapped once. Test whether two trees are mirror images without building the mirror. Check whether a tree is symmetric. Notice that the in-order list of the mirror is the in-order list of the original read backwards.
>
> **Classic mistakes.** Swapping only at the root. Swapping the keys instead of the pointers. Writing `root->left = root->right` and then using `root->left` as if it still held the old left child. Forgetting the `NULL` base case.

<Quiz id="q4" />

## Four problems, one habit {#habit}

All four solutions ask the same first question: what does the empty tree answer, and what does a node do with what its two subtrees tell it? For the depth the answer is 0 and the node takes 1 plus the larger value. For the shortest way to a leaf the empty tree also answers 0, but a node with a missing child has to pass on the other child's answer, which is why the minimum needs one extra rule. The in-order list replaces the call stack by an explicit stack of the nodes that are waiting, and the mirror does its work with three pointer moves at each node.

In each problem the brute force searches from the root again and again and costs about $n^2$ steps, while the solution visits each node once and costs $\Theta(n)$ steps. The remaining thing to say in an interview is how much stack the solution needs. It is as deep as the tree, which is about $\log_2 n$ for a balanced tree and $n$ for a chain.

As an exercise, change the depth function so that it also reports on which side the deepest chain lies, and check on the example that it reports the left side.

<Quiz id="q5" />
