---
title: "Minimum Spanning Trees: Prim and Kruskal"
slug: "minimum-spanning-trees"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to connect every vertex of a weighted graph as cheaply as possible: spanning trees, the cut and cycle properties that make greedy choices safe, Prim's algorithm with an array and with a heap, Kruskal's algorithm with union-find, and when the answer is unique."
tags: [data-structures, algorithms, graphs, minimum-spanning-tree, prim, kruskal, greedy]
series: "Data Structures and Algorithms"
series_order: 44
teaches: [minimum-spanning-tree, cut-property, cycle-property, prim, kruskal, mst-uniqueness]
mentions: [trees-and-forests-as-graphs, connected-components, weighted-graphs, adjacency-matrix, adjacency-list, edge-list, union-find, union-by-rank, path-compression, inverse-ackermann-bound, binary-heap, priority-queue-adt, dijkstra-array, dijkstra-with-heap, single-source-shortest-paths, greedy-choice-property, exchange-argument, np-hard]
prerequisites: [introduction-to-graphs, union-find, heaps-priority-queues-and-heapsort, shortest-paths]
merged_from: []
---

A company wants to lay fibre between six towns so that every town can reach every other one. Each possible cable has a cost, and the cables carry traffic in both directions, so a message may travel through other towns on its way. The company does not need the cheapest route between each pair of towns. It needs the cheapest set of cables that leaves all six towns connected. That set is a minimum spanning tree, and two short greedy algorithms find it: Prim's algorithm grows one tree outwards from a start vertex, and Kruskal's algorithm takes the cheapest edges first and skips any edge that would close a loop.

Both algorithms rest on one fact about cuts, which this chapter proves first. With that fact in hand, the correctness of each algorithm takes only a few lines.

**Prerequisites:** [Graphs](/introduction-to-graphs) for adjacency matrices and lists, [Union-find](/union-find) for the structure inside Kruskal's algorithm, [Heaps](/heaps-priority-queues-and-heapsort) for the priority queue, and [Shortest paths](/shortest-paths) for Dijkstra's algorithm, which Prim's algorithm closely resembles.

## Spanning trees and the MST problem {#problem}

Take a connected, undirected graph $G$ with vertex set $V$, edge set $E$ and a weight $w(e)$ on every edge. A **spanning tree** of $G$ is a set of edges that connects all the vertices and contains no cycle. The weight of a spanning tree $T$ is the sum of the weights of its edges, and a **minimum spanning tree** (MST) is a spanning tree of the smallest possible weight.

Three facts about trees, from [the graphs chapter](/introduction-to-graphs), are used constantly below.

1. A spanning tree of a graph with $V$ vertices has exactly $V - 1$ edges.
2. Adding any edge to a spanning tree creates exactly one cycle.
3. Removing any edge from a spanning tree splits it into exactly two connected pieces.

