---
title: "Shortest Paths: Dijkstra, Bellman-Ford and Floyd-Warshall"
slug: "shortest-paths"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to find the cheapest route in a weighted graph: relaxation, Dijkstra's algorithm with an array and with a heap, Bellman-Ford and negative cycles, one pass over a DAG, and Floyd-Warshall for every pair of vertices."
tags: [data-structures, algorithms, graphs, shortest-paths, dijkstra, bellman-ford, floyd-warshall]
series: "dsa"
series_order: 43
teaches: [single-source-shortest-paths, relaxation, dijkstra-array, dijkstra-with-heap, negative-edges-and-bellman-ford, negative-cycle-detection, dag-shortest-paths, floyd-warshall, path-reconstruction, zero-one-bfs]
mentions: [bfs, bfs-unweighted-shortest-paths, binary-heap, priority-queue-adt, decrease-increase-key, dag, topological-sort-dfs, kahn-algorithm, adjacency-matrix, adjacency-list, edge-list, weighted-graphs, optimal-substructure, greedy-choice-property, minimum-spanning-tree, prim, deque-adt]
prerequisites: [introduction-to-graphs, graph-traversal, heaps-priority-queues-and-heapsort, topological-sort-and-scc]
merged_from: []
---

A map application that suggests the fastest route, a router that forwards a packet towards its destination and a game character that walks around walls all solve the same problem: in a graph whose edges carry costs, find the cheapest way from one vertex to another. When every edge costs the same, breadth-first search already does this. This chapter handles edges with different costs, including negative ones.

Four algorithms cover the problem. Dijkstra's algorithm is the fastest when no cost is negative. Bellman-Ford accepts negative costs and detects the one situation in which shortest paths do not exist. A directed acyclic graph needs only a single pass in topological order. Floyd-Warshall finds the distances between every pair of vertices at once. All four are built from one operation, relaxation, and all four record the paths in the same way.

**Prerequisites:** [Graphs](/introduction-to-graphs) for adjacency matrices and lists, [Graph traversal](/graph-traversal) for BFS, [Heaps](/heaps-priority-queues-and-heapsort) for the priority queue, and [Topological sort](/topological-sort-and-scc) for the section on DAGs.

## The shortest-path problem {#problem}

Take a directed graph with vertices $0, 1, \dots, V-1$ and a weight $w(u,v)$ on every edge. An undirected edge counts as two directed edges with the same weight. The weight of a path is the sum of the weights of its edges, and the **shortest-path distance** $\delta(s,v)$ is the smallest weight of any path from $s$ to $v$. If there is no path, $\delta(s,v) = \infty$. Shortest means lightest here: a path with five cheap edges can beat a path with one expensive edge.

The problem comes in three sizes.

- **Single pair:** the cheapest path from $s$ to one target $t$.
- **Single source:** the distances from $s$ to every vertex, the main subject of this chapter.
- **All pairs:** the distances between every pair of vertices.

No algorithm is known that solves the single-pair problem faster in the worst case than the single-source problem, so in practice a single-source algorithm runs from $s$ and stops as soon as $t$ is finished.

**Negative weights and negative cycles.** Negative weights make sense in some models, for example an exchange that gains money or a downhill stretch that recharges an electric car's battery. A **negative cycle**, a cycle whose weights add up to less than 0, is a different matter. Going round it once more always gives a cheaper walk, so a vertex that can be reached through it has no shortest path at all. An algorithm that allows negative weights must therefore detect negative cycles.

Two facts are used throughout.

- **Subpaths of shortest paths are shortest paths.** If a shortest path from $s$ to $v$ passes through $u$, its part from $s$ to $u$ is a shortest path to $u$. Otherwise a cheaper path to $u$ could replace that part and make the whole path cheaper. This is the optimal substructure that both greedy algorithms and dynamic programming rely on.
- **Without negative cycles, some shortest path is simple.** A cycle on a path then weighs at least 0, and cutting it out does not make the path dearer. A simple path visits no vertex twice, so it has at most $V-1$ edges.

Together they mean that the shortest paths from $s$ fit in a tree. Each vertex records its **parent**, the vertex just before it on a shortest path, and the parent links form the **shortest-path tree**. Figure 1 shows one.

## Relaxation {#relaxation}

Every algorithm in this chapter keeps two arrays. `dist[v]` is the weight of the best path from $s$ to $v$ found so far, and `parent[v]` is the vertex before $v$ on that path. At the start, `dist[s]` is 0, every other label is INF, a number larger than the weight of any real path, and every parent is $-1$.

**Relaxing** the edge $(u,v)$ of weight $w$ asks whether going through $u$ gives a cheaper way to $v$:

$$
\begin{aligned}
&\text{if } \mathit{dist}[u] + w < \mathit{dist}[v]:\\
&\quad \mathit{dist}[v] \leftarrow \mathit{dist}[u] + w,\\
&\quad \mathit{parent}[v] \leftarrow u.
\end{aligned}
$$

If `dist[u]` is 5, the edge costs 3 and `dist[v]` is 10, relaxing the edge lowers `dist[v]` to 8 and makes $u$ the parent of $v$. If `dist[v]` were 7, nothing would change.

Three properties of relaxation make every algorithm below correct.

1. **Labels are upper bounds.** A finite `dist[v]` is always the weight of a real path from $s$ to $v$, so $\mathit{dist}[v] \ge \delta(s,v)$ at all times. Labels only go down, and once a label equals $\delta(s,v)$ it never changes again.
2. **Path relaxation.** If $s = v_0, v_1, \dots, v_k$ is a shortest path and its edges are relaxed in this order, with any other relaxations mixed in, then afterwards $\mathit{dist}[v_k] = \delta(s,v_k)$. By induction on $i$: once $v_{i-1}$ has its true distance, relaxing the edge into $v_i$ gives $\mathit{dist}[v_i] \le \delta(s,v_{i-1}) + w(v_{i-1},v_i) = \delta(s,v_i)$.
3. **No path, no change.** A vertex that cannot be reached from $s$ keeps INF.

The algorithms differ only in which edges they relax and in what order. Dijkstra relaxes each edge once, in an order chosen by the labels. Bellman-Ford relaxes all edges again and again until no label changes. The DAG algorithm relaxes the edges once each, in topological order.

