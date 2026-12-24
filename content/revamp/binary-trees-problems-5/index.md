---
title: "Binary Trees, Round 2, 5: Right Side View and Linking Neighbours on Each Level"
slug: "binary-trees-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems that ask about the levels of a binary tree: the key you see at the right end of every level, and linking each node of a perfect tree to its right neighbour without a queue."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 261
teaches: [lc199-binary-tree-right-side-view, lc116-populating-next-right-pointers-in-each-node]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-4]
merged_from: []
---

The chapters so far solved most tree questions with one recursive idea: [solve both subtrees, then combine their answers](/binary-tree-problems#pattern). A second tool came with [level order and its queue](/binary-tree-traversals#level-order): take the node at the front, put its children at the back, and the nodes come out row by row. The previous chapter used that queue to [list the keys level by level and in zigzag order](/binary-trees-problems-4). This chapter stays with rows and asks two further questions about them.

The first problem asks which key you see at the right end of every level. The second asks for a link from every node to its right neighbour on the same level, with no queue allowed.

## How to recognise this pattern {#recognise}

Tree questions fall into a few families, and the wording of the question usually tells which one you are in.

- The question talks about a level, a row, a view from one side or a neighbour on the same level. Walk the tree level by level with a queue and use `count = tail - head` to find where a level ends. A depth-first walk that carries the current depth down also works.
- The question asks for a value of the whole tree built from the values of its two subtrees, such as a height or a balance test. This is the recursive pattern from [Binary Tree Problems](/binary-tree-problems#pattern).
- The question asks about a path from the root, or about all of them. Recursion again, with the partial path passed down as an argument.

The two problems below belong to the first family.

## What you see from the right {#lc199}

Practise it on LeetCode: 199. Binary Tree Right Side View.

A binary tree stands in front of you and you look at it from the right. On each level you see only the node that is farthest to the right, because it hides the others on that level. List the keys you see, from the top level to the bottom one. An empty tree gives an empty list.

Our tree has the root 10 with the children 4 and 15. The key 4 has the children 2 and 7, and 7 has a left child 6. The key 15 has a left child 12 and no right child. The programs store it as a list in level order, where the children of entry `i` are the entries `2i+1` and `2i+2`, and `NIL`, which is -1, marks a place with no node. The levels are 10, then 4 and 15, then 2, 7 and 12, then 6. The key 12 is a left child, and 6 hangs below the left half of the tree, yet both are visible from the right because nothing on their level stands to their right. The answer is 10, 15, 12 and 6.

### Brute force {#lc199-brute}

The most direct method treats the levels one at a time. First compute the height of the tree. Then, for each depth from 0 up to the height minus 1, walk the whole tree, visit the nodes at exactly that depth from left to right, and keep the last one. The helper `last_at` does this walk, and `right_view_brute` calls it once per depth.

Every call may visit all $n$ nodes, and there are $h$ depths, so the cost is $O(n \cdot h)$. For a balanced tree $h$ is about $\log_2 n$ and this is tolerable, but a chain has $h = n$ and costs $O(n^2)$. The walks repeat work: a node on depth 3 is passed again by the walks for depth 0, 1 and 2 as well as its own.

<details><summary>Brute force program</summary>

```c title="right_view_brute.c"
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

static int height_rv(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = height_rv(t->left);
    r = height_rv(t->right);
    return 1 + (l > r ? l : r);
}

/* Last key (in left to right order) at exactly `depth` steps below t. */
static void last_at(const struct node *t, int depth,
                    int *found, int *key)
{
    if (t == NULL)
        return;
    if (depth == 0) {
        *found = 1;
        *key = t->key;
        return;
    }
    last_at(t->left, depth - 1, found, key);
    last_at(t->right, depth - 1, found, key);
}

/* Brute force: for each depth walk the whole tree, keep the last key met. */
int right_view_brute(const struct node *root,
                     int out[])
{
    int h = height_rv(root), d, found, key;
    for (d = 0; d < h; d++) {
        found = 0;
        key = 0;
        last_at(root, d, &found, &key);
        out[d] = key;
    }
    return h;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, NIL, NIL, NIL, 6, NIL};
    struct node *t = build(a, 11, 0);
    int out[64];
    int levels, i;

    levels = right_view_brute(t, out);
    printf("right view:");
    for (i = 0; i < levels; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
```

```text output-of="right_view_brute.c"
right view: 10 15 12 6
```

</details>

### The key observation {#lc199-idea}

A tempting shortcut is to follow only right pointers from the root. On our tree this gives 10 and 15 and then stops, because 15 has no right child. The correct answer continues with 12, which is the left child of 15. A level can show a left child whenever the nodes to its right are missing, so the right pointers alone are not enough.

The right observation is that the key you see on a level is the last node of that level in left to right order. Level order with a queue already produces the nodes in that order, level by level. The one thing missing is a way to know when the current node is the last of its level. The count from the previous chapter supplies it: when a level begins, `tail - head` is the number of nodes in the level, so the node taken in step `count - 1` of the inner loop is the last one.

### The solution in C {#lc199-code}

The function is the level order walk with a single new line. The test `root == NULL` returns 0 levels for an empty tree. The outer loop runs once per level, and `count` is read before the inner loop, so it stays fixed while children are added. The inner loop takes the front node `t`. When `i == count - 1`, the node is the last one of its level, and its key is written to `out[levels]` before `levels` grows by one. The two `if` lines after that append the children that exist.

```c id="lc199-core"
/* Writes the rightmost key of every level into
   out[], top to bottom. Returns the levels. */
int right_view(const struct node *root,
               int out[])
{
    const struct node *queue[MAXQ];
    int head = 0, tail = 0, levels = 0;
    if (root == NULL)
        return 0;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i;
        for (i = 0; i < count; i++) {
            const struct node *t = queue[head++];
            if (i == count - 1)
                out[levels++] = t->key;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
    }
    return levels;
}
```

<details><summary>Full program</summary>

```c title="right_view.c"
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

#define MAXQ 64

/* Writes the rightmost key of every level into
   out[], top to bottom. Returns the levels. */
int right_view(const struct node *root,
               int out[])
{
    const struct node *queue[MAXQ];
    int head = 0, tail = 0, levels = 0;
    if (root == NULL)
        return 0;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i;
        for (i = 0; i < count; i++) {
            const struct node *t = queue[head++];
            if (i == count - 1)
                out[levels++] = t->key;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
    }
    return levels;
}

int main(void)
{
    int a[] = {10, 4, 15, 2, 7, 12, NIL, NIL, NIL, 6, NIL};
    struct node *t = build(a, 11, 0);
    int out[MAXQ];
    int levels, i;

    levels = right_view(t, out);
    printf("right view:");
    for (i = 0; i < levels; i++)
        printf(" %d", out[i]);
    printf("\n");
    free_tree(t);
    return 0;
}
```

</details>

```text id="lc199-out" output-of="right_view.c"
right view: 10 15 12 6
```

<SeeLink src="verify/see/right_view.c" output="lc199-out" label="Step through this in See" />

### Trace on our example {#lc199-trace}

The trace below shows `head`, `tail` and the queue after each node was taken. At the start the queue holds only 10, and level 0 has `count = 1`. The key 10 is taken at `i = 0`, which equals `count - 1`, so `out[0] = 10`. Its children 4 and 15 join the queue.

Level 1 has `count = 2`. The key 4 is taken at `i = 0` and is not the last, but its children 2 and 7 are added. The key 15 is taken at `i = 1`, which is `count - 1`, so `out[1] = 15`, and its child 12 is added. The queue now reads `[2 7 12]`.

Level 2 has `count = 3`. The keys 2 and 7 are skipped, and 7 adds its child 6. The key 12 is taken at `i = 2`, so `out[2] = 12`. Level 3 has `count = 1`: the key 6 is the only node, so `out[3] = 6`. The queue is then empty and the function returns 4 levels, and the program prints 10, 15, 12 and 6.

<details><summary>Trace of the run</summary>

```text id="lc199-trace" output-of="right_view_trace.c"
start: head=0 tail=1 queue [10]
-- count = tail - head = 1
i=0 take 10 LAST of level: out[0]=10 ; tail=3 queue [4 15]
-- count = tail - head = 2
i=0 take 4 ; tail=5 queue [15 2 7]
i=1 take 15 LAST of level: out[1]=15 ; tail=6 queue [2 7 12]
-- count = tail - head = 3
i=0 take 2 ; tail=6 queue [7 12]
i=1 take 7 ; tail=7 queue [12 6]
i=2 take 12 LAST of level: out[2]=12 ; tail=7 queue [6]
-- count = tail - head = 1
i=0 take 6 LAST of level: out[3]=6 ; tail=7 queue []
right view: 10 15 12 6
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc199-cost}

Every node enters the queue once and leaves it once, and the extra test `i == count - 1` costs a constant. The time is $O(n)$, against $O(n \cdot h)$ for the brute force. The queue holds at most about one level, so the extra space is $O(w)$ for a widest level of $w$ nodes. In our tree the widest level has 3 nodes. In a bushy tree $w$ is about $n/2$. The array in the program has 64 cells, which is enough for the small trees used here.

Edge cases follow from the code.

- An empty tree returns 0 levels, because the function leaves before the queue is used.
- A tree with one node returns that key.
- A chain that leans left, such as 5, 3, 2, 1 going down on left children, shows every key, because each level has a single node. A chain that leans right gives the same result.
- Repeated or negative keys cause no difficulty, since the code never compares keys.

A depth-first version also exists. Visit the right child before the left child, pass the depth down, and record the first key met at a depth that has no answer yet. It uses $O(h)$ stack space and the same $O(n)$ time.

> [!NOTE] Interview corner
> **What to say aloud.** "I walk the tree level by level with a queue. At the start of a level I read `count = tail - head`, and the last node I take from that level is the one visible from the right. That is $O(n)$ time and $O(w)$ space."
>
> **Usual follow-ups.** The view from the left: record the node at `i == 0` instead. The depth-first version: go right first and keep the first key found for each depth. The largest key on each level: compare inside the inner loop. The view from the bottom or the top is a different question, because it also depends on horizontal position.
>
> **Classic mistakes.** Following only the right pointers. Reading `tail - head` inside the condition of the inner loop, which makes the level boundaries drift as children are added. Writing the answer for the first node of a level instead of the last. Returning the number of levels without filling `out`.

<Quiz id="q2" />

## Next pointers on each level {#lc116}

Practise it on LeetCode: 116. Populating Next Right Pointers in Each Node.

Take a perfect binary tree, which means every inner node has exactly two children and all leaves lie on the same level. Every node has one more pointer than usual, called `next`, and it starts as `NULL`. Set the `next` of each node to the node directly to its right on the same level. The last node of every level keeps `NULL`. The extra memory must be constant: no queue and no recursion stack.

Our tree has the root 20, its children 10 and 30, and the leaves 5, 15, 25 and 35. The list `{20, 10, 30, 5, 15, 25, 35}` describes it, with the children of entry `i` at `2i+1` and `2i+2`. The expected result, level by level, is 20, then 10 pointing to 30, then 5 pointing to 15, 15 to 25 and 25 to 35.

The difficulty sits in the leaves. The key 15 must point to 25, although the two have different parents, 10 and 30. A node cannot find a cousin through its own parent alone.

### Brute force {#lc116-brute}

The direct method is level order with a queue. For each level, read `count = tail - head`. Inside the level, the node taken in step `i` gets the node now at the front of the queue as its `next`, and the last node of the level gets `NULL`. This works for any tree and costs $O(n)$ time.

The cost is in the memory. The queue holds a whole level, and in a perfect tree with $n$ nodes the last level has $(n+1)/2$ nodes. In our tree that is 4 of the 7 nodes. The task asks for constant space, so the queue has to go.

<details><summary>Brute force program</summary>

```c title="link_next_brute.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef LNODE_DEFS
#define LNODE_DEFS

struct lnode {
    int key;
    struct lnode *left;
    struct lnode *right;
    struct lnode *next;
};

struct lnode *new_lnode(int key)
{
    struct lnode *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    n->next = NULL;
    return n;
}

struct lnode *build_perfect(const int a[], int n, int i)
{
    struct lnode *t;
    if (i >= n)
        return NULL;
    t = new_lnode(a[i]);
    t->left = build_perfect(a, n, 2 * i + 1);
    t->right = build_perfect(a, n, 2 * i + 2);
    return t;
}

void free_ltree(struct lnode *t)
{
    if (t == NULL)
        return;
    free_ltree(t->left);
    free_ltree(t->right);
    free(t);
}

void print_levels(const struct lnode *root)
{
    const struct lnode *level, *t;
    for (level = root; level != NULL; level = level->left) {
        for (t = level; t != NULL; t = t->next)
            printf("%d -> ", t->key);
        printf("NULL\n");
    }
}
#endif

#ifndef MAXQ
#define MAXQ 64
#endif

/* The direct way: level order with a queue; inside a
   level each node points to the one taken after it.
   Any tree, but the queue holds a whole level. */
void link_next_brute(struct lnode *root)
{
    struct lnode *queue[MAXQ];
    int head = 0, tail = 0;
    if (root == NULL)
        return;
    queue[tail++] = root;
    while (head < tail) {
        int count = tail - head;
        int i;
        for (i = 0; i < count; i++) {
            struct lnode *t = queue[head++];
            if (i < count - 1)
                t->next = queue[head];
            else
                t->next = NULL;
            if (t->left != NULL)
                queue[tail++] = t->left;
            if (t->right != NULL)
                queue[tail++] = t->right;
        }
    }
}

int main(void)
{
    int a[7] = {20, 10, 30, 5, 15, 25, 35};
    struct lnode *t = build_perfect(a, 7, 0);

    link_next_brute(t);
    print_levels(t);
    free_ltree(t);
    return 0;
}
```

```text output-of="link_next_brute.c"
20 -> NULL
10 -> 30 -> NULL
5 -> 15 -> 25 -> 35 -> NULL
```

</details>

### The key observation {#lc116-idea}

Look at a level whose `next` pointers are already set. Starting from its leftmost node and following `next`, you visit every node of that level, so the finished pointers form a linked list through the level. That list replaces the queue.

Stand on a node `t` of such a level and link its two children. The left child points to the right child, because they share the parent: `t->left->next = t->right`. The right child points to the left child of the neighbour of `t`: `t->right->next = t->next->left`. This line reaches the cousin, and it is the answer to the difficulty above. If `t` is the last node of its level, `t->next` is `NULL`, the right child is also the last of the next level, and its `next` stays `NULL`.

The root level is a single node and needs no linking. After finishing a level, go down to its leftmost node, which is `level->left`, and repeat. The state is two pointers, `level` and `t`, so the extra space is constant.

The word perfect matters here. Every inner node has both children, so `t->left`, `t->right` and `t->next->left` all exist whenever `t` has children, and the leftmost node has a left child until the leaves are reached.

### The solution in C {#lc116-code}

The comment on the function says what each part does. The outer loop runs while `level` exists and has a left child, so the walk stops on the leaf level, where nothing is left to link. The inner loop moves `t` along the finished level through `next`. The first line in the loop links the siblings. The `if` guards the second line against the end of the level, and the second line links the cousins. The last statement of the outer loop descends.

```c id="lc116-core"
/* Links every node to its right neighbour on the
   same level; the last node of a level keeps NULL.
   Perfect tree only. No queue: the finished next
   pointers of a level are the path along it. */
void link_next(struct lnode *root)
{
    struct lnode *level = root;  /* leftmost node */
    struct lnode *t;
    while (level != NULL && level->left != NULL) {
        for (t = level; t != NULL; t = t->next) {
            t->left->next = t->right;
            if (t->next != NULL)
                t->right->next = t->next->left;
        }
        level = level->left;
    }
}
```

<details><summary>Full program</summary>

```c title="link_next.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef LNODE_DEFS
#define LNODE_DEFS

/* The usual node, plus a 4th pointer: next, the
   neighbour on the right of the same level. */
struct lnode {
    int key;
    struct lnode *left;
    struct lnode *right;
    struct lnode *next;
};

struct lnode *new_lnode(int key)
{
    struct lnode *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    n->next = NULL;
    return n;
}

/* A perfect tree from a level order list of 2^h - 1 keys:
   the children of a[i] are a[2i+1] and a[2i+2]. */
struct lnode *build_perfect(const int a[], int n, int i)
{
    struct lnode *t;
    if (i >= n)
        return NULL;
    t = new_lnode(a[i]);
    t->left = build_perfect(a, n, 2 * i + 1);
    t->right = build_perfect(a, n, 2 * i + 2);
    return t;
}

void free_ltree(struct lnode *t)
{
    if (t == NULL)
        return;
    free_ltree(t->left);
    free_ltree(t->right);
    free(t);
}

/* Prints every level as its next chain, top to bottom. */
void print_levels(const struct lnode *root)
{
    const struct lnode *level, *t;
    for (level = root; level != NULL; level = level->left) {
        for (t = level; t != NULL; t = t->next)
            printf("%d -> ", t->key);
        printf("NULL\n");
    }
}
#endif

/* Links every node to its right neighbour on the
   same level; the last node of a level keeps NULL.
   Perfect tree only. No queue: the finished next
   pointers of a level are the path along it. */
void link_next(struct lnode *root)
{
    struct lnode *level = root;  /* leftmost node */
    struct lnode *t;
    while (level != NULL && level->left != NULL) {
        for (t = level; t != NULL; t = t->next) {
            t->left->next = t->right;
            if (t->next != NULL)
                t->right->next = t->next->left;
        }
        level = level->left;
    }
}

int main(void)
{
    int a[7] = {20, 10, 30, 5, 15, 25, 35};
    struct lnode *t = build_perfect(a, 7, 0);

    link_next(t);
    print_levels(t);
    free_ltree(t);
    return 0;
}
```

</details>

```text id="lc116-out" output-of="link_next.c"
20 -> NULL
10 -> 30 -> NULL
5 -> 15 -> 25 -> 35 -> NULL
```

<SeeLink src="verify/see/link_next.c" output="lc116-out" label="Step through this in See" />

### Trace on our example {#lc116-trace}

The trace shows the walk on our tree. The walk starts with `level` at 20. The key 20 has the children 10 and 30, so the first line sets the `next` of 10 to 30. The key 20 has no `next`, so the guard fails and 30 keeps `NULL`. The walk then goes down to 10.

On the level of 10 the walk first stands on `t = 10`. It links 5 to 15, which are siblings. Because 10 has the neighbour 30, it also links 15 to 25, the left child of 30. This is the link that crosses between parents. Then `t` moves along `next` to 30, which links 25 to 35. The key 30 is the last of its level, so 35 keeps `NULL`. The walk goes down to 5. That node has no left child, so the outer loop ends. Three levels are linked and the printed chains match the expected answer.

<details><summary>Trace of the run</summary>

```text id="lc116-trace" output-of="link_next_trace.c"
level starting at 20
  t=20: left 10 -> next = right 30
  t=20: next is NULL, so right 30 keeps next = NULL
  down to 10
level starting at 10
  t=10: left 5 -> next = right 15
  t=10: right 15 -> next = 25, the left child of t->next 30
  t=30: left 25 -> next = right 35
  t=30: next is NULL, so right 35 keeps next = NULL
  down to 5
5 has no children, done
20 -> NULL
10 -> 30 -> NULL
5 -> 15 -> 25 -> 35 -> NULL
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc116-cost}

Each node of the tree is the `t` of the inner loop at most once, and only the inner nodes do any work. A perfect tree of height $h$ has $n = 2^h - 1$ nodes, and the example has 7 nodes with $h = 3$. The loop body takes a constant time, and each node gets its `next` set once. The time is $O(n)$. The extra space is the two pointers `level` and `t`, which is $O(1)$, where the queue version needs $O(n)$.

Edge cases follow from the loop condition.

- An empty tree: `level` is `NULL`, the loop does not run.
- A single node: it has no left child, the loop does not run, and its `next` stays `NULL`.
- A tree of three nodes links the two leaves through their common parent only.
- Equal keys cause no trouble, because the code works with pointers and never compares keys.

If the tree is not perfect, the three pointers `t->left`, `t->right` and `t->next->left` may be missing, and the code above would dereference `NULL`. The fix is to keep a pointer to the head and a pointer to the tail of the next level while walking the current one, and to append every child that exists. That version still needs constant space.

> [!NOTE] Interview corner
> **What to say aloud.** "Once a level is linked, its `next` pointers form a list through that level, so I walk it without a queue. For each node I set `left->next = right` and, if the node has a neighbour, `right->next = next->left`. Then I go down to the leftmost node. That is $O(n)$ time and $O(1)$ space."
>
> **Usual follow-ups.** A tree that is not perfect: use a dummy head and a tail pointer for the next level. A recursive version: link the children as above and recurse into both, which takes $O(h)$ stack space and is not constant. The version with a queue: the level order walk from the brute force. Why perfect matters: the three pointers used always exist.
>
> **Classic mistakes.** Reading `t->next->left` without testing `t->next`, which crashes at the end of every level. Linking only the siblings and forgetting the cousins. Descending with `level = level->left` when `level` is a leaf. Using a queue or a recursion and calling the solution constant in space.

<Quiz id="q4" />

## What the two walks share {#shared}

Both problems read a tree row by row. The first walks the rows with a queue and notes the last node of each row. The second needs no queue because the links it has already written serve as the row. In both, the time is $O(n)$ as every node is handled once, and the brute force pays an extra factor for walking the tree again for each level.

The choice between the tools follows the question. A question about rows of any tree calls for the queue with `count = tail - head`. A question about a perfect tree with a hard space limit can use the finished pointers of one row to build the next.
