---
title: "Union-Find 1: Redundant Edge in a Graph and Does a Graph Form a Tree"
slug: "union-find-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two union-find problems: find the edge that closes the only loop in a graph that is a tree plus one edge, and decide whether a list of edges makes a tree. Both come down to one question asked of each edge in turn, whether its two ends are already in the same group."
tags: [data-structures, algorithms, interview-problems, union-find, c]
series: "Data Structures and Algorithms"
series_order: 130
teaches: [lc684-redundant-connection, lc261-graph-valid-tree]
mentions: [union-find, disjoint-set-adt, quick-find-vs-quick-union, union-by-rank]
prerequisites: [union-find]
merged_from: []
---

A [disjoint-set structure](/union-find#adt) keeps a collection of groups and answers two questions quickly. `find(x)` returns the leader of the group that holds `x`, and `unite(a, b)` merges the groups of `a` and `b`. Each group is a tree of parent pointers, the leader is the root, and two elements are in the same group exactly when their leaders are equal. The code in this chapter keeps the trees short in the two ways the [theory chapter](/union-find#union-by-rank) describes: the smaller group is hung under the larger one, and `find` halves the path as it climbs, as in [path compression](/union-find#path-compression). With both in place a call costs a very small amount of time on average, and we will treat it as constant.

This chapter solves two problems about undirected graphs whose edges arrive in a list. The first asks which edge of a graph, a tree with one extra edge, closes a loop. The second asks whether a list of edges forms a tree. Vertices are numbered from 0, as in the C arrays.

## How to recognise this pattern {#recognise}

A problem is probably a union-find problem when most of the signals below are present.

- Undirected edges arrive one at a time, or can be processed one at a time, and the question is about groups of connected vertices.
- The question asks whether two things are already connected, how many groups there are, or which edge joins two things that were already together.
- The words loop, cycle, redundant, tree, forest or connected appear in the statement. A tree on $n$ vertices is a connected graph with no loop.
- Equality rules or merge operations create groups, and nothing is ever split again.

Some problems look similar and are not suited to union-find. If the graph is directed, union-find forgets the direction of every edge. If the answer needs an actual path or a distance, a [graph traversal](/graph-traversal) is the tool, because union-find only says that a path exists. If edges are deleted while the questions are asked, the groups would have to split, which the structure cannot do.

The next two sections each follow the same steps: the problem, a brute force and its cost, the observation that removes the search, the C solution, a trace on a small example, the complexity, the edge cases and the points an interviewer listens for.

## The road that closes a loop {#lc684}

Practise it on LeetCode: 684. Redundant Connection.

There are 6 towns numbered 0 to 5 and 6 roads. The roads were built in this order, and the number in front is the position in the list.

| Position | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| Road | 0-1 | 2-3 | 1-2 | 0-3 | 3-4 | 4-5 |

The first 5 roads would already have joined every town into a tree. The sixth road was added on top, so the map has exactly one loop. Closing any road of that loop leaves a map in which every town is still reachable and no loop remains. There may be several such roads, and the problem asks for the one that appears last in the list.

In our map the loop is 0-1-2-3-0 and uses the roads at positions 0, 1, 2 and 3. The roads at positions 4 and 5 hang off town 3 as a tail, and closing either of them would cut off a town. Of the four loop roads, the one at position 3 comes last, so the answer is position 3, the road between towns 0 and 3. The function returns the position, and the program prints the two towns as well.

### Brute force {#lc684-brute}

The direct approach follows the definition. For each road, starting from the last one in the list, pretend that it is closed and search the remaining roads from town 0. If the search reaches all 6 towns, the map is still connected and no loop is left, so this road is the answer. The first road that passes the test, going from the end of the list towards the front, is the last one in the list that can be closed.

A single search that scans the whole list of roads for every town it visits costs about $n \cdot m$ steps, and the outer loop repeats it for up to $m$ roads. With $m = n$ roads the total is $n \cdot n \cdot n = n^3$ steps, so a map of 1000 towns needs about a billion. With adjacency lists each search would cost $n + m$ and the whole thing $O(n^2)$, which is still more work than the question deserves. The program below prints position 3 on our map and serves as a reference.

<details><summary>Brute force program</summary>

```c title="redundant_brute.c"
/* redundant_brute.c: try removing each edge, last one first; keep the first removal that leaves
   every vertex reachable. Cost: m removals, each with a search over the edges, O(m * n * m). */
#include <stdio.h>

int redundant_edge_brute(int e[][2], int m, int n)
{
    int skip, i, top, u, seen, found;
    int mark[1000], stack[1000];
    for (skip = m - 1; skip >= 0; skip--) {
        for (i = 0; i < n; i++)
            mark[i] = 0;
        top = 0;
        stack[top++] = 0;
        mark[0] = 1;
        seen = 1;
        while (top > 0) {
            u = stack[--top];
            for (i = 0; i < m; i++) {
                if (i == skip)
                    continue;
                found = -1;
                if (e[i][0] == u)
                    found = e[i][1];
                else if (e[i][1] == u)
                    found = e[i][0];
                if (found >= 0 && !mark[found]) {
                    mark[found] = 1;
                    seen++;
                    stack[top++] = found;
                }
            }
        }
        if (seen == n)
            return skip;
    }
    return -1;
}

int main(void)
{
    int e[][2] = {{0, 1}, {2, 3}, {1, 2}, {0, 3}, {3, 4}, {4, 5}};
    printf("edge %d\n", redundant_edge_brute(e, 6, 6));
    return 0;
}
```

```text output-of="redundant_brute.c"
edge 3
```

</details>

### The key observation {#lc684-idea}

Build the map the way it was built: add the roads one by one in list order, and keep the towns in groups, two towns being in one group when roads already connect them. Before a road joins its two towns, ask whether they are in the same group. For a road that extends the tree the answer is no, and the two groups merge. The first road for which the answer is yes would join two towns that are already connected, so it closes a loop.

That road is exactly the answer. The map has one loop, and a loop is complete only when its last road is placed. Every road before it in the list was added without trouble, so the roads placed so far form a forest. The road at the moment of the first yes is therefore the loop road that comes last in the list. Roads at the tail, built after the loop was complete, are never looked at.

In an interview this is the sentence to say: I add the roads in order with union-find, and the first road whose two towns already have the same leader is the one that closes the loop, which is the last loop road in the list.

### The solution in C {#lc684-code}

The helpers `find` and `unite` are the ones from the theory chapter and appear in the full program below. `parent[x] == x` marks `x` as the leader of a group, and `size[x]` holds the number of towns in the group while `x` leads it. `find` climbs from `x` to its leader, and at each step it points `parent[x]` at the grandparent so that later climbs are shorter. `unite` finds the two leaders. If they are equal it returns 0 and changes nothing. Otherwise it swaps them when the first group is smaller, so that `ra` always names the larger group, hangs `rb` under `ra`, adds the sizes and returns 1.

The function below uses only the return value of `unite`. It sets every town to lead its own group of size 1, and then feeds the roads in order. The first road for which `unite` returns 0 is the answer and is returned at once, and the roads after it are not examined. The final `return -1` is reached only when no road closes a loop, which cannot happen for the inputs this problem promises.

```c id="lc684-core"
/* e[i] = {a, b} joins towns a and b (0 .. n-1).
   The edges form a tree plus one extra edge.
   Returns the index of the edge that closes
   the loop: the last one that can be removed. */
int redundant_edge(int e[][2], int m, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++)
        if (!unite(e[i][0], e[i][1]))
            return i;       /* already joined */
    return -1;
}
```

<details><summary>Full program</summary>

```c title="redundant.c"
/* redundant.c: the edge that closes a loop, found with union-find. */
#include <stdio.h>

#define MAXV 1000

static int parent[MAXV];    /* parent[x] == x: x leads a group */
static int size[MAXV];      /* group size, kept at the leader */

/* the leader of x; halves the path */
static int find(int x)
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

/* 1 if two groups were joined, 0 if a and b
   were already together */
static int unite(int a, int b)
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {  /* smaller under */
        t = ra;                 /* the bigger */
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

/* e[i] = {a, b} joins towns a and b (0 .. n-1).
   The edges form a tree plus one extra edge.
   Returns the index of the edge that closes
   the loop: the last one that can be removed. */
int redundant_edge(int e[][2], int m, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++)
        if (!unite(e[i][0], e[i][1]))
            return i;       /* already joined */
    return -1;
}

int main(void)
{
    int e[][2] = {{0, 1}, {2, 3}, {1, 2}, {0, 3}, {3, 4}, {4, 5}};
    int k = redundant_edge(e, 6, 6);
    printf("edge %d = (%d, %d) closes a loop\n", k, e[k][0], e[k][1]);
    return 0;
}
```

</details>

```text id="lc684-out" output-of="redundant.c"
edge 3 = (0, 3) closes a loop
```

<SeeLink src="verify/see/redundant.c" output="lc684-out" label="Step through this in See" />

### Trace on our example {#lc684-trace}

At the start every town leads itself and every size is 1. The trace prints the `parent` and `size` arrays after each road.

Road 0 joins towns 0 and 1. Both are leaders, so they are in different groups. The sizes are equal, so town 1 goes under town 0, and the group of 0 has size 2.

Road 1 joins towns 2 and 3 in the same way. Town 2 leads a group of size 2 that holds 2 and 3.

Road 2 joins towns 1 and 2. The call `find(1)` climbs to leader 0 and `find(2)` is 2, which are different, so the groups merge. Both have size 2, so no swap happens: leader 2 goes under leader 0, and the group of 0 has size 4 and holds the towns 0, 1, 2 and 3.

Road 3 joins towns 0 and 3. Here `find(0)` is 0, and `find(3)` climbs from 3 through 2 to 0, halving the path on the way, so `parent[3]` becomes 0. The two leaders are equal, so `unite` returns 0 and the function returns position 3. The road between towns 0 and 3 is the answer, and the roads 3-4 and 4-5 are never read.

<details><summary>Trace of the run</summary>

```text id="lc684-trace" output-of="redundant_trace.c"
start: parent [0 1 2 3 4 5] size [1 1 1 1 1 1]
edge 0 (0,1): find(0)=0 find(1)=1 -> join, leader 0, size 2
       parent [0 0 2 3 4 5] size [2 1 1 1 1 1]
edge 1 (2,3): find(2)=2 find(3)=3 -> join, leader 2, size 2
       parent [0 0 2 2 4 5] size [2 1 2 1 1 1]
edge 2 (1,2): find(1)=0 find(2)=2 -> join, leader 0, size 4
       parent [0 0 0 2 4 5] size [4 1 2 1 1 1]
edge 3 (0,3): find(0)=0 find(3)=0 -> same leader, this edge closes a loop, answer edge 3
       parent [0 0 0 0 4 5] size [4 1 2 1 1 1]
```

</details>

### Cost and edge cases {#lc684-cost}

Every town is set up once, which costs $n$ steps. The loop then makes at most $m$ calls of `unite`, and each call makes two `find` calls and at most one link. Hanging the smaller group under the larger one means that a town's depth grows only when its group at least doubles in size, so no tree is deeper than $\log_2 n$ levels. A single `find` is therefore never worse than $O(\log n)$, and with path halving the cost of $m$ calls on $n$ towns is $O(m\,\alpha(n))$, where $\alpha$ is the very slowly growing inverse Ackermann function from the [theory chapter](/union-find#inverse-ackermann). Since $m = n$ here, the time is $O(n\,\alpha(n))$, practically linear. The arrays `parent` and `size` take $O(n)$ space, and there is no recursion, so the stack does not grow.

The cases below were run against the brute force and agreed.

- A triangle on towns 0, 1 and 2 has 3 roads and every road is on the loop. The answer is position 2, because the loop is complete when its last road arrives. The two towns printed depend on the order of the list.
- A square in which every road is on the loop gives position 3.
- A loop that comes first, followed by a tail road, gives position 2, which is the end of the loop even though the list continues.
- A path of 1000 towns whose closing road comes last gives position 999. `find` is a loop, so a long chain causes no stack overflow.
- The order of the list matters. The same set of roads in a different order can give a different answer, because the answer is the loop road that comes last.
- Towns numbered from 1 need arrays of size $n + 1$, or every number must be reduced by 1.

> [!NOTE] Interview corner
> **What to say aloud.** There are $n$ towns and $n$ roads, so there is exactly one loop. I add the roads in order and ask union-find whether both ends are already connected. The first road for which the answer is yes is the last loop road in the list. The time is $O(n\,\alpha(n))$ and the space is $O(n)$.
>
> **Usual follow-ups.** To print the whole loop, remove that road and run a [breadth-first search](/graph-traversal) between its two towns. To count the groups left after some roads, subtract the number of successful `unite` calls from $n$. For a graph with several redundant roads, the same loop reports the first one that closes a loop.
>
> **Classic mistakes.** Returning the first road of the loop instead of the last. Linking the towns themselves instead of their leaders, which leaves the groups unmerged. Sizing the arrays $n$ when the towns are numbered from 1.

<Quiz id="q1" />

<Quiz id="q2" />

## Do these edges make a tree {#lc261}

Practise it on LeetCode: 261. Graph Valid Tree.

Given $n$ vertices numbered 0 to $n-1$ and a list of undirected edges, decide whether the graph is a tree. A tree has two properties: every vertex can reach every other vertex, and there is no loop.

Our two examples both have 5 vertices and 4 edges. In the first, the edges are 0-1, 0-2, 1-3 and 3-4. Vertex 0 has two neighbours, and the chain 1, 3, 4 hangs below vertex 1, so the graph is a tree. In the second, the edges are 0-1, 1-2, 2-0 and 3-4. The vertices 0, 1 and 2 form a triangle, and 3 and 4 form a separate piece, so it is not a tree, although it has exactly 4 edges as well.

### Brute force {#lc261-brute}

The brute force checks the two properties directly. Start a depth-first search at vertex 0 and remember the edge by which each vertex was reached. If the search follows a different edge to a vertex that is already visited, it has found a loop. After the search ends, every vertex must have been visited, or the graph is not connected. Remembering the edge number, and not the parent vertex, means that a repeated edge, as in 0-1 twice, or a self loop such as 2-2 is also seen as a loop.

The program below stores the graph as a plain list of edges, so each visited vertex scans all $m$ edges and the cost is $O(n\,m)$. With adjacency lists the search would cost $O(n + m)$, which is also acceptable. The solution that follows replaces the search by counting.

<details><summary>Brute force program</summary>

```c title="valid_tree_brute.c"
/* valid_tree_brute.c: a tree is connected and has no loop. Walk from vertex 0 along the
   edges, never going back along the edge that brought us: meeting a visited vertex means
   a loop; a vertex never reached means not connected. Cost O(n * m): every vertex scans
   the whole edge list. */
#include <stdio.h>

#define MAXV 1000

static int vt_visited[MAXV];
static int (*vt_e)[2];
static int vt_m, vt_loop;

static void vt_walk(int u, int came_by)
{
    int k, v;
    vt_visited[u] = 1;
    for (k = 0; k < vt_m && !vt_loop; k++) {
        if (k == came_by)
            continue;
        if (vt_e[k][0] == u)
            v = vt_e[k][1];
        else if (vt_e[k][1] == u)
            v = vt_e[k][0];
        else
            continue;
        if (vt_visited[v]) {
            vt_loop = 1;                /* a new edge to a vertex we already stand on: a loop */
            return;
        }
        vt_walk(v, k);
    }
}

int is_tree_brute(int e[][2], int m, int n)
{
    int i;
    vt_e = e;
    vt_m = m;
    vt_loop = 0;
    for (i = 0; i < n; i++)
        vt_visited[i] = 0;
    vt_walk(0, -1);
    if (vt_loop)
        return 0;
    for (i = 0; i < n; i++)
        if (!vt_visited[i])
            return 0;
    return 1;
}

int main(void)
{
    int e[][2] = {{0, 1}, {0, 2}, {1, 3}, {3, 4}};
    int f[][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 4}};
    printf("edges 0-1 0-2 1-3 3-4 on 5 vertices: %s\n", is_tree_brute(e, 4, 5) ? "a tree" : "not a tree");
    printf("edges 0-1 1-2 2-0 3-4 on 5 vertices: %s\n", is_tree_brute(f, 4, 5) ? "a tree" : "not a tree");
    return 0;
}
```

```text output-of="valid_tree_brute.c"
edges 0-1 0-2 1-3 3-4 on 5 vertices: a tree
edges 0-1 1-2 2-0 3-4 on 5 vertices: not a tree
```

</details>

### The key observation {#lc261-idea}

Start with the number of edges. A tree on $n$ vertices has exactly $n - 1$ edges, so any other count is an immediate no. This also settles the two-vertices-no-edges case, which is loop-free but is two pieces.

With $m = n - 1$ edges, the two properties become the same property. At the start there are $n$ groups, one per vertex. An edge whose ends lie in different groups merges two groups and lowers the count by 1. If all $n - 1$ edges merge, the count falls from $n$ to 1, and the graph is connected. If some edge has both ends in one group, it is a loop, and then at most $n - 2$ edges were merging edges, leaving at least 2 groups, so the graph is not connected either. A tree is therefore exactly the case in which the count of edges is $n - 1$ and no edge finds both ends together.

The sentence for an interview is: a tree has $n - 1$ edges, so I check the count first, then I feed the edges to union-find and answer no at the first edge whose ends are already together. With $n - 1$ successful merges the $n$ groups have become one, so connectivity needs no separate check.

### The solution in C {#lc261-code}

The functions `find` and `unite` and the arrays `parent` and `size` are the same as in the previous problem, and the full program below contains them again. Only `is_tree` is new. It starts with the count test, so a list with the wrong number of edges is rejected before any work is done. It then resets every vertex to its own group, and runs through the edges. As soon as `unite` returns 0, the edge has both ends in one group, and the function answers 0. If all edges merge groups, it answers 1. Each edge is read in the order it is given, but here the order does not affect the answer.

```c id="lc261-core"
/* e[i] = {a, b} joins vertices a and b (0 .. n-1).
   Returns 1 if the edges form a tree on all n
   vertices: exactly n - 1 edges, and no loop. */
int is_tree(int e[][2], int m, int n)
{
    int i;
    if (m != n - 1)
        return 0;       /* a tree has n - 1 edges */
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++)
        if (!unite(e[i][0], e[i][1]))
            return 0;   /* this edge closes a loop */
    return 1;
}
```

<details><summary>Full program</summary>

```c title="valid_tree.c"
/* valid_tree.c: do these edges make the n vertices one tree? Union-find. */
#include <stdio.h>

#define MAXV 1000

static int parent[MAXV];    /* parent[x] == x: x leads a group */
static int size[MAXV];      /* group size, kept at the leader */

/* the leader of x; halves the path */
static int find(int x)
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

/* 1 if two groups were joined, 0 if a and b
   were already together */
static int unite(int a, int b)
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {  /* smaller under */
        t = ra;                 /* the bigger */
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

/* e[i] = {a, b} joins vertices a and b (0 .. n-1).
   Returns 1 if the edges form a tree on all n
   vertices: exactly n - 1 edges, and no loop. */
int is_tree(int e[][2], int m, int n)
{
    int i;
    if (m != n - 1)
        return 0;       /* a tree has n - 1 edges */
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < m; i++)
        if (!unite(e[i][0], e[i][1]))
            return 0;   /* this edge closes a loop */
    return 1;
}

int main(void)
{
    int e[][2] = {{0, 1}, {0, 2}, {1, 3}, {3, 4}};
    int f[][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 4}};
    printf("edges 0-1 0-2 1-3 3-4 on 5 vertices: %s\n",
           is_tree(e, 4, 5) ? "a tree" : "not a tree");
    printf("edges 0-1 1-2 2-0 3-4 on 5 vertices: %s\n",
           is_tree(f, 4, 5) ? "a tree" : "not a tree");
    return 0;
}
```

</details>

```text id="lc261-out" output-of="valid_tree.c"
edges 0-1 0-2 1-3 3-4 on 5 vertices: a tree
edges 0-1 1-2 2-0 3-4 on 5 vertices: not a tree
```

<SeeLink src="verify/see/valid_tree.c" output="lc261-out" label="Step through this in See" />

### Trace on our example {#lc261-trace}

The trace follows both examples.

In the first example, $n = 5$ and $m = 4$, which equals $n - 1$, so the count test passes. Edge 0-1 joins two single-vertex groups under leader 0, and the group has size 2. Edge 0-2 adds vertex 2 under leader 0, so the size is 3. Edge 1-3 finds leader 0 for vertex 1 and leader 3 for vertex 3, which differ, so vertex 3 joins and the size is 4. Edge 3-4 adds vertex 4 and the size is 5. All 4 edges merged, the 5 groups became 1, and the graph is a tree.

In the second example, $n = 5$ and $m = 4$ again, and the count test passes, which shows that the count alone does not decide the answer. Edge 0-1 gives a group of size 2 and edge 1-2 a group of size 3 with leader 0. The third edge is 2-0. Here `find(2)` and `find(0)` both give leader 0, so the edge closes a loop, `unite` returns 0, and the function answers not a tree. The last edge 3-4 is never read, and vertices 3 and 4 remain a separate piece, as predicted.

<details><summary>Trace of the run</summary>

```text id="lc261-trace" output-of="valid_tree_trace.c"
example 1: n = 5, m = 4, n - 1 = 4: edge count fits, check the loops
start: parent [0 1 2 3 4] size [1 1 1 1 1]
edge 0 (0,1): find(0)=0 find(1)=1 -> join, leader 0, size 2
       parent [0 0 2 3 4] size [2 1 1 1 1]
edge 1 (0,2): find(0)=0 find(2)=2 -> join, leader 0, size 3
       parent [0 0 0 3 4] size [3 1 1 1 1]
edge 2 (1,3): find(1)=0 find(3)=3 -> join, leader 0, size 4
       parent [0 0 0 0 4] size [4 1 1 1 1]
edge 3 (3,4): find(3)=0 find(4)=4 -> join, leader 0, size 5
       parent [0 0 0 0 0] size [5 1 1 1 1]
all 4 edges joined, 5 groups became 1: a tree
example 2: n = 5, m = 4, n - 1 = 4: edge count fits, check the loops
start: parent [0 1 2 3 4] size [1 1 1 1 1]
edge 0 (0,1): find(0)=0 find(1)=1 -> join, leader 0, size 2
       parent [0 0 2 3 4] size [2 1 1 1 1]
edge 1 (1,2): find(1)=0 find(2)=2 -> join, leader 0, size 3
       parent [0 0 0 3 4] size [3 1 1 1 1]
edge 2 (2,0): find(2)=0 find(0)=0 -> same leader, this edge closes a loop: not a tree
       parent [0 0 0 3 4] size [3 1 1 1 1]
```

</details>

### Cost and edge cases {#lc261-cost}

The function makes at most $n - 1$ calls of `unite`, each with two `find` calls, and the count test costs one comparison, so the time is $O(n\,\alpha(n))$, in practice linear. Space is $O(n)$ for `parent` and `size`. The brute force costs $O(n\,m)$ as written.

These cases were run against the brute force.

- One vertex and no edges is a tree. Here $m = 0 = n - 1$ and the loop runs zero times.
- Two vertices and no edges is not a tree. The count test rejects it, because $0 \ne 1$.
- Two vertices and one edge is a tree.
- One vertex with a self loop is not a tree. The count is wrong, and `unite(0, 0)` would also return 0.
- Three vertices with the edge 0-1 twice is not a tree. The count is 2, which equals $n - 1$, and the second copy of the edge finds both ends together.
- Four vertices with a triangle and vertex 3 alone has 3 edges, which equals $n - 1$, and the triangle is rejected by the loop check.
- A path of 3 vertices given as 4 vertices is not a tree, because the count is 2 and not 3.
- The edges of a path in a shuffled order give a tree. The order never matters for this problem.
- A path of 1000 vertices is a tree, and with the closing edge added it is not.

> [!NOTE] Interview corner
> **What to say aloud.** A tree has exactly $n - 1$ edges, so I check the count first. Then I add the edges to union-find, and every edge must join two different groups. An edge whose ends are already together is a loop. With $n - 1$ successful joins the $n$ groups have become one, so connectivity comes for free. The time is $O(n\,\alpha(n))$ and the space is $O(n)$.
>
> **Usual follow-ups.** Is the graph a forest? Drop the count test and keep the loop test. Could breadth-first search do it? Yes, in $O(n + m)$, and union-find is the better choice when edges keep arriving. How many groups are there in general? It is $n$ minus the number of successful `unite` calls. How many edges must be added to connect a graph with $g$ groups? It is $g - 1$. For a directed tree, check that every vertex except one root has exactly one incoming edge and that all vertices are reachable from the root.
>
> **Classic mistakes.** Checking only that there are $n - 1$ edges, a test that the triangle plus a lone vertex passes. Checking only that there is no loop, which accepts two vertices with no edge. Forgetting that one vertex with no edges is a tree. Depth-first searches that remember the parent vertex and so miss a repeated edge or a self loop. Forgetting to reset `parent` between test cases.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## What the two problems share {#shared}

Both problems feed edges to union-find one at a time and look at the return value of `unite`. If `unite` returns 0, the two ends were already together. The redundant-road problem stops at the first such edge and reports its position, so the order of the list matters. The tree problem stops at the first such edge and answers no, and it adds the count test $m = n - 1$ so that the absence of loops also means one connected piece.

The counting rule behind the second problem is useful on its own: start with $n$ groups and subtract 1 for every successful `unite`, and the result is the number of groups that are left. Questions that ask how many groups remain, or how many extra edges are needed to connect everything, use the same counting.