When weights can be negative, code must test `dist[u] != INF` before adding a weight to it. INF plus a negative weight is smaller than INF, so without the test an unreachable vertex would seem to offer a real path.

### Unweighted graphs: BFS already solves it {#bfs}

When every edge has weight 1, $\delta(s,v)$ is the number of edges on the best path, and [breadth-first search](/graph-traversal) finds it. BFS takes vertices from a FIFO queue in order of their distance, so the first time it reaches a vertex is along a path with the fewest edges.

With unequal weights BFS fails, because the fewest edges need not give the smallest weight. If an edge $s \to t$ costs 10 and the path $s \to a \to t$ costs $1 + 1 = 2$, BFS reaches $t$ first along the direct edge and reports 10. Dijkstra's algorithm repairs this by taking vertices in order of their labels instead of the order in which they were discovered.

## Dijkstra's algorithm {#dijkstra}

Dijkstra's algorithm requires every weight to be at least 0. It splits the vertices into the settled ones, whose labels are final, and the rest. In each round it settles the unsettled vertex with the smallest label and relaxes every edge leaving it. Edsger Dijkstra published the algorithm in 1959.

Figure 1 shows the example used in this section: six cities joined by nine roads, with the start at city 0.

![An undirected graph with six vertices. The edges and weights are 0-1 7, 0-2 9, 0-5 14, 1-2 10, 1-3 15, 2-3 11, 2-5 2, 3-4 6 and 4-5 9. The edges 0-1, 0-2, 2-3, 2-5 and 4-5 are drawn thick: they form the shortest-path tree from 0. A red box next to each vertex gives its distance from 0: vertex 0 has 0, vertex 1 has 7, vertex 2 has 9, vertex 3 has 20, vertex 4 has 20 and vertex 5 has 11.](figures/six-city.svg)

*Figure 1. The six-city graph. The thick edges form the shortest-path tree from vertex 0, and the red boxes give the distances.*

The trace below follows the array version of the algorithm, which finds the smallest label by scanning every vertex and breaks ties in favour of the lower index. Each row shows the labels after the vertex in the first column has been settled and its edges relaxed. A bold label was lowered in that row.

| Settled | 0 | 1 | 2 | 3 | 4 | 5 |
|:--|--:|--:|--:|--:|--:|--:|
| 0 | 0 | **7** | **9** | ∞ | ∞ | **14** |
| 1 | 0 | 7 | 9 | **22** | ∞ | 14 |
| 2 | 0 | 7 | 9 | **20** | ∞ | **11** |
| 5 | 0 | 7 | 9 | 20 | **20** | 11 |
| 3 | 0 | 7 | 9 | 20 | 20 | 11 |
| 4 | 0 | 7 | 9 | 20 | 20 | 11 |

When vertex 1 is settled, the route through it gives vertex 3 the label $7 + 15 = 22$. One round later vertex 2 offers $9 + 11 = 20$, which is cheaper, so the label of 3 drops to 20 and its parent changes from 1 to 2. Vertex 5 drops in the same round from 14, the direct road, to $9 + 2 = 11$. After four rounds, vertices 3 and 4 tie at 20; the scan settles 3 first because of its lower index, and either choice gives the same distances. In total 7 relaxations lower a label, and the final distances from 0 are 0, 7, 9, 20, 20 and 11.

The function below is the array version. The graph is an adjacency matrix in which 0 means that there is no edge.

```c id="dijkstra-array"
void dijkstra(int n, int s)
{
    bool done[MAXV] = { false };      /* done[v] once dist[v] is final */
    for (int v = 0; v < n; v++) {
        dist[v] = INF;
        parent[v] = -1;
    }
    dist[s] = 0;
    for (int k = 0; k < n; k++) {
        int u = -1;
        for (int i = 0; i < n; i++)       /* the closest unsettled vertex */
            if (!done[i] && (u == -1 || dist[i] < dist[u]))
                u = i;
        if (dist[u] == INF)               /* nothing else can be reached */
            break;
        done[u] = true;
        for (int v = 0; v < n; v++)       /* relax every edge out of u */
            if (adj[u][v] && !done[v] && dist[u] + adj[u][v] < dist[v]) {
                dist[v] = dist[u] + adj[u][v];
                parent[v] = u;
            }
    }
}
```

<details><summary>Full program</summary>

```c title="dijkstra_array.c"
/* dijkstra_array.c: Dijkstra with an adjacency matrix, O(V^2), on the six-city graph. */
#include <stdbool.h>
#include <stdio.h>

#define MAXV 10
#define INF 1000000          /* larger than any real path: "no path known yet" */

int adj[MAXV][MAXV];         /* adj[u][v] is the weight of the edge u-v; 0 means none */
int dist[MAXV];              /* the shortest distance from the start found so far */
int parent[MAXV];            /* the vertex before v on that path; -1 for none */

void dijkstra(int n, int s)
{
    bool done[MAXV] = { false };      /* done[v] once dist[v] is final */
    for (int v = 0; v < n; v++) {
        dist[v] = INF;
        parent[v] = -1;
    }
    dist[s] = 0;
    for (int k = 0; k < n; k++) {
        int u = -1;
        for (int i = 0; i < n; i++)       /* the closest unsettled vertex */
            if (!done[i] && (u == -1 || dist[i] < dist[u]))
                u = i;
        if (dist[u] == INF)               /* nothing else can be reached */
            break;
        done[u] = true;
        for (int v = 0; v < n; v++)       /* relax every edge out of u */
            if (adj[u][v] && !done[v] && dist[u] + adj[u][v] < dist[v]) {
                dist[v] = dist[u] + adj[u][v];
                parent[v] = u;
            }
    }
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
    dijkstra(6, 0);
    for (int v = 0; v < 6; v++)
        printf("vertex %d: dist %2d, parent %2d\n", v, dist[v], parent[v]);
    return 0;
}
```

</details>

```text id="dijkstra-array-out"
vertex 0: dist  0, parent -1
vertex 1: dist  7, parent  0
vertex 2: dist  9, parent  0
vertex 3: dist 20, parent  2
vertex 4: dist 20, parent  5
vertex 5: dist 11, parent  2
```

