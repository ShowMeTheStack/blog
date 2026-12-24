---
title: "Eulerian Paths and Bridges in Graphs"
slug: "euler-paths-and-bridges"
date: "2026-12-24"
updated: "2026-12-24"
description: "An Euler path uses every edge of a graph exactly once, and the degrees of the vertices decide whether one exists. This chapter builds Euler paths and circuits with Hierholzer's algorithm, then finds every bridge and articulation point of a graph in one depth-first search with Tarjan's low-link values."
tags: [data-structures, algorithms, graphs, euler-path, hierholzer, bridges, articulation-points, tarjan, c]
series: "Data Structures and Algorithms"
series_order: 138
teaches: [euler-paths-circuits, euler-degree-conditions, euler-directed-conditions, hierholzer-algorithm, tarjan-low-link, bridges, articulation-points]
mentions: [multigraph, handshake-lemma, in-out-degree, adjacency-list, stack-adt, dfs-recursive, dfs-iterative, dfs-timestamps-edge-classification, connected-components, union-find, tarjan-scc, recursion-stack-space, chinese-postman, de-bruijn-sequence, biconnected-components, strux-workbench]
prerequisites: [introduction-to-graphs, graph-traversal, topological-sort-and-scc]
merged_from: []
---

The city of Königsberg, today Kaliningrad, stood on both banks of the river Pregel and on two pieces of land in the river, and seven bridges joined the four parts. Its citizens asked whether a walk could cross every bridge exactly once. Leonhard Euler showed in 1736 that no such walk exists by counting how many bridges touch each piece of land. The same count decides whether a route can use every edge of any graph exactly once, and Carl Hierholzer's algorithm finds the route in linear time whenever it exists.

The second half of the chapter asks which edges and vertices a graph cannot afford to lose. One depth-first search with Tarjan's low-link values finds all of them.

