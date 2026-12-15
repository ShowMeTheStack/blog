---
title: "B-Trees and B+ Trees: Balanced Multiway Search Trees for Disks"
slug: "b-trees"
date: "2026-12-14"
updated: "2026-12-14"
description: "A B-tree keeps many sorted keys in each node, so that one node fills one disk block and a search over a billion keys reads only a handful of blocks. This chapter builds B-tree search, insertion and deletion in C, proves the height bound, and shows why databases and file systems store their indexes in B+ trees."
tags: [data-structures, trees, b-tree, b-plus-tree, balanced-trees, databases, file-systems, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 32
teaches: [multiway-search-tree, disk-block-motivation, b-tree-order, b-tree-invariants, b-tree-search, node-split, b-tree-insert, b-tree-delete-borrow-merge, height-bound-log-base-t, b-plus-tree, b-plus-tree-range-query, database-and-filesystem-indexes]
mentions: [bst-property, bst-cost-equals-height, avl-height-bound-fibonacci-proof, rb-height-bound, two-three-four-correspondence, binary-search, height-depth-level, binary-tree-min-height, memory-hierarchy, latency-vs-bandwidth, hash-set-hash-map-applications, skip-list]
prerequisites: [binary-search-trees, avl-trees, red-black-trees]
merged_from: []
---

[AVL trees](/avl-trees) and [red-black trees](/red-black-trees) keep a binary search tree short, about $\log_2 n$ levels, and each level costs one comparison. That is the right design while the tree sits in main memory. When the keys live on a disk, each level costs a block read, which is thousands of times slower than a comparison, and 30 block reads for one search are far too many. A B-tree puts hundreds of keys in each node, so that one node fills one block and the tree has only three or four levels even for a billion keys. This chapter builds B-tree search, insertion and deletion in C, proves how short the tree stays, and then turns to the B+ tree, the variant inside almost every database index.

**Prerequisites:** [Binary search trees](/binary-search-trees) for the search-tree property and the fact that every operation costs the height. Height in this series [counts nodes](/introduction-to-trees#height-depth): an empty tree has height 0 and a single node height 1.

## Why disks want wide nodes {#disk-blocks}

A disk, whether a spinning hard disk or a solid-state drive, never hands over a single key. It reads and writes whole blocks, typically 4096 bytes or more, and most of the time goes into reaching the block, while copying its bytes is quick. Commonly quoted round figures make the gap concrete. A main-memory reference takes about 100 nanoseconds, a random 4 KB read from an SSD about 150 microseconds, and a seek on a hard disk about 10 milliseconds. The hard-disk seek is about 100,000 times slower than a memory reference, and even the SSD read is about 1500 times slower.

Two consequences follow. First, the cost of a search on disk is the number of blocks it reads, and comparisons done on a block already in memory are almost free. Second, once a block has been read, every key in it can be used for nothing extra. A binary search tree wastes this: each node holds one key, so each block read buys one comparison.

The fix is to make each node as large as a block. Suppose a node stores up to 255 keys of 8 bytes, 256 child pointers of 8 bytes and an 8-byte count of its keys. That is

$$
255 \cdot 8 + 256 \cdot 8 + 8 = 4096 \text{ bytes},
$$

exactly one 4 KB block. One block read now chooses among 256 children, where a binary node chooses between 2. A tree whose nodes branch 256 ways needs about $\log_{256} n$ levels, which is $\log_2 n / 8$, so a search that needed 30 block reads in a binary tree needs 4 or 5.

## Multiway search trees {#multiway}

A **multiway search tree** generalises the binary search tree. A node holds $k$ keys in increasing order, $\text{key}[0] < \text{key}[1] < \dots < \text{key}[k-1]$, and, unless it is a leaf, $k + 1$ children. Child $i$ holds exactly the keys that lie between $\text{key}[i-1]$ and $\text{key}[i]$. Child 0 holds the keys smaller than $\text{key}[0]$ and the last child the keys larger than $\text{key}[k-1]$. A binary search tree is the case $k = 1$: one key and two children.

Here is a node with three keys and four children:

```text
       [10 | 20 | 30]
     /     |     |     \
[5 | 7]  [12]  [22 | 25]  [35 | 40 | 45]
```

The keys 22 and 25 sit in child 2 because they lie between key 20 and key 30. A search for 25 compares it with the keys of the root, finds that it lies between 20 and 30, and goes down child 2.

The in-order walk extends in the same way: visit child 0, then key 0, then child 1, then key 1, and so on. For this tree it gives 5, 7, 10, 12, 20, 22, 25, 30, 35, 40, 45, in sorted order. A multiway tree alone guarantees nothing about its height, any more than a plain binary search tree does. The B-tree adds rules that keep every node reasonably full and every leaf at the same depth.

## The B-tree rules {#rules}

The rules are stated with a number $t \ge 2$, the **minimum degree**, as in the textbook by Cormen, Leiserson, Rivest and Stein and in Strux.

> [!DEFINITION] B-tree of minimum degree t
> A B-tree is a multiway search tree with these properties.
>
> 1. Every node holds at most $2t - 1$ keys. A node with $2t - 1$ keys is **full**.
> 2. Every node other than the root holds at least $t - 1$ keys. The root of a non-empty tree holds at least one key.
> 3. An internal node with $k$ keys has exactly $k + 1$ children. A leaf has none.
> 4. All leaves are at the same depth.

It follows that an internal node other than the root has between $t$ and $2t$ children, and an internal root between 2 and $2t$. The smallest case, $t = 2$, allows 1 to 3 keys and 2 to 4 children per node. It is called a 2-3-4 tree, and it is the B-tree that a [red-black tree imitates with colours](/red-black-trees#two-three-four). In real indexes $t$ is in the hundreds.

Rule 4 is the one that keeps the tree short. A binary search tree can grow a long path on one side, while a B-tree cannot, because every path from the root to a leaf has the same length. Rules 1 and 2 keep each node at least about half full, so a block is never mostly empty.

Figure 1 shows the B-tree with $t = 2$ that the rest of the chapter uses. It is what you get by inserting 10, 20, 30, 40, 50, 60, 70, 80, 90, 25, 35 and 45, in that order, into an empty tree. Every node holds 1 to 3 keys, and all four leaves are on the bottom level.

![A B-tree of minimum degree 2 with 12 keys in three levels. The root holds 40. Its children hold 20 and 60. The leaves are 10; 25, 30, 35; 45, 50; and 70, 80, 90. The search for 35 is marked: root 40, then the node holding 20, then the leaf 25, 30, 35, where 35 is found.](figures/btree-tree.svg)

*Figure 1. The running example, a B-tree with t = 2. The marked path is the search for 35: three nodes read.*

**Order instead of minimum degree.** Many textbooks, and Knuth, describe a B-tree by its **order** $m$, the largest number of children a node may have. In that language every node has at most $m$ children, every internal node other than the root has at least $\lceil m/2 \rceil$ children, an internal root has at least 2, and all leaves are on one level. Counting keys instead of children, a non-root node holds between $\lceil m/2 \rceil - 1$ and $m - 1$ keys. The child rule applies to internal nodes only, since a leaf has no children at all. An even order $m = 2t$ is exactly the B-tree of minimum degree $t$: $\lceil 2t/2 \rceil - 1 = t - 1$ and $2t - 1$ keys. An odd order has no $t$ to match. The 2-3 tree is the B-tree of order 3, with 1 or 2 keys per node, and order 5 allows 2 to 4 keys.

| Tree | Keys | Children |
|---|---|---|
| $t = 2$ (order 4) | 1 to 3 | 2 to 4 |
| $t = 3$ (order 6) | 2 to 5 | 3 to 6 |
| order 3 (2-3) | 1 to 2 | 2 to 3 |
| order 5 | 2 to 4 | 3 to 5 |

The bounds in the table hold for every node except the root, and the children column applies to internal nodes.

> [!DEEPER] Going deeper: three meanings of "order"
> Bayer and McCreight, who introduced B-trees in 1972, used "order $k$" for a tree whose non-root nodes hold between $k$ and $2k$ keys. Knuth's order is the largest number of children, and the minimum degree of Cormen and coauthors is the smallest number of children of a non-root internal node. The same word can therefore name different trees. A tree whose non-root nodes hold 2 to 4 keys has order 2 for Bayer and McCreight and order 5 for Knuth, and no minimum degree at all, since $2t - 1$ is always odd. A tree with 2 to 5 keys has minimum degree 3 and Knuth order 6, and Bayer and McCreight's definition does not cover it. In an exam or an interview, ask which definition is meant, or state the bounds in keys, which leave no doubt.

<Quiz id="q1" />

<Quiz id="q2" />

## Searching a B-tree {#search}

The node of the programs in this chapter stores its key count, a leaf flag and two arrays, sized for a full node:

```c id="node"
#define T 2               // minimum degree: a node other than the root has at least T - 1 keys
#define MAX (2 * T - 1)   // and at most MAX keys

// n keys in increasing order and, unless the node is a leaf, n + 1 children;
// child[i] holds the keys between key[i - 1] and key[i]
struct bnode {
    int n;
    int leaf;
    int key[MAX];
    struct bnode *child[MAX + 1];
};
```

Search is the binary-search-tree search with a scan inside each node. In a node, skip the keys smaller than $k$. The scan stops at the first key that is not smaller than $k$, at index $i$. Either that key is $k$, or $k$ can only be in child $i$, the gap just before it. At a leaf there is nowhere further to go.

```c id="search"
// the node holding k (its index goes into *pos), or NULL; *reads counts nodes visited
struct bnode *search(struct bnode *x, int k, int *pos, int *reads)
{
    *reads = 0;
    for (;;) {
        (*reads)++;
        int i = 0;
        while (i < x->n && k > x->key[i])
            i++;
        if (i < x->n && k == x->key[i]) {
            *pos = i;
            return x;
        }
        if (x->leaf)
            return NULL;
        x = x->child[i];
    }
}
```

In Figure 1 the search for 35 reads the root, where $35 < 40$ sends it down child 0; then the node holding 20, where $35 > 20$ sends it down child 1; then the leaf 25, 30, 35, where it finds 35 at index 2. A search for 77 reads the root, the node holding 60 and the leaf 70, 80, 90, stops at 80 and, being at a leaf, reports that 77 is absent. Both searches read three nodes, the height of the tree. A search reads at most one node per level, and a successful one may stop higher: a search for 40 ends at the root.

The cost has two parts. The number of node reads is at most the height $h$, and on a disk this is the part that matters. The work inside a node is a scan of up to $2t - 1$ keys, so a search makes $O(t h)$ comparisons in the worst case. With $t$ in the hundreds a real implementation uses [binary search](/binary-search) inside the node, which brings the comparisons down to about $\log_2(2t)$ per node, and worst case $\Theta(\log n)$ for the whole search, the same as a balanced binary tree.

## How tall a B-tree can be {#height}

The height bound is the reason B-trees exist, and it follows from the minimum fill.

> [!THEOREM] Height of a B-tree
> A B-tree of minimum degree $t \ge 2$ holding $n \ge 1$ keys has height $h$ (counted in nodes) with
>
> $$
> \log_{2t}(n + 1) \;\le\; h \;\le\; 1 + \log_t \frac{n + 1}{2}.
> $$

> [!PROOF]
> For the upper bound, count the fewest keys a tree of height $h$ can hold. For $h = 1$ this is one key, which the bound below also gives. For $h \ge 2$ the root holds at least one key and so has at least 2 children. Every other internal node has at least $t$ children. So depth 1 has at least 2 nodes, depth 2 at least $2t$, and depth $d \ge 1$ at least $2t^{d-1}$, each holding at least $t - 1$ keys. The leaves are at depth $h - 1$, so
>
> $$
> \begin{aligned}
> n &\ge 1 + (t - 1) \sum_{d=1}^{h-1} 2t^{d-1}\\
>   &= 1 + 2(t^{h-1} - 1) = 2t^{h-1} - 1.
> \end{aligned}
> $$
>
> Then $t^{h-1} \le (n + 1)/2$, and taking $\log_t$ gives the upper bound. For the lower bound, a node has at most $2t$ children, so depth $d$ has at most $(2t)^d$ nodes of at most $2t - 1$ keys each, and
>
> $$
> n \le (2t - 1)\sum_{d=0}^{h-1} (2t)^d = (2t)^h - 1.
> $$

Textbooks that count height in edges, as Cormen and coauthors do, write the upper bound as $\log_t((n + 1)/2)$, one less. Either way the base of the logarithm is $t$, and that is the whole point. Doubling $t$ does not halve the height, but going from $t = 2$ to $t = 500$ divides it by about 9, since $\log_2 500 \approx 9$.

For the running example, $t = 2$ and $n = 12$ give $h \le 1 + \log_2 6.5 \approx 3.7$, so at most 3 levels, and the tree in Figure 1 has exactly 3. The smallest B-tree with $t = 2$ and height 3 holds $2 \cdot 2^2 - 1 = 7$ keys, one in every node, and the largest holds $4^3 - 1 = 63$.

Now take a billion keys, $n = 10^9$, and $t = 500$, so a node holds up to 999 keys and has up to 1000 children. The upper bound gives

$$
h \le 1 + \log_{500}(5 \cdot 10^8) \approx 1 + 3.22,
$$

so at most 4 levels. The lower bound gives $h \ge \log_{1000}(10^9 + 1)$, just above 3, so at least 4 as well. The tree has exactly 4 levels, and a search reads 4 nodes. A perfectly balanced binary tree with the same keys has at least $\lceil \log_2(10^9 + 1) \rceil = 30$ levels.

<Quiz id="q3" />

## Inserting: split on the way down {#insert}

A new key always goes into a leaf, at the place a search for it ends. If that leaf has room, the key is placed among the others and nothing else changes. If the leaf is full, it has $2t - 1$ keys and cannot take another, so it must **split**.

**Splitting a full node.** A full node has a middle key, at index $t - 1$, with $t - 1$ keys on each side. A split keeps the lower $t - 1$ keys in the node, moves the upper $t - 1$ keys (and, for an internal node, the upper $t$ children) into a new node, and moves the middle key up into the parent, between the two halves. Both halves have $t - 1$ keys, the minimum, so they are legal nodes. The parent gains one key and one child, so the parent must have room.

```c id="split"
// x->child[i] is full: split it around its middle key, which moves up into x
void split_child(struct bnode *x, int i)
{
    struct bnode *y = x->child[i];
    struct bnode *z = new_node(y->leaf);
    z->n = T - 1;
    for (int j = 0; j < T - 1; j++)          // the top T - 1 keys go to z
        z->key[j] = y->key[j + T];
    if (!y->leaf)
        for (int j = 0; j < T; j++)          // and the top T children
            z->child[j] = y->child[j + T];
    y->n = T - 1;                            // y keeps the bottom T - 1 keys
    for (int j = x->n; j > i; j--)           // make room for z in x
        x->child[j + 1] = x->child[j];
    x->child[i + 1] = z;
    for (int j = x->n - 1; j >= i; j--)      // and for the middle key
        x->key[j + 1] = x->key[j];
    x->key[i] = y->key[T - 1];
    x->n++;
}
```

**Proactive splitting.** A parent that is itself full cannot take the middle key. One way out is to split the parent too, and possibly its parent, all the way up. The method of Cormen and coauthors, which Strux follows, avoids going back up. On the way down, every full node the search is about to enter is split before stepping into it. The node being left is then never full, so it always has room for a middle key from below. When the leaf is reached it is not full either, and the key goes in. A full root is split first, under a new empty root, and this is the only way the tree gets taller. The tree grows at the top, never at the bottom, which is why all leaves stay on the same level.

```c id="insert"
// put k into the subtree of x, a node that is not full
void insert_nonfull(struct bnode *x, int k)
{
    int i = x->n - 1;
    while (!x->leaf) {
        while (i >= 0 && k < x->key[i])
            i--;
        i++;                                 // k belongs in child i
        if (x->child[i]->n == MAX) {         // full: split it before going down
            split_child(x, i);
            if (k > x->key[i])
                i++;
        }
        x = x->child[i];
        i = x->n - 1;
    }
    while (i >= 0 && k < x->key[i]) {        // a leaf with room: shift and place
        x->key[i + 1] = x->key[i];
        i--;
    }
    x->key[i + 1] = k;
    x->n++;
}
```

The function `insert()` in the full program below splits a full root under a new root and then calls `insert_nonfull()`. In Figure 2, 85 is inserted into the tree of Figure 1. The root 40 is not full, and 85 belongs under the node holding 60, which is not full either. Its child for 85 is the leaf 70, 80, 90, which is full, so it is split before the walk steps into it. The middle key 80 moves up beside 60, 70 stays on the left and 90 goes to a new leaf on the right. Since $85 > 80$, the walk continues into the new leaf, and 85 is placed before 90. The tree now holds 13 keys, still in 3 levels.

![Two B-trees with t = 2, before and after inserting 85. Before: root 40, children 20 and 60, leaves 10; 25, 30, 35; 45, 50; 70, 80, 90, with the full leaf 70, 80, 90 marked. After: root 40, children 20 and 60, 80, leaves 10; 25, 30, 35; 45, 50; 70; 85, 90. The key 80 is marked as the key that moved up, and 85 as the new key.](figures/split.svg)

*Figure 2. Inserting 85. The full leaf is split on the way down, its middle key 80 moves up, and 85 goes into the right half.*

<StruxReplay input="verify/strux/btree-split-leaf.json" label="Watch 85 go in with one split in Strux" />

![Strux's picture of the same insertion, paused just after the split: the root 40, the node holding 20 with leaves 10 and 25, 30, 35, and the node holding 60, 80 with leaves 45, 50, then 70 and 90 as the two halves of the split leaf. The key 80 is highlighted in its new place in the parent, and 85 waits above the node holding 60, 80. The narration reads: the parent now holds 60, 80; the split is done.](figures/strux-split.png)

*Figure 3. The split of Figure 2 in Strux, just after 80 has moved up. The old leaf keeps 70, the new leaf holds 90, and 85 has not been placed yet. Screenshot from Strux, strux.jyotiprakash.org.*

<details><summary>Full program</summary>

```c title="btree.c"
#include <stdio.h>
#include <stdlib.h>

#define T 2               // minimum degree: a node other than the root has at least T - 1 keys
#define MAX (2 * T - 1)   // and at most MAX keys

// n keys in increasing order and, unless the node is a leaf, n + 1 children;
// child[i] holds the keys between key[i - 1] and key[i]
struct bnode {
    int n;
    int leaf;
    int key[MAX];
    struct bnode *child[MAX + 1];
};

struct bnode *new_node(int leaf)
{
    struct bnode *x = malloc(sizeof *x);
    if (x == NULL)
        exit(1);
    x->n = 0;
    x->leaf = leaf;
    for (int i = 0; i <= MAX; i++)
        x->child[i] = NULL;
    return x;
}

// the node holding k (its index goes into *pos), or NULL; *reads counts nodes visited
struct bnode *search(struct bnode *x, int k, int *pos, int *reads)
{
    *reads = 0;
    for (;;) {
        (*reads)++;
        int i = 0;
        while (i < x->n && k > x->key[i])
            i++;
        if (i < x->n && k == x->key[i]) {
            *pos = i;
            return x;
        }
        if (x->leaf)
            return NULL;
        x = x->child[i];
    }
}

// x->child[i] is full: split it around its middle key, which moves up into x
void split_child(struct bnode *x, int i)
{
    struct bnode *y = x->child[i];
    struct bnode *z = new_node(y->leaf);
    z->n = T - 1;
    for (int j = 0; j < T - 1; j++)          // the top T - 1 keys go to z
        z->key[j] = y->key[j + T];
    if (!y->leaf)
        for (int j = 0; j < T; j++)          // and the top T children
            z->child[j] = y->child[j + T];
    y->n = T - 1;                            // y keeps the bottom T - 1 keys
    for (int j = x->n; j > i; j--)           // make room for z in x
        x->child[j + 1] = x->child[j];
    x->child[i + 1] = z;
    for (int j = x->n - 1; j >= i; j--)      // and for the middle key
        x->key[j + 1] = x->key[j];
    x->key[i] = y->key[T - 1];
    x->n++;
}

// put k into the subtree of x, a node that is not full
void insert_nonfull(struct bnode *x, int k)
{
    int i = x->n - 1;
    while (!x->leaf) {
        while (i >= 0 && k < x->key[i])
            i--;
        i++;                                 // k belongs in child i
        if (x->child[i]->n == MAX) {         // full: split it before going down
            split_child(x, i);
            if (k > x->key[i])
                i++;
        }
        x = x->child[i];
        i = x->n - 1;
    }
    while (i >= 0 && k < x->key[i]) {        // a leaf with room: shift and place
        x->key[i + 1] = x->key[i];
        i--;
    }
    x->key[i + 1] = k;
    x->n++;
}

// add k; a full root is split first, and the new root makes the tree taller
struct bnode *insert(struct bnode *root, int k)
{
    if (root->n == MAX) {
        struct bnode *s = new_node(0);
        s->child[0] = root;
        split_child(s, 0);
        insert_nonfull(s, k);
        return s;
    }
    insert_nonfull(root, k);
    return root;
}

void print_level(struct bnode *x, int d)
{
    if (d == 0) {
        printf(" [");
        for (int i = 0; i < x->n; i++)
            printf(i ? " %d" : "%d", x->key[i]);
        printf("]");
    } else if (!x->leaf) {
        for (int i = 0; i <= x->n; i++)
            print_level(x->child[i], d - 1);
    }
}

void print_tree(struct bnode *root)
{
    int h = 1;
    for (struct bnode *x = root; !x->leaf; x = x->child[0])
        h++;
    for (int d = 0; d < h; d++) {
        printf("level %d:", d);
        print_level(root, d);
        printf("\n");
    }
}

void free_tree(struct bnode *x)
{
    if (!x->leaf)
        for (int i = 0; i <= x->n; i++)
            free_tree(x->child[i]);
    free(x);
}

int main(void)
{
    int keys[] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 25, 35, 45};
    struct bnode *root = new_node(1);
    for (int i = 0; i < 12; i++)
        root = insert(root, keys[i]);
    print_tree(root);

    int probes[] = {35, 77};
    for (int i = 0; i < 2; i++) {
        int pos, reads;
        struct bnode *x = search(root, probes[i], &pos, &reads);
        if (x != NULL)
            printf("search %d: found at index %d, %d nodes read\n", probes[i], pos, reads);
        else
            printf("search %d: not found, %d nodes read\n", probes[i], reads);
    }

    root = insert(root, 85);
    printf("after inserting 85:\n");
    print_tree(root);
    free_tree(root);
    return 0;
}
```

```text output-of="btree.c"
level 0: [40]
level 1: [20] [60]
level 2: [10] [25 30 35] [45 50] [70 80 90]
search 35: found at index 2, 3 nodes read
search 77: not found, 3 nodes read
after inserting 85:
level 0: [40]
level 1: [20] [60 80]
level 2: [10] [25 30 35] [45 50] [70] [85 90]
```

</details>

An insertion reads and writes $O(h)$ nodes, $O(\log_t n)$, and does $O(t)$ work in each, for $O(t \log_t n)$ time. Each split creates one node, and splitting the root is the only event that adds a level.

**Problem.** Insert 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 in this order into an empty B-tree with $t = 2$, splitting on the way down. Which insertions cause splits, and what does the final tree look like?

> [!SOLUTION] Show solution
>
> 1. Keys 1, 2 and 3 fill the root, a leaf, which is now full.
> 2. Inserting 4: the root is full, so it splits under a new root. The middle key 2 moves up, giving root 2 with leaves 1 and 3, and 4 joins the leaf 3, 4. Key 5 then goes into that leaf, which becomes 3, 4, 5.
> 3. Inserting 6: the leaf 3, 4, 5 is full and is split before entering it. Key 4 moves up, so the root is 2, 4 and the leaves are 1; 3; 5. Key 6 joins 5. Key 7 makes the leaf 5, 6, 7.
> 4. Inserting 8: the leaf 5, 6, 7 splits, 6 moves up, and the root becomes 2, 4, 6, which is full. The leaves are 1; 3; 5; 7, 8.
> 5. Inserting 9: the root is full, so it splits first. Key 4 moves up into a new root, with children 2 and 6. Then 9 goes down to the leaf 7, 8, which becomes 7, 8, 9.
> 6. Inserting 10: the leaf 7, 8, 9 is full and splits on the way down. Key 8 moves up beside 6, and 10 joins 9.
> 7. Splits happen on the insertions of 4, 6, 8, 9 and 10, five in all, two of them root splits. The final tree has root 4, children 2 and 6, 8, and leaves 1; 3; 5; 7; 9, 10, so 3 levels.

> [!DEEPER] Going deeper: splitting on the way up
> The other classic method inserts into the leaf first and splits only a node that overflows, sending the middle key up and splitting the parent only if it overflows in turn. It never splits a node that did not need it, while the proactive method sometimes does. Take the tree drawn in the multiway section, with root 10, 20, 30, and insert 13. The leaf 12 has room, so splitting on the way up just makes it 12, 13. The proactive method splits the full root first and the tree gains a level, with root 20 and children 10 and 30. Both trees are valid B-trees. Splitting on the way up has to remember the path, through recursion or parent pointers, and needs a node with room for one extra key during the split, as the B+ tree program later in this chapter has. The proactive method makes one pass down, which matters when other threads may be reading the tree, and it fits an odd maximum key count $2t - 1$ that has a single middle key. A variant called the B* tree moves keys to a sibling before splitting and splits two full nodes into three, keeping nodes about two-thirds full.

<Quiz id="q4" />

## Deleting: borrow and merge {#delete}

Deleting is insertion run backwards, with one new difficulty: a key may be removed from an internal node, where it separates two children. The method of Cormen and coauthors again makes one pass down. Before stepping into a child, it makes sure the child has at least $t$ keys, one more than the minimum, so that whatever is removed further down never leaves a node too small.

When the key $k$ is found in the current node $x$, case 1 or case 2 applies, and case 2 has three variants.

- **Case 1**, $x$ is a leaf: remove $k$. The walk guaranteed that $x$ has a key to spare, or is the root.
- **Case 2a**, $x$ is internal and the child before $k$ has at least $t$ keys: replace $k$ by its **predecessor**, the largest key in that child's subtree, and delete the predecessor from that child.
- **Case 2b**, otherwise, if the child after $k$ has at least $t$ keys: use the **successor**, the smallest key in that child's subtree, in the same way.
- **Case 2c**, both children have only $t - 1$ keys: **merge** them, with $k$ brought down between them, into one node of $2t - 1$ keys, and delete $k$ from the merged node.

```c id="delete-found"
// remove k from the subtree of x; x has at least T keys, or is the root
void delete_key(struct bnode *x, int k)
{
    int i = 0;
    while (i < x->n && x->key[i] < k)
        i++;
    if (i < x->n && x->key[i] == k) {
        if (x->leaf) {                           // case 1: a leaf
            for (int j = i + 1; j < x->n; j++)
                x->key[j - 1] = x->key[j];
            x->n--;
        } else if (x->child[i]->n >= T) {        // case 2a: the predecessor
            int p = max_key(x->child[i]);
            x->key[i] = p;
            delete_key(x->child[i], p);
        } else if (x->child[i + 1]->n >= T) {    // case 2b: the successor
            int p = min_key(x->child[i + 1]);
            x->key[i] = p;
            delete_key(x->child[i + 1], p);
        } else {                                 // case 2c: merge around k
            merge(x, i);
            delete_key(x->child[i], k);
        }
        return;
```

When $k$ is not in $x$, the walk goes down child $i$, the only place $k$ can be. **Case 3** applies when that child has only $t - 1$ keys. It is topped up first, in one of two ways.

- **Case 3a, borrow**: a neighbouring sibling has at least $t$ keys. The separator between the two comes down from $x$ into the child, and the sibling's nearest key goes up into $x$ to take the separator's place. It is a rotation through the parent, and the keys stay in order. The sibling's nearest child moves across with it.
- **Case 3b, merge**: both neighbouring siblings have only $t - 1$ keys. The child is merged with one of them, with the separator from $x$ brought down into the middle, giving one node of $2t - 1$ keys. The parent loses a key and a child.

```c id="delete-descend"
    if (x->leaf)                                 // k is not in the tree
        return;
    if (x->child[i]->n == T - 1) {               // case 3: top the child up
        if (i > 0 && x->child[i - 1]->n >= T)
            borrow_left(x, i);
        else if (i < x->n && x->child[i + 1]->n >= T)
            borrow_right(x, i);
        else {
            if (i == x->n)
                i--;
            merge(x, i);
        }
    }
    delete_key(x->child[i], k);
}
```

The code tries the left sibling first, then the right, and merges with the right sibling unless the child is the last one. Other implementations choose differently, and every choice gives a valid B-tree.

**A borrow.** Build a tree with $t = 2$ from 10, 20, 30, 40, 50, 60, 70, 15, 25, 35, 45. Its root is 20, 40, 60 and its leaves are 10, 15; 25, 30, 35; 45, 50; and 70. To delete 70, the walk is about to enter the leaf 70, which has only one key. Its left sibling 45, 50 has two, so the separator 60 comes down into the leaf, which becomes 60, 70, and 50 goes up to replace it. The root is now 20, 40, 50, and removing 70 leaves the leaf 60 with one key, which is allowed (Figure 4, top).

<StruxReplay input="verify/strux/btree-borrow.json" label="Watch the borrow before deleting 70 in Strux" />

**A merge.** Build a tree from 10, 20, 30, 40, 50, 60, 70. Its root is 20, 40 and its leaves are 10; 30; and 50, 60, 70. To delete 10, the walk is about to enter the leaf 10, which has one key, and its only sibling 30 has one key too. The two leaves merge with the separator 20 between them into 10, 20, 30, and the root keeps only 40. Then 10 is removed from the leaf, leaving 20, 30 (Figure 4, bottom).

![Two deletions in B-trees with t = 2. Top, a borrow: before, root 20, 40, 60 over leaves 10, 15; 25, 30, 35; 45, 50; 70. After deleting 70, root 20, 40, 50 over leaves 10, 15; 25, 30, 35; 45; 60. Bottom, a merge: before, root 20, 40 over leaves 10; 30; 50, 60, 70. After deleting 10, root 40 over leaves 20, 30 and 50, 60, 70.](figures/borrow-merge.svg)

*Figure 4. Top: 60 comes down and 50 goes up before 70 is deleted. Bottom: the leaves 10 and 30 merge around 20 before 10 is deleted.*

<StruxReplay input="verify/strux/btree-merge.json" label="Watch the merge before deleting 10 in Strux" />

**Deleting a key from an internal node.** Go back to the tree of the borrow example, before 70 is deleted, and delete 40, which sits in the root. The child before it, 25, 30, 35, has more than the minimum, so case 2a applies. The predecessor 35 replaces 40 in the root and is then deleted from the leaf, which becomes 25, 30.

**The tree gets shorter.** A merge takes a key from the parent. If the parent is the root and that was its last key, the root is left empty with one child, and the code makes that child the new root. This is the only way the tree loses a level, and it happens at the top, as growth does, so the leaves stay level. Deleting 40 from the tree of Figure 1 shows it. The root 40 has two children with one key each, so case 2c merges them into 20, 40, 60 and the empty root is dropped. Then 40, now in the new root, is replaced by its predecessor 35. The result has 11 keys in 2 levels.

A deletion, like an insertion, reads and writes $O(\log_t n)$ nodes and takes $O(t \log_t n)$ time. Many database systems relax the minimum fill instead of merging eagerly, because a node that has just become thin often fills up again soon.

<details><summary>Full program</summary>

```c title="btree_delete.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TMAX 3                   // the largest minimum degree this program uses
static int T = 2;                // minimum degree of the tree being built
#define MAX (2 * T - 1)

struct bnode {
    int n;
    int leaf;
    int key[2 * TMAX - 1];
    struct bnode *child[2 * TMAX];
};

struct bnode *new_node(int leaf)
{
    struct bnode *x = malloc(sizeof *x);
    if (x == NULL)
        exit(1);
    x->n = 0;
    x->leaf = leaf;
    for (int i = 0; i < 2 * TMAX; i++)
        x->child[i] = NULL;
    return x;
}

// the node holding k (its index goes into *pos), or NULL; *reads counts nodes visited
struct bnode *search(struct bnode *x, int k, int *pos, int *reads)
{
    *reads = 0;
    for (;;) {
        (*reads)++;
        int i = 0;
        while (i < x->n && k > x->key[i])
            i++;
        if (i < x->n && k == x->key[i]) {
            *pos = i;
            return x;
        }
        if (x->leaf)
            return NULL;
        x = x->child[i];
    }
}

// x->child[i] is full: split it around its middle key, which moves up into x
void split_child(struct bnode *x, int i)
{
    struct bnode *y = x->child[i];
    struct bnode *z = new_node(y->leaf);
    z->n = T - 1;
    for (int j = 0; j < T - 1; j++)          // the top T - 1 keys go to z
        z->key[j] = y->key[j + T];
    if (!y->leaf)
        for (int j = 0; j < T; j++)          // and the top T children
            z->child[j] = y->child[j + T];
    y->n = T - 1;                            // y keeps the bottom T - 1 keys
    for (int j = x->n; j > i; j--)           // make room for z in x
        x->child[j + 1] = x->child[j];
    x->child[i + 1] = z;
    for (int j = x->n - 1; j >= i; j--)      // and for the middle key
        x->key[j + 1] = x->key[j];
    x->key[i] = y->key[T - 1];
    x->n++;
}

// put k into the subtree of x, a node that is not full
void insert_nonfull(struct bnode *x, int k)
{
    int i = x->n - 1;
    while (!x->leaf) {
        while (i >= 0 && k < x->key[i])
            i--;
        i++;                                 // k belongs in child i
        if (x->child[i]->n == MAX) {         // full: split it before going down
            split_child(x, i);
            if (k > x->key[i])
                i++;
        }
        x = x->child[i];
        i = x->n - 1;
    }
    while (i >= 0 && k < x->key[i]) {        // a leaf with room: shift and place
        x->key[i + 1] = x->key[i];
        i--;
    }
    x->key[i + 1] = k;
    x->n++;
}

// add k; a full root is split first, and the new root makes the tree taller
struct bnode *insert(struct bnode *root, int k)
{
    if (root->n == MAX) {
        struct bnode *s = new_node(0);
        s->child[0] = root;
        split_child(s, 0);
        insert_nonfull(s, k);
        return s;
    }
    insert_nonfull(root, k);
    return root;
}

int max_key(struct bnode *x)        // the largest key below x: keep going right
{
    while (!x->leaf)
        x = x->child[x->n];
    return x->key[x->n - 1];
}

int min_key(struct bnode *x)        // the smallest key below x: keep going left
{
    while (!x->leaf)
        x = x->child[0];
    return x->key[0];
}

// give x->child[i] one more key: the separator comes down from x,
// and the left sibling's last key goes up to take its place
void borrow_left(struct bnode *x, int i)
{
    struct bnode *c = x->child[i], *s = x->child[i - 1];
    for (int j = c->n - 1; j >= 0; j--)
        c->key[j + 1] = c->key[j];
    if (!c->leaf)
        for (int j = c->n; j >= 0; j--)
            c->child[j + 1] = c->child[j];
    c->key[0] = x->key[i - 1];
    if (!c->leaf)
        c->child[0] = s->child[s->n];
    x->key[i - 1] = s->key[s->n - 1];
    c->n++;
    s->n--;
}

// the same with the right sibling: its first key goes up
void borrow_right(struct bnode *x, int i)
{
    struct bnode *c = x->child[i], *s = x->child[i + 1];
    c->key[c->n] = x->key[i];
    if (!c->leaf)
        c->child[c->n + 1] = s->child[0];
    x->key[i] = s->key[0];
    for (int j = 1; j < s->n; j++)
        s->key[j - 1] = s->key[j];
    if (!s->leaf)
        for (int j = 1; j <= s->n; j++)
            s->child[j - 1] = s->child[j];
    c->n++;
    s->n--;
}

// children i and i + 1 both have T - 1 keys: join them around the separator
void merge(struct bnode *x, int i)
{
    struct bnode *c = x->child[i], *s = x->child[i + 1];
    c->key[T - 1] = x->key[i];               // the separator comes down
    for (int j = 0; j < s->n; j++)           // then the sibling's keys
        c->key[j + T] = s->key[j];
    if (!c->leaf)
        for (int j = 0; j <= s->n; j++)      // and its children
            c->child[j + T] = s->child[j];
    for (int j = i + 1; j < x->n; j++)       // close the gap in x
        x->key[j - 1] = x->key[j];
    for (int j = i + 2; j <= x->n; j++)
        x->child[j - 1] = x->child[j];
    c->n += s->n + 1;
    x->n--;
    free(s);
}

// remove k from the subtree of x; x has at least T keys, or is the root
void delete_key(struct bnode *x, int k)
{
    int i = 0;
    while (i < x->n && x->key[i] < k)
        i++;
    if (i < x->n && x->key[i] == k) {
        if (x->leaf) {                           // case 1: a leaf
            for (int j = i + 1; j < x->n; j++)
                x->key[j - 1] = x->key[j];
            x->n--;
        } else if (x->child[i]->n >= T) {        // case 2a: the predecessor
            int p = max_key(x->child[i]);
            x->key[i] = p;
            delete_key(x->child[i], p);
        } else if (x->child[i + 1]->n >= T) {    // case 2b: the successor
            int p = min_key(x->child[i + 1]);
            x->key[i] = p;
            delete_key(x->child[i + 1], p);
        } else {                                 // case 2c: merge around k
            merge(x, i);
            delete_key(x->child[i], k);
        }
        return;
    }
    if (x->leaf)                                 // k is not in the tree
        return;
    if (x->child[i]->n == T - 1) {               // case 3: top the child up
        if (i > 0 && x->child[i - 1]->n >= T)
            borrow_left(x, i);
        else if (i < x->n && x->child[i + 1]->n >= T)
            borrow_right(x, i);
        else {
            if (i == x->n)
                i--;
            merge(x, i);
        }
    }
    delete_key(x->child[i], k);
}

// delete k and return the root: an emptied root hands over to its only child
struct bnode *delete(struct bnode *root, int k)
{
    delete_key(root, k);
    if (root->n == 0 && !root->leaf) {
        struct bnode *old = root;
        root = root->child[0];
        free(old);
    }
    return root;
}

void print_level(struct bnode *x, int d)
{
    if (d == 0) {
        printf(" [");
        for (int i = 0; i < x->n; i++)
            printf(i ? " %d" : "%d", x->key[i]);
        printf("]");
    } else if (!x->leaf) {
        for (int i = 0; i <= x->n; i++)
            print_level(x->child[i], d - 1);
    }
}

void print_tree(struct bnode *root)
{
    int h = 1;
    for (struct bnode *x = root; !x->leaf; x = x->child[0])
        h++;
    for (int d = 0; d < h; d++) {
        printf("  level %d:", d);
        print_level(root, d);
        printf("\n");
    }
}

void free_tree(struct bnode *x)
{
    if (!x->leaf)
        for (int i = 0; i <= x->n; i++)
            free_tree(x->child[i]);
    free(x);
}

struct bnode *build(const int *keys, int n)
{
    struct bnode *root = new_node(1);
    for (int i = 0; i < n; i++)
        root = insert(root, keys[i]);
    return root;
}

void example(const char *what, const int *keys, int n, int k)
{
    struct bnode *root = build(keys, n);
    printf("%s: delete %d from\n", what, k);
    print_tree(root);
    root = delete(root, k);
    printf("gives\n");
    print_tree(root);
    free_tree(root);
}

// ---- the test: every rule checked after every operation
static int depth_of_leaves, count;

int check(struct bnode *x, int d, long lo, long hi, int is_root)
{
    if (x->n > MAX || (!is_root && x->n < T - 1))
        return 0;
    for (int i = 0; i < x->n; i++) {
        if (x->key[i] <= lo || x->key[i] >= hi)
            return 0;
        if (i > 0 && x->key[i - 1] >= x->key[i])
            return 0;
    }
    count += x->n;
    if (x->leaf) {
        if (depth_of_leaves < 0)
            depth_of_leaves = d;
        return depth_of_leaves == d;
    }
    for (int i = 0; i <= x->n; i++) {
        long l = i == 0 ? lo : x->key[i - 1], h = i == x->n ? hi : x->key[i];
        if (!check(x->child[i], d + 1, l, h, 0))
            return 0;
    }
    return 1;
}

static unsigned long long state = 1;
int next_random(int n)               // a small fixed generator: the same keys every run
{
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (int)((state >> 33) % (unsigned long long)n);
}

int test(int t, int ops)
{
    char in[1000];
    memset(in, 0, sizeof in);
    T = t;
    struct bnode *root = new_node(1);
    int size = 0;
    for (int op = 0; op < ops; op++) {
        int k = 1 + next_random(999);
        int pos, reads;
        if (next_random(3) < 2) {        // two inserts for every delete, on average
            if (!in[k]) {
                root = insert(root, k);
                in[k] = 1;
                size++;
            }
        } else {
            root = delete(root, k);
            if (in[k])
                size--;
            in[k] = 0;
        }
        depth_of_leaves = -1;
        count = 0;
        if (!check(root, 0, 0, 1000, 1) || count != size)
            return 0;
        for (int j = 1; j < 1000; j++)
            if ((search(root, j, &pos, &reads) != NULL) != in[j])
                return 0;
    }
    free_tree(root);
    return 1;
}

int main(void)
{
    int k11[] = {10, 20, 30, 40, 50, 60, 70, 15, 25, 35, 45};
    int k7[] = {10, 20, 30, 40, 50, 60, 70};
    int k12[] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 25, 35, 45};
    example("borrow", k11, 11, 70);
    example("merge", k7, 7, 10);
    example("predecessor", k11, 11, 40);
    example("shorter", k12, 12, 40);
    for (int t = 2; t <= 3; t++)
        printf("t = %d: 10000 random inserts and deletes, %s\n", t,
               test(t, 10000) ? "every check passed" : "CHECK FAILED");
    return 0;
}
```

```text output-of="btree_delete.c"
borrow: delete 70 from
  level 0: [20 40 60]
  level 1: [10 15] [25 30 35] [45 50] [70]
gives
  level 0: [20 40 50]
  level 1: [10 15] [25 30 35] [45] [60]
merge: delete 10 from
  level 0: [20 40]
  level 1: [10] [30] [50 60 70]
gives
  level 0: [40]
  level 1: [20 30] [50 60 70]
predecessor: delete 40 from
  level 0: [20 40 60]
  level 1: [10 15] [25 30 35] [45 50] [70]
gives
  level 0: [20 35 60]
  level 1: [10 15] [25 30] [45 50] [70]
shorter: delete 40 from
  level 0: [40]
  level 1: [20] [60]
  level 2: [10] [25 30 35] [45 50] [70 80 90]
gives
  level 0: [20 35 60]
  level 1: [10] [25 30] [45 50] [70 80 90]
t = 2: 10000 random inserts and deletes, every check passed
t = 3: 10000 random inserts and deletes, every check passed
```

</details>

The full program runs the four examples of this section, and then a test. For $t = 2$ and $t = 3$ it performs 10,000 random insertions and deletions of keys from 1 to 999, and after every operation it checks every rule of the definition, the key count, and the result of a search for every key against a plain array of flags.

> [!STRUX] Practice in Strux
> - [B-tree search](strux:topic/btree-search) has presets for a key in a leaf, a key in the root and a missing key; predict how many nodes each search reads before playing it.
> - [B-tree delete](strux:topic/btree-delete) has a preset for each case: borrowing from either side, a merge, the predecessor, the successor and the tree getting shorter. Name the case before you play each one.

<Quiz id="q5" />

## B+ trees {#bplus}

A database index rarely answers only "is key $k$ there?". It answers "give me every order placed between March 1 and March 31", in key order. In a B-tree the keys of such a range are spread over internal nodes and leaves, and listing them means an in-order walk that climbs up and down the tree. The **B+ tree** changes two things to make this cheap.

- **Every key is in a leaf.** The leaves hold all the keys, with the records or pointers to them. The internal nodes hold only copies of some keys, as signposts that guide the way down.
- **The leaves are linked.** Each leaf points to the next one, so the leaves form a sorted list.

Because internal nodes carry no records, they have room for more keys and children than B-tree nodes of the same size, so the tree is even shorter. A search always goes all the way to a leaf, even when it meets a copy of $k$ on the way.

The B+ tree in Strux and in the program below has order 4, so a node holds at most 3 keys. Inserting 10, 20, 30, 40, 50, 60, 70, 80, 90, 25 and 35 gives an inner root 30, 50, 70 above the leaves 10, 20, 25; 30, 35, 40; 50, 60; and 70, 80, 90. The separator 30 means "keys at least 30 go right", and 30 itself sits in the leaf to its right.

**Copy up and push up.** This B+ tree inserts into the leaf first and splits a node only when it overflows, as in the box on splitting on the way up. The two kinds of node split differently.

- A **leaf** that overflows splits into two leaves, and a **copy** of the first key of the right leaf goes up as the separator. The key stays in the leaf, because every key must remain in a leaf.
- An **internal node** that overflows splits around its middle key, which is **pushed** up and leaves the node, as in a B-tree split.

Inserting 95 into the tree above shows both (Figure 5). The leaf 70, 80, 90 overflows to 70, 80, 90, 95 and splits into 70, 80 and 90, 95. A copy of 90 goes up into the root, which overflows to 30, 50, 70, 90. The root splits, 70 is pushed up into a new root, and the inner nodes are 30, 50 and 90. Afterwards 90 appears in an inner node and in a leaf, and 70 appears in the new root and in a leaf.

![Copy up and push up in a B+ tree of order 4 after inserting 95. Top level: the new root 70. Middle level: inner nodes 30, 50 and 90. Bottom level, linked left to right: leaves 10, 20, 25; 30, 35, 40; 50, 60; 70, 80; 90, 95. The 90 in the inner node is marked as a copy of the leaf key 90, and the root key 70 is marked as pushed up from the inner level.](figures/copy-push.svg)

*Figure 5. Inserting 95. The leaf split copies 90 up; the root split pushes 70 up into a new root.*

**Range queries.** To list every key from $lo$ to $hi$, walk down once, to the leaf where $lo$ would be. From there, never go up again: print keys along the leaf chain until one is larger than $hi$.

```c id="range"
// print every key from lo to hi in increasing order; count the leaves read
void range(struct bpnode *root, int lo, int hi, int *leaves)
{
    struct bpnode *x = root;
    int i;
    while (!x->leaf) {                       // one walk down, to the leaf for lo
        i = 0;
        while (i < x->n && lo >= x->key[i])
            i++;
        x = x->child[i];
    }
    *leaves = 0;
    i = 0;
    while (i < x->n && x->key[i] < lo)
        i++;
    for (; x != NULL; x = x->next, i = 0) {  // then along the leaf chain
        (*leaves)++;
        for (; i < x->n; i++) {
            if (x->key[i] > hi)
                return;
            printf(" %d", x->key[i]);
        }
    }
}
```

On the 11-key tree, the range 25 to 65 reads the root, which sends it to the first leaf. It prints 25 there, then 30, 35, 40 and 50, 60 from the next two leaves, and reads the fourth leaf only to find 70, which ends the query: 6 keys from 4 leaves (Figure 6). A range query costs $O(\log_t n)$ reads to reach the first leaf plus one read per leaf of the answer, plus at most one more leaf to see where the range ends.

![The B+ tree of order 4 with 11 keys: inner root 30, 50, 70 above four linked leaves 10, 20, 25; 30, 35, 40; 50, 60; 70, 80, 90. The range query from 25 to 65 is marked: the root, then the first leaf, where 25 is found, then along the chain through the second and third leaves, printing 25, 30, 35, 40, 50, 60, and into the fourth leaf, where 70 is larger than 65 and the walk stops.](figures/bplus.svg)

*Figure 6. The range query 25 to 65: one step down, then along the leaf chain.*

<StruxReplay input="verify/strux/bplus-range.json" label="Watch the range query 25 to 65 in Strux" />

<details><summary>Full program</summary>

```c title="bplus.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXK 3   // order 4: at most 3 keys and 4 children per node

// a B+ tree node; the arrays have one spare slot, because a node may hold
// MAXK + 1 keys for a moment, just before it splits. Leaves are chained by next.
struct bpnode {
    int n;
    int leaf;
    int key[MAXK + 1];
    struct bpnode *child[MAXK + 2];
    struct bpnode *next;
};

struct bpnode *new_node(int leaf)
{
    struct bpnode *x = malloc(sizeof *x);
    if (x == NULL)
        exit(1);
    x->n = 0;
    x->leaf = leaf;
    x->next = NULL;
    for (int i = 0; i <= MAXK + 1; i++)
        x->child[i] = NULL;
    return x;
}

// leaf x has one key too many: its top half moves to a new leaf z,
// z joins the leaf chain, and a COPY of z's first key goes up
struct bpnode *split_leaf(struct bpnode *x, int *up)
{
    struct bpnode *z = new_node(1);
    int half = (MAXK + 1) / 2;
    z->n = x->n - half;
    for (int j = 0; j < z->n; j++)
        z->key[j] = x->key[half + j];
    x->n = half;
    z->next = x->next;
    x->next = z;
    *up = z->key[0];
    return z;
}

// inner node x has one key too many: its middle key MOVES up, and the keys
// and children after it go to a new node z
struct bpnode *split_internal(struct bpnode *x, int *up)
{
    struct bpnode *z = new_node(0);
    int half = (MAXK + 1) / 2;
    z->n = x->n - half - 1;
    for (int j = 0; j < z->n; j++)
        z->key[j] = x->key[half + 1 + j];
    for (int j = 0; j <= z->n; j++)
        z->child[j] = x->child[half + 1 + j];
    *up = x->key[half];
    x->n = half;
    return z;
}

// insert k below x; if x had to split, return its new right half
// (with the separator in *up), otherwise NULL
struct bpnode *insert_rec(struct bpnode *x, int k, int *up)
{
    int i = 0;
    while (i < x->n && k >= x->key[i])
        i++;
    if (x->leaf) {
        for (int j = x->n; j > i; j--)
            x->key[j] = x->key[j - 1];
        x->key[i] = k;
        x->n++;
    } else {
        int sep;
        struct bpnode *z = insert_rec(x->child[i], k, &sep);
        if (z == NULL)
            return NULL;
        for (int j = x->n; j > i; j--) {
            x->key[j] = x->key[j - 1];
            x->child[j + 1] = x->child[j];
        }
        x->key[i] = sep;
        x->child[i + 1] = z;
        x->n++;
    }
    if (x->n <= MAXK)
        return NULL;
    return x->leaf ? split_leaf(x, up) : split_internal(x, up);
}

// add k; when the split reaches the top, a new root goes above
struct bpnode *insert(struct bpnode *root, int k)
{
    int sep;
    struct bpnode *z = insert_rec(root, k, &sep);
    if (z == NULL)
        return root;
    struct bpnode *s = new_node(0);
    s->key[0] = sep;
    s->child[0] = root;
    s->child[1] = z;
    s->n = 1;
    return s;
}

// print every key from lo to hi in increasing order; count the leaves read
void range(struct bpnode *root, int lo, int hi, int *leaves)
{
    struct bpnode *x = root;
    int i;
    while (!x->leaf) {                       // one walk down, to the leaf for lo
        i = 0;
        while (i < x->n && lo >= x->key[i])
            i++;
        x = x->child[i];
    }
    *leaves = 0;
    i = 0;
    while (i < x->n && x->key[i] < lo)
        i++;
    for (; x != NULL; x = x->next, i = 0) {  // then along the leaf chain
        (*leaves)++;
        for (; i < x->n; i++) {
            if (x->key[i] > hi)
                return;
            printf(" %d", x->key[i]);
        }
    }
}

void print_level(struct bpnode *x, int d)
{
    if (d == 0) {
        printf(" [");
        for (int i = 0; i < x->n; i++)
            printf(i ? " %d" : "%d", x->key[i]);
        printf("]");
    } else if (!x->leaf) {
        for (int i = 0; i <= x->n; i++)
            print_level(x->child[i], d - 1);
    }
}

void free_tree(struct bpnode *x)
{
    if (!x->leaf)
        for (int i = 0; i <= x->n; i++)
            free_tree(x->child[i]);
    free(x);
}

int main(void)
{
    int keys[] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 25, 35};
    struct bpnode *root = new_node(1);
    for (int i = 0; i < 11; i++)
        root = insert(root, keys[i]);
    printf("inner:");
    print_level(root, 0);
    printf("\nleaves:");
    print_level(root, 1);
    printf("\n");

    int leaves;
    printf("keys from 25 to 65:");
    range(root, 25, 65, &leaves);
    printf("\n%d leaves read\n", leaves);
    free_tree(root);
    return 0;
}
```

```text output-of="bplus.c"
inner: [30 50 70]
leaves: [10 20 25] [30 35 40] [50 60] [70 80 90]
keys from 25 to 65: 25 30 35 40 50 60
4 leaves read
```

</details>

> [!STRUX] Practice in Strux
> - [B-tree insert beside B+ tree insert](strux:compare/btree-insert,bplus-insert) runs both on the same keys; type 10, 20, 30, 40, 50, 60, 70 with 65 to insert, and look for the keys that appear twice in the B+ tree.
> - [Keeping trees balanced](strux:course/balanced/6) opens at the step for B-tree insertion and goes on through deletion and the B+ tree range query, with a note on what to watch at each step.

<Quiz id="q6" />

## B-trees in databases and file systems {#indexes}

Nearly every relational database stores its indexes as B+ trees, with one node per page. PostgreSQL's default index type is a B-tree, on pages of 8192 bytes by default. MySQL's InnoDB engine uses 16 KB pages and keeps each table's rows in the leaves of its primary-key index, so a table is itself a B+ tree. SQLite stores each table in a B-tree whose leaves hold all the row data, while its interior pages hold only keys and child pointers, which is the B+ tree arrangement. Its indexes use a second kind of B-tree that holds keys only. A query such as `WHERE price BETWEEN 10 AND 20` becomes a range query: one walk down and a scan along the leaves. A connection from Java reaches the same indexes [through JDBC](/introduction-to-jdbc).

File systems use the same structures for directories and file metadata. Apple's HFS Plus keeps its catalog of files and folders in a B-tree whose leaf nodes hold all the data records, with the nodes of each level linked to their neighbours. Linux file systems use B-tree variants too: ext4, for example, indexes large directories with a B-tree keyed by a hash of the file name, and maps file offsets to disk blocks with an extent tree. The file-system chapters, [file-system implementation](/file-system-implementation-and-allocation) and [modern file systems](/vfs-nfs-and-modern-file-systems), describe where these indexes sit; the first covers ext4's [hashed directory index](/file-system-implementation-and-allocation#hash-table) and its [extent tree](/file-system-implementation-and-allocation#extent-tree).

A [hash index](/hashing) finds one key with about one probe on average, but it keeps no order, so it cannot answer a range query or return keys sorted. This is the main reason the B+ tree is the default index, and hashing appears as an extra option for equality lookups.

> [!DEEPER] Going deeper: B-trees with many readers and writers
> A database lets many transactions use one index at once. The proactive split helps here, since an insertion never needs to go back up, so it can release the lock on a node as soon as it has moved past it. PostgreSQL goes further with the method of Lehman and Yao, published in 1981. Each node also points to its right sibling, as the leaves of a B+ tree do, and stores a high key, an upper bound for its keys. A reader that arrives at a node just after a concurrent split, and finds that its key has moved right, follows the sibling pointer instead of starting again from the root.

## Classic interview questions {#interview}

**Why do databases use B+ trees rather than binary search trees or hash tables?** Answer it before opening the solution.

> [!SOLUTION] Show solution
>
> 1. The cost of an index lookup is the number of pages read from disk. A balanced binary tree with $n$ keys has at least $\lceil \log_2(n + 1) \rceil$ levels, 30 for a billion keys, and each level is a separate page read because each node holds one key.
> 2. A B+ tree node fills a page and holds hundreds of keys, so the height is $O(\log_t n)$ with $t$ in the hundreds. With $t = 500$ a billion keys fit in exactly 4 levels, of which the top one or two stay in memory.
> 3. All leaves are at the same depth after every insertion and deletion, so this cost holds in the worst case.
> 4. A hash index cannot answer range queries or return keys in order. A B+ tree answers them with one walk down and a scan along the linked leaves, and its internal nodes, which carry no records, branch more widely than B-tree nodes.

**How many disk reads does a search take among $10^9$ keys in a B-tree with $t = 500$, and how many if the top two levels are kept in memory?**

> [!SOLUTION] Show solution
>
> 1. The upper bound gives
>
>    $$
>    h \le 1 + \log_{500}\frac{10^9 + 1}{2} \approx 4.22,
>    $$
>
>    so at most 4 levels. A node has at most 1000 children, and $1000^3 - 1 < 10^9$, so 3 levels are too few and the height is exactly 4.
> 2. A search reads at most one node per level, so at most 4 reads.
> 3. The top two levels have at most $1 + 1000 = 1001$ nodes. With 8-byte keys, pointers and count, a node of 999 keys and 1000 pointers takes $999 \cdot 8 + 1000 \cdot 8 + 8 = 16\,000$ bytes, so the two levels need about 16 MB, which fits in memory easily. Only the third and fourth levels are read from disk: at most 2 reads.

**What is the difference between a B-tree and a B+ tree?** A B-tree stores each key once, in an internal node or a leaf, and a search may stop early at an internal node. A B+ tree stores every key in a leaf, uses copies of keys in the internal nodes, links the leaves for range scans, and copies a key up when a leaf splits but pushes it up when an internal node splits.

<Quiz id="q7" />

The next chapter, [splay trees and treaps](/splay-trees-and-treaps), returns to binary trees in memory and keeps them fast without storing any balance information at all.