<StruxReplay input="verify/strux/dijkstra-city.json" label="Watch Dijkstra on the six cities in Strux" />

If every vertex can be reached, each of the $V$ rounds scans all $V$ labels for the minimum and then all $V$ entries of one matrix row, so the array version takes $\Theta(V^2)$ time however many edges there are. For the six cities that is 36 label tests and 36 edge tests. On a dense graph, where $E$ is close to $V^2$, no method can do better, because reading the edges alone takes that long. The test `!done[v]` in the last loop changes no result when the weights are non-negative, since a settled label cannot be improved; it only skips useless work.

### Why the greedy choice is safe {#dijkstra-proof}

Dijkstra's algorithm is greedy: it commits to the smallest label and never reconsiders. The theorem below says why that is safe.

> [!THEOREM] Settled labels are final
>
> If every edge weight is at least 0, then whenever Dijkstra's algorithm settles a vertex $u$, $\mathit{dist}[u] = \delta(s,u)$.

> [!PROOF]
>
> Suppose not, and let $u$ be the first vertex settled with $\mathit{dist}[u] > \delta(s,u)$. Then $\delta(s,u)$ is finite, so a shortest path $P$ from $s$ to $u$ exists. Let $y$ be the first vertex on $P$ that was not settled before $u$, and $x$ the vertex just before $y$. The vertex $x$ was settled with its true distance, and its edges were relaxed then, so $\mathit{dist}[y] \le \delta(s,x) + w(x,y) = \delta(s,y)$. The part of $P$ from $y$ to $u$ has weight at least 0, so
>
> $$
> \mathit{dist}[y] \le \delta(s,y) \le \delta(s,u) < \mathit{dist}[u].
> $$
>
> The algorithm chose $u$ because no unsettled label was smaller, yet $y$ was unsettled with a smaller label. This contradiction proves the theorem.

