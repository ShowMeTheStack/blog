---
title: "Graph Traversal 1: Is There a Path and Cloning a Graph"
slug: "graph-traversal-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two graph problems solved with one traversal and a visited mark: deciding whether a route exists between two junctions of a road network, and making a deep copy of a network of linked nodes."
tags: [data-structures, algorithms, interview-problems, graph-traversal, c]
series: "Data Structures and Algorithms"
series_order: 122
teaches: [lc1971-find-if-path-exists-in-graph, lc133-clone-graph]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal]
merged_from: []
---

Earlier chapters ran breadth-first search on grids: the maze of [nearest exit](/shortest-steps-by-bfs-problems-3) is a graph in which every cell is a vertex and every step to a neighbouring cell is an edge. In this chapter the graph is handed to us directly, as a list of roads between numbered junctions or as nodes that hold pointers to their neighbours. The tools are the ones from [graph traversal](/graph-traversal). A [breadth-first search](/graph-traversal#bfs) or a [depth-first search](/graph-traversal#dfs) starts at one vertex, marks every vertex it reaches, and never visits a marked vertex again, so it touches each vertex once and each edge a constant number of times. The graph is stored as [adjacency lists](/introduction-to-graphs#lists), and in C the lists fit into three plain arrays that the first problem builds.

## How to recognise this pattern {#recognise}

A problem belongs here when most of the following signals appear.

1. The input is an explicit graph: a list of pairs of numbered vertices, an adjacency list or matrix, or structures that hold pointers to other structures of the same kind.
2. The question is about reachability or about the shape of the whole structure: is there a way from one vertex to another, copy everything, how many separate groups exist, can every vertex be reached. The question is not about the fewest steps, which is the territory of the [BFS distance problems](/shortest-steps-by-bfs-problems-3).
3. One traversal from a start vertex marks exactly the vertices that can be reached from it, so the answer is read off the marks: was the target marked, or how many searches had to be started.
4. A traversal can carry a small extra, such as a table that maps each original node to its copy.

The sentence to say aloud is: the graph is the input, I store it as adjacency lists, run one traversal with a visited mark, and read the answer from the marks. If the edges carry weights, the question asks for a cheapest route, or the tasks must be done in an order that respects dependencies, other tools are needed; the weighted and ordering problems come with their own chapters.

The two problems are: deciding whether a route exists between two junctions of a road network, and making a complete, independent copy of a network of linked nodes.

## Is there a route between two junctions {#lc1971}

Practise it on LeetCode: 1971. Find if Path Exists in Graph.

A region has $n$ junctions numbered from 0 to $n - 1$ and $m$ two-way roads, each given as a pair of junctions. Given two junctions $a$ and $b$, decide whether one can travel from $a$ to $b$ along the roads, possibly passing through other junctions. The function returns 1 for yes and 0 for no.

Our example has 8 junctions and these 8 roads: 0-1, 1-2, 2-0, 2-3, 3-7, 4-5, 5-6 and 6-4. Junctions 0, 1, 2, 3 and 7 are joined to each other through the roads 0-1, 1-2, 2-0, 2-3 and 3-7, and junctions 4, 5 and 6 form a separate triangle. A trip from 0 to 7 is possible (0, 2, 3, 7 is one way), and a trip from 0 to 5 is impossible, because no road leaves the triangle.

### Brute force {#lc1971-brute}

Keep a set of junctions known to be reachable from $a$, which at the start contains only $a$ itself. Read through the whole list of roads. Whenever one end of a road is in the set, the other end can be reached by driving along that road, so add it. Repeat the pass over the road list until a pass adds nothing, and then look at whether $b$ is in the set.

One pass costs $m$ steps. A pass can add a single new junction if the roads are listed in an unlucky order, for example a long chain written from its far end towards $a$, so about $n$ passes may be needed. The total is $O(n \cdot m)$ steps, which for a million junctions and a million roads is around $10^{12}$ steps. The program below is correct and is used to test the real solution.

<details><summary>Brute force program</summary>

```c title="has_route_brute.c"
/* has_route_brute.c: brute force. Keep a set of junctions reached so far (just a). Go through the whole road list again and again:
   when one end of a road is reached, the other end is reached too. Stop when a pass adds nothing. */
#include <stdio.h>

#define MAXN 100

int has_route_brute(int n, int m, const int *eu,
                    const int *ev, int a, int b)
{
    int reached[MAXN], i, changed = 1;
    for (i = 0; i < n; i++)
        reached[i] = 0;
    reached[a] = 1;
    while (changed) {
        changed = 0;
        for (i = 0; i < m; i++) {
            if (reached[eu[i]] && !reached[ev[i]]) {
                reached[ev[i]] = 1;
                changed = 1;
            }
            if (reached[ev[i]] && !reached[eu[i]]) {
                reached[eu[i]] = 1;
                changed = 1;
            }
        }
    }
    return reached[b];
}

int main(void)
{
    int eu[] = { 0, 1, 2, 2, 3, 4, 5, 6 };
    int ev[] = { 1, 2, 0, 3, 7, 5, 6, 4 };
    printf("brute from 0 to 7: %d\n", has_route_brute(8, 8, eu, ev, 0, 7));
    printf("brute from 0 to 5: %d\n", has_route_brute(8, 8, eu, ev, 0, 5));
    return 0;
}
```

```text output-of="has_route_brute.c"
brute from 0 to 7: 1
brute from 0 to 5: 0
```

</details>

### The key observation {#lc1971-idea}

The set of junctions reachable from $a$ is exactly what a breadth-first search from $a$ marks. The brute force finds that set by rescanning all roads many times. A search finds it by looking at each junction once: when a junction is taken from the queue, only the roads leaving that junction are examined, and each unmarked neighbour is marked and queued. The answer is whether $b$ ends up marked.

To look at the roads of one junction quickly, the road list is first turned into adjacency lists stored in three arrays. For junction $u$, `first[u]` is the index of the newest list entry of $u$, or -1 when $u$ has none. An entry $e$ stores its destination in `to[e]` and the index of the next entry of the same junction in `nxt[e]`. A two-way road between $x$ and $y$ makes two entries, one in the list of $x$ and one in the list of $y$, so the arrays for entries have room for twice the number of roads.

A junction is marked at the moment it is put into the queue. Then no junction enters the queue twice, and a queue array with one slot per junction is always enough.

<Quiz id="q1" />

### The solution in C {#lc1971-code}

The function has two phases. The first phase clears the arrays and builds the lists. The constants `MAXN` and `MAXM` in the full program bound the number of junctions and roads, and the function assumes the input respects them.

```c id="lc1971-core"
/* has_route reads the m roads (eu[i], ev[i]); junctions are 0 .. n - 1 */
int has_route(int n, int m, const int *eu,
              const int *ev, int a, int b)
{
    int first[MAXN], nxt[2 * MAXM], to[2 * MAXM];
    int seen[MAXN], queue[MAXN];
    int head = 0, tail = 0, ne = 0, i, u, e;
    for (i = 0; i < n; i++) {
        first[i] = -1;
        seen[i] = 0;
    }
    for (i = 0; i < m; i++) {           /* a two-way road is two entries */
        to[ne] = ev[i];
        nxt[ne] = first[eu[i]];
        first[eu[i]] = ne++;
        to[ne] = eu[i];
        nxt[ne] = first[ev[i]];
        first[ev[i]] = ne++;
    }
```

Each road $(x, y)$ is inserted twice. The new entry is written at index `ne`, its `nxt` is the old head of the list, and `first` of the junction is pointed at the new entry. This puts the newest road at the front of every list, so the lists are read from the last road to the first. The second phase is the search.

```c id="lc1971-core2"
    seen[a] = 1;
    queue[tail++] = a;
    while (head < tail) {
        u = queue[head++];
        if (u == b)
            return 1;
        for (e = first[u]; e != -1; e = nxt[e])
            if (!seen[to[e]]) {
                seen[to[e]] = 1;
                queue[tail++] = to[e];
            }
    }
    return 0;
}
```

The start junction is marked and queued. Each round takes the front of the queue into `u`. If `u` is the target the function returns 1 at once. Otherwise the loop over the entries of `u` marks and queues every neighbour that has not been marked. When the queue becomes empty, every junction reachable from `a` has been taken out and none of them was `b`, so the function returns 0. If `a` and `b` are the same junction, the first junction taken out is the target and the answer is 1 without looking at any road.

<details><summary>Full program</summary>

```c title="has_route.c"
/* has_route.c: is there a way to travel from junction a to junction b along two-way roads? Breadth-first search. */
#include <stdio.h>

#define MAXN 100
#define MAXM 400

/* has_route reads the m roads (eu[i], ev[i]); junctions are 0 .. n - 1 */
int has_route(int n, int m, const int *eu,
              const int *ev, int a, int b)
{
    int first[MAXN], nxt[2 * MAXM], to[2 * MAXM];
    int seen[MAXN], queue[MAXN];
    int head = 0, tail = 0, ne = 0, i, u, e;
    for (i = 0; i < n; i++) {
        first[i] = -1;
        seen[i] = 0;
    }
    for (i = 0; i < m; i++) {           /* a two-way road is two entries */
        to[ne] = ev[i];
        nxt[ne] = first[eu[i]];
        first[eu[i]] = ne++;
        to[ne] = eu[i];
        nxt[ne] = first[ev[i]];
        first[ev[i]] = ne++;
    }
    seen[a] = 1;
    queue[tail++] = a;
    while (head < tail) {
        u = queue[head++];
        if (u == b)
            return 1;
        for (e = first[u]; e != -1; e = nxt[e])
            if (!seen[to[e]]) {
                seen[to[e]] = 1;
                queue[tail++] = to[e];
            }
    }
    return 0;
}

int main(void)
{
    int eu[] = { 0, 1, 2, 2, 3, 4, 5, 6 };
    int ev[] = { 1, 2, 0, 3, 7, 5, 6, 4 };
    printf("from 0 to 7: %d\n", has_route(8, 8, eu, ev, 0, 7));
    printf("from 0 to 5: %d\n", has_route(8, 8, eu, ev, 0, 5));
    return 0;
}
```

</details>

```text id="lc1971-out" output-of="has_route.c"
from 0 to 7: 1
from 0 to 5: 0
```

The two lines are the answers for the trips 0 to 7 and 0 to 5. The brute force prints the same pair.

<SeeLink src="verify/see/has_route.c" output="lc1971-out" label="Step through this in See" />

### Trace on our example {#lc1971-trace}

Because the newest entry comes first, the lists are read from the last road to the first. Junction 0 appears in the roads 0-1 and 2-0, so its list reads 2 and then 1. The trace below prints the queue after every step.

For the trip from 0 to 7, the queue starts as [0]. In step 1 junction 0 is taken out, and its neighbours 2 and 1 are both new, so the queue becomes [2 1]. In step 2 junction 2 is taken out. Its neighbours are 3, which is new, and 0 and 1, which are already marked, so only 3 is added and the queue is [1 3]. In step 3 junction 1 has only marked neighbours, and the queue shrinks to [3]. In step 4 junction 3 contributes 7, and in step 5 junction 7 is taken out and equals the target, so the function returns 1.

The trip from 0 to 5 starts with the same four steps, because the search cannot know where the target is. In step 5 junction 7 is taken out and its only neighbour 3 is marked already. The queue is empty, the function returns 0, and the junctions 4, 5 and 6 have never been touched.

<details><summary>Trace of the run</summary>

```text id="lc1971-trace" output-of="has_route_trace.c"
== from 0 to 7
start: queue [0]
step 1: take u = 0, neighbours 2(new) 1(new); queue now [2 1]
step 2: take u = 2, neighbours 3(new) 0(seen) 1(seen); queue now [1 3]
step 3: take u = 1, neighbours 2(seen) 0(seen); queue now [3]
step 4: take u = 3, neighbours 7(new) 2(seen); queue now [7]
step 5: take u = 7, u is the target b = 7, return 1
== from 0 to 5
start: queue [0]
step 1: take u = 0, neighbours 2(new) 1(new); queue now [2 1]
step 2: take u = 2, neighbours 3(new) 0(seen) 1(seen); queue now [1 3]
step 3: take u = 1, neighbours 2(seen) 0(seen); queue now [3]
step 4: take u = 3, neighbours 7(new) 2(seen); queue now [7]
step 5: take u = 7, neighbours 3(seen); queue now []
queue empty, return 0
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc1971-cost}

Clearing the arrays costs $n$ steps and building the lists costs $m$ steps, with two entries written per road. In the search every junction is marked once and therefore enters the queue once, and when it is taken out its list is read once. The lists hold $2m$ entries in total, so all list reads together cost $2m$ steps. The time is $O(n + m)$. For a million junctions and a million roads that is a few million steps, against about $10^{12}$ for the brute force. The memory is $O(n + m)$: `first`, `seen` and `queue` have $n$ cells and `nxt` and `to` have $2m$ cells.

The cases worth testing are these.

- The same junction on both ends with no roads: the answer is 1, since the start is the target.
- Two junctions and no road: the answer is 0.
- A road list that splits the junctions into two separate parts, with the trip going from one part to the other: the answer is 0.
- A road from a junction to itself: the entry is added twice to the same list and the junction is already marked, so it is skipped.
- The same road listed twice: the second copy only adds entries that lead to marked junctions.

> [!NOTE] Interview corner
> **Say aloud.** "Reachability in an undirected graph is a traversal question. I build adjacency lists, start a BFS at the first junction, mark junctions when I enqueue them, and return true as soon as I take out the target. The cost is linear in junctions plus roads."
>
> **Follow-ups.** A depth-first search answers the same question with the same cost. When there are many queries on the same roads, label the [connected components](/graph-traversal#components) once, and then every query compares two labels. If the roads are one-way, insert one entry per road instead of two. If the route itself is wanted, store for each junction the junction it was reached from and walk back from the target.
>
> **Classic mistakes.** Adding a road in one direction only. Marking a junction when it is taken out of the queue, which allows duplicates and can overflow a queue sized for $n$ entries. Forgetting that the start can equal the target. Starting from the pair-list directly and scanning it for each junction, which brings back the $O(n \cdot m)$ cost.

<Quiz id="q3" />

## Copy a whole network {#lc133}

Practise it on LeetCode: 133. Clone Graph.

A network is made of nodes. Each node has an integer value, which is different for every node, and a list of pointers to the nodes it is linked to. Links work in both directions: when node $x$ lists $y$, node $y$ lists $x$. Given a pointer to one node, build a deep copy of everything reachable from it. The copy has new nodes with the same values and the same links among them, and no node of the copy may be an original node. If the pointer is `NULL`, the answer is `NULL`.

Our example has five nodes numbered 1 to 5 and five links: 1-2, 1-3, 2-4, 3-4 and 4-5. Nodes 1, 2, 4 and 3 form a cycle, and node `5` hangs off node `4`. The start is node `1`. Each node stores the value, the number of neighbours, and an array of pointers.

### Brute force {#lc133-brute}

The natural plan is to copy the start node and then, for each neighbour, copy that neighbour in the same way. This plan never stops on the cycle 1, 2, 4, 3: copying node `1` copies node `2`, which copies node `4`, which copies node `3`, which wants to copy node `1` again, and the recursion goes on until the stack is full. The copy needs a memory of which originals are already copied.

The brute force keeps that memory in two plain lists, one holding the originals and one holding their copies at the same positions. Before copying a neighbour, it scans the list of originals for it. A scan reads up to $n$ entries and there is one scan for each of the $2m$ neighbour entries, so the cost is $O(n \cdot m)$.

<details><summary>Brute force program</summary>

```c title="clone_graph_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 12
#define MAXD 8

typedef struct Node {
    int val;
    int deg;
    struct Node *nb[MAXD];
} Node;

/* Brute force: the same copy, but the pairs
   (original, copy) are kept in two plain lists and
   found by scanning the whole list each time:
   a scan of up to n entries for every edge. */
static Node *old_list[MAXN], *new_list[MAXN];
static int count;

static Node *find_copy(Node *u)
{
    int i;
    for (i = 0; i < count; i++)
        if (old_list[i] == u)
            return new_list[i];
    return NULL;
}

static Node *copy_from(Node *u)
{
    Node *v, *w, *x;
    int i;
    v = (Node *)malloc(sizeof(Node));
    v->val = u->val;
    v->deg = u->deg;
    old_list[count] = u;
    new_list[count++] = v;
    for (i = 0; i < u->deg; i++) {
        w = u->nb[i];
        x = find_copy(w);
        if (x == NULL)
            x = copy_from(w);
        v->nb[i] = x;
    }
    return v;
}

Node *clone_graph_brute(Node *start)
{
    count = 0;
    if (start == NULL)
        return NULL;
    return copy_from(start);
}

static void link2(Node *a, Node *b)
{
    a->nb[a->deg++] = b;
    b->nb[b->deg++] = a;
}

/* the example graph: nodes 1..5, edges 1-2 1-3 2-4 3-4 4-5 */
static void make_example(Node n[])
{
    int i;
    for (i = 1; i <= 5; i++) {
        n[i].val = i;
        n[i].deg = 0;
    }
    link2(&n[1], &n[2]);
    link2(&n[1], &n[3]);
    link2(&n[2], &n[4]);
    link2(&n[3], &n[4]);
    link2(&n[4], &n[5]);
}

/* prints "v: neighbours" for every node reachable from u, once each */
static void dump(Node *u, int seen[], Node *orig, int *shared)
{
    int i;
    seen[u->val] = 1;
    for (i = 1; i <= 5; i++)
        if (u == &orig[i])
            (*shared)++;
    printf("%d:", u->val);
    for (i = 0; i < u->deg; i++)
        printf(" %d", u->nb[i]->val);
    printf("\n");
    for (i = 0; i < u->deg; i++)
        if (!seen[u->nb[i]->val])
            dump(u->nb[i], seen, orig, shared);
}

/* frees every node reachable from u */
static void release(Node *u)
{
    Node *all[MAXN + 1];
    int seen[MAXN + 1] = {0}, head = 0, tail = 0, i;
    all[tail++] = u;
    seen[u->val] = 1;
    while (head < tail) {
        u = all[head++];
        for (i = 0; i < u->deg; i++)
            if (!seen[u->nb[i]->val]) {
                seen[u->nb[i]->val] = 1;
                all[tail++] = u->nb[i];
            }
    }
    for (i = 0; i < tail; i++)
        free(all[i]);
}

int main(void)
{
    Node n[6], *copy;
    int seen[MAXN + 1] = {0}, shared = 0;
    make_example(n);
    copy = clone_graph_brute(&n[1]);
    printf("the copy:\n");
    dump(copy, seen, n, &shared);
    printf("original nodes inside the copy: %d\n", shared);
    release(copy);
    return 0;
}
```

```text output-of="clone_graph_brute.c"
the copy:
1: 2 3
2: 1 4
4: 2 3 5
3: 1 4
5: 4
original nodes inside the copy: 0
```

</details>

### The key observation {#lc133-idea}

The memory should answer "does this node already have a copy, and where is it?" in one step. Because the values are different numbers between 1 and `MAXN`, a table `made` indexed by value does that: `made[v]` is the copy of the node with value $v$, or `NULL` when there is none yet.

The entry must be written as soon as the copy is allocated, before the loop over the neighbours starts. When the recursion comes back to a node around a cycle, its entry exists already, and the code reuses the copy instead of starting a second one. This is the visited mark of a depth-first search, where the mark is the pointer to the copy and so serves two purposes at once.

<Quiz id="q4" />

### The solution in C {#lc133-code}

The node structure holds the value, the number of neighbours and the array of neighbour pointers.

```c id="lc133-node"
#define MAXN 12   /* values are 1..MAXN, all different */
#define MAXD 8    /* at most 8 neighbours per node */

typedef struct Node {
    int val;
    int deg;
    struct Node *nb[MAXD];
} Node;
```

The recursive function copies one node and everything reachable from it.

```c id="lc133-copy"
/* Copies u and everything reachable from u.
   made[v] is the copy of the node with value v,
   or NULL if that node is not copied yet. */
static Node *copy_from(Node *u, Node *made[])
{
    Node *v, *w;
    int i;
    v = (Node *)malloc(sizeof(Node));
    v->val = u->val;
    v->deg = u->deg;
    made[u->val] = v;
    for (i = 0; i < u->deg; i++) {
        w = u->nb[i];
        if (made[w->val] == NULL)
            copy_from(w, made);
        v->nb[i] = made[w->val];
    }
    return v;
}
```

A call first allocates the copy `v` and records it in `made` at once. The loop then goes through the neighbours of the original `u` in order. If a neighbour `w` has no copy yet, the function calls itself to make one. Whichever way the copy was found, `v->nb[i]` is set to it, so the copy lists its neighbours in the same order as the original. The wrapper below prepares an empty table and handles the empty network.

```c id="lc133-clone"
/* Returns a deep copy of the connected graph
   that contains start (NULL for an empty graph). */
Node *clone_graph(Node *start)
{
    Node *made[MAXN + 1];
    int i;
    if (start == NULL)
        return NULL;
    for (i = 0; i <= MAXN; i++)
        made[i] = NULL;
    return copy_from(start, made);
}
```

The program that checks the result prints the copy and counts how many of the nodes it visits are original nodes. It then frees the copy with a helper that is itself a small BFS over the nodes. The helper first collects every node into the array `all` using a queue and a `seen` array indexed by value, exactly as in the first problem, and only then calls `free` on each. Freeing during the walk would destroy a node whose neighbour pointers are still needed.

```c id="lc133-core"
/* frees every node reachable from u */
static void release(Node *u)
{
    Node *all[MAXN + 1];
    int seen[MAXN + 1] = {0}, head = 0, tail = 0, i;
    all[tail++] = u;
    seen[u->val] = 1;
    while (head < tail) {
        u = all[head++];
        for (i = 0; i < u->deg; i++)
            if (!seen[u->nb[i]->val]) {
                seen[u->nb[i]->val] = 1;
                all[tail++] = u->nb[i];
            }
    }
    for (i = 0; i < tail; i++)
        free(all[i]);
}
```

<details><summary>Full program</summary>

```c title="clone_graph.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 12   /* values are 1..MAXN, all different */
#define MAXD 8    /* at most 8 neighbours per node */

typedef struct Node {
    int val;
    int deg;
    struct Node *nb[MAXD];
} Node;

/* Copies u and everything reachable from u.
   made[v] is the copy of the node with value v,
   or NULL if that node is not copied yet. */
static Node *copy_from(Node *u, Node *made[])
{
    Node *v, *w;
    int i;
    v = (Node *)malloc(sizeof(Node));
    v->val = u->val;
    v->deg = u->deg;
    made[u->val] = v;
    for (i = 0; i < u->deg; i++) {
        w = u->nb[i];
        if (made[w->val] == NULL)
            copy_from(w, made);
        v->nb[i] = made[w->val];
    }
    return v;
}

/* Returns a deep copy of the connected graph
   that contains start (NULL for an empty graph). */
Node *clone_graph(Node *start)
{
    Node *made[MAXN + 1];
    int i;
    if (start == NULL)
        return NULL;
    for (i = 0; i <= MAXN; i++)
        made[i] = NULL;
    return copy_from(start, made);
}

static void link2(Node *a, Node *b)
{
    a->nb[a->deg++] = b;
    b->nb[b->deg++] = a;
}

/* the example graph: nodes 1..5, edges 1-2 1-3 2-4 3-4 4-5 */
static void make_example(Node n[])
{
    int i;
    for (i = 1; i <= 5; i++) {
        n[i].val = i;
        n[i].deg = 0;
    }
    link2(&n[1], &n[2]);
    link2(&n[1], &n[3]);
    link2(&n[2], &n[4]);
    link2(&n[3], &n[4]);
    link2(&n[4], &n[5]);
}

/* prints "v: neighbours" for every node reachable from u, once each */
static void dump(Node *u, int seen[], Node *orig, int *shared)
{
    int i;
    seen[u->val] = 1;
    for (i = 1; i <= 5; i++)
        if (u == &orig[i])
            (*shared)++;
    printf("%d:", u->val);
    for (i = 0; i < u->deg; i++)
        printf(" %d", u->nb[i]->val);
    printf("\n");
    for (i = 0; i < u->deg; i++)
        if (!seen[u->nb[i]->val])
            dump(u->nb[i], seen, orig, shared);
}

/* frees every node reachable from u */
static void release(Node *u)
{
    Node *all[MAXN + 1];
    int seen[MAXN + 1] = {0}, head = 0, tail = 0, i;
    all[tail++] = u;
    seen[u->val] = 1;
    while (head < tail) {
        u = all[head++];
        for (i = 0; i < u->deg; i++)
            if (!seen[u->nb[i]->val]) {
                seen[u->nb[i]->val] = 1;
                all[tail++] = u->nb[i];
            }
    }
    for (i = 0; i < tail; i++)
        free(all[i]);
}

int main(void)
{
    Node n[6], *copy;
    int seen[MAXN + 1] = {0}, shared = 0;
    make_example(n);
    copy = clone_graph(&n[1]);
    printf("the copy:\n");
    dump(copy, seen, n, &shared);
    printf("original nodes inside the copy: %d\n", shared);
    release(copy);
    return 0;
}
```

</details>

```text id="lc133-out" output-of="clone_graph.c"
the copy:
1: 2 3
2: 1 4
4: 2 3 5
3: 1 4
5: 4
original nodes inside the copy: 0
```

The copy lists the same neighbours as the original in the same order, the nodes are printed in the order in which the depth-first walk of the printing code meets them (1, 2, 4, 3, 5), and none of the five nodes visited is an original node.

<SeeLink src="verify/see/clone_graph.c" output="lc133-out" label="Step through this in See" />

### Trace on our example {#lc133-trace}

Each indentation level in the trace is one active call of `copy_from`. The call for node `1` makes its copy and then looks at its first neighbour, node `2`, which has no copy. The call for node `2` makes its copy, finds that node `1` already has one and reuses it, and then reaches node `4`, which has no copy. The call for node `4` reuses node `2`, then needs node `3`. The call for node `3` reuses node `1` and node `4`, because both exist; this is the moment at which the cycle would have run forever without the table. The call for 3 returns, and node `4` continues with its third neighbour, node `5`. The call for node `5` reuses node `4` and returns, and then the calls for 4 and 2 return in turn. Back in the call for node `1`, the second neighbour, node `3`, already has a copy and is reused.

Counting from the trace, the five nodes have 10 neighbour entries in total. Four of them start a new call (for nodes 2, 4, 3 and 5), and the other six find an existing copy.

<details><summary>Trace of the run</summary>

```text id="lc133-trace" output-of="clone_graph_trace.c"
copy_from(1): new copy of 1 made, made[1] set
  nb[0] = 2: made[2] is empty, copy it first
  copy_from(2): new copy of 2 made, made[2] set
    nb[0] = 1: made[1] exists, reuse it
    copy 2 now has neighbour 1 at place 0
    nb[1] = 4: made[4] is empty, copy it first
    copy_from(4): new copy of 4 made, made[4] set
      nb[0] = 2: made[2] exists, reuse it
      copy 4 now has neighbour 2 at place 0
      nb[1] = 3: made[3] is empty, copy it first
      copy_from(3): new copy of 3 made, made[3] set
        nb[0] = 1: made[1] exists, reuse it
        copy 3 now has neighbour 1 at place 0
        nb[1] = 4: made[4] exists, reuse it
        copy 3 now has neighbour 4 at place 1
      leave copy_from(3)
      copy 4 now has neighbour 3 at place 1
      nb[2] = 5: made[5] is empty, copy it first
      copy_from(5): new copy of 5 made, made[5] set
        nb[0] = 4: made[4] exists, reuse it
        copy 5 now has neighbour 4 at place 0
      leave copy_from(5)
      copy 4 now has neighbour 5 at place 2
    leave copy_from(4)
    copy 2 now has neighbour 4 at place 1
  leave copy_from(2)
  copy 1 now has neighbour 2 at place 0
  nb[1] = 3: made[3] exists, reuse it
  copy 1 now has neighbour 3 at place 1
leave copy_from(1)
the copy:
1: 2 3
2: 1 4
4: 2 3 5
3: 1 4
5: 4
original nodes inside the copy: 0
```

</details>

<Quiz id="q5" />

### Cost and edge cases {#lc133-cost}

Every node is copied once, because a node gets a table entry the first time it is reached and later arrivals only read the entry. The loop over the neighbours of a node runs once per call, so each neighbour entry is looked at once, and there are $2m$ of them for $m$ links. Each look is one table read. The time is $O(n + m)$, in contrast to the $O(n \cdot m)$ of the list scans. The table has one cell per possible value, the copies take space proportional to $n + m$, and the recursion goes as deep as the longest chain of new nodes, which is $n$ in the worst case.

The cases worth testing are these.

- An empty network, where the start is `NULL`: the function returns `NULL` before touching the table.
- A single node with no links: one copy with no neighbours.
- Two nodes linked to each other, and a triangle: the smallest cycles.
- A node linked to itself: its entry is already in the table when the loop reaches its own pointer, so the copy points to itself.
- A start node that is not the hub of the network: the copy is built from wherever the traversal begins.
- A network with several separate parts: only the part that contains the start is copied, since only that part is reachable.

> [!NOTE] Interview corner
> **Say aloud.** "A plain recursive copy loops on cycles, so I keep a map from each original node to its copy. I create the copy and put it in the map before I follow any neighbour. That is a depth-first search where the visited mark is the copy itself, and it runs in linear time."
>
> **Follow-ups.** The same copy works with a queue instead of recursion: create the copy of the start, queue the original, and whenever an unseen neighbour is found, create its copy and queue it. A deep chain of nodes can overflow the call stack, and this version avoids that. When values are not small distinct integers, the table becomes a [hash map](/hashing) from the original node's address to its copy.
>
> **Classic mistakes.** Writing the table entry after the neighbour loop, which brings back the endless recursion. Storing the original pointer `w` in the copy, which gives a shallow copy that still shares nodes with the original. Forgetting the `NULL` start. Calling `free` on a node while the traversal still needs its pointers.

<Quiz id="q6" />

## What both problems share {#shared}

In both problems the work is one traversal with a mark on every vertex it reaches. In the road problem the mark is a flag, the traversal is a breadth-first search over adjacency lists built from a pair list, and the answer is whether the target carries the mark. In the copy problem the mark is a pointer to the new node, the traversal is a depth-first recursion, and the answer is the structure that the marks build. Both run in time proportional to the number of vertices plus the number of edges, and both mark a vertex before the search moves on from it.

As an exercise, change `has_route` so that it also reports how many roads the shortest route uses. Store a distance in an array next to `seen`, set it to the distance of `u` plus one when a neighbour is queued, and print the value for `b` when it is taken out.
