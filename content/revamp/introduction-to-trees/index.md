---
title: "Trees and Binary Trees: Terminology, Properties and Representations"
slug: "introduction-to-trees"
date: "2024-09-25T15:46:54.231Z"
updated: "2026-12-14"
description: "A tree stores items in a hierarchy instead of a line. This chapter defines the vocabulary of trees, the kinds of binary trees and their counting rules with proofs, and the two ways to store a binary tree in C: linked nodes and an array with index arithmetic."
tags: [data-structures, trees, binary-trees, complete-binary-tree, tree-height, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 26
teaches: [tree-terminology, root-parent-child-sibling-leaf, height-depth-level, node-degree, subtree, binary-tree, full-binary-tree, complete-binary-tree, perfect-binary-tree, extended-binary-tree-external-nodes, binary-tree-max-nodes, binary-tree-min-height, leaves-equal-internal-plus-one, n-minus-1-edges, linked-representation, array-representation-index-math, trees-vs-arrays-and-lists]
mentions: [malloc, null-pointer, struct-padding-alignment, integer-division-truncation, linear-vs-tree-recursion, linked-list-vs-array, big-theta, bst-property, binary-heap, level-order, threaded-binary-tree, avl-invariant]
prerequisites: [introduction-to-linked-lists, recursion-in-c, performance-of-algorithms]
merged_from: [introduction-to-trees]
---

Arrays, linked lists, [stacks](/introduction-to-stacks) and [queues](/introduction-to-queues) all keep their items in a line: every item has at most one item before it and one after it. Many collections are not lines. A folder contains files and other folders, a company has a chief executive with managers below, and an arithmetic expression such as $(3 + 4) \times 2$ applies the multiplication to the result of the addition. A **tree** stores items in such a hierarchy, where every item except one sits below exactly one other item.

This chapter fixes the vocabulary that every later tree chapter uses, proves the counting rules that interview questions ask about, and builds binary trees in C in the two standard ways: as linked nodes and as an array.

**Prerequisites:** [linked lists](/introduction-to-linked-lists) for nodes joined by pointers, [recursion in C](/recursion-in-c) for functions that call themselves, and [the performance chapter](/performance-of-algorithms) for $\Theta$ notation.

## The vocabulary of trees {#terminology}

A tree is a set of **nodes** joined by **edges**. One node, the **root**, is drawn at the top. Every other node has exactly one node directly above it, its **parent**, and the edge joins the two. The nodes directly below a node are its **children**, and nodes with the same parent are **siblings**.

Figure 1 shows a tree with ten nodes named A to J. A is the root, and its children B, C and D are siblings. F is a child of B and the parent of I and J.

![A tree with root A. A has three children B, C and D. B has children E and F, F has children I and J, and D has children G and H. C, E, G, H, I and J are shaded as leaves. A dashed box surrounds B, E, F, I and J and is labelled "subtree rooted at B". Labels on the left give the depth of each row, from depth 0 for A to depth 3 for I and J.](figures/terminology.svg)

*Figure 1. A tree with ten nodes. Shaded nodes are leaves; the dashed box is the subtree rooted at B.*

The remaining terms describe positions in the tree.

- A **leaf** is a node with no children: C, E, G, H, I and J. A node with at least one child is an **internal node**: A, B, D and F.
- The **degree** of a node is its number of children. A has degree 3, B has degree 2, and every leaf has degree 0. The degree of a tree is the largest degree of any of its nodes, so this tree has degree 3.
- A **path** is a sequence of nodes in which each node is joined to the next by an edge. Its **length** is its number of edges. The path from A to I is A, B, F, I, of length 3.
- The **ancestors** of a node are the nodes on the path from the root down to it, the node itself excluded: the ancestors of I are F, B and A. Conversely, I is a **descendant** of each of them.
- The **subtree rooted at** a node consists of that node and all of its descendants. The subtree rooted at B has the five nodes B, E, F, I and J.

The idea of a subtree gives a short recursive definition. A tree is a root together with zero or more subtrees, each of them a tree, with no node shared between them. Removing A from Figure 1 leaves three trees, rooted at B, C and D. This definition is why most tree algorithms are recursive: a function handles the root and calls itself on each subtree.

Each node has exactly one path from the root, because walking upwards from a node through its parents can go only one way. A file system without links is such a tree: every file has a single absolute path, such as `/home/ana/notes.txt`, and the operating system finds the file by following that path one directory at a time. [Directories and links](/directories-links-and-file-protection) shows what happens to that guarantee when links are added.

## Height, depth and level {#height-depth}

Two numbers describe how far a node is from the top and from the bottom of the tree.

> [!DEFINITION] Depth, level and height
>
> The **depth** of a node is the number of edges on the path from the root to it. The root has depth 0. All the nodes with the same depth form a **level**, numbered like the depth.
>
> The **height** of a node is the number of nodes on the longest downward path from it to a leaf, so a leaf has height 1. The height of a tree is the height of its root, and the empty tree has height 0.

In Figure 1, I and J have depth 3, and the height of the tree is 4, because the longest path from the root, A, B, F, I, has four nodes. The height of B is 3 and the height of D is 2. The two numbers count different things: depth counts edges and height counts nodes, so in a tree of height $h$ the deepest nodes have depth $h - 1$, as I and J do here.

This series counts height in nodes, as Strux does and as LeetCode's "maximum depth" problem does. Many textbooks count edges instead. Under the edges convention a leaf has height 0 and the empty tree has height $-1$, so every height is one less than in this series, and every formula with a height changes accordingly. The formulas in this chapter are given in both forms where it matters. Some books also number the levels from 1 at the root, and their formulas shift by one in the same way, so check the convention before you use a formula from another source.

Figure 2 shows the binary tree used for the height program: every node is labelled with its height, and the rows with their depth.

![The binary tree of the height program, with root 8. Each node is labelled with its height in nodes: the root has height 4 and every leaf has height 1. The thick path from the root through 3 and 6 down to 4 has four nodes. Labels on the left give the depth of each row, from 0 to 3.](figures/height-depth.svg)

*Figure 2. Heights counted in nodes. The thick path is a longest path from the root: four nodes, three edges.*

### Height in C {#height-code}

The definition turns into code directly. A node's height is 1 more than the height of its taller subtree, and the empty subtree answers 0.

```c id="build"
struct node {
    int key;
    struct node *left;
    struct node *right;
};

// keys[] lists the tree level by level: the children of
// position i are at 2i + 1 and 2i + 2, and -1 means no node
struct node *build(const int keys[], int n, int i)
{
    if (i >= n || keys[i] == -1)
        return NULL;
    struct node *t = malloc(sizeof *t);
    if (t == NULL)
        exit(1);
    t->key = keys[i];
    t->left = build(keys, n, 2 * i + 1);
    t->right = build(keys, n, 2 * i + 2);
    return t;
}
```

`build` makes the tree from a list of its keys read level by level, left to right, with $-1$ where a node is missing. The tree of Figure 2 is the list 8, 3, 10, 1, 6, $-1$, 14, $-1$, $-1$, 4, 7, read one row at a time: 8; then 3 and 10; then 1, 6, $-1$ and 14, where the $-1$ is the missing left child of 10; then $-1$, $-1$, 4 and 7, which are the two empty children of the leaf 1 followed by the two children of 6. The list ends at the last node, so the empty places after 7 are left out. The positions $2i + 1$ and $2i + 2$ are explained in [the section on arrays](#array).

```c id="height"
// height in nodes: empty tree 0, a single node 1
int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int lh = height(t->left);
    int rh = height(t->right);
    return (lh > rh ? lh : rh) + 1;
}
```

On the tree of Figure 2 the function returns 4. It makes one call for each of the 8 nodes and one for each of the 9 empty subtrees, 17 calls in all, so it runs in $\Theta(n)$ time on a tree of $n$ nodes. The recursion is as deep as the tree is high, which matters for the chains of the [section on minimum height](#min-height).

<StruxReplay input="verify/strux/tree-height-uneven.json" label="Watch the height of this tree computed in Strux" />

<Quiz id="q1" />

## Binary trees {#binary-trees}

A **binary tree** is either empty, or a root with two binary trees below it, called its **left subtree** and **right subtree**. Each node therefore has at most two children, and each child is either a left child or a right child.

The left-right distinction is part of the definition. A root with a single child on its left and a root with a single child on its right are two different binary trees, although as general trees they are the same. The empty tree is also a binary tree, which a general tree in the sense of Figure 1 is not. Binary trees are the most used trees in programs, because two links per node are easy to store and a yes-or-no decision at every node selects one of the two subtrees.

> [!DEEPER] Going deeper: how many binary trees have n nodes?
>
> Let $C_n$ be the number of shapes of binary trees with $n$ nodes. The empty tree gives $C_0 = 1$. A tree with $n \ge 1$ nodes has a root and splits the other $n - 1$ nodes into a left subtree with $i$ nodes and a right subtree with $n - 1 - i$, so
>
> $$
> C_n = \sum_{i=0}^{n-1} C_i \, C_{n-1-i}.
> $$
>
> This gives $C_1 = 1$, $C_2 = 2$, $C_3 = 5$ and $C_4 = 14$, the Catalan numbers, with the closed form
>
> $$
> C_n = \frac{1}{n+1}\binom{2n}{n}.
> $$
>
> Three nodes make five shapes: two chains that bend at the middle node, two straight chains, and the root with two children. LeetCode 96, Unique Binary Search Trees, asks for the same number: each shape holds the keys 1 to $n$ as a [search tree](/binary-search-trees) in exactly one way.

### Full, complete, perfect and extended binary trees {#kinds}

Four kinds of binary trees have names, and the names are often confused. Figure 3 draws one example of each.

![Four binary trees in a two by two grid. Top left, full: a root whose left child is a leaf and whose right child has two leaf children. Top right, complete: a root with two children, and a single node as the left child of the left child. Bottom left, perfect: three full levels with seven nodes. Bottom right, extended: a tree whose four original nodes are circles and whose five empty places are drawn as small squares, so that every circle has exactly two children.](figures/kinds.svg)

*Figure 3. The four named kinds, one example of each. Squares are external nodes.*

> [!DEFINITION] Full, complete, perfect
>
> - A binary tree is **full** if every node has 0 or 2 children. Some books call such a tree *strict* or *proper*.
> - A binary tree of height $h$ is **complete** if every level except possibly the last is filled, and the nodes of the last level sit as far left as possible.
> - A binary tree is **perfect** if every internal node has two children and every leaf has the same depth. A perfect tree of height $h$ has all $h$ levels filled.

The names vary between books: some use *full* for what this chapter calls perfect, and some, including CLRS, use *complete* for perfect, so check the definition before you use a result from another source.

The three conditions are independent in the following sense.

- A full tree need not be complete. In the top left of Figure 3, the leaves sit at depths 1 and 2, and the last level has its two nodes at the right end of the level.
- A complete tree need not be full. In the top right, the left child of the root has a single child.
- A tree can be full and complete without being perfect. The root with two children, whose left child again has two children, is both, with five nodes. Its leaves have different depths, so it is not perfect.
- A perfect tree is always full and complete.

Complete trees matter because they are the shape that fits in an array without gaps, as [the array section](#array) shows; [heaps](/heaps-priority-queues-and-heapsort#array) keep their trees complete for that reason.

**Extended binary trees.** An extended binary tree is made from any binary tree by drawing every empty subtree as a special node, called an **external node** and drawn as a square. The original nodes are then the **internal nodes**. In the bottom right of Figure 3 the original tree has four nodes and five empty places, so the extended tree has four internal and five external nodes.

In the extended tree every internal node has exactly two children, and every external node has none. The extended tree is therefore always full, but the original tree need not be: in Figure 3 the left child of the root had only one child. The external nodes are not data, so an extended tree is a way to draw and count the empty places of a tree. Search trees use it to analyse unsuccessful searches, which end at an external node. Some books call an extended binary tree a 2-tree and use "strictly binary" for full trees, which is a different thing: a full tree's leaves are real nodes holding data.

<Quiz id="q2" />

## Counting nodes, edges and leaves {#properties}

Four counting rules about trees appear in proofs, in cost estimates and in interview questions. Each has a short proof.

### n nodes, n − 1 edges {#edges}

> [!THEOREM] Edges of a tree
>
> Every tree with $n \ge 1$ nodes has exactly $n - 1$ edges.

Every node except the root has exactly one edge to its parent, and every edge joins a node to its parent. So the edges and the non-root nodes can be paired off one to one, and there are $n - 1$ of each. The tree of Figure 1 has 10 nodes and 9 edges. The rule holds for every tree, binary or not, and it is the reason why removing any edge splits a tree into two pieces. [Graphs](/introduction-to-graphs#trees) use it the other way round: a connected graph with $n$ vertices and $n - 1$ edges has no cycle.

### How many nodes fit in height h {#max-nodes}

Level 0 holds the root alone. Each node of a level has at most two children on the next level, so each level holds at most twice as many nodes as the one above it.

> [!THEOREM] Nodes per level and per height
>
> A binary tree has at most $2^d$ nodes at depth $d$, and a binary tree of height $h$ has at most $2^h - 1$ nodes.

The first statement follows by induction on $d$: depth 0 has $1 = 2^0$ node, and if depth $d$ has at most $2^d$ nodes, depth $d + 1$ has at most $2 \cdot 2^d = 2^{d+1}$. A tree of height $h$ has depths 0 to $h - 1$, so it has at most

$$
1 + 2 + 4 + \dots + 2^{h-1} = 2^h - 1
$$

nodes. Equality holds exactly for the perfect tree, which fills every level: a perfect tree of height 3 has 7 nodes and one of height 4 has 15. Under the edges convention, where the same tree has height $h - 1$, the bound reads $2^{h+1} - 1$ for a tree of height $h$.

A binary tree of height $h \ge 1$ has at most $2^{h-1}$ leaves, as many as the last level of a perfect tree holds; the proof uses the leaf rule of the [leaves section](#leaves) below. A chain of $h$ nodes has a single leaf, the fewest possible.

<Quiz id="q3" />

### The smallest possible height {#min-height}

The bound turns round into a lower bound on the height. A tree with $n$ nodes and height $h$ satisfies $n \le 2^h - 1$, so $2^h \ge n + 1$ and $h \ge \log_2(n+1)$. Heights are whole numbers, which gives the following theorem.

> [!THEOREM] Minimum height
>
> A binary tree with $n$ nodes has height at least $\lceil \log_2(n+1) \rceil$, and a complete tree with $n$ nodes has exactly this height.

The ceiling matters. Seven nodes fit in height 3, because $\log_2 8 = 3$. Eight nodes need height 4, because $\log_2 9 \approx 3.17$, and 20 nodes need height 5, because $\log_2 21 \approx 4.39$. A million nodes need height 20. Under the edges convention the minimum height is $\lceil \log_2(n+1) \rceil - 1$. Both forms are often written with a floor instead, since $\lceil \log_2(n+1) \rceil = \lfloor \log_2 n \rfloor + 1$ for every $n \ge 1$: when $2^k \le n < 2^{k+1}$, both sides equal $k + 1$.

At the other extreme, a tree in which every node has one child is a chain, and its height is $n$. The height of a binary tree with $n$ nodes therefore lies between about $\log_2 n$ and $n$. That range is the main theme of the search-tree chapters: an operation that walks one path from the root costs the height, so a search in a [binary search tree](/binary-search-trees) is fast only when the tree stays short, which [AVL trees](/avl-trees) guarantee by rebalancing.

<Quiz id="q4" />

### Leaves and nodes with two children {#leaves}

Write $n_0$, $n_1$ and $n_2$ for the numbers of nodes with 0, 1 and 2 children. The tree of Figure 4 has three leaves (3, 6 and 20), two nodes with one child (7 and 15) and two nodes with two children (10 and 5). The leaves outnumber the two-child nodes by exactly one, and that is no accident.

![The binary tree with root 10 used for counting. Leaves are shaded green, nodes with one child amber and nodes with two children blue. Every empty child link is drawn as a short dashed stub ending in a small square. A legend gives the counts: 3 leaves, 2 nodes with one child, 2 nodes with two children and 8 empty links.](figures/degrees.svg)

*Figure 4. Nodes coloured by their number of children. The dashed stubs are the empty child links.*

> [!THEOREM] Leaves and two-child nodes
>
> In every nonempty binary tree, $n_0 = n_2 + 1$.

The proof counts the edges in two ways. Every node is counted once by its number of children, so $n = n_0 + n_1 + n_2$, and the tree has $n - 1$ edges. Every edge also leads from a parent to a child, a one-child node starts one edge and a two-child node starts two, so

$$
n - 1 = n_1 + 2 n_2 .
$$

Subtracting this from $n = n_0 + n_1 + n_2$ gives $1 = n_0 - n_2$. In Figure 4, $n = 7$, the edges number $2 + 2 \cdot 2 = 6$, and $3 = 2 + 1$.

The nodes with one child do not appear in the result at all, which gives three useful special cases.

- In a **full** tree $n_1 = 0$, so the number of leaves is the number of internal nodes plus one. A full tree with $i$ internal nodes has $2i + 1$ nodes, always an odd number.
- In an **extended** tree the external nodes are the leaves and every internal node has two children, so a tree with $n$ nodes has $n + 1$ external nodes.
- Each of the $n$ nodes has two child links and $n - 1$ of them are edges, so $n + 1$ links are empty. Figure 4 shows 8 empty links for 7 nodes; these are exactly the squares of the extended tree.

Counting the three kinds of nodes is one recursive walk:

```c id="degrees"
// count[k] += number of nodes with exactly k children
void degrees(const struct node *t, int count[3])
{
    if (t == NULL)
        return;
    int k = (t->left != NULL) + (t->right != NULL);
    count[k]++;
    degrees(t->left, count);
    degrees(t->right, count);
}
```

A comparison such as `t->left != NULL` has the value 1 or 0 in C, so `k` is the number of children. For the tree of Figure 4 the program prints 3 leaves, 2 nodes with one child and 2 with two, and for the tree of Figure 2 it prints 4, 1 and 3, again one leaf more than two-child nodes.

<StruxReplay input="verify/strux/tree-leaves.json" label="Watch the leaves of this tree counted in Strux" />

> [!STRUX] Practice in Strux
> - [Height](strux:topic/bt-height) has a preset with a chain to the left; predict the height and the number of calls before you play it.
> - [Size (count the nodes)](strux:topic/bt-size) adds 1 for each node on the way back up; try the chain to the right and the full tree.
> - [Count the leaves](strux:topic/bt-leaves) has a zigzag chain among its presets; check $n_0 = n_2 + 1$ on each nonempty preset.

<Quiz id="q5" />

## The linked representation {#linked}

The `struct node` of the height program is the **linked representation**: every node is a separate block from [`malloc`](/dynamic-memory-in-c) with a key and two pointers, and `NULL` stands for an empty subtree. The tree is reached through a pointer to its root, and an empty tree is a `NULL` root.

The representation suits every shape of binary tree, and a node can be added or removed by changing a pointer or two, as in a [linked list](/introduction-to-linked-lists). Its costs are in memory and in movement.

- **Memory.** On a typical 64-bit machine a node with an `int` key takes 24 bytes: 4 for the key, 4 bytes of [padding](/you-need-structures) to align the pointers, and 8 for each pointer. Two thirds of the node are links, and by the counting rule above, $n + 1$ of the $2n$ links in the tree are `NULL`. [Threaded trees](/binary-tree-traversals#threaded) put those empty links to use.
- **Movement.** A node knows its children and not its parent. Going up requires a stack of the nodes on the way down, which recursion keeps for free, or an extra `parent` pointer in every node, which costs 8 more bytes per node and one more pointer to update on every change. [Red-black trees](/red-black-trees#rotations) keep parent pointers for this reason.

**General trees.** A node of the tree in Figure 1 may have any number of children. Two layouts are common. A node can hold an array or a list of pointers to its children, as a directory holds its entries. Or each node keeps two pointers, to its **first child** and to its **next sibling**. In Figure 1, A's first child is B, B's next sibling is C and C's is D, and B's first child is E. Drawn with the first-child pointer to the left and the next-sibling pointer to the right, every general tree becomes a binary tree, so all the code for binary trees applies to it.

<details><summary>Full program</summary>

```c title="trees.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    struct node *left;
    struct node *right;
};

// keys[] lists the tree level by level: the children of
// position i are at 2i + 1 and 2i + 2, and -1 means no node
struct node *build(const int keys[], int n, int i)
{
    if (i >= n || keys[i] == -1)
        return NULL;
    struct node *t = malloc(sizeof *t);
    if (t == NULL)
        exit(1);
    t->key = keys[i];
    t->left = build(keys, n, 2 * i + 1);
    t->right = build(keys, n, 2 * i + 2);
    return t;
}

// height in nodes: empty tree 0, a single node 1
int height(const struct node *t)
{
    if (t == NULL)
        return 0;
    int lh = height(t->left);
    int rh = height(t->right);
    return (lh > rh ? lh : rh) + 1;
}

// print every key with its depth (the root has depth 0)
void depths(const struct node *t, int d)
{
    if (t == NULL)
        return;
    printf(" %d:%d", t->key, d);
    depths(t->left, d + 1);
    depths(t->right, d + 1);
}

// count[k] += number of nodes with exactly k children
void degrees(const struct node *t, int count[3])
{
    if (t == NULL)
        return;
    int k = (t->left != NULL) + (t->right != NULL);
    count[k]++;
    degrees(t->left, count);
    degrees(t->right, count);
}

void destroy(struct node *t)
{
    if (t == NULL)
        return;
    destroy(t->left);
    destroy(t->right);
    free(t);
}

void report(const char *name, const int keys[], int n)
{
    struct node *t = build(keys, n, 0);
    int c[3] = {0, 0, 0};
    degrees(t, c);
    int size = c[0] + c[1] + c[2];
    printf("%s: height %d, %d nodes\n", name, height(t), size);
    printf("  depths:");
    depths(t, 0);
    printf("\n  leaves %d, one child %d, two children %d\n",
           c[0], c[1], c[2]);
    printf("  edges %d, NULL links %d\n",
           c[1] + 2 * c[2], 2 * size - (c[1] + 2 * c[2]));
    destroy(t);
}

int main(void)
{
    int uneven[] = {8, 3, 10, 1, 6, -1, 14, -1, -1, 4, 7};
    int second[] = {10, 5, 15, 3, 7, -1, 20, -1, -1, 6};
    report("figure 2", uneven, 11);
    report("figure 4", second, 10);
    printf("one node takes %zu bytes\n", sizeof(struct node));
    return 0;
}
```

It prints, for each tree, the height, the depth of every key in the order the recursion meets them, the three counts and the empty links:

```text output-of="trees.c"
figure 2: height 4, 8 nodes
  depths: 8:0 3:1 1:2 6:2 4:3 7:3 10:1 14:2
  leaves 4, one child 1, two children 3
  edges 7, NULL links 9
figure 4: height 4, 7 nodes
  depths: 10:0 5:1 3:2 7:2 6:3 15:1 20:2
  leaves 3, one child 2, two children 2
  edges 6, NULL links 8
one node takes 24 bytes
```

</details>

## The array representation {#array}

A binary tree can also be stored without any pointers. Number the positions of a tree level by level and left to right, starting with 0 at the root: the root's children get positions 1 and 2, their children 3 to 6, and so on. Put the key of the node at position $i$ into `a[i]`.

> [!THEOREM] Index arithmetic
>
> With positions numbered from 0, the node at position $i$ has its left child at $2i + 1$, its right child at $2i + 2$, and, for $i > 0$, its parent at $\lfloor (i - 1)/2 \rfloor$.

The reason is a count. Levels 0 to $d - 1$ hold $2^d - 1$ positions, so the node at place $p$ of level $d$, counting from 0 at the left, has position $i = 2^d - 1 + p$. Its left child sits at place $2p$ of level $d + 1$, which is position

$$
\begin{aligned}
2^{d+1} - 1 + 2p &= 2(2^d - 1 + p) + 1\\
&= 2i + 1.
\end{aligned}
$$

The right child is the next position, $2i + 2$. Both children give the parent back: $\lfloor 2i/2 \rfloor = i$ and $\lfloor (2i + 1)/2 \rfloor = i$. For example, the parent of position 9 is $\lfloor 8/2 \rfloor = 4$. Books that number from 1 at the root use $2i$, $2i + 1$ and $\lfloor i/2 \rfloor$ instead, the same rules shifted by one.

### A gap in the array {#array-gap}

Take the tree with root 1, children 2 and 3, where 2 has children 4 and 5 and 3 has only a right child, 6. The root 1 goes to index 0, its children 2 and 3 to indices 1 and 2, and 4 and 5 to indices 3 and 4. The key 6 is the right child of index 2, so it goes to $2 \cdot 2 + 2 = 6$. Index 5, the left child of 3, stays empty. The tree needs seven slots for six nodes, and the slot it does not use is a gap. The tree is not complete, because the last level has a hole before 6.

![Top: the tree with root 1, each node labelled with its array index; the missing left child of 3 is an empty dashed circle at index 5, and 6 sits at index 6. Bottom: the array of seven cells, with the cell at index 5 empty. Two arrows below the array climb from index 6 to index 2 and from index 2 to index 0.](figures/array.svg)

*Figure 5. The tree in an array. Index 5 is the gap left by the missing left child of 3; the arrows climb from 6 to the root.*

The two functions below store a linked tree in an array and climb from any index to the root by arithmetic alone. Slots that hold no node keep the value $-1$.

```c id="to-array"
// store the tree in a[]: the node at index i keeps its
// children at 2i + 1 and 2i + 2, so no pointers are needed
void to_array(const struct node *t, int i, int a[])
{
    if (t == NULL)
        return;
    a[i] = t->key;
    to_array(t->left, 2 * i + 1, a);
    to_array(t->right, 2 * i + 2, a);
}

// climb from index i to the root: the parent of i is (i - 1) / 2
void path_up(const int a[], int i)
{
    while (i > 0) {
        printf("%d ", a[i]);
        i = (i - 1) / 2;
    }
    printf("%d\n", a[0]);
}
```

For the tree of Figure 5 the array is 1 2 3 4 5 $-1$ 6, and `path_up(a, 6)` prints 6 3 1. The loop tests `i > 0` before it divides, and the test is needed in C: integer division truncates towards zero, so `(0 - 1) / 2` is 0 and the root would look like its own parent. In Python, `(0 - 1) // 2` rounds down to $-1$ instead.

<StruxReplay input="verify/strux/tree-array-gap.json" label="Watch this tree stored in an array in Strux" />

**How much space.** The array needs as many slots as the largest position plus one. For a complete tree the positions are exactly 0 to $n - 1$, so the array has no gaps at all; this is the precise sense of "as far left as possible" in the definition. A tree is complete exactly when its $n$ nodes occupy positions 0 to $n - 1$.

Every other shape wastes slots, and a chain that always turns right wastes the most. A chain of four nodes, each the right child of the one before, occupies positions 0, 2, 6 and 14, so it needs 15 slots for 4 nodes. A right chain of $h$ nodes needs $2^h - 1$ slots, as many as a perfect tree of height $h$, which is $2^{20} - 1$, more than a million, for a chain of 20.

<details><summary>Full program</summary>

```c title="tree_array.c"
#include <stdio.h>
#include <stdlib.h>

#define SLOTS 15

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key, struct node *l, struct node *r)
{
    struct node *t = malloc(sizeof *t);
    if (t == NULL)
        exit(1);
    t->key = key;
    t->left = l;
    t->right = r;
    return t;
}

// store the tree in a[]: the node at index i keeps its
// children at 2i + 1 and 2i + 2, so no pointers are needed
void to_array(const struct node *t, int i, int a[])
{
    if (t == NULL)
        return;
    a[i] = t->key;
    to_array(t->left, 2 * i + 1, a);
    to_array(t->right, 2 * i + 2, a);
}

// climb from index i to the root: the parent of i is (i - 1) / 2
void path_up(const int a[], int i)
{
    while (i > 0) {
        printf("%d ", a[i]);
        i = (i - 1) / 2;
    }
    printf("%d\n", a[0]);
}

void destroy(struct node *t)
{
    if (t == NULL)
        return;
    destroy(t->left);
    destroy(t->right);
    free(t);
}

// fill SLOTS slots with -1, store t, print the first n slots
void show(const char *name, const struct node *t, int a[], int n)
{
    for (int i = 0; i < SLOTS; i++)
        a[i] = -1;
    to_array(t, 0, a);
    printf("%s:", name);
    for (int i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void)
{
    int a[SLOTS];
    // 1 with children 2 and 3; 2 has 4 and 5; 3 has only a right child, 6
    struct node *t = new_node(1,
        new_node(2, new_node(4, NULL, NULL), new_node(5, NULL, NULL)),
        new_node(3, NULL, new_node(6, NULL, NULL)));
    show("gap tree", t, a, 7);
    printf("climb from index 6: ");
    path_up(a, 6);
    destroy(t);

    // a chain of 4 nodes, each the right child of the one before
    struct node *c = new_node(1, NULL, new_node(2, NULL,
        new_node(3, NULL, new_node(4, NULL, NULL))));
    show("right chain", c, a, SLOTS);
    destroy(c);

    int i = 0;
    printf("in C, (i - 1) / 2 for i = 0 gives %d\n", (i - 1) / 2);
    return 0;
}
```

```text output-of="tree_array.c"
gap tree: 1 2 3 4 5 -1 6
climb from index 6: 6 3 1
right chain: 1 -1 2 -1 -1 -1 3 -1 -1 -1 -1 -1 -1 -1 4
in C, (i - 1) / 2 for i = 0 gives 0
```

</details>

The array form is the right choice when the tree is complete and keeps that shape: the links cost nothing, the nodes sit next to each other in memory, and a parent is one subtraction and one division away. A binary heap is exactly such a tree, and [its chapter](/heaps-priority-queues-and-heapsort#array) builds a priority queue on this index arithmetic. For trees whose shape changes freely, such as search trees, the linked form is the usual choice.

> [!STRUX] Practice in Strux
> - [A tree in an array](strux:topic/bt-array) fills the array from a tree of your choice and climbs back up; try its preset with a chain to the right and count the gaps before you play it.
> - [Level order](strux:topic/bt-levelorder) visits the nodes in increasing order of their array positions; compare its output with the array of the same tree, gaps left out.

<Quiz id="q6" />

<Quiz id="q7" />

## Trees, arrays and lists {#trees-vs}

A tree is the natural structure when the data is a hierarchy: directories in a file system, the [multi-level page tables](/page-table-structures-and-sharing) of a virtual memory system, the questions of a [decision tree](/from-branches-to-forests-decision-trees-and-random-forests-in-python), or the parse tree a compiler builds for an expression. For data without a hierarchy, the reason to use a tree is speed, and the speed depends on two conditions that a plain binary tree does not meet.

The table compares the worst-case costs for $n$ keys. "Search tree, balanced" is a binary search tree whose height stays near $\log_2 n$, as the [AVL trees](/avl-trees) chapter arranges.

| Operation | Unsorted array | Sorted array | Linked list | Search tree, balanced |
|:--|:--|:--|:--|:--|
| find a key | $\Theta(n)$ | $\Theta(\log n)$ | $\Theta(n)$ | $\Theta(\log n)$ |
| insert a key | $\Theta(1)$ amortized at the end | $\Theta(n)$ | $\Theta(1)$ at the head | $\Theta(\log n)$ |
| delete a found key | $\Theta(1)$ by swapping in the last | $\Theta(n)$ | $\Theta(1)$ | $\Theta(\log n)$ |
| element at index $k$ | $\Theta(1)$ | $\Theta(1)$ | $\Theta(k)$ | $\Theta(\log n)$ with subtree sizes |
| keys in sorted order | sort first | $\Theta(n)$ | sort first | $\Theta(n)$ |

Two points are easy to get wrong.

- A binary tree whose keys are placed without an ordering rule gives no fast search: finding a key means visiting every node, $\Theta(n)$, as in a list. The logarithm comes from the [search-tree property](/binary-search-trees#bst-property), which sends every search down a single path.
- A search tree is fast only while its height stays near $\log_2 n$. Inserting [sorted keys](/binary-search-trees#sorted-input) into a plain binary search tree builds a chain of height $n$, and every operation then costs $\Theta(n)$, like a linked list with extra pointers.

A balanced search tree is the only column in which every operation is cheap. Each structure in the table is the right choice for some workload; the tree is the one to use when keys are inserted, deleted and searched in any mix and must stay in order.

## Classic interview questions {#interview}

The counting rules of this chapter answer several classic interview questions directly, and two more need a short program.

**Maximum depth (LeetCode 104).** The problem defines the maximum depth as the number of nodes on the longest path from the root down to a leaf, which is the height in this series' convention, and the `height` function above is the whole answer.

**How many leaves can a binary tree of height h have?** At least 1 (a chain) and at most $2^{h-1}$ (a perfect tree, whose last level is full): with $n_0 = n_2 + 1$, the node count is at least $n_0 + n_2 = 2n_0 - 1$, and it is at most $2^h - 1$, so $n_0 \le 2^{h-1}$.

**Prove that a full binary tree has one more leaf than internal nodes.** This is the theorem of the [leaves section](#leaves) with $n_1 = 0$; the proof counts the edges once as $n - 1$ and once as two per internal node.

**Check completeness of a binary tree (LeetCode 958).** The [array section](#array) gives a test: a tree with $n$ nodes is complete exactly when every node's array position is less than $n$. Count the nodes, then walk the tree with the positions.

```c id="is-complete"
int size(const struct node *t)
{
    return t == NULL ? 0 : size(t->left) + 1 + size(t->right);
}

// complete exactly when every node's array index is below n
bool fits(const struct node *t, int i, int n)
{
    if (t == NULL)
        return true;
    if (i >= n)
        return false;
    return fits(t->left, 2 * i + 1, n) && fits(t->right, 2 * i + 2, n);
}

bool is_complete(const struct node *t)
{
    return fits(t, 0, size(t));
}
```

On the tree of Figure 5, which has six nodes, the key 6 sits at position 6, so the test fails. The walk stops at the first position that is too large, so the positions never grow past $2n$ and cannot overflow an `int`, even on a long chain. The usual alternative is a [level-order walk](/binary-tree-traversals#level-order) with a queue that fails if a node appears after the first empty place.

**Count the nodes of a complete tree in less than linear time (LeetCode 222).** Counting every node costs $\Theta(n)$. A complete tree allows less, because some of its subtrees are perfect, and a perfect tree of height $h$ has $2^h - 1$ nodes without any counting.

```c id="count-complete"
// nodes of a complete tree; *calls counts the calls made
int count_complete(const struct node *t, int *calls)
{
    ++*calls;
    if (t == NULL)
        return 0;
    int hl = 0, hr = 0;
    for (const struct node *p = t; p != NULL; p = p->left)
        hl++;
    for (const struct node *p = t; p != NULL; p = p->right)
        hr++;
    if (hl == hr)               // perfect: 2^h - 1 nodes
        return (1 << hl) - 1;
    return 1 + count_complete(t->left, calls)
             + count_complete(t->right, calls);
}
```

Problem: explain why `count_complete` takes $O(\log^2 n)$ time on a complete tree with $n$ nodes, and why the bound cannot be improved.

> [!SOLUTION] Show solution
>
> 1. The two loops walk the leftmost and the rightmost path of the subtree. In a complete tree these paths have the subtree's height or one less, so each call costs $O(\log n)$ before it recurses.
> 2. If the two lengths are equal, every level of the subtree is filled, the subtree is perfect, and the call returns $2^h - 1$ without recursing.
> 3. Otherwise the last level of the subtree ends somewhere in the middle. At most one of its two subtrees contains that end, and the other one is perfect, so its call returns after the two loops.
> 4. Each level of the tree therefore has at most two calls, of which at most one recurses. With height $\lceil \log_2(n+1) \rceil$ there are $O(\log n)$ calls, each costing $O(\log n)$, which gives $O(\log^2 n)$.
> 5. When $n$ is a power of 2, the last level holds a single node, every level above it has a call that recurses into its left subtree, and the loops take $\Theta(\log^2 n)$ steps in total, so $O(\log^2 n)$ is tight. When $n = 2^k - 1$ the tree is perfect, and the first call returns after $\Theta(\log n)$ steps.

<details><summary>Full program</summary>

```c title="complete.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int key;
    struct node *left;
    struct node *right;
};

// a tree with the keys 0 .. n-1 in level order and no gaps
struct node *build_complete(int i, int n)
{
    if (i >= n)
        return NULL;
    struct node *t = malloc(sizeof *t);
    if (t == NULL)
        exit(1);
    t->key = i;
    t->left = build_complete(2 * i + 1, n);
    t->right = build_complete(2 * i + 2, n);
    return t;
}

int size(const struct node *t)
{
    return t == NULL ? 0 : size(t->left) + 1 + size(t->right);
}

// complete exactly when every node's array index is below n
bool fits(const struct node *t, int i, int n)
{
    if (t == NULL)
        return true;
    if (i >= n)
        return false;
    return fits(t->left, 2 * i + 1, n) && fits(t->right, 2 * i + 2, n);
}

bool is_complete(const struct node *t)
{
    return fits(t, 0, size(t));
}

// nodes of a complete tree; *calls counts the calls made
int count_complete(const struct node *t, int *calls)
{
    ++*calls;
    if (t == NULL)
        return 0;
    int hl = 0, hr = 0;
    for (const struct node *p = t; p != NULL; p = p->left)
        hl++;
    for (const struct node *p = t; p != NULL; p = p->right)
        hr++;
    if (hl == hr)               // perfect: 2^h - 1 nodes
        return (1 << hl) - 1;
    return 1 + count_complete(t->left, calls)
             + count_complete(t->right, calls);
}

void destroy(struct node *t)
{
    if (t == NULL)
        return;
    destroy(t->left);
    destroy(t->right);
    free(t);
}

int main(void)
{
    int sizes[] = {10, 1000000};
    for (int k = 0; k < 2; k++) {
        struct node *t = build_complete(0, sizes[k]);
        int calls = 0;
        int n = count_complete(t, &calls);
        printf("%d nodes, complete: %s, counted in %d calls\n",
               n, is_complete(t) ? "yes" : "no", calls);
        destroy(t);
    }
    // the gap tree: 0 with children 1 and 2; 1 has 3 and 4; 2 has only a right child
    struct node *g = build_complete(0, 5);
    struct node *six = malloc(sizeof *six);
    if (six == NULL)
        exit(1);
    *six = (struct node){6, NULL, NULL};
    g->right->right = six;
    printf("gap tree, complete: %s\n", is_complete(g) ? "yes" : "no");
    destroy(g);
    return 0;
}
```

The program builds complete trees of 10 and of a million nodes and then the tree of Figure 5, with other keys:

```text output-of="complete.c"
10 nodes, complete: yes, counted in 7 calls
1000000 nodes, complete: yes, counted in 39 calls
gap tree, complete: no
```

</details>

For a million nodes, `count_complete` finishes in 39 calls where a full count would visit every node.

<Quiz id="q8" />

The next chapter, [binary tree traversals](/binary-tree-traversals), visits every node of a binary tree in the four standard orders. One of them, level order, is the order of the array positions of this chapter. Two others already appeared here without a name: `degrees` handles a node before its subtrees, which is pre-order, and `height` combines the answers of both subtrees after they return, which is post-order.