The only step that needs non-negative weights is $\delta(s,y) \le \delta(s,u)$: the rest of the path after $y$ cannot reduce the total. That step fails in the [negative-edge example](#negative-edges) below. For a single target $t$, the theorem also means the algorithm may stop the moment $t$ is settled.

<Quiz id="q1" />

## Dijkstra with a binary heap {#dijkstra-heap}

The array version spends $\Theta(V)$ per round searching for the smallest label. In a sparse graph, such as a road network in which each junction has a handful of roads, that search dominates. A [binary min-heap](/heaps-priority-queues-and-heapsort) returns the smallest label in $O(\log V)$ time instead, and adjacency lists let each round look only at the edges that exist.

The difficulty is that a label can drop while its vertex is waiting in the heap. A heap with a decrease-key operation could move the entry up, but it needs an index from each vertex to its position in the heap. The common simpler method is **lazy deletion**: every successful relaxation pushes a new entry (new distance, vertex) and leaves the old entry where it is. When an entry is popped whose distance is larger than the vertex's current label, it is stale and is skipped. The first entry popped for a vertex carries its final label, so each vertex is still processed once. The program stores the adjacency lists in arrays: `first[u]` is the first edge leaving $u$, `next_edge[e]` is the edge after $e$ in the same list (−1 ends the list), and edge $e$ leads to `to[e]` with weight `wt[e]`.

```c id="dijkstra-heap"
void dijkstra(int n, int s)
{
    for (int v = 0; v < n; v++) {
        dist[v] = INF;
        parent[v] = -1;
    }
    dist[s] = 0;
    push(0, s);
    while (hsize > 0) {
        struct entry top = pop();
        int u = top.v;
        if (top.d > dist[u]) {      /* stale: u was settled with a smaller distance */
            stale++;
            continue;
        }
        for (int e = first[u]; e != -1; e = next_edge[e]) {
            int v = to[e];
            if (dist[u] + wt[e] < dist[v]) {
                dist[v] = dist[u] + wt[e];
                parent[v] = u;
                push(dist[v], v);   /* the old entry for v stays in the heap */
            }
        }
    }
}
```

<details><summary>Full program</summary>

```c title="dijkstra_heap.c"
/* dijkstra_heap.c: Dijkstra with adjacency lists and a binary min-heap with lazy deletion. */
#include <stdio.h>

#define MAXV 100
#define MAXE 1000            /* directed edges; an undirected edge is stored twice */
#define INF 1000000

/* adjacency lists in arrays: the edges out of u are first[u], then next_edge[e] until -1 */
int first[MAXV], next_edge[MAXE], to[MAXE], wt[MAXE], nedges;
int dist[MAXV], parent[MAXV];

void add_edge(int u, int v, int w)
{
    to[nedges] = v;
    wt[nedges] = w;
    next_edge[nedges] = first[u];
    first[u] = nedges++;
}

/* a binary min-heap of (distance, vertex) entries, ordered by distance */
struct entry { int d, v; };
struct entry heap[MAXE + 1];  /* at most one entry per relaxation, plus the start */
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

void dijkstra(int n, int s)
{
    for (int v = 0; v < n; v++) {
        dist[v] = INF;
        parent[v] = -1;
    }
    dist[s] = 0;
    push(0, s);
    while (hsize > 0) {
        struct entry top = pop();
        int u = top.v;
        if (top.d > dist[u]) {      /* stale: u was settled with a smaller distance */
            stale++;
            continue;
        }
        for (int e = first[u]; e != -1; e = next_edge[e]) {
            int v = to[e];
            if (dist[u] + wt[e] < dist[v]) {
                dist[v] = dist[u] + wt[e];
                parent[v] = u;
                push(dist[v], v);   /* the old entry for v stays in the heap */
            }
        }
    }
}

void print_path(int v)              /* the path from the start to v */
{
    if (parent[v] != -1)
        print_path(parent[v]);
    printf(" %d", v);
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
    dijkstra(n, 0);
    for (int v = 0; v < n; v++) {
        printf("vertex %d: dist %2d, path", v, dist[v]);
        print_path(v);
        printf("\n");
    }
    printf("%d entries pushed, %d stale entries skipped\n", pushes, stale);
    return 0;
}
```

</details>

```text id="dijkstra-heap-out"
vertex 0: dist  0, path 0
vertex 1: dist  7, path 0 1
vertex 2: dist  9, path 0 2
vertex 3: dist 20, path 0 2 3
vertex 4: dist 20, path 0 2 5 4
vertex 5: dist 11, path 0 2 5
8 entries pushed, 2 stale entries skipped
```

The heap version finds the same distances. It pushes 8 entries, one for the start and one for each of the 7 relaxations, and 2 of them turn out stale: the entry (14, 5) was overtaken by (11, 5), and (22, 3) by (20, 3). Strux animates only the array version; this program is the one to use on large sparse graphs.

**The running time.** Each relaxation pushes at most one entry, so the heap never holds more than $E + 1$ entries, counting an undirected edge as two directed edges. A push or a pop therefore costs $O(\log E)$, and since $E \le V^2$, $\log E \le 2\log V$, which makes $O(\log E)$ the same as $O(\log V)$. With at most $E + 1$ pushes and pops and every adjacency list read once, the total is

$$
O\bigl((V + E)\log V\bigr)
$$

time, with $O(V + E)$ extra space for the heap and the arrays. With $V = 1000$ and $E = 3000$, the array version makes about $V^2 = 1{,}000{,}000$ label tests, while the heap version takes on the order of $(V + E)\log_2 V \approx 4000 \cdot 10 = 40{,}000$ steps. On a dense graph with $E$ near $V^2$ the heap version costs $O(V^2 \log V)$ and loses to the array. Use the array for dense graphs and the heap for sparse ones.

> [!DEEPER] Going deeper
>
> - **Decrease-key heaps.** A heap that stores each vertex once, with an index from vertex to heap position, supports decrease-key in $O(\log V)$ and keeps the heap at $V$ entries. The bound stays $O((V + E)\log V)$, and the bookkeeping is more code, which is why lazy deletion is the usual interview answer.
> - **Fibonacci heaps** make decrease-key cost $O(1)$ amortized, which gives Dijkstra $O(E + V\log V)$. That is the best bound any version of Dijkstra's algorithm can reach, because it settles the vertices in sorted order of distance, but the constant factors are large, and binary heaps are faster on real inputs of ordinary size.
> - **A-star search** is Dijkstra for a single target with a heuristic: the heap is ordered by $\mathit{dist}[v] + h(v)$, where $h(v)$ is a lower bound on the remaining distance that never drops by more than an edge's weight along that edge, $h(u) \le w(u,v) + h(v)$, as the straight-line distance on a map does. With a good $h$ it settles far fewer vertices before reaching the target.

<Quiz id="q2" />

## Why negative edges break Dijkstra {#negative-edges}

Figure 2, left, has one negative edge. Dijkstra from 0 gives vertex 1 the label 2 and vertex 2 the label 3. It settles vertex 1 first, because $2 < 3$, and declares its distance final. Then it settles vertex 2 and meets the edge $2 \to 1$ of weight $-2$, which offers $3 + (-2) = 1$, but vertex 1 is already settled. The array version skips the edge and reports 2, while the true distance is 1. The proof breaks exactly at $\delta(s,y) \le \delta(s,u)$: the path to vertex 1 continues past the unsettled vertex 2 and becomes cheaper.

A tempting fix is to add a constant to every weight so that none is negative. It changes the answer, because a path with $k$ edges grows by $k$ times the constant, so paths with many edges are penalised more. Figure 2, right, adds 2 to every weight: the direct edge now costs 4 and the path through vertex 2 costs 5, so the shortest path itself has changed.

![Two small directed graphs side by side, each with vertices 0, 1 and 2 and edges 0 to 1, 0 to 2 and 2 to 1. Left, the weights as given: 2, 3 and -2. Dijkstra settles vertex 1 at 2, but the path 0, 2, 1 costs 1. Right, every weight plus 2: 4, 5 and 0. Now the direct edge costs 4 and the path 0, 2, 1 costs 5, so the shortest path is a different one.](figures/negative-edge.svg)

*Figure 2. Left: Dijkstra settles vertex 1 too early. Right: adding the same constant to every edge changes which path is shortest.*

> [!DEEPER] Going deeper
>
> - Dijkstra without a settled test, such as the heap program above, lowers the label of vertex 1 again and pushes it a second time, and on this small graph it ends with the right distance. In general such a repaired version may process vertices many times, exponentially many on some graphs, so it loses Dijkstra's time bound. With negative edges, use Bellman-Ford.
> - Adding a different amount to each edge does work when the amount depends on the two ends in the right way. Johnson's algorithm runs Bellman-Ford once to find a potential $h(v)$ for every vertex and replaces each weight $w(u,v)$ by $w(u,v) + h(u) - h(v)$, which is never negative. Every path from $s$ to $t$ changes by the same amount $h(s) - h(t)$, so shortest paths stay shortest, and Dijkstra can then run from every vertex.

<Quiz id="q3" />

## Bellman-Ford {#bellman-ford}

Bellman-Ford makes no greedy choice. It relaxes every edge, in some fixed order, and then repeats the whole pass, called a round. By the path-relaxation property, after the first round every vertex whose shortest path has one edge has its true distance, after the second round every vertex whose shortest path has two edges, and so on, whatever the order of the edges within a round. A shortest path has at most $V - 1$ edges, so $V - 1$ rounds are always enough. Each round relaxes all $E$ edges, so the algorithm takes $O(VE)$ time.

Figure 3 is a standard example with five vertices, ten edges and three negative weights. The edges are relaxed in the order 0→1, 0→3, 1→2, 1→3, 1→4, 2→1, 3→2, 3→4, 4→2, 4→0.

![A directed graph with five vertices and ten edges: 0 to 1 weight 6, 0 to 3 weight 7, 1 to 2 weight 5, 1 to 3 weight 8, 1 to 4 weight -4, 2 to 1 weight -2, 3 to 2 weight -3, 3 to 4 weight 9, 4 to 2 weight 7 and 4 to 0 weight 2. The shortest-path tree from 0 is drawn thick: 0 to 3, 3 to 2, 2 to 1 and 1 to 4. The red boxes give the distances 0, 2, 4, 7 and -2 for vertices 0 to 4.](figures/bellman-ford.svg)

*Figure 3. A graph with negative edges. The thick edges form the shortest-path tree from vertex 0.*

| Round | Labels lowered | Labels after the round |
|:--|:--|:--|
| 1 | 1 to 6, 3 to 7, 2 to 11, 4 to 2, 2 to 4 | 0, 6, 4, 7, 2 |
| 2 | 1 to 2 | 0, 2, 4, 7, 2 |
| 3 | 4 to −2 | 0, 2, 4, 7, −2 |
| 4 | none | 0, 2, 4, 7, −2 |

In round 1, vertex 2 is lowered twice: first through vertex 1 to $6 + 5 = 11$, then through vertex 3 to $7 - 3 = 4$. Round 2 uses the negative edge $2 \to 1$ to bring vertex 1 down to $4 - 2 = 2$, and round 3 passes that improvement on to vertex 4: $2 - 4 = -2$. Round 4 changes nothing.

<StruxReplay input="verify/strux/bf-negative.json" label="Watch Bellman-Ford on this graph in Strux" />

Strux runs the classic form, which always makes $V - 1 = 4$ rounds and then one separate pass that looks for an edge that can still be relaxed. The program below adds an **early stop**. Once a whole round changes no label, no later round can change one either, because every round looks at the same edges with the same labels. So the loop stops at the first quiet round. It runs at most $V$ rounds, and round $V$ plays the part of the separate pass: if it still lowers a label, a negative cycle is to blame, as the next section shows.

```c id="bellman-ford"
/* Returns the number of rounds it ran, or -1 when a negative cycle can be reached from s. */
int bellman_ford(const struct edge e[], int m, int n, int s)
{
    for (int v = 0; v < n; v++) {
        dist[v] = INF;
        parent[v] = -1;
    }
    dist[s] = 0;
    for (int round = 1; round <= n; round++) {
        bool changed = false;
        for (int i = 0; i < m; i++)
            if (dist[e[i].u] != INF && dist[e[i].u] + e[i].w < dist[e[i].v]) {
                dist[e[i].v] = dist[e[i].u] + e[i].w;
                parent[e[i].v] = e[i].u;
                changed = true;
            }
        if (!changed)
            return round;           /* a quiet round: every label is final */
    }
    return -1;                      /* round n still lowered a label */
}
```

<details><summary>Full program</summary>

```c title="bellman_ford.c"
/* bellman_ford.c: Bellman-Ford with an early stop and a negative-cycle test. */
#include <stdbool.h>
#include <stdio.h>

#define MAXV 10
#define INF 1000000

struct edge { int u, v, w; };       /* a directed edge from u to v costing w */
int dist[MAXV], parent[MAXV];

/* Returns the number of rounds it ran, or -1 when a negative cycle can be reached from s. */
int bellman_ford(const struct edge e[], int m, int n, int s)
{
    for (int v = 0; v < n; v++) {
        dist[v] = INF;
        parent[v] = -1;
    }
    dist[s] = 0;
    for (int round = 1; round <= n; round++) {
        bool changed = false;
        for (int i = 0; i < m; i++)
            if (dist[e[i].u] != INF && dist[e[i].u] + e[i].w < dist[e[i].v]) {
                dist[e[i].v] = dist[e[i].u] + e[i].w;
                parent[e[i].v] = e[i].u;
                changed = true;
            }
        if (!changed)
            return round;           /* a quiet round: every label is final */
    }
    return -1;                      /* round n still lowered a label */
}

void run(const char *name, const struct edge e[], int m, int n)
{
    int rounds = bellman_ford(e, m, n, 0);
    if (rounds == -1) {
        printf("%-15s a negative cycle can be reached from 0\n", name);
        return;
    }
    printf("%-15s %d rounds, dist", name, rounds);
    for (int v = 0; v < n; v++)
        printf(" %d", dist[v]);
    printf("\n");
}

int main(void)
{
    struct edge neg[] = { {0, 1, 6}, {0, 3, 7}, {1, 2, 5}, {1, 3, 8}, {1, 4, -4},
                          {2, 1, -2}, {3, 2, -3}, {3, 4, 9}, {4, 2, 7}, {4, 0, 2} };
    struct edge dag[] = { {0, 1, 2}, {0, 2, 6}, {1, 3, 1}, {1, 2, 4},
                          {3, 2, -1}, {3, 4, 5}, {2, 4, 2} };
    struct edge rev[] = { {2, 4, 2}, {3, 4, 5}, {3, 2, -1}, {1, 2, 4},
                          {1, 3, 1}, {0, 2, 6}, {0, 1, 2} };
    struct edge cyc[] = { {0, 1, 4}, {1, 2, 3}, {2, 3, -2}, {3, 1, -4}, {3, 4, 2} };
    run("negative edges", neg, 10, 5);
    run("dag, topo order", dag, 7, 5);
    run("dag, reversed", rev, 7, 5);
    run("negative cycle", cyc, 5, 5);
    return 0;
}
```

</details>

```text id="bellman-ford-out"
negative edges  4 rounds, dist 0 2 4 7 -2
dag, topo order 2 rounds, dist 0 2 2 3 4
dag, reversed   5 rounds, dist 0 2 2 3 4
negative cycle  a negative cycle can be reached from 0
```

The first line is the graph of Figure 3: three rounds lower labels and the fourth is quiet. The next two lines use the seven edges of the [DAG example](#dag) listed in two orders. In topological order a single round does all the work, and in the reverse order four rounds lower labels before the fifth is quiet. Changing the order of the edges changes the number of rounds, but the distances come out the same.

<Quiz id="q4" />

### Negative cycles {#negative-cycles}

If no negative cycle can be reached from $s$, every label is final after $V - 1$ rounds, so round $V$ lowers nothing. If a negative cycle can be reached, some edge can always be relaxed, so round $V$ lowers a label. The argument is short.

> [!PROOF]
>
> Let $v_0, v_1, \dots, v_k = v_0$ be a negative cycle reachable from $s$, so every label on it is finite, and let $W < 0$ be its weight. Suppose no edge of the cycle can be relaxed. Then $\mathit{dist}[v_i] \le \mathit{dist}[v_{i-1}] + w(v_{i-1},v_i)$ for every $i$ from 1 to $k$. Add these $k$ inequalities. Each label of the cycle appears once on each side, so the labels cancel and leave $0 \le W$, a contradiction.

The test is therefore exact: Bellman-Ford reports a negative cycle exactly when one can be reached from $s$. A negative cycle that cannot be reached does not affect any distance from $s$, and the algorithm never sees it, because its vertices keep INF and the INF test skips their edges.

The last line of the output comes from five vertices with the edges 0→1 of weight 4, 1→2 of weight 3, 2→3 of weight −2, 3→1 of weight −4 and 3→4 of weight 2. The cycle 1, 2, 3 weighs $3 - 2 - 4 = -3$, and from the second round on, every round lowers the labels of vertices 1 to 4 by another 3. After the four rounds of the classic form the labels are 0, −8, −2, −4 and −2, and the check finds the edge $1 \to 2$ still relaxable: $-8 + 3 = -5 < -2$.

<StruxReplay input="verify/strux/bf-neg-cycle.json" label="Watch Bellman-Ford find the negative cycle in Strux" />

> [!DEEPER] Going deeper
>
> - **Printing the cycle.** Take a vertex whose label dropped in round $V$ and follow `parent` $V$ times; that is enough steps to be sure of landing on the cycle. From there, follow parents until the walk comes back to the same vertex.
> - **Marking the damage.** Every vertex reachable from a vertex on a negative cycle has distance $-\infty$. A BFS or DFS from the vertices whose labels dropped in round $V$ finds them all; the other labels are correct.
> - **Currency arbitrage.** With exchange rates $r(u,v)$, a cycle of trades makes money when the product of its rates exceeds 1. With weights $-\log r(u,v)$, products become sums, and a profitable cycle is exactly a negative cycle.

> [!STRUX] Practice in Strux
> - [Bellman-Ford](strux:topic/bellman-ford) has presets with the edges of one path in the best and in the worst order; predict how many rounds lower a label before you play each one.
> - [Bellman-Ford against Dijkstra](strux:compare/bellman-ford,dijkstra) runs both side by side; type the same positive weights, written as directed edges, into both and compare the work each one does.

<Quiz id="q5" />

## Shortest paths in a DAG {#dag}

In a directed acyclic graph, a topological order lists every vertex before all the vertices its edges lead to ([Topological sort](/topological-sort-and-scc) computes one). Every path therefore visits its vertices in topological order. If the vertices are taken in that order and each one relaxes its outgoing edges, the edges of every shortest path are relaxed in path order, and by the path-relaxation property one pass gives every distance. Negative weights are allowed, because a DAG has no cycles at all.

1. Compute a topological order, in $\Theta(V + E)$ time.
2. Set the labels as usual: 0 for $s$, INF for the rest.
3. For each vertex $u$ in topological order, relax every edge leaving $u$.

The whole algorithm takes $\Theta(V + E)$ time, the fastest in this chapter. Figure 4 draws a DAG in its topological order 0, 1, 3, 2, 4.

![Five vertices in a row in the order 0, 1, 3, 2, 4. Four thick edges join neighbours in the row: 0 to 1 weight 2, 1 to 3 weight 1, 3 to 2 weight -1 and 2 to 4 weight 2. Three thin curved edges skip ahead: 0 to 2 weight 6, 1 to 2 weight 4 and 3 to 4 weight 5. Red boxes below give the distances from 0: 0 for vertex 0, 2 for vertex 1, 3 for vertex 3, 2 for vertex 2 and 4 for vertex 4.](figures/dag.svg)

*Figure 4. A DAG drawn in topological order, so every edge points to the right. The thick edges form the shortest-path tree from vertex 0.*

Vertex 0 gives vertex 1 the label 2 and vertex 2 the label 6. Vertex 1 gives vertex 3 the label $2 + 1 = 3$ and offers vertex 2 the value $2 + 4 = 6$, which is no lower. Vertex 3 lowers vertex 2 to $3 - 1 = 2$ and gives vertex 4 the label $3 + 5 = 8$. Vertex 2 lowers vertex 4 to $2 + 2 = 4$. The distances are 0, 2, 2, 3 and 4 for vertices 0 to 4, and the shortest path to vertex 4 is 0, 1, 3, 2, 4.

This is Bellman-Ford with the edges sorted by the topological position of their tails, which is why the second line of the program's output needed only one round that lowers labels.

The same pass with the maximum in place of the minimum gives **longest paths** in a DAG. Project planners use it to find the critical path, the chain of tasks that fixes the earliest finishing time. In a graph with cycles there is no such shortcut: finding a longest simple path is NP-hard, as [P, NP and intractability](/p-np-and-intractability) explains.

## Floyd-Warshall: every pair at once {#floyd-warshall}

For the distances between every pair, a single-source algorithm could run from every vertex. Floyd-Warshall is a short alternative that also accepts negative weights. It keeps a $V \times V$ matrix $d$ and grows the set of vertices that a path may pass through: first no intermediate stops are allowed, then vertex 0, then 0 and 1, and so on.

Let $d_k[i][j]$ be the weight of the shortest path from $i$ to $j$ whose intermediate vertices all lie in $\{0, \dots, k\}$. If there is no negative cycle, a shortest such path either avoids $k$, or passes through $k$ once and splits into a path from $i$ to $k$ and a path from $k$ to $j$, both with intermediate vertices below $k$. Hence

$$
\begin{aligned}
d_k[i][j] = \min\bigl(&d_{k-1}[i][j],\\
&d_{k-1}[i][k] + d_{k-1}[k][j]\bigr),
\end{aligned}
$$

where $d_{-1}$ holds the edge weights, with 0 on the diagonal and $\infty$ where there is no edge. Each table is computed from the one before, which makes Floyd-Warshall a [dynamic programming](/dynamic-programming) algorithm.

One matrix is enough. In round $k$, row $k$ and column $k$ do not change, because $d[i][k] + d[k][k] = d[i][k]$ when $d[k][k] = 0$, so the update can be done in place. The loop over $k$ must be the outermost of the three. With $k$ inside, the entry for a pair would be decided before all its possible stops were allowed, a classic bug. Three nested loops over $V$ vertices give $\Theta(V^3)$ time and $\Theta(V^2)$ space.

![Four vertices at the corners of a rectangle: 0 top left, 1 top right, 2 bottom right, 3 bottom left. Directed edges: 0 to 1 weight 3 and 1 to 0 weight 8 along the top, 1 to 2 weight 2 down the right side, 2 to 3 weight 1 along the bottom, 3 to 0 weight 2 and 0 to 3 weight 7 along the left side, and 2 to 0 weight 5 across the diagonal.](figures/four-towns.svg)

*Figure 5. Four towns joined by seven one-way roads.*

For the four towns of Figure 5 the matrix starts with the edge weights:

| from \ to | 0 | 1 | 2 | 3 |
|:--|--:|--:|--:|--:|
| 0 | 0 | 3 | ∞ | 7 |
| 1 | 8 | 0 | 2 | ∞ |
| 2 | 5 | ∞ | 0 | 1 |
| 3 | 2 | ∞ | ∞ | 0 |

Follow two entries through the rounds. The entry $d[1][3]$ is $\infty$ at first. In round $k = 0$ it becomes $8 + 7 = 15$, the path 1, 0, 3, and in round $k = 2$ it drops to $2 + 1 = 3$, the path 1, 2, 3. The entry $d[1][0]$ starts at 8, drops to $2 + 5 = 7$ in round 2 through vertex 2, and to $3 + 2 = 5$ in round 3, the path 1, 2, 3, 0. Over the four rounds 11 entries are lowered. The program below also records the paths, which the [next section](#paths) explains.

```c id="floyd-warshall"
void floyd_warshall(int n)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            d[i][j] = i == j ? 0 : adj[i][j] ? adj[i][j] : INF;
            nxt[i][j] = i != j && adj[i][j] ? j : -1;
        }
    for (int k = 0; k < n; k++)               /* now k may be a stop as well */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                if (d[i][k] != INF && d[k][j] != INF && d[i][k] + d[k][j] < d[i][j]) {
                    d[i][j] = d[i][k] + d[k][j];
                    nxt[i][j] = nxt[i][k];    /* go towards k first */
                }
}

void print_path(int i, int j)                 /* assumes d[i][j] < INF */
{
    printf(" %d", i);
    while (i != j) {
        i = nxt[i][j];
        printf(" %d", i);
    }
}
```

<details><summary>Full program</summary>

```c title="floyd_warshall.c"
/* floyd_warshall.c: all-pairs shortest distances and paths on the four-town graph. */
#include <stdio.h>

#define MAXV 10
#define INF 1000000

int adj[MAXV][MAXV];         /* adj[i][j] is the weight of the edge i->j; 0 means none */
int d[MAXV][MAXV];           /* d[i][j]: the shortest distance from i to j found so far */
int nxt[MAXV][MAXV];         /* nxt[i][j]: the first step on that path; -1 for none */

void floyd_warshall(int n)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            d[i][j] = i == j ? 0 : adj[i][j] ? adj[i][j] : INF;
            nxt[i][j] = i != j && adj[i][j] ? j : -1;
        }
    for (int k = 0; k < n; k++)               /* now k may be a stop as well */
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                if (d[i][k] != INF && d[k][j] != INF && d[i][k] + d[k][j] < d[i][j]) {
                    d[i][j] = d[i][k] + d[k][j];
                    nxt[i][j] = nxt[i][k];    /* go towards k first */
                }
}

void print_path(int i, int j)                 /* assumes d[i][j] < INF */
{
    printf(" %d", i);
    while (i != j) {
        i = nxt[i][j];
        printf(" %d", i);
    }
}

int main(void)
{
    int edges[][3] = { {0, 1, 3}, {0, 3, 7}, {1, 0, 8}, {1, 2, 2},
                       {2, 0, 5}, {2, 3, 1}, {3, 0, 2} };
    int n = 4, m = sizeof edges / sizeof edges[0];
    for (int i = 0; i < m; i++)
        adj[edges[i][0]][edges[i][1]] = edges[i][2];
    floyd_warshall(n);
    printf("    to  0  1  2  3\n");
    for (int i = 0; i < n; i++) {
        printf("from %d", i);
        for (int j = 0; j < n; j++)
            printf(" %2d", d[i][j]);
        printf("\n");
    }
    for (int i = 0; i < n; i++)
        if (d[i][i] < 0)
            printf("negative cycle through %d\n", i);
    printf("path from 1 to 0:");
    print_path(1, 0);
    printf(", cost %d\n", d[1][0]);
    return 0;
}
```

</details>

```text id="floyd-warshall-out"
    to  0  1  2  3
from 0  0  3  5  6
from 1  5  0  2  3
from 2  3  6  0  1
from 3  2  5  7  0
path from 1 to 0: 1 2 3 0, cost 5
```

<StruxReplay input="verify/strux/fw-four-towns.json" label="Watch Floyd-Warshall fill the matrix in Strux" />

Strux's version keeps only the matrix and accepts positive weights only, so it needs no INF test. The test matters with negative weights, for the reason given under [relaxation](#relaxation). With a negative cycle, some vertex on it finds a path to itself cheaper than 0, so a diagonal entry ends below 0; the program checks the diagonal for that.

Running Dijkstra with a heap from every vertex costs $O(V(V + E)\log V)$, which beats $\Theta(V^3)$ on sparse graphs with non-negative weights. Floyd-Warshall's three short loops win on dense graphs and on graphs of a few hundred vertices, and they handle negative weights.

<Quiz id="q6" />

## Recovering the paths {#paths}

A route planner must print the route as well as its length. Every algorithm above sets `parent[v]` whenever a relaxation lowers `dist[v]`, and following parents from a vertex leads back to $s$ along a shortest path, in reverse. The heap program prints the path forwards with a recursive function that prints the path to the parent first and then the vertex itself; an explicit stack does the same without recursion. For vertex 4 of the six cities the parents are 5, 2 and 0, so the path is 0, 2, 5, 4.

Floyd-Warshall keeps one more matrix, `nxt[i][j]`, the first vertex after $i$ on the best known path from $i$ to $j$. It starts as $j$ wherever an edge exists. When a stop $k$ improves the pair, the new path begins the way the path to $k$ begins, so `nxt[i][j]` takes the value of `nxt[i][k]`. Walking from $i$ with `i = nxt[i][j]` until $i = j$ prints the path: 1, 2, 3, 0 for the pair (1, 0).

The distances are unique, but the shortest-path tree need not be. When two paths to a vertex tie, the parent records whichever relaxation came first, because the test is a strict $<$, and another edge order gives another tree with the same distances.

A shortest-path tree is also different from a minimum spanning tree. The tree in Figure 1 weighs $7 + 9 + 11 + 2 + 9 = 38$, while the cheapest tree that connects the six cities weighs 33, as [Minimum spanning trees](/minimum-spanning-trees) shows. The first keeps every path from the start short; the second keeps the total length of road small.

> [!STRUX] Practice in Strux
> - [Floyd-Warshall against Dijkstra](strux:compare/floyd-warshall,dijkstra) runs both side by side; type the same positive edges into both and check that one row of the matrix equals Dijkstra's labels from that vertex.
> - [Dijkstra against Prim](strux:compare/dijkstra,prim) shows the two greedy rules on one graph; type the six-city roads into both and see where the green trees differ.

<Quiz id="q7" />

## Choosing an algorithm {#choosing}

| Graph | Algorithm | Time |
|:--|:--|:--|
| unweighted | BFS | $\Theta(V + E)$ |
| weights 0 and 1 only | 0-1 BFS | $\Theta(V + E)$ |
| DAG, any weights | one pass in topological order | $\Theta(V + E)$ |
| non-negative weights, dense | Dijkstra with an array | $\Theta(V^2)$ |
| non-negative weights, sparse | Dijkstra with a heap | $O((V + E)\log V)$ |
| negative weights | Bellman-Ford | $O(VE)$ |
| all pairs | Floyd-Warshall | $\Theta(V^3)$ |

> [!DEEPER] Going deeper
>
> **0-1 BFS.** When every weight is 0 or 1, a double-ended queue replaces the heap. Pop a vertex from the front and relax its edges; a vertex whose label drops along an edge of weight 0 goes to the front, and one whose label drops along an edge of weight 1 goes to the back. The deque then always holds labels $d$ and $d + 1$ in order, front to back, so the front has the smallest label, as in Dijkstra. Each successful relaxation pushes one entry, so there are at most $E + 1$ pushes, and the time is $\Theta(V + E)$. Grids where some moves are free and others cost one unit, such as "remove the fewest obstacles to reach the corner", are the typical use.

## Interview problems {#interview}

The two questions asked most often have appeared above: why Dijkstra fails with negative edges, and what it costs with a heap. The problems below are the usual exercises.

**Network Delay Time (LeetCode 743).** A signal leaves node $k$ of a directed network in which each edge has a travel time of at least 0. How long until every node has received it, or $-1$ if some node never does?

> [!SOLUTION] Show solution
>
> 1. Build adjacency lists and run Dijkstra with a heap from $k$.
> 2. Every node receives the signal at its distance from $k$, so the answer is the largest distance, or $-1$ if any distance is still INF.
> 3. The time is $O((V + E)\log V)$. A frequent slip is to add up the distances; the signal travels along all paths at once, so only the latest arrival counts.

**Cheapest Flights Within K Stops (LeetCode 787).** Find the cheapest price from city `src` to city `dst` using at most $k$ stops, that is at most $k + 1$ flights.

> [!SOLUTION] Show solution
>
> 1. Run Bellman-Ford for exactly $k + 1$ rounds. After round $r$, `dist[v]` must be the cheapest price with at most $r$ flights.
> 2. In each round, relax every flight using the labels from a copy made at the start of the round. Without the copy, one round can chain several flights. With flights 0→1 costing 100, 1→2 costing 100 and 0→2 costing 500, and $k = 0$, the answer is 500, but an in-place round that takes 0→1 before 1→2 finds 200 using two flights.
> 3. Plain Dijkstra on price alone fails, because the cheapest way to an intermediate city may use too many stops. The rounds, each with its copy of the labels, take $O((k + 1)(V + E))$ time.

**Path With Minimum Effort (LeetCode 1631).** In a grid of heights, the effort of a path is the largest height difference between neighbouring cells on it. Find the least effort from the top-left cell to the bottom-right one.

> [!SOLUTION] Show solution
>
> 1. Treat cells as vertices and neighbouring cells as edges weighted by their height difference.
> 2. Run Dijkstra with "the maximum of the edges so far" in place of "the sum of the edges so far". The proof still works, because extending a path never lowers its maximum, just as a non-negative edge never lowers a sum.
> 3. Two other solutions are a binary search on the answer with a BFS for each guess, and union-find adding edges in increasing order until the corners join.

**Path with Maximum Probability (LeetCode 1514).** Each edge of an undirected graph succeeds with some probability. Find the path from a given start node to a given end node with the highest product of probabilities.

> [!SOLUTION] Show solution
>
> 1. Run Dijkstra with a max-heap, multiplying instead of adding.
> 2. Probabilities are at most 1, so extending a path never raises its probability; this plays the part of the non-negative weights in the proof.
> 3. Equivalently, the weight $-\log p$ is at least 0 and turns products into sums, so ordinary Dijkstra applies.

**Find the City With the Smallest Number of Neighbors at a Threshold Distance (LeetCode 1334).** For each city, count the other cities within a given distance, and return the city with the fewest, preferring the larger index on a tie.

> [!SOLUTION] Show solution
>
> 1. The graph is small, so Floyd-Warshall gives every distance in $\Theta(V^3)$.
> 2. For each city $i$, count the $j \ne i$ with $d[i][j]$ at most the threshold.
> 3. Scan the cities in increasing order and keep the last one with the smallest count, which handles the tie rule. Dijkstra from every city also works.

<Quiz id="q8" />

The array version of Dijkstra's algorithm reappears in the next chapter with one change: the label of a vertex becomes the weight of the single cheapest edge joining it to the tree, instead of the weight of a whole path. That is Prim's algorithm, and [Minimum spanning trees](/minimum-spanning-trees) explains why this small change answers a different question.