**Prerequisites:** [Graphs](/introduction-to-graphs) for degrees, multigraphs and [walks, trails and circuits](/introduction-to-graphs#walks), [graph traversal](/graph-traversal#dfs) for depth-first search, discovery times and back edges, and the low values of [Tarjan's algorithm for strongly connected components](/topological-sort-and-scc#kosaraju). The animations come from [Strux](/strux-the-dsa-workbench).

## The seven bridges of Königsberg {#konigsberg}

The top of Figure 1 shows the puzzle. Four land masses, the north bank B, the south bank C, the island A and the land D to the east, are joined by seven bridges: two from A to B, two from A to C, and one each from A to D, B to D and C to D. A walk may start anywhere and may cross land as often as it likes, but it must cross each bridge exactly once.

Euler saw that only one thing matters: which land masses each bridge joins. In graph terms each land mass is a vertex and each bridge an edge, and because two bridges join A to B, two edges join the same pair of vertices. A graph that allows such **parallel edges**, and edges from a vertex to itself (**self-loops**), is a **multigraph**. Numbering A, B, C and D as 0, 1, 2 and 3 gives the seven edges 0-1, 0-1, 0-2, 0-2, 0-3, 1-3 and 2-3. The **degree** of a vertex counts the edges that touch it, a self-loop counting twice, so the degrees are 5, 3, 3 and 3.

![Top: a river drawn in blue with the north bank B above it, the south bank C below it, the island A in the middle and the land D on the right. Seven brown bars cross the water: two between A and B, two between A and C, and one each between A and D, B and D, and C and D. Bottom: the same situation as a multigraph with vertex 0 for A, 1 for B, 2 for C and 3 for D, two curved edges between 0 and 1, two curved edges between 0 and 2, and single edges 0-3, 1-3 and 2-3. The degrees are written beside the vertices: 5 at vertex 0 and 3 at each of vertices 1, 2 and 3.](figures/konigsberg.svg)

*Figure 1. The seven bridges of Königsberg (top) and Euler's multigraph with the degree of each vertex (bottom).*

> [!DEFINITION] Euler path and Euler circuit
> An **Euler path** of a graph is a walk that uses every edge exactly once. An **Euler circuit** is an Euler path that ends at the vertex where it started. A graph with an Euler circuit is called **Eulerian**.

In the vocabulary of [the graphs chapter](/introduction-to-graphs#walks) an Euler path is a trail, since it repeats no edge, but "Euler path" is the usual name in books and interviews. It may pass through a vertex many times, and its list of vertices has one more entry than the graph has edges.

## The degree condition {#degree-condition}

Each time a walk passes through a vertex, it arrives along one edge and leaves along another, using two edges there. If the walk uses every edge exactly once, the edges at a vertex in the middle are used up in pairs, so its degree is even. The start has one extra edge, used to leave at the beginning, and the end has one extra edge, used to arrive. In a circuit the start and the end are the same vertex, so these two extra edges pair up as well.

So in an Euler circuit every degree is even, and in an Euler path that is not a circuit exactly two vertices, its ends, have odd degree. Königsberg has four odd vertices, so no walk crosses every bridge once. By the [handshake lemma](/introduction-to-graphs#degree) the degrees add up to twice the number of edges, so the number of odd vertices is even: 0, 2, or 4 or more.

This shows that the condition is necessary. Euler stated, without proof, that it is also sufficient, taking for granted that the edges hang together. The first complete proof, by Carl Hierholzer, was published after his death, in 1873. His proof is the algorithm of the next section.

> [!THEOREM] Euler's theorem
> Suppose every edge of an undirected graph or multigraph lies in one connected component; vertices without edges do not matter. The graph has an Euler circuit exactly when every vertex has even degree. It has an Euler path that is not a circuit exactly when exactly two vertices have odd degree, and every such path starts at one of them and ends at the other. With 4 or more odd vertices it has neither.

The connectivity condition is needed. Figure 2 shows the three graphs of the first half of the chapter. Graph C is two triangles that share vertex 1, with the edges 0-1, 1-2, 2-0, 1-3, 3-4 and 4-1. Its degrees are 2, 4, 2, 2 and 2, all even, so it has an Euler circuit. Graph P adds the edge 2-3, which makes vertices 2 and 3 odd, so it has an Euler path from 2 to 3. Graph D is two separate triangles. Every vertex has degree 2, but no walk can get from one triangle to the other, so graph D has neither.

![Three graphs. Graph C: vertices 0 to 4 forming two triangles 0-1-2 and 1-3-4 that share vertex 1, with degrees 2, 4, 2, 2, 2 written beside the vertices, labelled circuit. Graph P: the same graph plus the edge 2-3, with degrees 2, 4, 3, 3, 2 and vertices 2 and 3 ringed in orange as the odd vertices, labelled path from 2 to 3. Graph D: two separate triangles 0-1-2 and 3-4-5, every degree 2, labelled neither, all degrees even but the edges are in two pieces.](figures/three-graphs.svg)

*Figure 2. The degree test on three graphs. Odd vertices are ringed in orange.*

The program below counts each edge at both of its ends and then counts the odd vertices. Connectivity comes for free in the next section.

```c title="euler_check.c"
#include <stdio.h>

// 0 odd vertices: an Euler circuit; 2: an Euler path; else none
// (the edges must also be connected, which this does not test).
void verdict(const char *name, int n, int m, const int e[][2]) {
    int deg[8] = {0}, odd = 0;
    for (int i = 0; i < m; i++) {
        deg[e[i][0]]++;
        deg[e[i][1]]++;
    }
    printf("%s\n  degrees:", name);
    for (int u = 0; u < n; u++) {
        printf(" %d", deg[u]);
        odd += deg[u] % 2;
    }
    printf("\n  odd vertices: %d, %s\n", odd, odd == 0 ? "an Euler circuit"
           : odd == 2 ? "an Euler path, not a circuit" : "no Euler walk");
}

int main(void) {   // land masses A B C D of Koenigsberg are 0 1 2 3
    const int k[7][2] = {{0,1}, {0,1}, {0,2}, {0,2}, {0,3}, {1,3}, {2,3}};
    const int p[7][2] = {{0,1}, {1,2}, {2,0}, {1,3}, {3,4}, {4,1}, {2,3}};
    verdict("Koenigsberg", 4, 7, k);
    verdict("two triangles at 1", 5, 6, p);   // the first 6 edges of p
    verdict("plus the edge 2-3", 5, 7, p);
    return 0;
}
```

```text output-of="euler_check.c"
Koenigsberg
  degrees: 5 3 3 3
  odd vertices: 4, no Euler walk
two triangles at 1
  degrees: 2 4 2 2 2
  odd vertices: 0, an Euler circuit
plus the edge 2-3
  degrees: 2 4 3 3 2
  odd vertices: 2, an Euler path, not a circuit
```

Some small cases: a single edge 0-1 has two odd vertices and the Euler path 0, 1. A self-loop at vertex 0 adds 2 to its degree and is the Euler circuit 0, 0 on its own. Two parallel edges between 0 and 1 give degrees 2 and 2 and the circuit 0, 1, 0. A star with centre 0 and three leaves has four odd vertices and neither. A graph with no edges has nothing to walk, and some books call that a trivial circuit. The degree program above would call it a circuit, since it has no odd vertices, while the Hierholzer programs below find no vertex to start from and report that there is no Euler walk.

<Quiz id="q1" />

## Hierholzer's algorithm {#hierholzer}

The obvious way to find an Euler circuit walks from the start along any unused edge until it cannot continue. On graph C from vertex 0 it may go 0, 1, 2, 0 and then be stuck at 0 after 3 of the 6 edges, with the right triangle 1, 3, 4 untouched. The walk it found is closed, and so is the part it missed: a second loop 1, 3, 4, 1 that hangs off vertex 1, which the walk passed through.

Hierholzer's idea is to continue instead of giving up. When the walk is stuck, go back to a vertex on the walk that still has unused edges, walk a closed loop from there, and **splice** that loop into the walk at that vertex. Here the loop 1, 3, 4, 1 goes in at vertex 1, and 0, 1, 2, 0 becomes 0, 1, 3, 4, 1, 2, 0, which uses all six edges (Figure 3). Repeating the splice until no vertex on the walk has an unused edge gives an Euler circuit.

![Left, the first walk: graph C with the arrows 0 to 1, 1 to 2 and 2 to 0 numbered 1, 2, 3 in grey, the word "stuck" at vertex 0, and the right triangle 1, 3, 4 still black. Right, the splice: the loop 1 to 3, 3 to 4, 4 to 1 drawn in green and inserted at vertex 1, giving the circuit 0, 1, 3, 4, 1, 2, 0 with the arrows numbered 1 to 6 in walking order.](figures/splice.svg)

*Figure 3. The first walk on graph C gets stuck at its start (left). The loop at vertex 1 is spliced in (right).*

### Splicing with a stack {#stack}

A stack does the splicing without any list surgery. It holds the current walk, with the newest vertex on top. Repeat until the stack is empty:

1. Look at the vertex `u` on top of the stack.
2. If `u` has an unused edge, mark that edge used and push its other end.
3. Otherwise `u` is finished: pop it and append it to the output `walk[]`.

A vertex is written only when it has no unused edge left, so the output comes out in reverse order: the Euler walk is `walk[]` read from the end. The table follows the algorithm on graph C from vertex 0. Each vertex tries its edges in the order they were added.

| step | top | action | stack | written |
|---|---|---|---|---|
| 1 | 0 | take 0-1, push 1 | 0 1 | |
| 2 | 1 | take 1-2, push 2 | 0 1 2 | |
| 3 | 2 | take 2-0, push 0 | 0 1 2 0 | |
| 4 | 0 | pop | 0 1 2 | 0 |
| 5 | 2 | pop | 0 1 | 0 2 |
| 6 | 1 | take 1-3, push 3 | 0 1 3 | 0 2 |
| 7 | 3 | take 3-4, push 4 | 0 1 3 4 | 0 2 |
| 8 | 4 | take 4-1, push 1 | 0 1 3 4 1 | 0 2 |
| 9 | 1 | pop | 0 1 3 4 | 0 2 1 |
| 10 | 4 | pop | 0 1 3 | 0 2 1 4 |
| 11 | 3 | pop | 0 1 | 0 2 1 4 3 |
| 12 | 1 | pop | 0 | 0 2 1 4 3 1 |
| 13 | 0 | pop | empty | 0 2 1 4 3 1 0 |

Steps 1 to 3 are the first walk, stuck at 0. Steps 4 to 6 are the splice: 0 and 2 are written, and then vertex 1, still on the stack, starts the second loop along 1-3. Read backwards, the written sequence is 0, 1, 3, 4, 1, 2, 0, a circuit of 7 vertices and 6 edges.

The program stores each edge once, as a number `e` with the ends `eu[e]` and `ev[e]`, and each vertex keeps a list of the numbers of its edges. Two parallel edges get different numbers, so marking an edge used is one array write, and the other end of edge `e` seen from `u` is `eu[e] + ev[e] - u`. The pointer `ptr[u]` records how far down its list `u` has looked, and it only moves forward.

```c id="euler-fn"
// Hierholzer: an Euler walk from s that uses every edge once.
// A vertex is written when it has no unused edge left, so
// walk[] comes out reversed.
void euler(int s) {
    int stack[MAXE + 1], top = 0;
    stack[top++] = s;
    len = 0;
    while (top > 0) {
        int u = stack[top - 1];
        while (ptr[u] < deg[u] && used[adj[u][ptr[u]]])
            ptr[u]++;                       // skip walked edges
        if (ptr[u] == deg[u]) {
            walk[len++] = u;                // stuck: u is done
            top--;
        } else {
            int e = adj[u][ptr[u]];
            used[e] = 1;
            stack[top++] = eu[e] + ev[e] - u;   // the other end
        }
    }
}
```

<details><summary>Full program</summary>

```c title="euler.c"
#include <stdio.h>

#define MAXV 8
#define MAXE 16

// Vertices 0..n-1, edges 0..m-1 with ends eu[e] and ev[e].
// adj[u] lists the ids of the edges at u, ptr[u] is the next
// edge of u to try, and walk[] collects the answer reversed.
int n, m;
int eu[MAXE], ev[MAXE];
int adj[MAXV][MAXE];
int deg[MAXV];
int used[MAXE], ptr[MAXV];
int walk[MAXE + 1], len;

void add_edge(int u, int v) {
    eu[m] = u;
    ev[m] = v;
    adj[u][deg[u]++] = m;
    adj[v][deg[v]++] = m;
    m++;
}

// Hierholzer: an Euler walk from s that uses every edge once.
// A vertex is written when it has no unused edge left, so
// walk[] comes out reversed.
void euler(int s) {
    int stack[MAXE + 1], top = 0;
    stack[top++] = s;
    len = 0;
    while (top > 0) {
        int u = stack[top - 1];
        while (ptr[u] < deg[u] && used[adj[u][ptr[u]]])
            ptr[u]++;                       // skip walked edges
        if (ptr[u] == deg[u]) {
            walk[len++] = u;                // stuck: u is done
            top--;
        } else {
            int e = adj[u][ptr[u]];
            used[e] = 1;
            stack[top++] = eu[e] + ev[e] - u;   // the other end
        }
    }
}

// 0 odd vertices: any vertex with an edge may start.
// 2 odd vertices: the first of them starts. Otherwise -1.
int start_vertex(void) {
    int odd = 0, s = -1, any = -1;
    for (int u = 0; u < n; u++) {
        if (deg[u] % 2 == 1) {
            odd++;
            if (s < 0)
                s = u;
        }
        if (deg[u] > 0 && any < 0)
            any = u;
    }
    if (odd == 0)
        return any;
    return odd == 2 ? s : -1;
}

void run(const char *name, int nv, int k, const int e[][2]) {
    n = nv;
    m = 0;
    for (int i = 0; i < n; i++)
        deg[i] = ptr[i] = 0;
    for (int i = 0; i < k; i++) {
        used[i] = 0;
        add_edge(e[i][0], e[i][1]);
    }
    int s = start_vertex();
    printf("%s: ", name);
    if (s < 0) {
        printf("no Euler walk\n");
        return;
    }
    euler(s);
    if (len != m + 1) {             // some edges were never reached
        printf("edges not connected\n");
        return;
    }
    printf("%s", walk[0] == walk[len - 1] ? "circuit" : "path");
    for (int i = len - 1; i >= 0; i--)
        printf(" %d", walk[i]);
    printf("\n");
}

int main(void) {
    const int p[7][2] = {{0, 1}, {1, 2}, {2, 0}, {1, 3},
                         {3, 4}, {4, 1}, {2, 3}};
    const int d[6][2] = {{0, 1}, {1, 2}, {2, 0},
                         {3, 4}, {4, 5}, {5, 3}};
    run("two triangles at 1", 5, 6, p);     // the first 6 edges
    run("plus the edge 2-3", 5, 7, p);
    run("two separate triangles", 6, 6, d);
    return 0;
}
```

</details>

```text output-of="euler"
two triangles at 1: circuit 0 1 3 4 1 2 0
plus the edge 2-3: path 2 1 0 2 3 1 4 3
two separate triangles: edges not connected
```

<SeeLink src="verify/see/euler.c" label="Step through Hierholzer's algorithm in See" />

### Why it works and what it costs {#hierholzer-cost}

Three facts make the algorithm correct on a connected graph whose degrees are all even.

1. **A walk can get stuck only where it started.** At any other vertex the walk arrived along an edge, so it has used one more edge there to arrive than to leave, an odd number in total. An even degree then leaves at least one edge unused. The same holds for every later loop: it starts at a vertex on the stack, the edges still unused have even degree at every vertex, and so the loop can get stuck only back at its own start.
2. **The written sequence is a walk that uses every edge once.** When a vertex `x` is popped, the vertex `y` now on top is the one that pushed `x`, along some edge. The next vertex written is `y` again: either `y` itself is finished, or a loop starts from `y` and, by the first fact, ends at a new copy of `y` that is written first. So consecutive written vertices are joined by the edge that pushed one from the other. Every edge pushes exactly one vertex and every pushed vertex is popped once, so every edge appears exactly once.
3. **Every edge is used when the edges are connected.** A vertex leaves the stack only when all its edges are used. If some edge were never used, a route from the start to that edge would contain a first unused edge, and one end of it was on the stack and was popped with an edge still unused, which cannot happen.

The third fact turns into the connectivity test the degree program lacked. A walk over all $m$ edges writes $m + 1$ vertices, so if `len` is smaller, some edges lie in a different piece of the graph. On graph D the walk from 0 covers only the first triangle and writes 4 vertices instead of 7, and the program prints "edges not connected".

The cost is linear: there are $m$ pushes after the first and $m + 1$ pops, and since each edge appears in the lists of both its ends, the pointers advance $2m$ times in total. With $V$ vertices and $E$ edges the time is $\Theta(V + E)$, and the stack and the output take $O(E)$ space.

> [!DEEPER] Going deeper
> The recursive form of the algorithm is shorter and common in interviews: `visit(u)` follows every unused edge from `u` to `v` by calling `visit(v)`, and appends `u` to the output after its loop ends. The output order is the same, reversed. Its recursion depth can reach $E$, so for graphs with $10^5$ or more edges the explicit stack above is the safer choice. The older textbook form of Hierholzer's algorithm keeps the circuit in a linked list and splices each new loop in with pointer changes, which costs the same.

### Starting an Euler path {#path-start}

With two odd vertices, every Euler path starts at one of them and ends at the other, so the walk must start at an odd vertex. The function `start_vertex()` in the full program returns the first odd vertex, or any vertex with an edge when there are no odd vertices, or $-1$ when there are 4 or more.

On graph P from vertex 2, the first walk pushes 2, 1, 0, 2, 3, 1, 4, 3, eight entries that use all 7 edges, and is stuck at 3, the other odd vertex. Eight pops then write 3, 4, 1, 3, 2, 0, 1, 2, which read backwards is the Euler path 2, 1, 0, 2, 3, 1, 4, 3. Here the first walk happened to use every edge. A walk that went 2, 3, 4, 1, 3 instead would be stuck at 3 after 4 of the 7 edges, with the triangle 0, 1, 2 left over. The stack would then write 3 and splice the triangle in at vertex 1, exactly as on graph C. The stack is what guarantees success whichever edges are tried first.

<Quiz id="q2" />

## Euler paths in directed graphs {#directed}

In a directed graph a walk must follow the arrows, and each pass through a vertex uses one arrow in and one arrow out. The **out-degree** of a vertex counts the arrows that leave it and the **in-degree** counts the arrows that enter it.

> [!THEOREM] Euler's theorem for directed graphs
> Suppose every arrow lies in one connected piece when the directions are ignored. The graph has an Euler circuit exactly when every vertex has out-degree equal to in-degree. It has an Euler path that is not a circuit exactly when one vertex has out-degree one more than its in-degree, one vertex has in-degree one more than its out-degree, and all others are balanced. The path starts at the first of these two vertices and ends at the second.

Take the four arrows 2 → 0, 0 → 1, 1 → 2 and 1 → 3. The out-degrees of vertices 0 to 3 are 1, 2, 1, 0 and the in-degrees are 1, 1, 1, 1. Vertex 1 has one more arrow out than in, so it starts, and vertex 3 has one more in than out, so it ends; the Euler path is 1, 2, 0, 1, 3. The three arrows 0 → 1, 0 → 2 and 0 → 3 have no Euler path, because vertex 0 has 3 more arrows out than in. Two parallel arrows 0 → 1 fail for the same reason, with a difference of 2.

The stack algorithm carries over. Each arrow appears only in the list of its tail, so moving `ptr[u]` past it marks it used, and no `used[]` array is needed.

**The smallest Euler path.** Problems often ask for the Euler path that comes first in dictionary order, comparing the vertex lists position by position. Sorting every adjacency list, so that the walk always tries the smallest target first, gives exactly that path. The interesting case is a dead end. The arrows 0 → 1, 0 → 2 and 2 → 0 give vertex 0 out-degree 2 and in-degree 1, so the path must start at 0. A greedy walk that always takes the smallest target and never goes back moves to 1 and is stuck with two arrows unused. Hierholzer's algorithm also pushes 1 first, but 1 has no way out, so it is popped and written first, and it ends up last in the reversed output, the only place where a dead end can go.

| step | top | action | stack | written |
|---|---|---|---|---|
| 1 | 0 | take 0 → 1, push 1 | 0 1 | |
| 2 | 1 | pop | 0 | 1 |
| 3 | 0 | take 0 → 2, push 2 | 0 2 | 1 |
| 4 | 2 | take 2 → 0, push 0 | 0 2 0 | 1 |
| 5 | 0 | pop | 0 2 | 1 0 |
| 6 | 2 | pop | 0 | 1 0 2 |
| 7 | 0 | pop | empty | 1 0 2 0 |

Read backwards, the output is 0, 2, 0, 1, which is the only Euler path of this graph (Figure 4).

![Left: three vertices 0, 1, 2 with arrows 0 to 1, 0 to 2 and 2 to 0. The greedy walk takes the arrow 0 to 1, drawn in red, and is stuck at vertex 1 with the arrows 0 to 2 and 2 to 0 unused. Right: the same graph with the Euler path found by Hierholzer's algorithm, the arrows numbered in walking order: 1 on 0 to 2, 2 on 2 to 0 and 3 on 0 to 1, giving 0, 2, 0, 1.](figures/dead-end.svg)

*Figure 4. Smallest target first, without going back, walks into the dead end 1 (left). Hierholzer's algorithm writes 1 first, so it comes last in the path (right).*

```c id="euler-directed-fn"
// Hierholzer on a directed graph. Every list is sorted, so the
// walk tries the smallest target first and the reversed result
// is the smallest Euler walk in dictionary order.
void euler(int s) {
    int stack[MAXE + 1], top = 0;
    for (int u = 0; u < n; u++)
        qsort(adj[u], outd[u], sizeof(int), cmp_int);
    stack[top++] = s;
    len = 0;
    while (top > 0) {
        int u = stack[top - 1];
        if (ptr[u] == outd[u]) {
            walk[len++] = u;                // no way out: u is done
            top--;
        } else {
            stack[top++] = adj[u][ptr[u]++];    // follow an arrow
        }
    }
}
```

<details><summary>Full program</summary>

```c title="euler_directed.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXV 8
#define MAXE 16

// adj[u] lists the targets of u's arrows; outd and ind are the
// out-degree and in-degree of each vertex.
int n, m;
int adj[MAXV][MAXE];
int outd[MAXV], ind[MAXV];
int ptr[MAXV];
int walk[MAXE + 1], len;

void add_edge(int u, int v) {
    adj[u][outd[u]++] = v;
    ind[v]++;
    m++;
}

int cmp_int(const void *p, const void *q) {
    int x = *(const int *)p, y = *(const int *)q;
    return (x > y) - (x < y);
}

// Hierholzer on a directed graph. Every list is sorted, so the
// walk tries the smallest target first and the reversed result
// is the smallest Euler walk in dictionary order.
void euler(int s) {
    int stack[MAXE + 1], top = 0;
    for (int u = 0; u < n; u++)
        qsort(adj[u], outd[u], sizeof(int), cmp_int);
    stack[top++] = s;
    len = 0;
    while (top > 0) {
        int u = stack[top - 1];
        if (ptr[u] == outd[u]) {
            walk[len++] = u;                // no way out: u is done
            top--;
        } else {
            stack[top++] = adj[u][ptr[u]++];    // follow an arrow
        }
    }
}

// All in = out: a circuit from any vertex with an arrow. One
// vertex with out = in + 1 and one with in = out + 1: a path
// from the first. Anything else: -1.
int start_vertex(void) {
    int plus = 0, minus = 0, s = -1, any = -1;
    for (int u = 0; u < n; u++) {
        if (outd[u] - ind[u] == 1) {
            plus++;
            s = u;
        } else if (ind[u] - outd[u] == 1) {
            minus++;
        } else if (outd[u] != ind[u]) {
            return -1;
        }
        if (outd[u] > 0 && any < 0)
            any = u;
    }
    if (plus == 0 && minus == 0)
        return any;
    return plus == 1 && minus == 1 ? s : -1;
}

void run(const char *name, int nv, int k, const int e[][2]) {
    n = nv;
    m = 0;
    for (int i = 0; i < n; i++)
        outd[i] = ind[i] = ptr[i] = 0;
    for (int i = 0; i < k; i++)
        add_edge(e[i][0], e[i][1]);
    int s = start_vertex();
    printf("%s: ", name);
    if (s < 0) {
        printf("no Euler walk\n");
        return;
    }
    euler(s);
    if (len != m + 1) {
        printf("edges not connected\n");
        return;
    }
    printf("%s", walk[0] == walk[len - 1] ? "circuit" : "path");
    for (int i = len - 1; i >= 0; i--)
        printf(" %d", walk[i]);
    printf("\n");
}

int main(void) {
    const int a[4][2] = {{2, 0}, {0, 1}, {1, 2}, {1, 3}};
    const int b[3][2] = {{0, 1}, {0, 2}, {2, 0}};
    const int c[3][2] = {{0, 1}, {0, 2}, {0, 3}};
    run("four arrows", 4, 4, a);
    run("dead end first", 3, 3, b);
    run("three arrows out of 0", 4, 3, c);
    return 0;
}
```

</details>

```text output-of="euler_directed"
four arrows: path 1 2 0 1 3
dead end first: path 0 2 0 1
three arrows out of 0: no Euler walk
```

The walk is still $\Theta(V + E)$, and sorting the lists adds $O(E \log E)$. The test `len == m + 1` again catches arrows in a separate piece.

> [!DEEPER] Going deeper
> **Why sorting gives the smallest path.** At each vertex the walk tries the smallest target first. If the rest of the graph can be completed from that target, the final path continues with it, and no path can do better at that position. If it cannot, the branch from that target gets stuck and is written before anything else from this vertex, so it lands after everything else in the final path, which is the only order in which those arrows can still be used. An induction on the number of arrows turns this into a proof. The weak connectivity in the theorem is enough: when every vertex is balanced, every arrow lies on a cycle, so a graph that is connected when directions are ignored is strongly connected on the vertices that have arrows.

<Quiz id="q3" />

## Bridges and articulation points {#bridges}

A **bridge**, or cut edge, is an edge whose removal increases the number of connected components. An **articulation point**, or cut vertex, is a vertex whose removal, together with its edges, increases the number of components. In a computer network they are the single cable and the single router whose failure splits the network. None of the seven bridges of Königsberg is a bridge in this sense, because each of them lies on a cycle.

Graph B in Figure 5 has seven vertices: a triangle 0, 1, 2, the edge 1-3, a triangle 3, 4, 5, and a leaf 6 attached to 4 by the edge 4-6. Its bridges are 1-3 and 4-6, and its articulation points are 1, 3 and 4. Removing the edge 0-1 changes nothing, because 0 and 1 stay connected through 2. Removing 1-3 leaves two pieces, and removing vertex 4 cuts off vertex 6. An edge is a bridge exactly when it lies on no cycle, since a cycle through it would give a second route between its ends.

![Graph B: vertices 0, 1, 2 form a triangle on the left, the edge 1-3 joins it to a triangle 3, 4, 5, and the edge 4-6 leads to the leaf 6 on the right. The bridges 1-3 and 4-6 are drawn thick in red, and the articulation points 1, 3 and 4 are ringed in orange.](figures/graph-b.svg)

*Figure 5. Graph B. The bridges are thick and red, and the articulation points are ringed.*

The brute-force method removes each edge in turn and counts the components with a search. That is $E$ searches of $\Theta(V + E)$ each, $\Theta(E(V + E))$ in total, and the same test per vertex costs $\Theta(V(V + E))$. With $10^5$ vertices and $10^5$ edges the edge test takes about $2 \times 10^{10}$ steps, while one search takes about $2 \times 10^5$. The next section does all of it in one search. Strux's connected-components animation shows the definition at work: graph B without the edge 1-3 has 2 components, where the whole graph has 1.

<StruxReplay input="verify/strux/components-cut.json" label="Count the components of graph B without the edge 1-3 in Strux" />

<Quiz id="q4" />

## Low-link values {#low-link}

Tarjan's algorithm for strongly connected components, in the box of [the Kosaraju section](/topological-sort-and-scc#kosaraju), gives each vertex a discovery number and a low value. The same pair on an undirected graph finds bridges and articulation points. That box states the bridge test in one sentence; this section derives it and adds articulation points. The box writes the discovery number as `idx[u]`, and this chapter writes $\text{disc}[u]$, as [the traversal chapter](/graph-traversal#dfs) does. Such a search produces only two kinds of edges, as [the classification of edges](/graph-traversal#edge-classes) showed. **Tree edges** lead to newly discovered vertices and form the DFS tree. **Back edges** lead from a vertex to one of its ancestors in that tree. There are no cross edges, so the only edges that leave the **subtree** of a vertex $v$ (the vertex $v$ and everything below it in the tree) are the tree edge from its parent and back edges to ancestors of $v$.

> [!DEFINITION] Discovery time and low value
> $\text{disc}[u]$ is the time at which the search first reaches $u$, counting from 1 (0 means not yet reached). $\text{low}[u]$ is the smallest discovery time that can be reached from $u$ by going down tree edges inside $u$'s subtree and then following at most one back edge. The tree edge by which $u$ was reached does not count as a back edge.

**The bridge test.** Let $u$ be the parent of $v$ in the DFS tree. If the tree edge $u$-$v$ is removed, the subtree of $v$ stays connected to the rest only through a back edge from the subtree to $u$ or to an ancestor of $u$. All of these have discovery times at most $\text{disc}[u]$. So $u$-$v$ is a bridge exactly when

$$
\text{low}[v] > \text{disc}[u].
$$

**The articulation test.** If the vertex $u$ is removed, the subtree of its child $v$ is cut off unless a back edge from it reaches strictly above $u$. A back edge to $u$ itself does not help, because $u$ is gone. So a vertex $u$ that is not the root is an articulation point exactly when some child $v$ has

$$
\text{low}[v] \ge \text{disc}[u].
$$

The strict test says that nothing below $v$ climbs back even to $u$; the other says that nothing climbs above $u$. The root has nothing above it and needs its own rule: it is an articulation point exactly when it has two or more children, since with no cross edges its subtrees are joined only through it.

The low values are computed during the search with three rules. When $u$ is discovered, $\text{low}[u] = \text{disc}[u]$. For a back edge from $u$ to an already discovered $v$, $\text{low}[u] = \min(\text{low}[u], \text{disc}[v])$. For a tree edge from $u$ to $v$, after the call for $v$ returns, $\text{low}[u] = \min(\text{low}[u], \text{low}[v])$, and the two tests above are applied.

Here is the search on graph B from vertex 0, with the edges added in the order 0-1, 1-2, 2-0, 1-3, 3-4, 4-5, 5-3, 4-6.

1. The search discovers 0, 1 and 2 at times 1, 2 and 3. At 2 the edge 2-0 leads to the discovered vertex 0, a back edge, so $\text{low}[2]$ drops from 3 to 1.
2. Back at 1, $\text{low}[1] = \min(2, 1) = 1$. Since $\text{low}[2] = 1 < \text{disc}[1] = 2$, the edge 1-2 is no bridge.
3. From 1 the search discovers 3, 4 and 5 at times 4, 5 and 6. At 5 the back edge 5-3 gives $\text{low}[5] = 4$, and back at 4, $\text{low}[4] = 4$.
4. From 4 the search discovers 6 at time 7. Its only edge is the one it came by, so $\text{low}[6] = 7$. Back at 4, $7 > 5$, so 4-6 is a bridge, and $7 \ge 5$ makes 4 an articulation point.
5. Back at 3, $\text{low}[4] = 4 \ge \text{disc}[3] = 4$, so 3 is an articulation point. But $4 > 4$ is false, so 3-4 is not a bridge: the back edge 5-3 gives a second route to 3.
6. Back at 1, $\text{low}[3] = 4 > \text{disc}[1] = 2$, so 1-3 is a bridge and 1 is an articulation point.
7. Back at 0, the root has one child, vertex 1, so 0 is not an articulation point.

| vertex | disc | low |
|---|---|---|
| 0 | 1 | 1 |
| 1 | 2 | 1 |
| 2 | 3 | 1 |
| 3 | 4 | 4 |
| 4 | 5 | 4 |
| 5 | 6 | 4 |
| 6 | 7 | 7 |

In Figure 6 the two back edges 2-0 and 5-3 pull the low values of each triangle down to its top vertex.

![The DFS tree of graph B from vertex 0, drawn top to bottom: 0, then 1, then its children 2 and 3, then 4 below 3, then 5 and 6 below 4. Tree edges are green arrows. The back edges 2 to 0 and 5 to 3 are dashed red curves. Each vertex is labelled with disc/low: 0 has 1/1, 1 has 2/1, 2 has 3/1, 3 has 4/4, 4 has 5/4, 5 has 6/4 and 6 has 7/7. The tree edges 1-3 and 4-6 are marked as bridges.](figures/low-link.svg)

*Figure 6. The DFS tree of graph B with disc/low at each vertex. Dashed edges are back edges.*

Strux's depth-first search animation on graph B shows the same tree and the same two back edges. It counts discovery and finish times on one clock from 1 to 14, so its discovery times are 1, 2, 3, 5, 6, 7 and 9, in the same order as the times 1 to 7 above.

<StruxReplay input="verify/strux/dfs-graph-b.json" label="Watch the DFS of graph B and its back edges in Strux" />

<Quiz id="q5" />

## Tarjan's algorithm in C {#tarjan-code}

As in Hierholzer's program, edges are stored by number, and `pe` is the number of the edge by which the search reached `u`.

```c id="bridges-dfs"
// pe is the id of the edge we arrived by, -1 at the root
void dfs(int u, int pe) {
    int children = 0;
    disc[u] = low[u] = ++timer;
    for (int k = 0; k < deg[u]; k++) {
        int e = adj[u][k];
        if (e == pe)
            continue;                   // not back along the same edge
        int v = eu[e] + ev[e] - u;
        if (disc[v] == 0) {             // tree edge
            children++;
            dfs(v, e);
            if (low[v] < low[u])
                low[u] = low[v];
            if (low[v] > disc[u])
                bridge[e] = 1;          // nothing below climbs to u
            if (pe != -1 && low[v] >= disc[u])
                cut[u] = 1;             // nothing below climbs above u
        } else if (disc[v] < low[u]) {
            low[u] = disc[v];           // back edge
        }
    }
    if (pe == -1 && children > 1)
        cut[u] = 1;                     // the root: two or more subtrees
}
```

<details><summary>Full program</summary>

```c title="bridges.c"
#include <stdio.h>

#define MAXV 8
#define MAXE 16

// Edges 0..m-1 with ends eu[e] and ev[e]; adj[u] lists the ids
// of the edges at u. disc[u] is the discovery time, and low[u]
// the smallest disc reachable from u's subtree using at most
// one back edge.
int n, m;
int eu[MAXE], ev[MAXE];
int adj[MAXV][MAXE];
int deg[MAXV];
int disc[MAXV], low[MAXV], timer;
int bridge[MAXE], cut[MAXV];

void add_edge(int u, int v) {
    eu[m] = u;
    ev[m] = v;
    adj[u][deg[u]++] = m;
    adj[v][deg[v]++] = m;
    m++;
}

// pe is the id of the edge we arrived by, -1 at the root
void dfs(int u, int pe) {
    int children = 0;
    disc[u] = low[u] = ++timer;
    for (int k = 0; k < deg[u]; k++) {
        int e = adj[u][k];
        if (e == pe)
            continue;                   // not back along the same edge
        int v = eu[e] + ev[e] - u;
        if (disc[v] == 0) {             // tree edge
            children++;
            dfs(v, e);
            if (low[v] < low[u])
                low[u] = low[v];
            if (low[v] > disc[u])
                bridge[e] = 1;          // nothing below climbs to u
            if (pe != -1 && low[v] >= disc[u])
                cut[u] = 1;             // nothing below climbs above u
        } else if (disc[v] < low[u]) {
            low[u] = disc[v];           // back edge
        }
    }
    if (pe == -1 && children > 1)
        cut[u] = 1;                     // the root: two or more subtrees
}

void run(const char *name, int nv, int k, const int e[][2]) {
    n = nv;
    m = 0;
    timer = 0;
    for (int i = 0; i < n; i++)
        deg[i] = disc[i] = cut[i] = 0;
    for (int i = 0; i < k; i++) {
        bridge[i] = 0;
        add_edge(e[i][0], e[i][1]);
    }
    for (int u = 0; u < n; u++)         // every component
        if (disc[u] == 0)
            dfs(u, -1);
    printf("%s\n  disc:", name);
    for (int i = 0; i < n; i++)
        printf(" %d", disc[i]);
    printf("\n  low: ");
    for (int i = 0; i < n; i++)
        printf(" %d", low[i]);
    printf("\n  bridges:");
    for (int i = 0; i < m; i++)
        if (bridge[i])
            printf(" %d-%d", eu[i], ev[i]);
    printf("\n  articulation points:");
    for (int i = 0; i < n; i++)
        if (cut[i])
            printf(" %d", i);
    printf("\n");
}

int main(void) {
    const int g[8][2] = {{0, 1}, {1, 2}, {2, 0}, {1, 3},
                         {3, 4}, {4, 5}, {5, 3}, {4, 6}};
    const int d[2][2] = {{0, 1}, {0, 1}};
    run("seven vertices", 7, 8, g);
    run("a double edge", 2, 2, d);
    return 0;
}
```

</details>

```text output-of="bridges"
seven vertices
  disc: 1 2 3 4 5 6 7
  low:  1 1 1 4 4 4 7
  bridges: 1-3 4-6
  articulation points: 1 3 4
a double edge
  disc: 1 2
  low:  1 1
  bridges:
  articulation points:
```

<SeeLink src="verify/see/bridges.c" label="Step through the bridge search in See" />

**Skipping by edge number.** The search must not treat the edge it arrived by as a back edge, or every `low[v]` would be at most `disc[u]` and no bridge would ever be found. Many programs skip the parent vertex instead, with a test such as `v != parent`. On a simple graph the two are the same, which is why [the traversal chapter's DFS](/graph-traversal#cycle-undirected) can use the parent vertex. On a multigraph they differ. With the double edge 0-1, 0-1, the program above skips only the copy it arrived by, sees the second copy as a back edge, sets $\text{low}[1] = 1$ and correctly reports no bridge: removing one copy leaves the other. A search that skips the parent vertex ignores both copies, keeps $\text{low}[1] = 2$, and reports 0-1 as a bridge.

<details><summary>Full program</summary>

```c title="bridges_wrong.c"
#include <stdio.h>

// The same search, but it skips the parent vertex instead of the
// edge it arrived by. Two edges join 0 and 1.
int eu[2] = {0, 0}, ev[2] = {1, 1};
int adj[2][2] = {{0, 1}, {0, 1}}, deg[2] = {2, 2};
int disc[2], low[2], timer, bridge[2];

void dfs(int u, int parent) {
    disc[u] = low[u] = ++timer;
    for (int k = 0; k < deg[u]; k++) {
        int e = adj[u][k], v = eu[e] + ev[e] - u;
        if (v == parent)
            continue;                   // skips both copies of 0-1
        if (disc[v] == 0) {
            dfs(v, u);
            if (low[v] < low[u])
                low[u] = low[v];
            if (low[v] > disc[u])
                bridge[e] = 1;
        } else if (disc[v] < low[u]) {
            low[u] = disc[v];
        }
    }
}

int main(void) {
    dfs(0, -1);
    printf("disc: %d %d\nlow:  %d %d\nbridges:",
           disc[0], disc[1], low[0], low[1]);
    for (int e = 0; e < 2; e++)
        if (bridge[e])
            printf(" %d-%d", eu[e], ev[e]);
    printf("\n");
    return 0;
}
```

```text output-of="bridges_wrong.c"
disc: 1 2
low:  1 2
bridges: 0-1
```

</details>

**Disconnected graphs and deep graphs.** The program starts a search from every vertex that is still undiscovered, so it handles graphs in several pieces; each start is the root of its own DFS tree. The recursion is as deep as the longest path in the DFS tree, up to $V$ calls. A path of $10^5$ vertices can overflow the default call stack, and the fix is the same as for [depth-first search with an explicit stack](/graph-traversal#dfs-iterative): keep pairs of a vertex and its next edge position on a stack of your own.

**Cost and the link with strongly connected components.** Each vertex is discovered once and each edge is looked at twice, once from each end, so the search runs in $\Theta(V + E)$ time, against $\Theta(E(V + E))$ for the brute force. Tarjan's algorithm for strongly connected components uses the same `disc` (named `idx` there) and `low`. In a directed graph an edge may lead into a component that is already finished, so that algorithm keeps a stack and counts an edge only when its target is still on it. In an undirected graph there are no cross edges, so the only test needed is whether an edge is the one the search arrived by.

> [!DEEPER] Going deeper
> - **2-edge-connected components.** Removing every bridge splits a graph into pieces in which every two vertices are joined by two routes with no edge in common. Graph B falls into the 3 pieces {0, 1, 2}, {3, 4, 5} and {6}. Shrinking each piece to a single vertex leaves a tree whose edges are the bridges, called the bridge tree.
> - **Biconnected components.** The edges of a graph also split into maximal pieces with no articulation point of their own, called blocks or biconnected components. Graph B has 4 blocks: the triangle 0, 1, 2, the edge 1-3, the triangle 3, 4, 5 and the edge 4-6. The articulation points are exactly the vertices that lie in more than one block. Hopcroft and Tarjan's version of the search finds the blocks by pushing edges on a stack and popping one block each time the test $\text{low}[v] \ge \text{disc}[u]$ succeeds.
> - **Directed graphs.** The bridge test does not carry over to arrows unchanged. The directed counterpart of "stays connected" is strong connectivity, handled by the components of [the strongly connected components section](/topological-sort-and-scc#scc).

> [!STRUX] Practice in Strux
> - [Depth-first search](strux:topic/dfs) has a Ring preset; play it and check that the one back edge keeps every low value at 1, so the ring has no bridge and no articulation point.
> - [Connected components](strux:topic/components) takes any edge list; type graph B, then delete one edge at a time and watch which deletions raise the count from 1 to 2.
> - [Strongly connected components](strux:topic/scc) runs the directed relative of this search; compare what plays the role of a back edge there.

<Quiz id="q6" />

## Where Euler paths and bridges appear {#applications}

**Itineraries from tickets.** Flight tickets, each from one airport to another, must be ordered into one trip that uses every ticket. Each ticket is an arrow, so the trip is an Euler path of a directed multigraph, and the trip that comes first in dictionary order comes from sorted lists, as in [the directed section](#directed).

**The Chinese postman.** A postman must walk along every street at least once and return to the post office, repeating as few streets as possible. If every vertex has even degree, an Euler circuit repeats nothing. Otherwise some streets must be walked twice so that every degree becomes even, and in an unweighted graph the cheapest choice pairs up the odd vertices so that the [shortest paths](/shortest-paths#bfs) between partners have the smallest possible total length (a minimum-weight perfect matching), then walks each of those paths a second time. In graph P the odd vertices 2 and 3 are joined by an edge, so repeating 2-3 gives a closed route of 8 edge traversals. The same idea settles Königsberg: one bridge walked twice, between two odd land masses, leaves only two odd vertices, so a walk with 8 crossings covers all seven bridges.

**De Bruijn sequences and genome assembly.** The cyclic string 00010111 contains each of the 8 binary strings of length 3 exactly once as a window. Such strings are Euler circuits in a directed graph whose vertices are the 4 strings of length 2, with an arrow from $ab$ to $bc$ for every string $abc$. Every vertex has two arrows in and two out, so the circuit exists. Genome assembly uses the same kind of graph, built from short overlapping pieces of DNA.

**Practice.** Two problems in the later problem chapters use this chapter directly: LeetCode 332, Reconstruct Itinerary, is the ticket problem above, and LeetCode 1192, Critical Connections in a Network, asks for every bridge.

**Problem.** Which single new edge added to graph B leaves it with no bridge and no articulation point?

> [!SOLUTION] Show solution
>
> 1. Both bridges, 1-3 and 4-6, must end up on a cycle, so the new edge must close a cycle through both. It therefore joins vertex 6 to a vertex on the far side of 1-3, which is 0, 1 or 2.
> 2. The edge 1-6 closes the cycle 1, 3, 4, 6, 1, but vertex 1 stays an articulation point: removing it still cuts off 0 and 2.
> 3. The edge 0-6 closes the cycle 0, 1, 3, 4, 6, 0. Removing 1 leaves 2 joined to 0, and 0 joined to 6, 4, 3 and 5. Removing 3 leaves 4 and 5 joined to 6 and through 6 to 0. Removing 4 leaves 6 joined to 0, and 5 joined to 3. No vertex and no edge is critical any more.
> 4. The edge 2-6 works for the same reason, by symmetry between 0 and 2. The answer is 0-6 or 2-6.

<Quiz id="q7" />

## Practice {#practice}

> [!NOTE] Practice
> - Harder: [One trip that uses every ticket, alphabetically first](/graph-traversal-problems-5#lc332); [Links whose failure splits the network](/graph-traversal-problems-6#lc1192)