Figure 1 shows the six-city graph from [the previous chapter](/shortest-paths#dijkstra). Its thick edges form a minimum spanning tree of weight $7 + 9 + 2 + 9 + 6 = 33$.

![An undirected graph with six vertices numbered 0 to 5 and nine weighted edges: 0-1 7, 0-2 9, 0-5 14, 1-2 10, 1-3 15, 2-3 11, 2-5 2, 3-4 6 and 4-5 9. The five edges 0-1, 0-2, 2-5, 4-5 and 3-4 are drawn thick, and a note says the tree weighs 33.](figures/six-city-mst.svg)

*Figure 1. The six-city graph. The thick edges form a minimum spanning tree.*

Why should the cheapest connected set of edges be a tree at all? If it contained a cycle, removing any edge of that cycle would keep every vertex connected, and with positive weights it would also make the set cheaper. So with positive weights the cheapest connecting set is always a tree. The MST problem asks for a tree even when some weights are 0 or negative, and everything in this chapter works for any real weights.

Trying every spanning tree is hopeless. The six-city graph already has 66 of them, and the complete graph on $n$ vertices has $n^{n-2}$ spanning trees by Cayley's formula. For 20 vertices that is $20^{18} \approx 2.6 \times 10^{23}$. The algorithms below look at each edge a small number of times instead.

If the graph is not connected, no spanning tree exists. The natural answer is then a **minimum spanning forest**, one minimum spanning tree for each [connected component](/introduction-to-graphs). Kruskal's algorithm produces it without any change. Prim's algorithm spans only the component of its start vertex.

A minimum spanning tree is also different from the [shortest-path tree](/shortest-paths#paths) of the previous chapter. On the six cities the shortest-path tree from vertex 0 weighs 38, five more than the MST, because it keeps every route from vertex 0 short. In the MST the route from 0 to 3 runs 0, 2, 5, 4, 3 and costs $9 + 2 + 9 + 6 = 26$, while the shortest path costs 20. An MST minimises the total length of road and makes no promise about any single route.

## The cut property {#cut-property}

A **cut** is a split of the vertices into two non-empty groups, $S$ and the rest, $V - S$. An edge **crosses** the cut if one end lies in $S$ and the other does not. Every spanning tree must contain at least one crossing edge for every cut, since otherwise nothing would connect $S$ to the rest. The cut property says which crossing edge is a safe choice.

![The six-city graph with a dashed line separating vertices 0, 1 and 2 on the left from 3, 4 and 5 on the right. The four edges that cross the line are orange: 0-5 of weight 14, 1-3 of weight 15, 2-3 of weight 11 and 2-5 of weight 2. Edge 2-5, the lightest of them, is thick. The other five edges are grey.](figures/cut.svg)

*Figure 2. The cut with $S = \{0, 1, 2\}$. Four edges cross it, and the lightest of them, 2-5, belongs to every minimum spanning tree.*

In Figure 2, $S = \{0, 1, 2\}$ and four edges cross the cut, with weights 14, 15, 11 and 2. The cut property says that the lightest of them, the edge 2-5 of weight 2, belongs to every minimum spanning tree of this graph.

> [!THEOREM] The cut property
>
> Let $A$ be a set of edges contained in some minimum spanning tree, and let $(S, V - S)$ be a cut that no edge of $A$ crosses. If $e$ is a lightest edge crossing the cut, then $A \cup \{e\}$ is also contained in some minimum spanning tree. If $e$ is the only lightest crossing edge, every minimum spanning tree contains it.

> [!PROOF]
>
> Let $T$ be a minimum spanning tree that contains $A$. If $T$ contains $e$, there is nothing to prove. Otherwise add $e = (u, v)$ to $T$. This closes a cycle, made of $e$ and the path in $T$ from $u$ to $v$. That path starts in $S$ and ends outside it, so it contains some edge $f$ that also crosses the cut. Figure 3 draws the situation. Now $T' = T + e - f$ is again a spanning tree: removing $f$ breaks the cycle, and every vertex stays connected. Since $e$ is a lightest crossing edge, $w(e) \le w(f)$, so
>
> $$
> w(T') = w(T) + w(e) - w(f) \le w(T).
> $$
>
> So $T'$ is also a minimum spanning tree. It contains $e$, and it still contains $A$, because $f$ crosses the cut and no edge of $A$ does. For the last claim, let $T$ be any minimum spanning tree that does not contain $e$ and make the same swap, which does not use $A$. If $e$ is strictly lighter than every other crossing edge, then $w(T') < w(T)$, which contradicts the minimality of $T$. So every minimum spanning tree contains $e$.

![A dashed vertical line separates S on the left from the rest on the right. On the left are vertices u and x, on the right v and y. A thick path u, x, y, v belongs to a spanning tree T; its edge f from x to y crosses the line. An orange edge e joins u and v directly and also crosses the line. A note at the bottom says T + e - f is again a spanning tree.](figures/exchange.svg)

*Figure 3. Adding $e$ to the tree closes a cycle through $f$. Swapping $f$ for $e$ keeps a spanning tree and does not raise its weight.*

This swap of one edge for another is an **exchange argument**, the standard way to prove a greedy algorithm correct. It returns in [Greedy algorithms](/greedy-algorithms#exchange-argument) for problems that have nothing to do with graphs.

The theorem gives a recipe that both algorithms in this chapter follow. Start with $A$ empty. Repeatedly pick a cut that no edge of $A$ crosses, and add a lightest edge crossing it. After $V - 1$ additions, $A$ is a minimum spanning tree. Prim's and Kruskal's algorithms differ only in which cut they look at.

### The cycle property {#cycle-property}

The cut property says which edges to take. The cycle property, its mirror image, says which edges can be thrown away.

> [!THEOREM] The cycle property
>
> If an edge $e$ is strictly heavier than every other edge on some cycle $C$, then no minimum spanning tree contains $e$.

> [!PROOF]
>
> Suppose a minimum spanning tree $T$ contains $e$. Removing $e$ splits $T$ into two pieces, and these define a cut that $e$ crosses. The rest of the cycle $C$ leads from one end of $e$ back to the other, so it crosses the same cut at some other edge $f$, and $f$ is not in $T$. Then $T - e + f$ is a spanning tree, and it is lighter than $T$ because $w(f) < w(e)$. This contradicts the minimality of $T$.

In the six-city graph, the cycle 0, 2, 5 has the edges 0-2 of weight 9, 2-5 of weight 2 and 0-5 of weight 14, so the edge 0-5 is in no minimum spanning tree. The cycle 1, 2, 3 removes 1-3 of weight 15 in the same way, and two more cycles remove 1-2 and 2-3, which leaves exactly the five edges of Figure 1. Kruskal's algorithm uses this reasoning every time it skips an edge.

The word "strictly" matters. If two edges tie for the heaviest place on a cycle, either of them may appear in some minimum spanning tree, and the section on [uniqueness](#uniqueness) returns to this.

<Quiz id="q1" />

## Prim's algorithm {#prim}

Prim's algorithm grows a single tree. It starts with one vertex and, in each round, adds the cheapest edge that joins the tree to a vertex outside it. The cut it uses is always (tree vertices, the other vertices), and no tree edge crosses that cut, so by the cut property each added edge is safe. After $V - 1$ rounds the tree spans the graph.

To find the cheapest edge leaving the tree quickly, the algorithm keeps, for every vertex $v$ outside the tree, the value `key[v]`: the weight of the lightest edge known from the tree to $v$, together with `parent[v]`, the tree vertex at the other end of that edge. When a vertex $u$ joins the tree, only the edges at $u$ can offer a cheaper way in, so the algorithm checks each neighbour $v$ of $u$ that is still outside:

$$
\begin{aligned}
&\text{if } w(u,v) < \mathit{key}[v]:\\
&\quad \mathit{key}[v] \leftarrow w(u,v),\\
&\quad \mathit{parent}[v] \leftarrow u.
\end{aligned}
$$

This is the relaxation step of Dijkstra's algorithm with one change. Dijkstra compares $\mathit{dist}[u] + w(u,v)$ with $\mathit{dist}[v]$, the length of a whole path from the start. Prim compares the single edge weight $w(u,v)$ with $\mathit{key}[v]$, because a vertex joins the tree by one edge and the path that led to $u$ no longer matters.

The table traces Prim's algorithm on the six cities from vertex 0. Each row shows the keys after the vertex in the first column has joined and its edges have been checked; a bold key dropped in that row. The array version breaks ties in favour of the lower index.

| Joins | by edge | 0 | 1 | 2 | 3 | 4 | 5 |
|:--|:--|--:|--:|--:|--:|--:|--:|
| 0 | start | 0 | **7** | **9** | ∞ | ∞ | **14** |
| 1 | 0-1 | 0 | 7 | 9 | **15** | ∞ | 14 |
| 2 | 0-2 | 0 | 7 | 9 | **11** | ∞ | **2** |
| 5 | 2-5 | 0 | 7 | 9 | 11 | **9** | 2 |
| 4 | 5-4 | 0 | 7 | 9 | **6** | 9 | 2 |
| 3 | 4-3 | 0 | 7 | 9 | 6 | 9 | 2 |

The key of vertex 3 falls three times, from 15 through vertex 1 to 11 through vertex 2 and finally to 6 through vertex 4. In total 8 keys drop. When a vertex joins, its key is the weight of the edge that brings it in, so the tree weighs $7 + 9 + 2 + 9 + 6 = 33$, the sum of the final keys. Dijkstra's algorithm on the same graph settles vertex 3 before vertex 4, because both are at distance 20. Prim's algorithm takes vertex 4 first, since the single edge 5-4 of weight 9 is cheaper than 2-3 of weight 11.

The function below is the array version, on an adjacency matrix in which 0 means that there is no edge.

```c id="prim-array"
bool prim(int n, int s)
{
    bool intree[MAXV] = { false };
    for (int v = 0; v < n; v++) {
        key[v] = INF;
        parent[v] = -1;
    }
    key[s] = 0;
    for (int k = 0; k < n; k++) {
        int u = -1;
        for (int i = 0; i < n; i++)          /* the cheapest edge leaving the tree */
            if (!intree[i] && (u == -1 || key[i] < key[u]))
                u = i;
        if (key[u] == INF)                   /* no edge leaves the tree */
            return false;
        intree[u] = true;
        for (int v = 0; v < n; v++)          /* u's edges may be cheaper ways in */
            if (adj[u][v] && !intree[v] && adj[u][v] < key[v]) {
                key[v] = adj[u][v];
                parent[v] = u;
            }
    }
    return true;
}
```

<details><summary>Full program</summary>

```c title="prim_array.c"
/* prim_array.c: Prim with an adjacency matrix, O(V^2), on the six-city graph. */
#include <stdbool.h>
#include <stdio.h>

#define MAXV 10
#define INF 1000000          /* larger than any edge weight: "no edge known yet" */

int adj[MAXV][MAXV];         /* adj[u][v] is the weight of the edge u-v; 0 means none */
int key[MAXV];               /* the cheapest edge known from the tree to v */
int parent[MAXV];            /* the tree vertex at the other end of that edge; -1 for none */

/* Grows a minimum spanning tree from s; returns false if the graph is not connected. */
bool prim(int n, int s)
{
    bool intree[MAXV] = { false };
    for (int v = 0; v < n; v++) {
        key[v] = INF;
        parent[v] = -1;
    }
    key[s] = 0;
    for (int k = 0; k < n; k++) {
        int u = -1;
        for (int i = 0; i < n; i++)          /* the cheapest edge leaving the tree */
            if (!intree[i] && (u == -1 || key[i] < key[u]))
                u = i;
        if (key[u] == INF)                   /* no edge leaves the tree */
            return false;
        intree[u] = true;
        for (int v = 0; v < n; v++)          /* u's edges may be cheaper ways in */
            if (adj[u][v] && !intree[v] && adj[u][v] < key[v]) {
                key[v] = adj[u][v];
                parent[v] = u;
            }
    }
    return true;
}

int main(void)
{
    int edges[][3] = { {0, 1, 7}, {0, 2, 9}, {0, 5, 14}, {1, 2, 10}, {1, 3, 15},
                       {2, 3, 11}, {2, 5, 2}, {3, 4, 6}, {4, 5, 9} };
    int m = sizeof edges / sizeof edges[0];
    for (int i = 0; i < m; i++) {         /* undirected: store both directions */
        adj[edges[i][0]][edges[i][1]] = edges[i][2];
        adj[edges[i][1]][edges[i][0]] = edges[i][2];
    }
    if (!prim(6, 0))
        return 1;
    int total = 0;
    for (int v = 1; v < 6; v++) {         /* key[v] is now the weight of the edge parent[v]-v */
        printf("edge %d-%d, weight %2d\n", parent[v], v, key[v]);
        total += key[v];
    }
    printf("total weight %d\n", total);
    return 0;
}
```

</details>

```text id="prim-array-out"
edge 0-1, weight  7
edge 0-2, weight  9
edge 4-3, weight  6
edge 5-4, weight  9
edge 2-5, weight  2
total weight 33
```

<StruxReplay input="verify/strux/prim-city.json" label="Watch Prim grow the tree on the six cities in Strux" />

Once a vertex is in the tree its key never changes again, because the test `!intree[v]` protects it. That is why the program can print each tree edge with `key[v]` as its weight after the function returns. If the smallest key outside the tree is still INF, no edge leaves the tree, the graph is not connected, and the function reports failure.

**The running time.** Each of the $V$ rounds scans all $V$ keys for the minimum and then all $V$ entries of one matrix row, so the array version takes $\Theta(V^2)$ time, whatever the number of edges. For the six cities that is 36 key tests and 36 edge tests. On a dense graph, where $E$ is close to $V^2$, this is as good as possible, because reading the edges alone takes that long.

## Prim with a binary heap {#prim-heap}

On a sparse graph, such as a road network in which each junction has a few roads, most of the $\Theta(V^2)$ work is the scan for the smallest key. A [binary min-heap](/heaps-priority-queues-and-heapsort) finds it in $O(\log V)$ time, and adjacency lists let each round look only at the edges that exist. The heap uses lazy deletion, exactly as in [Dijkstra with a heap](/shortest-paths#dijkstra-heap): whenever a key drops, a new entry (key, vertex) is pushed and the old entry stays in the heap. When an entry is popped for a vertex that is already in the tree, it is stale and is skipped. The first entry popped for a vertex carries its smallest key, so each vertex still joins once. As in the previous chapter, the adjacency lists are stored in arrays: `first[u]` is the first edge leaving $u$, `next_edge[e]` is the next edge in the same list ($-1$ ends it), and edge $e$ leads to `to[e]` with weight `wt[e]`. The heap functions `push` and `pop` work on `hsize` entries, and `stale` counts the entries that are skipped.

```c id="prim-heap"
void prim(int n, int s)
{
    for (int v = 0; v < n; v++) {
        key[v] = INF;
        parent[v] = -1;
    }
    key[s] = 0;
    push(0, s);
    while (hsize > 0) {
        struct entry top = pop();
        int u = top.v;
        if (intree[u]) {             /* stale: u already joined by a cheaper edge */
            stale++;
            continue;
        }
        intree[u] = true;
        for (int e = first[u]; e != -1; e = next_edge[e])
            if (!intree[to[e]] && wt[e] < key[to[e]]) {
                key[to[e]] = wt[e];
                parent[to[e]] = u;
                push(wt[e], to[e]);  /* the old entry for to[e] stays in the heap */
            }
    }
}
```

<details><summary>Full program</summary>

```c title="prim_heap.c"
/* prim_heap.c: Prim with adjacency lists and a binary min-heap with lazy deletion. */
#include <stdbool.h>
#include <stdio.h>

#define MAXV 100
#define MAXE 1000            /* directed edges; an undirected edge is stored twice */
#define INF 1000000

/* adjacency lists in arrays: the edges out of u are first[u], then next_edge[e] until -1 */
int first[MAXV], next_edge[MAXE], to[MAXE], wt[MAXE], nedges;
int key[MAXV], parent[MAXV];
bool intree[MAXV];

void add_edge(int u, int v, int w)
{
    to[nedges] = v;
    wt[nedges] = w;
    next_edge[nedges] = first[u];
    first[u] = nedges++;
}

/* a binary min-heap of (key, vertex) entries, ordered by key */
struct entry { int d, v; };
struct entry heap[MAXE + 1];  /* at most one entry per lowered key, plus the start */
int hsize, pushes, stale;

void push(int d, int v)
{
    int i = hsize++;
    while (i > 0 && heap[(i - 1) / 2].d > d) {     /* sift up */
        heap[i] = heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    heap[i] = (struct entry){ d, v };
    pushes++;
}

struct entry pop(void)
{
    struct entry top = heap[0], last = heap[--hsize];
    int i = 0;
    for (;;) {                                     /* sift down */
        int c = 2 * i + 1;
        if (c >= hsize)
            break;
        if (c + 1 < hsize && heap[c + 1].d < heap[c].d)
            c++;
        if (heap[c].d >= last.d)
            break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = last;
    return top;
}

void prim(int n, int s)
{
    for (int v = 0; v < n; v++) {
        key[v] = INF;
        parent[v] = -1;
    }
    key[s] = 0;
    push(0, s);
    while (hsize > 0) {
        struct entry top = pop();
        int u = top.v;
        if (intree[u]) {             /* stale: u already joined by a cheaper edge */
            stale++;
            continue;
        }
        intree[u] = true;
        for (int e = first[u]; e != -1; e = next_edge[e])
            if (!intree[to[e]] && wt[e] < key[to[e]]) {
                key[to[e]] = wt[e];
                parent[to[e]] = u;
                push(wt[e], to[e]);  /* the old entry for to[e] stays in the heap */
            }
    }
}

int main(void)
{
    int edges[][3] = { {0, 1, 7}, {0, 2, 9}, {0, 5, 14}, {1, 2, 10}, {1, 3, 15},
                       {2, 3, 11}, {2, 5, 2}, {3, 4, 6}, {4, 5, 9} };
    int n = 6, m = sizeof edges / sizeof edges[0];
    for (int v = 0; v < n; v++)
        first[v] = -1;
    for (int i = 0; i < m; i++) {
        add_edge(edges[i][0], edges[i][1], edges[i][2]);
        add_edge(edges[i][1], edges[i][0], edges[i][2]);
    }
    prim(n, 0);
    int total = 0;
    for (int v = 1; v < n; v++) {
        printf("edge %d-%d, weight %2d\n", parent[v], v, key[v]);
        total += key[v];
    }
    printf("total weight %d\n", total);
    printf("%d entries pushed, %d stale entries skipped\n", pushes, stale);
    return 0;
}
```

</details>

```text id="prim-heap-out"
edge 0-1, weight  7
edge 0-2, weight  9
edge 4-3, weight  6
edge 5-4, weight  9
edge 2-5, weight  2
total weight 33
9 entries pushed, 3 stale entries skipped
```

The heap version finds the same tree. It pushes 9 entries, one for the start and one for each of the 8 dropped keys. Three of them are stale: vertex 3 was pushed with the keys 15, 11 and 6 and joined with 6, and vertex 5 was pushed with 14 and joined with 2. Strux animates only the array version.

**The running time.** Every dropped key pushes one entry, and each edge can lower a key at most once, when the first of its two ends joins the tree, so there are at most $E + 1$ pushes. Each push and pop costs $O(\log E)$, which is $O(\log V)$ because $E \le V^2$. Reading every adjacency list once adds $O(V + E)$, so the total is

$$
O\bigl((V + E)\log V\bigr) = O(E \log V)
$$

for a connected graph, where $V - 1 \le E$. The extra space is $O(V + E)$.

> [!DEEPER] Going deeper
>
> - **Decrease-key and Fibonacci heaps.** A heap that holds each vertex once, with an index from vertex to heap position, keeps the heap at $V$ entries and gives the same $O(E \log V)$ bound. A Fibonacci heap makes decrease-key cost $O(1)$ amortized and brings Prim's algorithm down to $O(E + V\log V)$, which is better in theory when $E$ is much larger than $V$, although binary heaps are usually faster in practice.
> - **History.** Vojtěch Jarník described this algorithm in 1930, Robert Prim rediscovered it in 1957, and Dijkstra again in 1959. Some books call it the Jarník-Prim algorithm.

<Quiz id="q2" />

## Kruskal's algorithm {#kruskal}

Kruskal's algorithm makes the greedy choice over the whole graph at once. It sorts the edges by weight and looks at them from the lightest up. An edge whose ends are in different pieces of the forest built so far is taken; an edge whose ends are already connected is skipped, because it would close a cycle. The algorithm stops when it has taken $V - 1$ edges.

Figure 4 runs it on five vertices and eight edges. The lightest edges 0-1 of weight 1 and 1-2 of weight 2 are taken. The edge 0-2 of weight 3 is skipped, because 0 and 2 are already joined through 1. Then 2-3 of weight 4 is taken, 1-3 of weight 5 is skipped, and 3-4 of weight 6 is taken. That makes 4 edges, so the tree is complete and the edges of weight 7 and 9 are never looked at. The tree weighs $1 + 2 + 4 + 6 = 13$.

![Left: five vertices and eight weighted edges, 0-1 1, 1-2 2, 0-2 3, 2-3 4, 1-3 5, 3-4 6, 2-4 7 and 0-4 9. The edges 0-1, 1-2, 2-3 and 3-4 are thick, and 0-2 and 1-3 are dashed. Right: a table of the edges in order of weight with the action for each: 0-1 take, 1-2 take, 0-2 skip, 2-3 take, 1-3 skip, 3-4 take, 2-4 unused, 0-4 unused.](figures/kruskal-five.svg)

*Figure 4. Kruskal's algorithm on five vertices. Dashed edges were skipped because they would close a cycle; the last two edges are never looked at.*

<StruxReplay input="verify/strux/kruskal-cycles.json" label="Watch Kruskal on these five vertices in Strux" />

**Why it is correct.** Suppose the algorithm takes the edge $e = (u, v)$. Let $S$ be the piece of the current forest that contains $u$. No taken edge crosses the cut $(S, V - S)$, since $S$ is a whole piece, and $e$ crosses it, since $v$ lies in another piece. Every edge lighter than $e$ was looked at earlier and is now either in the forest or inside one piece, so none of them crosses the cut. So $e$ is a lightest crossing edge, and the cut property says that taking it is safe. Every skipped edge is at least as heavy as every other edge on the cycle it would close, the situation of the cycle property.

**Which piece is a vertex in?** That question is exactly what [union-find](/union-find) answers: `find(u)` returns the root of the tree that holds $u$, and two vertices are connected if and only if their roots are equal. Taking an edge joins two pieces with one union. The program below uses union by rank and path compression, and `qsort` with a comparison function that orders edges by weight, breaking ties by their ends so that the output does not depend on the sorting algorithm. Its `unite` receives the two roots that the finds have just returned, so unlike the `unite` of [the union-find chapter](/union-find#union-by-rank) it does not call `find` again.

```c id="kruskal"
int kruskal(struct edge e[], int m, int n)
{
    int total = 0, taken = 0;
    qsort(e, m, sizeof e[0], by_weight);
    for (int v = 0; v < n; v++) {
        parent[v] = v;
        rank[v] = 0;
    }
    for (int i = 0; i < m && taken < n - 1; i++) {
        int a = find(e[i].u), b = find(e[i].v);
        printf("  %s %d-%d (%d)\n", a == b ? "skip" : "take", e[i].u, e[i].v, e[i].w);
        if (a == b)                 /* the ends are already joined: a cycle */
            continue;
        unite(a, b);
        total += e[i].w;
        taken++;
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="kruskal.c"
/* kruskal.c: Kruskal with qsort and union-find (union by rank, path compression). */
#include <stdio.h>
#include <stdlib.h>

#define MAXV 10

struct edge { int u, v, w; };       /* an undirected edge between u and v costing w */
int parent[MAXV], rank[MAXV];       /* the union-find forest */

int find(int x)                     /* the root of x's tree; compresses the path */
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);
    return parent[x];
}

void unite(int a, int b)            /* joins two roots: union by rank */
{
    if (rank[a] < rank[b])
        parent[a] = b;
    else {
        parent[b] = a;
        if (rank[a] == rank[b])
            rank[a]++;
    }
}

int by_weight(const void *pa, const void *pb)   /* lighter first; ties by the ends */
{
    const struct edge *a = pa, *b = pb;
    if (a->w != b->w)
        return a->w < b->w ? -1 : 1;
    if (a->u != b->u)
        return a->u < b->u ? -1 : 1;
    return (a->v > b->v) - (a->v < b->v);
}

/* Returns the weight of a minimum spanning forest and prints every edge it looks at. */
int kruskal(struct edge e[], int m, int n)
{
    int total = 0, taken = 0;
    qsort(e, m, sizeof e[0], by_weight);
    for (int v = 0; v < n; v++) {
        parent[v] = v;
        rank[v] = 0;
    }
    for (int i = 0; i < m && taken < n - 1; i++) {
        int a = find(e[i].u), b = find(e[i].v);
        printf("  %s %d-%d (%d)\n", a == b ? "skip" : "take", e[i].u, e[i].v, e[i].w);
        if (a == b)                 /* the ends are already joined: a cycle */
            continue;
        unite(a, b);
        total += e[i].w;
        taken++;
    }
    return total;
}

int main(void)
{
    struct edge five[] = { {2, 3, 4}, {0, 4, 9}, {1, 2, 2}, {3, 4, 6},
                           {0, 1, 1}, {2, 4, 7}, {0, 2, 3}, {1, 3, 5} };
    struct edge city[] = { {0, 1, 7}, {0, 2, 9}, {0, 5, 14}, {1, 2, 10}, {1, 3, 15},
                           {2, 3, 11}, {2, 5, 2}, {3, 4, 6}, {4, 5, 9} };
    printf("five vertices:\n");
    printf("  total weight %d\n", kruskal(five, 8, 5));
    printf("six cities:\n");
    printf("  total weight %d\n", kruskal(city, 9, 6));
    return 0;
}
```

</details>

```text id="kruskal-out"
five vertices:
  take 0-1 (1)
  take 1-2 (2)
  skip 0-2 (3)
  take 2-3 (4)
  skip 1-3 (5)
  take 3-4 (6)
  total weight 13
six cities:
  take 2-5 (2)
  take 3-4 (6)
  take 0-1 (7)
  take 0-2 (9)
  take 4-5 (9)
  total weight 33
```

On the six cities, Kruskal's algorithm takes the five lightest edges in a row and never skips one. It reaches the same tree of weight 33 as Prim's algorithm, by a different route: Prim's tree grows outwards from vertex 0, while Kruskal's forest starts as the two separate pieces 2-5 and 3-4 and joins them only at the last edge.

<StruxReplay input="verify/strux/kruskal-city.json" label="Watch Kruskal on the six cities in Strux" />

Strux's version sorts the edges with insertion sort and finds roots by following parents without union by rank or path compression. It takes the same edges, since only the order of the edges decides which ones are taken.

**The running time.** Sorting takes $O(E \log E)$ time. The loop makes at most $2E$ finds and $V - 1$ unions, which cost $O(E\,\alpha(V))$ in total with union by rank and path compression, where $\alpha$ is the [inverse Ackermann function](/union-find#inverse-ackermann), at most 4 for any graph that fits in a computer. Sorting dominates, and since $E \le V^2$ gives $\log E \le 2 \log V$, Kruskal's algorithm runs in

$$
O(E \log E) = O(E \log V)
$$

time with $O(V + E)$ extra space. If the edges arrive already sorted, or the weights are small integers that [counting sort](/sorting-lower-bound-and-linear-sorts) can order in linear time, the rest costs only $O(E\,\alpha(V))$.

<Quiz id="q3" />

## Prim or Kruskal? {#choosing}

Both algorithms find a minimum spanning tree, so the choice depends on the graph and on how it is stored.

| Situation | Good choice | Time |
|:--|:--|:--|
| dense graph, adjacency matrix | Prim with an array | $\Theta(V^2)$ |
| sparse graph, adjacency lists | Prim with a heap | $O(E \log V)$ |
| edge list, or edges already sorted | Kruskal | $O(E \log V)$ |
| graph not connected | Kruskal | $O(E \log V)$ |

For a dense graph the array version of Prim wins. A complete graph on 1000 vertices has $E = 1000 \cdot 999 / 2 = 499{,}500$ edges. Prim's array version makes about $V^2 = 1{,}000{,}000$ key tests, while Kruskal's sort alone needs about $E \log_2 E \approx 499{,}500 \cdot 19 \approx 9.5$ million comparisons. For a sparse graph the two $O(E \log V)$ bounds are the same, and Kruskal is often simpler to write when the input is a list of edges. Kruskal also handles a disconnected graph without change, producing a minimum spanning forest, and it can stop early to form clusters, as the [applications](#applications) show.

> [!DEEPER] Going deeper
>
> - **Borůvka's algorithm**, the oldest of the three (1926, for an electricity network in Moravia), works in phases: every piece of the forest picks its cheapest outgoing edge, and all of them are added at once. Each phase at least halves the number of pieces, so there are at most $\log_2 V$ phases of $O(E)$ work each. Because the pieces choose independently, it suits parallel computers. With equal weights it needs a tie-breaking rule, or two pieces may pick two edges that close a cycle.
> - **Reverse-delete** is the cycle property turned into an algorithm: go through the edges from the heaviest down and delete each one whose removal keeps the graph connected.
> - **Faster bounds.** A randomized algorithm by Karger, Klein and Tarjan finds an MST in expected linear time. Whether a deterministic linear-time algorithm exists is still an open question.

> [!STRUX] Practice in Strux
> - [Prim against Kruskal](strux:compare/prim,kruskal) runs both side by side; type the six-city roads into both and watch one tree grow from a single vertex while the other joins separate pieces.
> - [Union-find against Kruskal](strux:compare/union-find,kruskal) shows the forest that Kruskal's skip test relies on; type the five-vertex edges into Kruskal and the matching unions into union-find.

<Quiz id="q4" />

## When is the minimum spanning tree unique? {#uniqueness}

The minimum weight is always unique, but the tree need not be. In the extreme case where every edge has the same weight, every spanning tree is a minimum spanning tree. A square with one diagonal, all five edges of weight 5, has 8 spanning trees, all of weight 15.

> [!THEOREM] Distinct weights give a unique MST
>
> If all edge weights are different, the graph has exactly one minimum spanning tree.

The six-city graph shows that the converse is false. Two of its edges weigh 9, yet its minimum spanning tree is unique: every edge outside the tree is strictly heavier than every edge on the tree path between its ends, so the cycle property excludes all of them. That test is exact: an MST $T$ is the only one if and only if every edge outside $T$ is strictly heavier than all the edges on the path in $T$ between its ends.

Ties also explain why two correct programs can print different trees for the same graph. With equal weights, the order in which the edges are sorted, or the tie rule of Prim's minimum search, decides which of the equally light trees appears. Both answers are right, and a test that compares trees edge by edge should compare their weights instead.

> [!DEEPER] Going deeper
>
> - **Proof of the theorem.** Suppose $T_1$ and $T_2$ are different minimum spanning trees, and let $e$ be the lightest edge that lies in one of them but not the other, say in $T_1$. Adding $e$ to $T_2$ closes a cycle. That cycle cannot lie entirely inside $T_1$, which has no cycles, so it contains an edge $f$ of $T_2$ that is not in $T_1$. Since $e$ was the lightest edge in only one tree and the weights are distinct, $w(f) > w(e)$, and $T_2 + e - f$ is a spanning tree lighter than $T_2$, a contradiction.
> - **All minimum spanning trees share the same weights.** Even with ties, any two minimum spanning trees contain the same multiset of edge weights. In particular, the largest edge weight is the same in all of them.
> - **Breaking ties.** Comparing edges by (weight, smaller end, larger end), as the Kruskal program does, makes all weights effectively distinct. The tree is then unique for that order, and it is a minimum spanning tree for the original weights.

<Quiz id="q5" />

## Negative weights, maximum trees and bottlenecks {#properties}

Interviewers like to check whether a candidate has understood what the algorithms actually depend on. Both of them only ever compare edge weights with each other. Several facts follow from this.

- **Negative weights are fine.** Neither algorithm adds weights along a path, so a negative edge is just a very light edge. This differs from [shortest paths](/shortest-paths#negative-edges), where Dijkstra's algorithm fails on negative edges.
- **Adding a constant changes nothing.** Every spanning tree has $V - 1$ edges, so adding $c$ to every weight adds $(V - 1)c$ to every tree, and the same trees stay minimum. Adding 10 to every road of the six cities raises every spanning tree by 50 and the MST weight to 83. For shortest paths, the same shift changes the answer, because paths have different numbers of edges.
- **Any increasing transformation changes nothing either.** Squaring positive weights, or taking their logarithms, keeps the order of the edges, so the algorithms take the same edges. A tree that minimises the product of positive weights is therefore an ordinary MST.
- **Maximum spanning tree.** Sorting from the heaviest edge down, or negating every weight, gives a spanning tree of the largest weight.
- **The bottleneck property.** For any two vertices, the path between them in a minimum spanning tree has the smallest possible largest edge among all paths between them. In the six cities, the tree path from 0 to 3 is 0, 2, 5, 4, 3 with largest edge 9, and every route from 0 to 3 uses an edge of weight at least 9. This is why union-find over the sorted edges solves "minimise the worst step" problems such as finding a route across a grid of heights where the effort of a route is its largest single climb.

> [!DEEPER] Going deeper
>
> - **Directed graphs.** The MST problem is defined for undirected graphs. Its directed version, the cheapest set of edges that reaches every vertex from a root, is the **minimum spanning arborescence**. The cut property fails there, and neither Prim nor Kruskal works; the Chu-Liu/Edmonds algorithm solves it in $O(VE)$ time.
> - **Second-best MST.** For every edge $(u, v)$ outside the tree, add it and remove the largest edge on the tree path from $u$ to $v$. The cheapest of these trees is a second-best spanning tree. The largest edge on every tree path can be precomputed in $O(V^2)$ time with one search from each vertex, so the whole method takes $O(V^2)$ time after the MST.

<Quiz id="q6" />

## Applications: networks and clustering {#applications}

**Network design.** Cables, pipes, roads and circuit wiring that must connect a set of sites at the least total cost are the textbook use, and Borůvka's electricity network was the first. The model assumes that any connected network is acceptable. Real networks often add redundancy, so that one broken cable does not split the network, and then the problem becomes harder.

**Clustering.** Kruskal's algorithm merges the closest pieces first. Stopping it early, when $k$ pieces remain, splits the vertices into $k$ clusters. This is **single-linkage clustering**, and it maximises the **spacing**, the smallest distance between two points in different clusters. On the five vertices of Figure 4, stopping at two clusters means taking only $5 - 2 = 3$ edges, 0-1, 1-2 and 2-3. The clusters are $\{0, 1, 2, 3\}$ and $\{4\}$, and the spacing is 6, the weight of the next edge Kruskal would take. Equivalently, compute the full tree and delete its $k - 1$ heaviest edges.

**Approximation.** For the travelling salesman problem with distances that satisfy the triangle inequality, which is NP-hard, a walk around a minimum spanning tree gives a tour at most twice as long as the best one. The [P versus NP chapter](/p-np-and-intractability#approximation) explains why such approximations matter.

<Quiz id="q7" />

## More worked examples {#examples}

The question asked most often, which algorithm to use for a dense graph, has been answered in [Prim or Kruskal?](#choosing): the array version of Prim. The examples below show where each algorithm fits.

**Connecting points on a grid.** Given points on a grid, connect all of them at the least total cost, where joining two points costs their Manhattan distance $|x_1 - x_2| + |y_1 - y_2|$. For the points (0, 0), (2, 2), (3, 10), (5, 2) and (7, 0) the answer is 20.

> [!SOLUTION] Show solution
>
> 1. Every pair of points can be joined, so the graph is complete, with $E = n(n - 1)/2$ edges.
> 2. Use the array version of Prim's algorithm and compute each distance when it is needed instead of storing a matrix. That takes $\Theta(n^2)$ time and $\Theta(n)$ extra space.
> 3. On the five points, Prim's algorithm from (0, 0) first takes (2, 2) at cost 4. From there it takes (5, 2) at cost 3 and then (7, 0) at cost 4. Last comes (3, 10) at cost 9, joined from (2, 2). The total is $4 + 3 + 4 + 9 = 20$.
> 4. Kruskal also works, but it must first build and sort all $n(n - 1)/2$ edges, which takes $O(n^2 \log n)$ time and $\Theta(n^2)$ space. This is the standard case where Prim's array version is the better choice.

**Connecting cities at the least cost.** Given $n$ cities and a list of possible connections with costs, return the least cost that connects all cities, or $-1$ if they cannot all be connected.

> [!SOLUTION] Show solution
>
> 1. The input is an edge list, so run Kruskal's algorithm with union-find.
> 2. Count the edges taken. If the count reaches $n - 1$, return the total; otherwise the graph is not connected, so return $-1$.
> 3. The time is $O(E \log E)$ for the sort.

**Supplying water to a village.** Each house can either dig its own well at a given cost or be connected by pipe to another house that has water. Find the least total cost that supplies every house.

> [!SOLUTION] Show solution
>
> 1. Add a virtual vertex, the water source, and join it to every house by an edge whose weight is the cost of that house's well.
> 2. A house gets water exactly when it is connected to the source, so the answer is the weight of a minimum spanning tree of the enlarged graph.
> 3. Run Kruskal's algorithm on the pipes plus the well edges. The trick of adding one vertex turns a choice between two kinds of cost into a plain MST problem.

**Critical and pseudo-critical edges.** An edge is critical if deleting it raises the MST weight (or disconnects the graph), and pseudo-critical if it lies in some MST but not in all of them. Find both sets.

> [!SOLUTION] Show solution
>
> 1. Compute the MST weight $W$ with Kruskal's algorithm.
> 2. For each edge $e$, run Kruskal without $e$. If the result is heavier than $W$ or does not connect the graph, $e$ is critical.
> 3. Otherwise, run Kruskal with $e$ forced in first. If the result is still $W$, then $e$ lies in some MST but not in all of them, so it is pseudo-critical.
> 4. That is $O(E)$ runs of $O(E\,\alpha(V))$ each after one sort, fast enough for the problem's limits. The tie analysis of the [uniqueness section](#uniqueness) explains the result: only edges that tie for the heaviest place on some cycle can be pseudo-critical.

<Quiz id="q8" />

> [!NOTE] Practice
> - [When every city has heard](/weighted-graphs-problems-1#lc743); [The route with the smallest effort](/weighted-graphs-problems-1#lc1631)
> - [Cheapest trip, at most k stops](/weighted-graphs-problems-2#lc787); [Cheapest wiring of all the points](/weighted-graphs-problems-2#lc1584)
> - [Water trapped on a 2D height map](/weighted-graphs-problems-3#lc407)
> - Harder: the [Round 2 chapters](/weighted-graphs-problems-4) of this pattern.

Prim's algorithm keeps returning in this series as the model greedy algorithm: it makes the locally cheapest choice, never undoes it, and the cut property guarantees that the result is optimal. [Greedy algorithms](/greedy-algorithms) asks when that kind of reasoning works for other problems, such as scheduling and data compression, and shows a simple [coin problem](/greedy-algorithms#coin-change) where it fails.
