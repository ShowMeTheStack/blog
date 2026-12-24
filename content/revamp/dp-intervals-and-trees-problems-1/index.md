---
title: "DP Intervals and Trees 1: Counting Tree Shapes and Robbing Houses in a Tree"
slug: "dp-intervals-and-trees-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Count the binary search trees that n distinct keys can form, and find the most loot that can be taken from houses on a tree when a parent and its child cannot both be robbed. Both use a table or a pair of values built from smaller pieces of the same kind."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 170
teaches: [lc96-unique-binary-search-trees, lc337-house-robber-iii]
mentions: [dp-on-trees]
prerequisites: [dynamic-programming-patterns]
merged_from: []
---

The earlier dynamic programming chapters filled tables over prefixes of a string and over the cells of a grid. [Dynamic programming patterns](/dynamic-programming-patterns) added two further shapes of state. In [matrix-chain multiplication](/dynamic-programming-patterns#matrix-chain) the state is a piece of the input, from position i to position j, and the last split cuts the piece into two independent smaller pieces, so short pieces are solved before long ones. In [house robber on a tree](/dynamic-programming-patterns#tree-dp) the state is a subtree, and a recursive function returns two numbers for each node, one for each situation the parent cares about. This chapter has two problems of that kind: counting the binary search trees that n keys can form, and robbing houses that sit on a tree.

## How to recognise this pattern {#recognise}

Three signals point to this family of problems.

1. The question asks for the best value, or the number of ways, inside a range or a size, and one choice in the middle splits the range into two parts. Typical wordings are "which element is the root", "which element is removed last" and "where is the last split". When the element in the middle is fixed, the left part and the right part never touch each other. They are solved separately and their answers are multiplied or added.
2. The data is a tree in which a node and its child cannot both be chosen, or the question asks for a value for every subtree. Each node then returns one or two numbers after its children have returned, which is the post-order walk of [the traversal chapter](/binary-tree-traversals#depth-first).
3. The answer for a large piece is built from answers for smaller pieces of the same kind: the inside of a range, the two sides of a root, the subtrees of a node.

Some problems look similar and belong elsewhere. A longest palindromic substring with no gaps grows from a centre. Houses in a line need two running variables and no table. Two different strings need the two-dimensional table of [the string chapters](/dynamic-programming-patterns#lcs).

## How many search trees can n keys form? {#lc96}

Practise it on LeetCode: 96. Unique Binary Search Trees.

A binary search tree keeps smaller keys in the left subtree and larger keys in the right subtree, as described in [the binary search tree chapter](/binary-search-trees#bst-property). Take the keys 1, 2, ..., n. The question is how many different binary search trees hold exactly these n keys. Two trees are different when their shapes differ, and a mirror image counts as a different tree.

For n = 3 the answer is 5. Writing a tree as root(left, right) with a dot for an empty side, the five trees are these.

```text
1(., 2(., 3))
1(., 3(2, .))
2(1, 3)
3(1(., 2), .)
3(2(1, .), .)
```

Two trees have root 1, one has root 2 and two have root 3. It is tempting to answer with the number of ways to insert the keys, which is 6 for three keys, but the insertion orders 2, 1, 3 and 2, 3, 1 build the same tree, so the number of orders overcounts.

### Brute force {#lc96-brute}

The direct method inserts the keys in every possible order, builds the search tree each time and counts the different trees that come out. A tree with distinct keys is identified by the order in which a pre-order walk meets its keys, so the program keeps a list of these names and adds a name only if it is new. On our example it finds 6 orders and 5 different trees for 3 keys, and 24 orders and 14 different trees for 4 keys.

There are n! insertion orders, and each one costs about $n^2$ steps to build and to compare with the names found so far, so the work is at least $n \cdot n!$. For 4 keys there are 24 orders, for 8 keys there are 40320, for 12 keys there are 479001600 and for 19 keys there are 121645100408832000, which no computer can walk through. The program works only up to 8 keys.

<details><summary>Brute force program</summary>

```c title="bst_shapes_brute.c"
#include <stdio.h>
#include <string.h>

#define BMAX 8
#define BSHAPES 1430   /* the shapes of 8 keys */

/* Brute force: insert the n distinct keys in every
   possible order (n! orders, n <= 8), build the search
   tree each time, and count how many DIFFERENT trees
   come out. A search tree is known by the order in
   which a pre-order walk meets its keys, so that key
   order is the name of the tree. */
static int key[BMAX], lft[BMAX], rgt[BMAX];
static int names[BSHAPES][BMAX], nshapes, norders;

/* insert key number j into the tree whose root is node root */
static void insert(int root, int j)
{
    int v = root;
    for (;;) {
        if (key[j] < key[v]) {
            if (lft[v] < 0) { lft[v] = j; return; }
            v = lft[v];
        } else {
            if (rgt[v] < 0) { rgt[v] = j; return; }
            v = rgt[v];
        }
    }
}

static void preorder(int v, int name[], int *len)
{
    if (v < 0)
        return;
    name[(*len)++] = key[v];
    preorder(lft[v], name, len);
    preorder(rgt[v], name, len);
}

/* build the tree of one insertion order, remember a new shape */
static void one_order(const int seq[], int n)
{
    int name[BMAX], len = 0, i, s;
    size_t sz = sizeof(int) * (size_t)n;
    for (i = 0; i < n; i++)
        lft[i] = rgt[i] = -1;
    for (i = 1; i < n; i++)
        insert(seq[0], seq[i]);
    preorder(seq[0], name, &len);
    for (s = 0; s < nshapes; s++)
        if (memcmp(names[s], name, sz) == 0)
            return;
    memcpy(names[nshapes++], name, sz);
}

/* every order of the key numbers 0..n-1 (a permutation) */
static void orders(int seq[], int used[], int depth, int n)
{
    int i;
    if (depth == n) {
        norders++;
        one_order(seq, n);
        return;
    }
    for (i = 0; i < n; i++)
        if (!used[i]) {
            used[i] = 1;
            seq[depth] = i;
            orders(seq, used, depth + 1, n);
            used[i] = 0;
        }
}

/* number of different search trees of the n distinct keys k[] */
int bst_shapes_brute(const int k[], int n)
{
    int seq[BMAX], used[BMAX], i;
    nshapes = 0;
    norders = 0;
    if (n == 0)
        return 1;             /* the empty tree is 1 shape */
    for (i = 0; i < n; i++) {
        key[i] = k[i];
        used[i] = 0;
    }
    orders(seq, used, 0, n);
    return nshapes;
}

int main(void)
{
    int k[] = {1, 2, 3, 4};
    int n, shapes;
    for (n = 3; n <= 4; n++) {
        shapes = bst_shapes_brute(k, n);
        printf("%d keys: %d orders, %d different trees\n",
               n, norders, shapes);
    }
    return 0;
}
```

```text output-of="bst_shapes_brute.c"
3 keys: 6 orders, 5 different trees
4 keys: 24 orders, 14 different trees
```

</details>

### The key observation {#lc96-idea}

Pick the root first. If key k is the root, then the keys 1 to k-1 must all go into the left subtree and the keys k+1 to n must all go into the right subtree, because that is what the search-tree property demands. The left subtree is therefore any search tree of k-1 keys, the right subtree is any search tree of n-k keys, and the two choices are independent, so the numbers of choices are multiplied.

The count depends only on how many keys a side has and not on which keys they are. Let g[m] be the number of search trees on m distinct keys, with g[0] = 1 for the empty tree, which is one way to have no tree at all. Then

$$
g[m] = \sum_{k=1}^{m} g[k-1] \cdot g[m-k]
$$

and the answer is g[n]. For 3 keys, root 1 leaves nothing on the left (g[0] = 1) and two keys on the right (g[2] = 2), giving 2 trees. Root 2 leaves one key on each side, giving 1 times 1 = 1 tree. Root 3 mirrors root 1 and gives 2. The total is 2 + 1 + 2 = 5, which matches the five trees drawn above.

This is the idea of the matrix chain with the root in the role of the last split. Only the size of a piece matters here and not its position, so the table is indexed by the size m alone. A size-m tree reads only smaller sizes, so filling m = 1, 2, ..., n in order means that every value read is already final.

<Quiz id="q1" />

<Quiz id="q2" />

The function keeps the table g in a local array. The outer loop is over the size m, the inner loop is over the root k, and each pass adds one product. The array has room for 20 entries, which covers n up to 19.

```c title="bst_shapes.c"
#include <stdio.h>

#define NMAX 19

/* g[m] = how many different binary search trees can
   hold m distinct keys. Any of the m keys can be the
   root; the keys smaller than it form the left subtree
   and the larger ones the right subtree, and the two
   sides are chosen independently of each other. */
int bst_shapes(int n)
{
    int g[NMAX + 1], m, k;
    g[0] = 1;
    for (m = 1; m <= n; m++) {
        g[m] = 0;
        for (k = 1; k <= m; k++)
            g[m] += g[k - 1] * g[m - k];
    }
    return g[n];
}

int main(void)
{
    printf("3 keys: %d shapes\n", bst_shapes(3));
    printf("4 keys: %d shapes\n", bst_shapes(4));
    return 0;
}
```

```text id="lc96-out" output-of="bst_shapes.c"
3 keys: 5 shapes
4 keys: 14 shapes
```

<SeeLink src="verify/see/bst_shapes.c" output="lc96-out" label="Step through this in See" />

### Trace on our example {#lc96-trace}

The trace prints every product. For m = 1 there is one root, with empty sides on both sides, and 1 times 1 gives g[1] = 1. For m = 2, root 1 has an empty left side and one key on the right, and root 2 has the mirror situation, so the two products are 1 and 1 and g[2] = 2.

For m = 3 the sum grows as 2, then 3, then 5, which are the three terms 1 times 2, 1 times 1 and 2 times 1 from the previous section. That is where the five trees come from, and g[3] = 5.

For m = 4 the four roots give 1 times 5, 1 times 2, 2 times 1 and 5 times 1, so the running sum goes 5, 7, 9 and 14. Notice that the products for roots 1 and 4 are equal, and so are the products for roots 2 and 3, because a root k with k-1 keys on the left mirrors a root with k-1 keys on the right. The answer for 4 keys is g[4] = 14, which agrees with the brute force.

<details><summary>Trace of the run</summary>

```text id="lc96-trace" output-of="bst_shapes_trace.c"
g[0] = 1 (the empty tree is 1 shape)
m = 1 keys:
  root k = 1: left 0 key(s) g[0] = 1, right 0 key(s) g[0] = 1, 1 * 1 = 1, sum so far 1
  g[1] = 1
m = 2 keys:
  root k = 1: left 0 key(s) g[0] = 1, right 1 key(s) g[1] = 1, 1 * 1 = 1, sum so far 1
  root k = 2: left 1 key(s) g[1] = 1, right 0 key(s) g[0] = 1, 1 * 1 = 1, sum so far 2
  g[2] = 2
m = 3 keys:
  root k = 1: left 0 key(s) g[0] = 1, right 2 key(s) g[2] = 2, 1 * 2 = 2, sum so far 2
  root k = 2: left 1 key(s) g[1] = 1, right 1 key(s) g[1] = 1, 1 * 1 = 1, sum so far 3
  root k = 3: left 2 key(s) g[2] = 2, right 0 key(s) g[0] = 1, 2 * 1 = 2, sum so far 5
  g[3] = 5
m = 4 keys:
  root k = 1: left 0 key(s) g[0] = 1, right 3 key(s) g[3] = 5, 1 * 5 = 5, sum so far 5
  root k = 2: left 1 key(s) g[1] = 1, right 2 key(s) g[2] = 2, 1 * 2 = 2, sum so far 7
  root k = 3: left 2 key(s) g[2] = 2, right 1 key(s) g[1] = 1, 2 * 1 = 2, sum so far 9
  root k = 4: left 3 key(s) g[3] = 5, right 0 key(s) g[0] = 1, 5 * 1 = 5, sum so far 14
  g[4] = 14
answer g[4] = 14
```

</details>

### Cost and edge cases {#lc96-cost}

The outer loop runs n times and the inner loop runs m times for size m, so the number of products is $1 + 2 + \cdots + n = n(n+1)/2$. For n = 3 that is 6 products and for n = 19 it is 190, while the brute force would have to walk through 19! orders. The time is $O(n^2)$. The table has n + 1 entries, so the space is $O(n)$.

The counts grow quickly. The value for 19 keys is 1767263190, which still fits in a 32-bit int whose largest value is 2147483647. For 20 keys the answer is 6564120420, which does not fit, so the function accepts n up to 19. Each product is at most the sum it contributes to, so no intermediate value is larger than the final g[m].

Edge cases:

- n = 0 gives 1, the empty tree. The function returns g[0] directly.
- n = 1 gives 1, and n = 2 gives 2, one tree for each choice of root.
- The key values do not matter. Any n distinct keys give the same count as the keys 1 to n.
- Duplicate keys change the problem, because the search-tree property must then say on which side an equal key goes.

> [!NOTE] Interview corner
> **Say aloud.** "If key k is the root, the k-1 smaller keys go left and the n-k larger keys go right. The two sides are independent, so the count for that root is g[k-1] times g[n-k]. I sum over all roots with g[0] = 1. I fill the table by increasing size, which is $O(n^2)$ time and $O(n)$ space."
>
> **Follow-ups.**
> - Give a closed form. The counts are the Catalan numbers, $\binom{2n}{n}/(n+1)$. For n = 3 this is 20 divided by 4, which is 5.
> - Return the trees themselves. Build them recursively: for each root, combine every left tree with every right tree. The output size is the count itself, so no method can do better than that.
> - What changes if the keys are not distinct? The count then depends on the rule for equal keys.
>
> **Classic mistakes.**
> - Answering n! because every insertion order seems to give a tree. Different orders give the same tree.
> - Adding g[k-1] and g[m-k] instead of multiplying them.
> - Starting g[0] at 0, which makes every product 0.
> - Looping the root from 0 to m, or the size from 0, and reading an index outside the table.

<Quiz id="q3" />

## Robbing houses on a tree {#lc337}

Practise it on LeetCode: 337. House Robber III.

The houses are the nodes of a binary tree, and the entrance is the root. Every house holds some loot, a whole number that is at least 0. Two houses joined by a branch, a parent and its child, set off an alarm if both are robbed. What is the most loot that can be taken?

Our example has 7 houses. The root holds 4 and has two children: a left child holding 20 and a right child holding 5. The house with 20 has children holding 3 and 6. The house with 5 has only a right child holding 9, and that house has only a left child holding 2. In the program the houses are numbered 0 to 6 in the order root, 20, 5, 3, 6, 9, 2, and arrays give each house's loot and its left and right child, with -1 for no child.

```text
            4
          /   \
        20     5
       /  \     \
      3    6     9
                /
               2
```

The answer is 29, from robbing the house with 20 and the house with 9. They are not joined by a branch, and no better pair of houses is allowed. This plan takes one house from the second level and one from the third, so a rule such as "rob every other level" fails. Levels 0 and 2 give 4 + 3 + 6 + 9 = 22, levels 1 and 3 give 20 + 5 + 2 = 27, and both are below 29.

### Brute force {#lc337-brute}

The direct method tries every group of houses, keeps the groups in which no chosen house has its parent chosen as well, and takes the best total. A tree with n houses has $2^n$ groups, and checking a group costs about n steps, so the work is $\Theta(n \cdot 2^n)$. With 7 houses there are 128 groups, which is easy, but with 40 houses there are more than a trillion groups.

<details><summary>Brute force program</summary>

```c title="tree_loot_brute.c"
#include <stdio.h>

#define MAXN 64

/* Brute force: every group of houses (2 to the power n
   choices, n <= 20); a group is allowed when no chosen
   house has its parent chosen too. Keep the best loot. */
int tree_loot_brute(const int val[], const int left[],
                    const int right[], int n)
{
    int parent[MAXN], v, best = 0, sum, ok;
    unsigned long mask;
    for (v = 0; v < n; v++)
        parent[v] = -1;
    for (v = 0; v < n; v++) {
        if (left[v] >= 0)
            parent[left[v]] = v;
        if (right[v] >= 0)
            parent[right[v]] = v;
    }
    for (mask = 0; mask < (1UL << n); mask++) {
        sum = 0;
        ok = 1;
        for (v = 0; v < n && ok; v++)
            if (mask >> v & 1UL) {
                sum += val[v];
                if (parent[v] >= 0 && (mask >> parent[v] & 1UL))
                    ok = 0;
            }
        if (ok && sum > best)
            best = sum;
    }
    return best;
}

int main(void)
{
    int val[]   = {4, 20, 5, 3, 6, 9, 2};
    int left[]  = {1, 3, -1, -1, -1, 6, -1};
    int right[] = {2, 4, 5, -1, -1, -1, -1};
    printf("%d\n", tree_loot_brute(val, left, right, 7));
    return 0;
}
```

```text output-of="tree_loot_brute.c"
29
```

</details>

### The key observation {#lc337-idea}

Looking at the subtree of a house v, the parent of v cares about only two situations: v is robbed, or v is not robbed. Let take(v) be the most loot from the subtree of v when v is robbed, and skip(v) the most loot when v is not robbed.

If v is robbed, its children must be left alone, so each child contributes its skip value:

$$
\text{take}(v) = \text{loot}(v) + \text{skip}(\text{left}) + \text{skip}(\text{right}).
$$

If v is not robbed, each child is free to do whatever is better for it:

$$
\begin{aligned}
\text{skip}(v) &= \max(\text{take}(\text{left}), \text{skip}(\text{left}))\\
&\quad + \max(\text{take}(\text{right}), \text{skip}(\text{right})).
\end{aligned}
$$

A missing child contributes 0. The answer is the larger of take and skip at the root.

A single number per house does not work, because the parent could not tell whether the child itself was used. That is why each subtree reports a pair. When the recursive call for v returns, both numbers are final for the whole subtree, because the function visits the children first, which is the post-order order of [the traversal chapter](/binary-tree-traversals#depth-first).

<Quiz id="q4" />

The helper best computes the pair for one house and writes it through two pointers. The function below calls it for the root and returns the larger value. The complete program, with the helper, follows in the box.

```c id="lc337-core"
/* Most loot when no two houses joined by a branch
   (a parent and its child) are both robbed. */
int tree_loot(const int val[], const int left[],
              const int right[], int n)
{
    int take, skip;
    if (n == 0)
        return 0;
    best(val, left, right, 0, &take, &skip);
    return take > skip ? take : skip;
}
```

<details><summary>Full program</summary>

```c title="tree_loot.c"
#include <stdio.h>

#define MAXN 64

/* A tree in arrays: node v has loot val[v], left child
   left[v] and right child right[v] (-1 = none). Node 0
   is the root. For the subtree at v: *take = best total
   when v is robbed, *skip = best total when it is not. */
static void best(const int val[], const int left[],
                 const int right[], int v,
                 int *take, int *skip)
{
    int lt = 0, ls = 0, rt = 0, rs = 0;
    if (left[v] >= 0)
        best(val, left, right, left[v], &lt, &ls);
    if (right[v] >= 0)
        best(val, left, right, right[v], &rt, &rs);
    *take = val[v] + ls + rs;
    *skip = (lt > ls ? lt : ls) + (rt > rs ? rt : rs);
}

/* Most loot when no two houses joined by a branch
   (a parent and its child) are both robbed. */
int tree_loot(const int val[], const int left[],
              const int right[], int n)
{
    int take, skip;
    if (n == 0)
        return 0;
    best(val, left, right, 0, &take, &skip);
    return take > skip ? take : skip;
}

int main(void)
{
    int val[]   = {4, 20, 5, 3, 6, 9, 2};
    int left[]  = {1, 3, -1, -1, -1, 6, -1};
    int right[] = {2, 4, 5, -1, -1, -1, -1};
    printf("%d\n", tree_loot(val, left, right, 7));
    return 0;
}
```

</details>

```text id="lc337-out" output-of="tree_loot.c"
29
```

### Trace on our example {#lc337-trace}

The trace shows each house when the call enters it and when it leaves, with the pair it computed. The calls go down the left side first.

- The houses 3 and 6 are leaves with no children. Their pairs are take = 3, skip = 0 and take = 6, skip = 0.
- The house 20 combines them. Taking it gives 20 + 0 + 0 = 20. Skipping it lets both children be robbed, so skip = 3 + 6 = 9.
- The house 2 is a leaf with take = 2 and skip = 0. Its parent, the house 9, has only a left child. Taking the 9 gives 9 + 0 = 9, and skipping it gives max(2, 0) = 2.
- The house 5 has only a right child, the house 9. Taking the 5 gives 5 + 2 = 7, because the 9 must be skipped. Skipping the 5 gives max(9, 2) = 9.
- The root holds 4. Taking it gives 4 + 9 + 9 = 22, from the two skip values of its children. Skipping it gives max(20, 9) + max(7, 9) = 20 + 9 = 29.

The answer is max(22, 29) = 29. The 20 comes from taking the left child, and the 9 comes from skipping the house 5 so that its child 9 can be robbed.

<details><summary>Trace of the run</summary>

```text id="lc337-trace" output-of="tree_loot_trace.c"
enter node 0 (val 4)
  enter node 1 (val 20)
    enter node 3 (val 3)
    leave node 3: lt = 0, ls = 0, rt = 0, rs = 0, take = 3 + 0 + 0 = 3, skip = max(0, 0) + max(0, 0) = 0
    enter node 4 (val 6)
    leave node 4: lt = 0, ls = 0, rt = 0, rs = 0, take = 6 + 0 + 0 = 6, skip = max(0, 0) + max(0, 0) = 0
  leave node 1: lt = 3, ls = 0, rt = 6, rs = 0, take = 20 + 0 + 0 = 20, skip = max(3, 0) + max(6, 0) = 9
  enter node 2 (val 5)
    enter node 5 (val 9)
      enter node 6 (val 2)
      leave node 6: lt = 0, ls = 0, rt = 0, rs = 0, take = 2 + 0 + 0 = 2, skip = max(0, 0) + max(0, 0) = 0
    leave node 5: lt = 2, ls = 0, rt = 0, rs = 0, take = 9 + 0 + 0 = 9, skip = max(2, 0) + max(0, 0) = 2
  leave node 2: lt = 0, ls = 0, rt = 9, rs = 2, take = 5 + 0 + 2 = 7, skip = max(0, 0) + max(9, 2) = 9
leave node 0: lt = 20, ls = 9, rt = 7, rs = 9, take = 4 + 9 + 9 = 22, skip = max(20, 9) + max(7, 9) = 29
answer max(22, 29) = 29
```

</details>

### Cost and edge cases {#lc337-cost}

Each house is entered once and does a constant amount of work, so the time is $O(n)$ for n houses. The brute force needs $2^n$ groups. The space is the depth of the recursion, which equals the height of the tree. A balanced tree has a height near $\log_2 n$, and a tree that is a single chain has a height of n, so the worst case is $O(n)$.

Edge cases:

- No houses gives 0, which the function checks before it reads the root.
- One house gives its own loot. A single house holding 7 gives 7.
- A chain of 4 houses holding 5, 1, 1 and 5 gives 10, from the two ends. They are not neighbours, so taking both is allowed.
- A root holding 3 with two children holding 9 each gives 18. The two children together beat the root.
- All loot equal to 0 gives 0.
- Large loot values need a wider type than int once the sum can pass 2147483647, so a long type is the safer choice there.
- A very long chain makes the recursion as deep as the tree. An interviewer may ask for an explicit stack or a post-order loop in that case.

> [!NOTE] Interview corner
> **Say aloud.** "For each house I compute two numbers: the best loot of its subtree if the house is robbed, and the best loot if it is not. If I rob the house, I take its own loot plus the skip values of the children. If I skip it, each child contributes the larger of its two values. I compute the children first, so every call returns after one visit of its subtree. The answer is the larger value at the root. This is $O(n)$ time and $O(h)$ stack for height h."
>
> **Follow-ups.**
> - Return the houses that are robbed. Store the choice at each node, or walk down from the root with the same comparisons.
> - Houses in a row, or houses in a circle. A row needs two running variables and no recursion, and a circle needs two runs of the row version.
> - A tree with any number of children per node. The sums run over all children, and the time remains $O(n)$.
> - Avoid the recursion. A post-order loop with an explicit stack computes the same pairs.
>
> **Classic mistakes.**
> - Keeping one number per house, so the parent cannot tell whether the child was robbed.
> - Taking the larger value of each child for a robbed house, which allows two neighbours to be robbed.
> - Alternating levels, which fails on the example above.
> - Forgetting that a missing child contributes 0 for both values.
> - Using the maximum at every node, which ignores the effect of the choice on the parent.

<Quiz id="q5" />

## Two ways to split a tree {#split}

Both problems solve a big piece from smaller pieces of the same kind. Counting the search trees on m keys splits the keys at the root into two independent sides, and the table g is filled from small sizes to large ones. Robbing houses splits a subtree at its root into the two subtrees of its children, and each call hands the parent a pair of numbers that describes the two situations of the root. The first problem needs about $n^2/2$ products where the brute force needs n! orders, and the second needs one visit per house where the brute force needs $2^n$ groups.

To practise, look for the same signals in a new problem: a root, a last move or a split point that cuts a range into two independent parts, or a tree in which a node and its children interact through a choice.
