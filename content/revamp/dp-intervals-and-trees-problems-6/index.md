---
title: "DP Intervals and Trees, Round 2, 6: Placing Cameras on a Tree"
slug: "dp-intervals-and-trees-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the fewest cameras that watch every node of a binary tree. A post-order walk gives each node one of three states, and a greedy rule at each node decides where a camera goes."
tags: [data-structures, algorithms, interview-problems, dp-intervals-and-trees, c]
series: "Data Structures and Algorithms"
series_order: 346
teaches: [lc968-binary-tree-cameras]
mentions: [dp-on-trees]
prerequisites: [dynamic-programming-patterns, advanced-dynamic-programming, dp-intervals-and-trees-problems-5]
merged_from: []
---

[Robbing houses in a tree](/dynamic-programming-patterns#tree-dp) gave every subtree a pair of numbers, one for each choice at its root, and computed them children before parent. [Tree DP](/advanced-dynamic-programming#tree-dp) generalises that shape: a node decides only after its children have reported. This chapter uses the same post-order walk on a problem where each node reports a single small label, three states in all, and a greedy rule at each node is enough.

There is one problem: the fewest cameras that watch every node of a binary tree.

## Fewest cameras to watch every node {#lc968}

Practise it on LeetCode: 968. Binary Tree Cameras.

A binary tree has $n$ nodes. You may place a camera on any node. A camera watches three things: its own node, its parent and its children. It does not watch grandparents or grandchildren. The task is to place as few cameras as possible so that every node is watched.

In the code the nodes are numbered 0 to $n-1$ with the root at 0, and two arrays `L` and `R` hold the left and right child of each node, or -1 when there is none. Our example has 9 nodes:

```text
              0
            /   \
           1     2
          / \     \
         3   4     5
        /     \   /
       6       7 8
```

The answer for this tree is 4. One optimal choice puts cameras on nodes 3, 4, 5 and 0. Node $3$ watches 6, 3 and 1, node $4$ watches 7, 4 and 1, node $5$ watches 8, 5 and 2, and node $0$ watches 0, 1 and 2. Three cameras cannot be enough. The leaves 6, 7 and 8 are far apart, and each leaf can be watched only from itself or from its parent, so three separate cameras are forced, one near each leaf. Node $0$ is the parent of 1 and 2 only, so none of those three cameras can watch it, and a fourth camera is needed.

### Brute force {#lc968-brute}

The direct method tries every subset of the nodes as the camera set. For each subset it checks that every node is watched, which means that the node, its parent or one of its children carries a camera. Among the subsets that pass, it keeps the smallest.

A tree with 9 nodes has $2^9 = 512$ subsets, and each check visits 9 nodes, which is instant. The count doubles with every extra node. For 30 nodes there are $2^{30}$ subsets, more than a billion, and for 1000 nodes the number of subsets cannot be written down in any useful way. The brute force is useful as a reference for small trees, and the solution below is compared against it.

<details><summary>Brute force program</summary>

```c title="cameras_brute.c"
#include <stdio.h>

/* Tries every set of nodes as the camera set (2^n sets, n <= 16), keeps those that watch every node, and
   returns the smallest size. */
int cameras_brute(const int L[], const int R[], int n)
{
    int par[16], mask, v, best = n, size;
    for (v = 0; v < n; v++)
        par[v] = -1;
    for (v = 0; v < n; v++) {
        if (L[v] >= 0)
            par[L[v]] = v;
        if (R[v] >= 0)
            par[R[v]] = v;
    }
    for (mask = 0; mask < (1 << n); mask++) {
        int ok = 1;
        for (v = 0; v < n && ok; v++) {
            int watched = (mask >> v) & 1;
            if (par[v] >= 0 && ((mask >> par[v]) & 1))
                watched = 1;
            if (L[v] >= 0 && ((mask >> L[v]) & 1))
                watched = 1;
            if (R[v] >= 0 && ((mask >> R[v]) & 1))
                watched = 1;
            ok = watched;
        }
        if (ok) {
            size = 0;
            for (v = 0; v < n; v++)
                size += (mask >> v) & 1;
            if (size < best)
                best = size;
        }
    }
    return n == 0 ? 0 : best;
}

int main(void)
{
    int L[] = {1, 3, -1, 6, -1, 8, -1, -1, -1};
    int R[] = {2, 4, 5, -1, 7, -1, -1, -1, -1};
    printf("brute force = %d\n", cameras_brute(L, R, 9));
    return 0;
}
```

```text output-of="cameras_brute.c"
brute force = 4
```

</details>

### The key observation {#lc968-idea}

Start at the bottom. A leaf has nobody below it, so it can be watched only by itself or by its parent. A camera on the parent is at least as good as a camera on the leaf: the parent's camera watches the leaf, the parent, the grandparent and the leaf's sibling, which is everything the leaf's camera watches and more. Any solution with a camera on a leaf can therefore move that camera to the leaf's parent and still watch every node it watched before. This exchange argument says that cameras never need to sit on leaves, and it applies again one level up: put a camera as high as the situation allows.

To use this, visit the nodes in post order, children before parent, so that a node decides after it knows what happened below it. Each node reports one of three states to its parent:

- state 0: the node is not watched yet, so its parent must help;
- state 1: the node is watched and has no camera;
- state 2: the node has a camera.

A missing child counts as state 1. It needs nothing, and it must not force a camera onto its parent.

At a node $v$ whose children report states $a$ and $b$, the rule has three cases, tested in this order:

1. If $a$ or $b$ is 0, some child is unwatched and only $v$ can watch it. Put a camera on $v$, add one to the count and report state 2.
2. Otherwise, if $a$ or $b$ is 2, a child has a camera, so $v$ is watched. Report state 1.
3. Otherwise both children are watched and neither has a camera, so $v$ is not watched. Report state 0 and let the parent decide.

The order of the first two cases matters. When one child is unwatched and the other has a camera, $v$ still needs a camera for the unwatched child, so case 1 must come first.

Nothing above the root can help it, so the root gets a final check: if the root reports state 0, one more camera goes on the root.

The greedy rule is safe because a node reports state 0 only when its whole subtree below is watched and nothing cheaper is available there. The camera is delayed until a child forces it, and then it goes on the parent, where it watches the most new nodes. That is the exchange argument again, applied at every level.

<Quiz id="q1" />

### The solution in C {#lc968-code}

The function `visit` implements the three states, and `cameras` starts it at the root and applies the final root check. The listing below shows `cameras`; the recursive `visit` is in the Full program box underneath and has exactly the rules above. A null child returns 1, the two recursive calls come first, and the tests `a == 0 || b == 0` and `a == 2 || b == 2` come in that order.

```c id="lc968-core"
int cameras(const int L[], const int R[], int n)
{
    lc = L;
    rc = R;
    count = 0;
    if (n == 0)
        return 0;
    if (visit(0) == 0)
        count++;
    return count;
}
```

<details><summary>Full program</summary>

```c title="cameras.c"
#include <stdio.h>

/* A binary tree with nodes 0..n-1 and root 0.
   lc[v] and rc[v] are the children of v, or -1
   when there is none. */
static const int *lc, *rc;
static int count;

/* 0: v is not watched yet, 1: v is watched but
   has no camera, 2: v has a camera. A camera
   watches its own node, its parent and its
   children. */
static int visit(int v)
{
    int a, b;
    if (v < 0)
        return 1;
    a = visit(lc[v]);
    b = visit(rc[v]);
    if (a == 0 || b == 0) {
        count++;
        return 2;
    }
    if (a == 2 || b == 2)
        return 1;
    return 0;
}

int cameras(const int L[], const int R[], int n)
{
    lc = L;
    rc = R;
    count = 0;
    if (n == 0)
        return 0;
    if (visit(0) == 0)
        count++;
    return count;
}

int main(void)
{
    int L[] = {1, 3, -1, 6, -1, 8, -1, -1, -1};
    int R[] = {2, 4, 5, -1, 7, -1, -1, -1, -1};
    printf("cameras = %d\n", cameras(L, R, 9));
    return 0;
}
```

</details>

```text id="lc968-out" output-of="cameras.c"
cameras = 4
```

<SeeLink src="verify/see/cameras.c" output="lc968-out" label="Step through this in See" />

### Trace on our example {#lc968-trace}

The trace shows every node when it is entered and when it finishes, with the states of its two children and the number of cameras placed so far. Indentation shows the depth. The nodes finish in the order 6, 3, 7, 4, 1, 8, 5, 2, 0, which is the post order of the tree.

1. Node $6$ is a leaf. Both its children are missing and count as state 1, so no case fires and it reports state 0: it is not watched.
2. Node $3$ has the unwatched child 6, so case 1 fires. A camera goes on node $3$, the count becomes 1, and node $3$ reports state 2.
3. Node $7$ is a leaf and reports state 0. Its parent, node $4$, sees the unwatched child on its right, so it gets a camera: the count becomes 2 and node $4$ reports state 2.
4. Node $1$ has children 3 and 4, both with cameras. Neither is unwatched, a child has a camera, so node $1$ is watched and reports state 1. No camera is added.
5. Node $8$ is a leaf with state 0. Node $5$ puts a camera on itself, the count becomes 3, and it reports state 2.
6. Node $2$ has no left child (state 1) and a right child with a camera (state 2), so it is watched and reports state 1.
7. Node $0$ has two children that are watched without cameras, both state 1. No case fires and the root reports state 0.

Back in `cameras`, the root's state is 0, so the root is unwatched and one more camera is placed there. The total is 4, the same as the brute force, and the cameras are on nodes 3, 4, 5 and 0.

The trace does not show the mixed case, where one child reports 0 and the other 2. A node with a leaf on one side and a camera-carrying child on the other side is such a case: it needs a camera for the leaf even though a child already has one. Placing case 2 before case 1 would miss it.

<StruxReplay input="verify/strux/postorder.json" label="Watch the post-order walk in Strux" />

<details><summary>Trace of the run</summary>

```text id="lc968-trace" output-of="cameras_trace.c"
enter node 0
  enter node 1
    enter node 3
      enter node 6
      finish node 6: left state 1, right state 1 -> state 0, cameras so far 0
    finish node 3: left state 0, right state 1 -> state 2, cameras so far 1
    enter node 4
      enter node 7
      finish node 7: left state 1, right state 1 -> state 0, cameras so far 1
    finish node 4: left state 1, right state 0 -> state 2, cameras so far 2
  finish node 1: left state 2, right state 2 -> state 1, cameras so far 2
  enter node 2
    enter node 5
      enter node 8
      finish node 8: left state 1, right state 1 -> state 0, cameras so far 2
    finish node 5: left state 0, right state 1 -> state 2, cameras so far 3
  finish node 2: left state 1, right state 2 -> state 1, cameras so far 3
finish node 0: left state 1, right state 1 -> state 0, cameras so far 3
root state 0, the root is not watched: one more camera
cameras = 4
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc968-cost}

**Time.** `visit` is called once for every node and once for every missing child. A tree with $n$ nodes has $n + 1$ missing child slots in total, so there are $n + (n + 1) = 2n + 1$ calls. For our 9 nodes that is 19 calls. Each call does a constant amount of work, so the time is $O(n)$. The brute force costs $2^n \cdot n$, which is 4608 steps for the example, and grows far faster.

**Space.** The only extra memory is the recursion stack, whose depth is the height $h$ of the tree: $O(h)$. A tree shaped like a path has $h = n$. For $n$ up to 1000 this is harmless. For a path of 100000 nodes the recursion could overflow the stack, and the usual remedy is to process the nodes in reverse breadth-first order with an array of states, which gives the same answer without recursion.

**Edge cases.**

- An empty tree needs 0 cameras, and `cameras` returns at once when $n = 0$.
- A single node reports state 0, and the root check adds the only camera: the answer is 1.
- A root with two leaves needs 1 camera, on the root.
- A path of $n$ nodes needs $\lceil n/3 \rceil$ cameras, because one camera covers three consecutive nodes. A path of 4 nodes needs 2 and a path of 7 nodes needs 3.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** "A node can only decide after its children have reported, so I walk in post order. Each node returns one of three states: not watched, watched without a camera, or has a camera. A missing child counts as watched. If any child is not watched, I put a camera here. Otherwise, if a child has a camera, I am watched. Otherwise I am not watched and my parent decides. A camera on a leaf's parent is never worse than one on the leaf, so the greedy choice is safe. The root needs a final check. The time is $O(n)$ and the stack is $O(h)$."
>
> **Follow-ups.**
> - Each node has a cost for its camera. The greedy argument no longer holds, and the answer is a DP with three values per node: the cheapest cost with a camera here, with the node watched by a child, and with the node watched by its parent.
> - A camera also watches grandparents. The states become the distance to the nearest camera, with the same post-order idea.
> - Print where the cameras go. Store the node in an array at the point where the count increases.
> - The tree has any number of children per node. Loop over the children, and the rule "any child in state 0 forces a camera here" stays the same.
> - A tree of 100000 nodes. Replace the recursion with a loop over the nodes in reverse breadth-first order.
>
> **Classic mistakes.**
> - Returning 0 for a missing child, which forces a camera onto every leaf's parent and over-counts.
> - Forgetting the root check, which misses the camera when the root is the only unwatched node.
> - Testing for a camera below before testing for an unwatched child.
> - Putting the camera on the leaf instead of its parent.
> - Keeping the count in a global variable and not resetting it between calls.

## What the three states teach {#closing}

The house-robber tree problem needed two numbers per node because the best choice at a parent depended on the exact value of each choice below. Here the choices are ordered by how much they help the parent, and the greedy rule picks the cheapest valid one at each node, so one small state per node is enough. When a tree problem asks for a minimum count of something placed on nodes, it is worth asking whether a state per node and a delayed, bottom-up decision work before reaching for a full table.

The pieces of the solution are the post-order walk, the three states with null counted as watched, the case order, and the root check. The result is a linear-time answer to a problem whose direct method grows as $2^n$.

<Quiz id="q4" />
