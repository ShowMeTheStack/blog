---
title: "Graph Traversal: BFS, DFS, Components and Bipartite Graphs"
slug: "graph-traversal"
date: "2026-12-14"
updated: "2026-12-14"
description: "Breadth-first and depth-first search on the house graph, with distances, discovery and finish times and edge classes, and what they solve: connected components, cycles, two-colouring and searches on grids."
tags: [data-structures, algorithms, graphs, bfs, dfs, connected-components, bipartite-graphs, flood-fill]
series: "dsa"
series_order: 40
teaches: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative, dfs-timestamps-edge-classification, finding-connected-components, cycle-detection-undirected, bipartite-check, grid-bfs-multi-source, flood-fill]
mentions: [graph-definitions, adjacency-list, adjacency-matrix, connected-components, walk-trail-path-cycle-circuit, trees-and-forests-as-graphs, queue-adt, fifo, stack-adt, lifo, recursion-stack-space, level-order, multi-source-bfs-on-grid, union-find, topological-sort-dfs, cycle-detection-directed, strongly-connected-components, dijkstra-array, zero-one-bfs, backtracking, word-search-grid, big-theta]
prerequisites: [introduction-to-graphs, introduction-to-queues, introduction-to-stacks]
merged_from: []
---

Most questions about a graph start with the same step: find every vertex that can be reached from a starting vertex, without going round in circles. Is there a route from one town to another? Which computers can still talk to each other after a cable fails? A **traversal** answers such questions. It visits each reachable vertex exactly once and looks at each edge a bounded number of times, so it runs in time proportional to the size of the graph.

There are two basic orders. **Breadth-first search** (BFS) visits the vertices in order of distance from the start, using a [queue](/introduction-to-queues). **Depth-first search** (DFS) follows one path as far as it goes before backing up, using a [stack](/introduction-to-stacks), often the call stack of a recursive function. The chapter runs both on the **house graph** from [the previous chapter](/introduction-to-graphs#definitions): vertices 0 to 5 and the seven edges 0-1, 0-2, 1-3, 2-3, 2-4, 3-5 and 4-5.

**Prerequisites:** [Graphs](/introduction-to-graphs) for adjacency lists and connected components, [queues](/introduction-to-queues) and [stacks](/introduction-to-stacks).

## Breadth-first search {#bfs}

BFS explores the graph in waves: first the start vertex, then all its neighbours, then all their neighbours not seen yet, and so on. A FIFO queue produces exactly this order, because vertices leave it in the order they were found.

The rule that keeps BFS from going round in circles is to **mark a vertex when it enters the queue**. A marked vertex is never enqueued again, so each vertex enters and leaves the queue at most once. In the program below the mark is the distance itself: `dist[v]` is -1 until `v` is discovered.

The programs in this chapter store a graph as [adjacency lists kept in arrays](/introduction-to-graphs#lists): `adj[u][0]` to `adj[u][deg[u] - 1]` are the neighbours of `u`. Filling them in the order of the edge list above puts every list of the house in increasing order, so the searches try neighbours from the smallest up.

```c id="bfs-fn"
int dist[MAXV], parent[MAXV];   // dist[v] == -1: v not discovered yet

void bfs(int s) {
    int queue[MAXV], front = 0, rear = 0;
    for (int v = 0; v < n; v++) {
        dist[v] = -1;
        parent[v] = -1;
    }
    dist[s] = 0;                        // mark s as it enters the queue
    queue[rear++] = s;
    while (front < rear) {
        int u = queue[front++];
        printf("visit %d (distance %d)\n", u, dist[u]);
        for (int k = 0; k < deg[u]; k++) {
            int v = adj[u][k];
            if (dist[v] == -1) {        // first time v is seen
                dist[v] = dist[u] + 1;
                parent[v] = u;
                queue[rear++] = v;
            }
        }
    }
}
```

<details><summary>Full program</summary>

```c title="bfs.c"
#include <stdio.h>

#define MAXV 16

int n, deg[MAXV], adj[MAXV][MAXV];   // adj[u][0..deg[u]-1]: the neighbours of u

void add_edge(int u, int v) {
    adj[u][deg[u]++] = v;
    adj[v][deg[v]++] = u;
}

int dist[MAXV], parent[MAXV];   // dist[v] == -1: v not discovered yet

void bfs(int s) {
    int queue[MAXV], front = 0, rear = 0;
    for (int v = 0; v < n; v++) {
        dist[v] = -1;
        parent[v] = -1;
    }
    dist[s] = 0;                        // mark s as it enters the queue
    queue[rear++] = s;
    while (front < rear) {
        int u = queue[front++];
        printf("visit %d (distance %d)\n", u, dist[u]);
        for (int k = 0; k < deg[u]; k++) {
            int v = adj[u][k];
            if (dist[v] == -1) {        // first time v is seen
                dist[v] = dist[u] + 1;
                parent[v] = u;
                queue[rear++] = v;
            }
        }
    }
}

// print the tree path from the start to v, start first
void print_path(int v) {
    if (parent[v] != -1)
        print_path(parent[v]);
    printf(" %d", v);
}

int main(void) {
    int house[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {2, 4}, {3, 5}, {4, 5}};
    n = 6;
    for (int i = 0; i < 7; i++)
        add_edge(house[i][0], house[i][1]);
    bfs(0);
    printf("path to 5:");
    print_path(5);
    printf("\n");
    return 0;
}
```

</details>

```text output-of="bfs.c"
visit 0 (distance 0)
visit 1 (distance 1)
visit 2 (distance 1)
visit 3 (distance 2)
visit 4 (distance 2)
visit 5 (distance 3)
path to 5: 0 1 3 5
```

From vertex 0 the trace runs as follows. Vertex 0 leaves the queue and discovers 1 and 2 at distance 1. Vertex 1 discovers 3 at distance 2. Vertex 2 finds 3 already marked and discovers 4. Vertex 3 discovers 5 at distance 3, and 4 and 5 find nothing new. The queue never holds more than 2 vertices here.

The edge along which a vertex was discovered is recorded in `parent`. These five edges form the **BFS tree**: every vertex except the start has exactly one parent, so 6 vertices and 5 edges make a [tree](/introduction-to-graphs#trees). Figure 1 redraws the house in layers by distance, with the tree edges in green.

![The house graph redrawn in layers by distance from vertex 0. Distance 0: vertex 0. Distance 1: vertices 1 and 2. Distance 2: vertices 3 and 4. Distance 3: vertex 5. Solid green tree edges 0-1, 0-2, 1-3, 2-4 and 3-5 show where each vertex was discovered from. The dashed edges 2-3 and 4-5 are not in the tree; each joins two adjacent layers, and no edge skips a layer.](figures/bfs-layers.svg)

*Figure 1. BFS from vertex 0 sorts the house into layers. Green edges form the BFS tree.*

<StruxReplay input="verify/strux/bfs-house.json" label="Watch BFS explore the house in Strux" />

**Why mark on enqueue.** Suppose the mark were set only when a vertex leaves the queue. Then vertices 1 and 2 would both enqueue vertex 3 before either copy left, and 3 and 4 would both enqueue vertex 5. The queue would take 8 entries instead of 6, and on a dense graph it could hold one entry per edge. The distances would still be right if `dist` is set only once, but work and memory grow for nothing.

**Cost.** Each vertex is enqueued and dequeued once, and when it is dequeued its list is scanned once. The lists of an undirected graph hold $2E$ entries in total, so BFS takes $\Theta(V + E)$ time on the vertices it reaches, plus $\Theta(V)$ to initialise the arrays. With an adjacency matrix, scanning a row costs $V$ whatever the degree, so BFS takes $\Theta(V^2)$: on the house that is 36 matrix tests against 14 list entries. Strux stores its graphs as a matrix and scans each row from 0 upward, so it visits neighbours in the same increasing order and prints the same distances. The extra space is the queue and the arrays, $\Theta(V)$.

### Why BFS finds shortest paths {#bfs-shortest}

In an unweighted graph the length of a path is its number of edges, and the **distance** $\delta(s, v)$ is the length of a shortest path from $s$ to $v$. BFS computes it.

> [!THEOREM] BFS distances
>
> When BFS from $s$ finishes, $\text{dist}[v] = \delta(s, v)$ for every vertex $v$ reachable from $s$, and the tree path from $s$ to $v$ is a shortest path.

The proof rests on one property of the queue: at every moment, the distances of the vertices in the queue, read from front to back, are non-decreasing, and the last is at most one more than the first. This holds at the start, when only $s$ is in the queue. When the front vertex $u$ with distance $d$ leaves and its new neighbours join at the back with distance $d + 1$, the queue holds some values $d$ or $d + 1$ followed by new values $d + 1$, so the property still holds. Consequently, vertices leave the queue in non-decreasing order of `dist`, which is the layer order of Figure 1.

Now suppose some reachable vertex had $\text{dist}[v] > \delta(s, v)$, counting a vertex never discovered as $\text{dist}[v] = \infty$, and pick such a $v$ with the smallest $\delta(s, v) = k$. Let $u$ be the vertex just before $v$ on a shortest path, so $\delta(s, u) = k - 1$ and, by the choice of $v$, $\text{dist}[u] = k - 1$. When $u$ was dequeued, $v$ was either undiscovered, in which case $u$ discovered it and gave it $k$, or already discovered by a vertex that left the queue no later than $u$, whose distance is at most $k - 1$, which again gives $v$ at most $k$. Either way $\text{dist}[v] \le k$, a contradiction. The value can never be too small either, because every `dist` value is the length of the tree path that produced it.

The parent array turns distances into routes. Following `parent` back from 5 gives 3, then 1, then 0, so the shortest path is 0, 1, 3, 5, of length 3. The argument needs every edge to cost the same. With weights, a path of three short edges can beat one long edge, and BFS, which counts edges, picks the wrong one. Weighted graphs need [Dijkstra's algorithm](/shortest-paths#dijkstra), and graphs whose weights are only 0 and 1 have a deque-based variant of BFS described in [shortest paths](/shortest-paths#bfs).

> [!DEEPER] Going deeper
>
> - **Every edge joins equal or adjacent layers.** If $\{u, v\}$ is an edge then $|\delta(s, u) - \delta(s, v)| \le 1$, because a path to $u$ followed by the edge is a path to $v$. Figure 1 shows it: the non-tree edges 2-3 and 4-5 each join layers 1 and 2 or 2 and 3. This is the fact that the bipartite test later in the chapter uses.
> - **Level order is BFS.** The [level-order traversal of a binary tree](/binary-tree-traversals#level-order) is BFS on a graph that happens to be a tree, where no vertex can be found twice and the visited marks are unnecessary.
> - **Directed graphs.** The same code works when `adj[u]` lists only the arcs leaving `u`. It then finds the vertices reachable along the arrows, with their shortest directed distances.

<Quiz id="q1" />

## Depth-first search {#dfs}

DFS goes deep first. From the current vertex it moves to the first neighbour that has not been visited, and from there to that vertex's first unvisited neighbour, and so on. When a vertex has no unvisited neighbours left, the search backs up to the vertex it came from and tries that vertex's next neighbour. Recursion expresses this directly: the call for `u` makes a call for each unvisited neighbour, and returning from a call is backing up.

DFS also records two **timestamps** for every vertex. A counter ticks once when a vertex is first reached, its **discovery time**, and once when its call returns, its **finish time**. Together with three colours they describe the state of the search: a vertex is **white** before discovery, **grey** while its call is running, and **black** once it has finished.

```c id="dfs-fn"
enum { WHITE, GREY, BLACK };
int colour[MAXV], disc[MAXV], fin[MAXV], timer;

void dfs(int u, int p) {                 // p: the vertex u was reached from
    colour[u] = GREY;
    disc[u] = ++timer;
    for (int k = 0; k < deg[u]; k++) {
        int v = adj[u][k];
        if (colour[v] == WHITE) {
            printf("  %d to %d: tree\n", u, v);
            dfs(v, u);
        } else if (colour[v] == GREY) {
            if (directed || v != p)      // undirected: skip the tree edge back up
                printf("  %d to %d: back\n", u, v);
        } else if (directed) {           // undirected: already seen from v's side
            printf("  %d to %d: %s\n", u, v, disc[u] < disc[v] ? "forward" : "cross");
        }
    }
    colour[u] = BLACK;
    fin[u] = ++timer;
}
```

From vertex 0 of the house, the search goes to 1, then from 1 to 3 (0 is grey), then from 3 to 2, the first unvisited neighbour of 3. At 2 the neighbour 0 is grey, so the edge 2-0 closes a loop back to an ancestor. The search continues to 4 and then 5, where the neighbour 3 is grey again. Vertex 5 has nothing left, so it finishes at time 7, and the calls unwind: 4 finishes at 8, 2 at 9, 3 at 10, 1 at 11 and 0 at 12. The visit order is 0, 1, 3, 2, 4, 5, and Figure 2 shows the times.

![Left: the house graph with the depth-first search tree from vertex 0 drawn as green arrows 0 to 1, 1 to 3, 3 to 2, 2 to 4 and 4 to 5, and the two back edges 2-0 and 5-3 dashed in red. Beside each vertex are its discovery and finish times: 0 has 1/12, 1 has 2/11, 3 has 3/10, 2 has 4/9, 4 has 5/8 and 5 has 6/7. Right: one bar per vertex from its discovery time to its finish time, in discovery order 0, 1, 3, 2, 4, 5. Each bar lies inside the bar above it.](figures/dfs-times.svg)

*Figure 2. DFS of the house from vertex 0. Each label is discovery time / finish time.*

<StruxReplay input="verify/strux/dfs-house.json" label="Watch the recursive DFS and its times in Strux" />

With $V$ vertices the counter runs from 1 to $2V$, here from 1 to 12. The intervals from discovery to finish have a strict structure, known as the **parenthesis theorem**: for any two vertices $u$ and $v$, their intervals are either disjoint or one lies inside the other, and $v$'s interval lies inside $u$'s exactly when $v$ is a descendant of $u$ in the DFS tree. The reason is the call stack. If $v$ is discovered while $u$ is grey, the call for $v$ sits above the call for $u$ and must return first. Writing "(u" at each discovery and "u)" at each finish therefore gives a correctly nested string of brackets.

The cost is the same as for BFS. Each vertex gets one call and each call scans its list once, so DFS runs in $\Theta(V + E)$ time with adjacency lists and $\Theta(V^2)$ with a matrix. The extra space is the call stack, which holds one frame per grey vertex. On the house all 6 vertices are grey at once when 5 is discovered, because the DFS tree is a single path. On a long path graph the recursion is as deep as the graph has vertices, which matters on large inputs, as the section on [grids](#flood-fill) shows.

### Classifying the edges {#edge-classes}

When DFS looks along an edge from $u$ to $v$, the colour of $v$ says what kind of edge it is.

| colour of $v$ | edge $u \to v$ is | meaning |
|---|---|---|
| white | tree edge | $v$ is discovered from $u$ |
| grey | back edge | $v$ is an ancestor of $u$ |
| black, $\text{disc}[u] < \text{disc}[v]$ | forward edge | $v$ is a descendant, already finished |
| black, $\text{disc}[u] > \text{disc}[v]$ | cross edge | neither is an ancestor of the other |

In an undirected graph only tree edges and back edges occur. An edge $\{u, v\}$ with $u$ discovered first is looked at from $u$ before $u$ finishes, and if $v$ is still white at that moment it becomes a tree edge. Otherwise $v$ was discovered while $u$ was grey, so $v$ is a descendant of $u$ and the edge, seen from $v$, is a back edge. The program skips the two ways an undirected edge would otherwise be counted twice: the tree edge seen again from the child, and a back edge seen again from the ancestor, when the descendant is already black. In the house the back edges are 2-0 and 5-3.

In a directed graph all four kinds occur. The program also runs on the directed house, with every edge pointing from its smaller end to its larger one, plus two extra arcs 0→3 and 5→1. Figure 3 shows the result: the arc 5→1 reaches a grey vertex and is a back edge; 0→3 reaches 3, which finished earlier inside 0's call, so it is a forward edge; and 2→3 and 4→5 reach vertices finished in an earlier branch, so they are cross edges.

![The directed house with the extra arcs 0 to 3 and 5 to 1, after a depth-first search from 0. Tree arcs, solid green: 0 to 1, 1 to 3, 3 to 5, 0 to 2 and 2 to 4. Back arc, red dashes: 5 to 1. Forward arc, blue dots: 0 to 3. Cross arcs, orange long dashes: 2 to 3 and 4 to 5. Discovery and finish times: 0 has 1/12, 1 has 2/7, 3 has 3/6, 5 has 4/5, 2 has 8/11 and 4 has 9/10.](figures/edge-classes.svg)

*Figure 3. The four kinds of arcs in a DFS of a directed graph, with the times of each vertex.*

<details><summary>Full program</summary>

```c title="dfs.c"
#include <stdio.h>

#define MAXV 16

int n, deg[MAXV], adj[MAXV][MAXV], directed;

void add_edge(int u, int v) {
    adj[u][deg[u]++] = v;
    if (!directed)
        adj[v][deg[v]++] = u;
}

enum { WHITE, GREY, BLACK };
int colour[MAXV], disc[MAXV], fin[MAXV], timer;

void dfs(int u, int p) {                 // p: the vertex u was reached from
    colour[u] = GREY;
    disc[u] = ++timer;
    for (int k = 0; k < deg[u]; k++) {
        int v = adj[u][k];
        if (colour[v] == WHITE) {
            printf("  %d to %d: tree\n", u, v);
            dfs(v, u);
        } else if (colour[v] == GREY) {
            if (directed || v != p)      // undirected: skip the tree edge back up
                printf("  %d to %d: back\n", u, v);
        } else if (directed) {           // undirected: already seen from v's side
            printf("  %d to %d: %s\n", u, v, disc[u] < disc[v] ? "forward" : "cross");
        }
    }
    colour[u] = BLACK;
    fin[u] = ++timer;
}

void run(const char *name, int nv, int m, int e[][2], int dir) {
    n = nv;
    directed = dir;
    timer = 0;
    for (int u = 0; u < n; u++) {
        deg[u] = 0;
        colour[u] = WHITE;
    }
    for (int i = 0; i < m; i++)
        add_edge(e[i][0], e[i][1]);
    printf("%s\n", name);
    dfs(0, -1);
    for (int u = 0; u < n; u++)
        printf("  vertex %d: discovered %d, finished %d\n", u, disc[u], fin[u]);
}

int main(void) {
    int house[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {2, 4}, {3, 5}, {4, 5}};
    int arcs[][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 3}, {2, 3}, {2, 4}, {3, 5}, {4, 5}, {5, 1}};
    run("house, undirected", 6, 7, house, 0);
    run("directed house with 0->3 and 5->1", 6, 9, arcs, 1);
    return 0;
}
```

```text output-of="dfs.c"
house, undirected
  0 to 1: tree
  1 to 3: tree
  3 to 2: tree
  2 to 0: back
  2 to 4: tree
  4 to 5: tree
  5 to 3: back
  vertex 0: discovered 1, finished 12
  vertex 1: discovered 2, finished 11
  vertex 2: discovered 4, finished 9
  vertex 3: discovered 3, finished 10
  vertex 4: discovered 5, finished 8
  vertex 5: discovered 6, finished 7
directed house with 0->3 and 5->1
  0 to 1: tree
  1 to 3: tree
  3 to 5: tree
  5 to 1: back
  0 to 2: tree
  2 to 3: cross
  2 to 4: tree
  4 to 5: cross
  0 to 3: forward
  vertex 0: discovered 1, finished 12
  vertex 1: discovered 2, finished 7
  vertex 2: discovered 8, finished 11
  vertex 3: discovered 3, finished 6
  vertex 4: discovered 9, finished 10
  vertex 5: discovered 4, finished 5
```

</details>

The classes are the reason DFS is the tool for structure. A back edge closes a cycle, made of the tree path from the ancestor down to $u$ plus the edge itself. Conversely, a cycle always produces a back edge, since the first vertex of the cycle to be discovered becomes an ancestor of all the others. A directed graph therefore [has a cycle exactly when its DFS finds a back edge](/topological-sort-and-scc#cycle), and finish times sorted in decreasing order give a [topological order](/topological-sort-and-scc#dfs-order) of a graph without cycles. Both are the subject of the next chapter.

> [!DEEPER] Going deeper
>
> - **The white-path theorem.** $v$ becomes a descendant of $u$ exactly when, at the moment $u$ is discovered, there is a path from $u$ to $v$ through white vertices only. The search cannot leave $u$'s call before it has reached everything along such a path. This is the tool behind the correctness proofs of topological sort and of the strongly connected components algorithm.
> - **Timestamps as interval tests.** With `disc` and `fin` stored, "is $v$ a descendant of $u$?" is answered in constant time by $\text{disc}[u] < \text{disc}[v]$ and $\text{fin}[v] < \text{fin}[u]$. Tree algorithms use the same trick after one DFS of a rooted tree.
> - **Neighbour order matters.** A different order of the lists gives a different tree and different times, though the same set of vertices. Interview answers that print a traversal order should say which order the lists are in.

<Quiz id="q2" />

<Quiz id="q3" />

## Depth-first search with an explicit stack {#dfs-iterative}

Recursion can be replaced by a stack of vertices still to be looked at, which avoids deep call stacks. The natural version pushes the start, then repeatedly pops a vertex, visits it and pushes its unvisited neighbours. The one decision is when to mark a vertex as visited.

**Marking on pop.** A vertex is marked when it is popped. Before that, nothing stops two of its neighbours from pushing it twice, so a popped vertex that is already visited is an old copy and is skipped. Pushing the neighbours from the largest down leaves the smallest on top, so it is explored first, as in the recursive version. This is the version Strux animates.

```c id="dfs-iter-fn"
// depth-first from s with a stack; a vertex is marked when it is popped
void dfs_iter(int s) {
    int visited[MAXV] = {0}, stack[MAXE + 1], top = 0;
    int pushes = 1, most = 1;
    stack[top++] = s;
    printf("visit:");
    while (top > 0) {
        int u = stack[--top];
        if (visited[u])
            continue;                   // an old copy: u was visited meanwhile
        visited[u] = 1;
        printf(" %d", u);
        for (int k = deg[u] - 1; k >= 0; k--) {   // largest first: smallest on top
            int v = adj[u][k];
            if (!visited[v]) {
                stack[top++] = v;
                pushes++;
            }
        }
        if (top > most)
            most = top;
    }
    printf("\n  pushes %d, largest stack %d\n", pushes, most);
}
```

On the house this version visits 0, 1, 3, 2, 4, 5, the same order as the recursion, with the same tree. Vertex 2 is pushed twice, first by 0 and again by 3, and vertex 5 is pushed by 3 and again by 4. The two old copies are skipped when they come off, so 8 pushes produce 6 visits.

<StruxReplay input="verify/strux/dfs-iter-house.json" label="Watch the stack version run on the house in Strux" />

The copy of a vertex on top of the stack is always the one pushed most recently, by the deepest visited vertex next to it, which is exactly the vertex whose recursive call would discover it. With this push order the stack version and the recursion produce the same visit order and the same tree on every graph. The stack, however, can be large. Each edge causes at most one push, since by the time the second endpoint of an edge is visited the first is already marked, so there are at most $E + 1$ pushes and the stack never holds more than $E + 1$ entries. A stack of $V$ entries is too small: on the complete graph with 16 vertices the stack reaches 106 entries.

**Marking on push.** A vertex is marked when it is pushed, so it enters the stack at most once and the stack never holds more than $V$ entries. The price is the order. On the house, vertex 0 pushes and marks both 1 and 2, so when 3 is explored later, the edge 3-2 is ignored and 2 is visited last: the order is 0, 1, 3, 5, 4, 2. The tree, in Figure 4, has an edge 2-3 between two vertices neither of which is an ancestor of the other. That is a cross edge, which a true DFS of an undirected graph never has. The result is a valid traversal, good enough for reachability and for counting components, but its tree is not a depth-first tree, and on some graphs no depth-first search produces its order, so back-edge tests, timestamps and the algorithms of the next chapter cannot use it.

![Two stack-based searches of the house from vertex 0. Left, marking a vertex when it is popped: the tree arrows are 0 to 1, 1 to 3, 3 to 2, 2 to 4 and 4 to 5, the same tree as the recursive search, and the remaining edges 0-2 and 3-5 are back edges, dashed in red. The visit order is 0, 1, 3, 2, 4, 5. Right, marking a vertex when it is pushed: the tree arrows are 0 to 1, 0 to 2, 1 to 3, 3 to 5 and 5 to 4, and the remaining edges 2-3 and 2-4 join vertices of which neither is an ancestor of the other, drawn in orange. The visit order is 0, 1, 3, 5, 4, 2.](figures/pop-vs-push.svg)

*Figure 4. Marking on pop reproduces the recursive DFS. Marking on push gives a different tree with cross edges.*

<details><summary>Full program</summary>

```c title="dfs_iter.c"
#include <stdio.h>

#define MAXV 16
#define MAXE (MAXV * (MAXV - 1) / 2)

int n, deg[MAXV], adj[MAXV][MAXV];

void add_edge(int u, int v) {
    adj[u][deg[u]++] = v;
    adj[v][deg[v]++] = u;
}

// depth-first from s with a stack; a vertex is marked when it is popped
void dfs_iter(int s) {
    int visited[MAXV] = {0}, stack[MAXE + 1], top = 0;
    int pushes = 1, most = 1;
    stack[top++] = s;
    printf("visit:");
    while (top > 0) {
        int u = stack[--top];
        if (visited[u])
            continue;                   // an old copy: u was visited meanwhile
        visited[u] = 1;
        printf(" %d", u);
        for (int k = deg[u] - 1; k >= 0; k--) {   // largest first: smallest on top
            int v = adj[u][k];
            if (!visited[v]) {
                stack[top++] = v;
                pushes++;
            }
        }
        if (top > most)
            most = top;
    }
    printf("\n  pushes %d, largest stack %d\n", pushes, most);
}

// the other choice: mark a vertex when it is pushed, so it is pushed once
void dfs_mark_on_push(int s) {
    int visited[MAXV] = {0}, stack[MAXV], top = 0, most = 1;
    visited[s] = 1;
    stack[top++] = s;
    printf("visit:");
    while (top > 0) {
        int u = stack[--top];
        printf(" %d", u);
        for (int k = deg[u] - 1; k >= 0; k--) {
            int v = adj[u][k];
            if (!visited[v]) {
                visited[v] = 1;
                stack[top++] = v;
            }
        }
        if (top > most)
            most = top;
    }
    printf("\n  largest stack %d\n", most);
}

int main(void) {
    int house[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {2, 4}, {3, 5}, {4, 5}};
    n = 6;
    for (int i = 0; i < 7; i++)
        add_edge(house[i][0], house[i][1]);
    printf("house, mark on pop:  ");
    dfs_iter(0);
    printf("house, mark on push: ");
    dfs_mark_on_push(0);

    n = 16;                             // the complete graph on 16 vertices
    for (int u = 0; u < n; u++)
        deg[u] = 0;
    for (int u = 0; u < n; u++)
        for (int v = u + 1; v < n; v++)
            add_edge(u, v);
    printf("K16, mark on pop:  ");
    dfs_iter(0);
    printf("K16, mark on push: ");
    dfs_mark_on_push(0);
    return 0;
}
```

```text output-of="dfs_iter.c"
house, mark on pop:  visit: 0 1 3 2 4 5
  pushes 8, largest stack 3
house, mark on push: visit: 0 1 3 5 4 2
  largest stack 2
K16, mark on pop:  visit: 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15
  pushes 121, largest stack 106
K16, mark on push: visit: 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15
  largest stack 15
```

</details>

> [!DEEPER] Going deeper
>
> - **Why 106.** On the complete graph $K_n$, vertex 0 pushes $n - 1$ vertices, the next visited vertex pushes the $n - 2$ unvisited ones above them, and so on, while each visit removes one entry. The stack peaks at $1 + (n-1)(n-2)/2$ entries, which is 106 for $n = 16$, out of $E + 1 = 121$ pushes in total.
> - **Without the skip.** A version that marks on pop but does not skip old copies, and pushes neighbours in increasing order, still visits each vertex once: when an old copy of $u$ comes off, every neighbour that $u$ pushed has already been popped and visited, so it pushes nothing. It wastes one scan of $u$'s list per old copy, which costs $V$ each on a matrix, and its order is that of the recursive DFS with the lists reversed, 0, 2, 4, 5, 3, 1 on the house.
> - **Finish times without recursion.** The stack version above gives discovery order only. To get finish times, push a pair (vertex, position in its list) and advance the position each time the vertex is on top; the vertex finishes when its list is exhausted. This is a faithful simulation of the call stack, at most $V$ entries deep.

> [!STRUX] Practice in Strux
> - [Breadth-first search vs Depth-first search](strux:compare/bfs,dfs) runs both on the same graph; type the house edges and predict which vertex each one visits fourth.
> - [Depth-first search with a stack vs Depth-first search](strux:compare/dfs-iter,dfs) puts the two versions side by side; watch the old copies come off the stack.
> - [Graphs](strux:course/graphs) is a guided sequence through the graph topics with a note on what to watch at each step.

<Quiz id="q4" />

## Connected components {#components}

A single traversal reaches exactly one [connected component](/introduction-to-graphs#components), the one that contains the start, because no edge leaves a component. To find all components, loop over the vertices and start a new traversal from every vertex that no earlier traversal reached, giving each traversal a new number.

```c id="comp-fn"
int comp[MAXV];                     // comp[v] == -1: v not reached yet

void label(int u, int c) {          // give c to everything reachable from u
    comp[u] = c;
    for (int k = 0; k < deg[u]; k++)
        if (comp[adj[u][k]] == -1)
            label(adj[u][k], c);
}

int components(void) {
    int count = 0;
    for (int u = 0; u < n; u++)
        comp[u] = -1;
    for (int u = 0; u < n; u++)
        if (comp[u] == -1)          // u starts a new component
            label(u, count++);
    return count;
}
```

On [the graph of the previous chapter](/introduction-to-graphs#components), with a triangle 0, 1, 2, a path 3-4-5 and the isolated vertex 6, the outer loop starts traversals at 0, 3 and 6, and the program prints 3 components with labels 0 0 0 1 1 1 2. Every vertex is labelled once and every list is scanned once over all the traversals together, so the whole loop takes $\Theta(V + E)$ time, however the vertices are split. Any traversal works here, BFS as well as DFS. After the labelling, "are $u$ and $v$ connected?" is the constant-time test `comp[u] == comp[v]`. When edges keep arriving and the question is asked between arrivals, [union-find](/union-find) answers it without relabelling.

## Cycles in an undirected graph {#cycle-undirected}

The edge classes give a cycle test at once: an undirected graph has a cycle exactly when DFS finds a back edge. In code, a back edge is a visited neighbour other than the parent, the vertex the current one was reached from.

```c id="cycle-fn"
bool visited[MAXV];

// is there a cycle around u? p is the vertex u was reached from (-1: none)
bool has_cycle(int u, int p) {
    visited[u] = true;
    for (int k = 0; k < deg[u]; k++) {
        int v = adj[u][k];
        if (v == p)
            continue;               // the tree edge back to the parent
        if (visited[v] || has_cycle(v, u))
            return true;
    }
    return false;
}
```

The parent must be skipped because, in an undirected graph, the edge that led from $p$ to $u$ also appears in $u$'s list, and $p$ is visited. Without the skip, every edge would look like a cycle. With it, the only visited neighbours left are ancestors reached by a back edge. In the triangle 0, 1, 2 the search goes 0, 1, 2, and at 2 the neighbour 0 is visited and is not the parent 1, so the answer is yes. Remove the edge 0-1, and the same graph is a forest of paths, and no visited neighbour other than a parent is ever met. A driver calls `has_cycle(u, -1)` from every vertex not yet visited, exactly as the components loop does.

A counting argument gives the same answer without a search. A tree on $k$ vertices has $k - 1$ edges, so a graph with $C$ components is a forest exactly when $E = V - C$. The triangle graph has 7 vertices, 3 components and 5 edges, one more than the $7 - 3 = 4$ of a forest, so it contains a cycle.

<details><summary>Full program</summary>

```c title="components.c"
#include <stdbool.h>
#include <stdio.h>

#define MAXV 16

int n, deg[MAXV], adj[MAXV][MAXV];

void add_edge(int u, int v) {
    adj[u][deg[u]++] = v;
    adj[v][deg[v]++] = u;
}

int comp[MAXV];                     // comp[v] == -1: v not reached yet

void label(int u, int c) {          // give c to everything reachable from u
    comp[u] = c;
    for (int k = 0; k < deg[u]; k++)
        if (comp[adj[u][k]] == -1)
            label(adj[u][k], c);
}

int components(void) {
    int count = 0;
    for (int u = 0; u < n; u++)
        comp[u] = -1;
    for (int u = 0; u < n; u++)
        if (comp[u] == -1)          // u starts a new component
            label(u, count++);
    return count;
}

bool visited[MAXV];

// is there a cycle around u? p is the vertex u was reached from (-1: none)
bool has_cycle(int u, int p) {
    visited[u] = true;
    for (int k = 0; k < deg[u]; k++) {
        int v = adj[u][k];
        if (v == p)
            continue;               // the tree edge back to the parent
        if (visited[v] || has_cycle(v, u))
            return true;
    }
    return false;
}

bool any_cycle(void) {
    for (int u = 0; u < n; u++)
        visited[u] = false;
    for (int u = 0; u < n; u++)
        if (!visited[u] && has_cycle(u, -1))
            return true;
    return false;
}

void build(int nv, int m, int e[][2]) {
    n = nv;
    for (int u = 0; u < n; u++)
        deg[u] = 0;
    for (int i = 0; i < m; i++)
        add_edge(e[i][0], e[i][1]);
}

int main(void) {
    int g[][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}};
    build(7, 5, g);
    printf("%d components:", components());
    for (int u = 0; u < n; u++)
        printf(" %d", comp[u]);
    printf("\ncycle: %s\n", any_cycle() ? "yes" : "no");
    build(7, 4, g + 1);             // the same graph without the edge 0-1
    printf("without 0-1: %d components, cycle: %s\n", components(), any_cycle() ? "yes" : "no");
    return 0;
}
```

```text output-of="components.c"
3 components: 0 0 0 1 1 1 2
cycle: yes
without 0-1: 3 components, cycle: no
```

</details>

The parent test is for undirected graphs only. In a directed graph a visited vertex can be black and in another branch, as the cross edges of Figure 3 show, and reaching it closes no cycle. The directed test needs the three colours and reports only grey vertices; it is taught in [the next chapter](/topological-sort-and-scc#cycle). [Union-find](/union-find#applications) has the same limit, since it ignores direction too.

> [!DEEPER] Going deeper
>
> - **Parallel edges and self-loops.** Skipping the parent vertex assumes at most one edge between two vertices. In a multigraph, two edges between $u$ and $p$ form a cycle of length 2 that the test misses. Store an edge number with each list entry and skip only the edge used to arrive. A self-loop makes $u$ its own neighbour while $u$ is visited, which the test reports correctly as a cycle.
> - **Printing the cycle.** When the back edge from $u$ to an ancestor $v$ is found, follow the parent links from $u$ up to $v$; those vertices and the back edge are the cycle. In the triangle that is 2, 1, 0.
> - **Deadlock.** An operating system that finds deadlocks looks for a cycle in a directed wait-for graph, which needs the directed test, as in [deadlock detection](/deadlock-detection-and-recovery#cycle-search).

<Quiz id="q5" />

## Bipartite graphs and two-colouring {#bipartite}

A graph is **bipartite** if its vertices can be split into two sides so that every edge has one end on each side. Students and the courses they take, or jobs and the machines that can run them, form bipartite graphs. Splitting a group into two teams so that no two rivals share a team asks whether the rivalry graph is bipartite.

The test colours the vertices with two colours by BFS. The start gets side 0; every vertex discovered from $u$ gets the side opposite to $u$; and if an edge is found whose two ends already have the same side, the graph is not bipartite. Since a graph can have several components, the test runs one BFS from every vertex that has no side yet. In code, `side[v] = 1 - side[u]` takes the place of `dist[v] = dist[u] + 1` in the BFS of the first section, and the clash test is added for neighbours that already have a side. Colouring by BFS puts every vertex on the side given by the parity of its distance from the start.

On the house the sides come out 0 1 1 0 0 1: vertices 0, 3 and 4 on one side, 1, 2 and 5 on the other, and every one of the seven edges crosses. Now take the graph with edges 0-1, 1-2, 2-3, 3-1 and 3-4, a triangle 1, 2, 3 with a tail at each end. BFS from 0 puts 0 on side 0 and 1 on side 1, and then 1 puts both 2 and 3 on side 0. When 2 is explored, its neighbour 3 is on its own side, so the edge 2-3 clashes and the graph is not bipartite.

<StruxReplay input="verify/strux/bipartite-triangle.json" label="Watch the two-colouring hit the clash in Strux" />

> [!THEOREM] Bipartite graphs
>
> A graph is bipartite exactly when it has no cycle of odd length, and the BFS two-colouring decides which case holds in $\Theta(V + E)$ time.

An odd cycle cannot be coloured: going round it the colours must alternate, and an odd number of steps brings the walk back to the start with the opposite colour. Conversely, if the BFS finds a clash on an edge $\{u, v\}$, the two ends have equal parity of distance, and since the ends of an edge differ in [BFS distance](#bfs-shortest) by at most one, they lie in the same layer. The tree paths from $u$ and $v$ climb to their first common ancestor $w$ in the same number of steps, $j$, so the two paths and the edge form a cycle of length $2j + 1$, which is odd. In the example, $u = 2$ and $v = 3$ meet at $w = 1$ after one step each, and the cycle 1, 2, 3 has length 3. So the test either produces a valid split or exhibits an odd cycle that proves no split exists.

<details><summary>Full program</summary>

```c title="bipartite.c"
#include <stdbool.h>
#include <stdio.h>

#define MAXV 16

int n, deg[MAXV], adj[MAXV][MAXV];

void add_edge(int u, int v) {
    adj[u][deg[u]++] = v;
    adj[v][deg[v]++] = u;
}

int side[MAXV];                         // -1: no side yet; otherwise 0 or 1

// BFS from s, putting each new vertex on the side opposite its discoverer
bool two_colour(int s) {
    int queue[MAXV], front = 0, rear = 0;
    side[s] = 0;
    queue[rear++] = s;
    while (front < rear) {
        int u = queue[front++];
        for (int k = 0; k < deg[u]; k++) {
            int v = adj[u][k];
            if (side[v] == -1) {
                side[v] = 1 - side[u];
                queue[rear++] = v;
            } else if (side[v] == side[u]) {
                printf("  edge %d-%d has both ends on side %d\n", u, v, side[u]);
                return false;
            }
        }
    }
    return true;
}

bool is_bipartite(void) {
    for (int u = 0; u < n; u++)
        side[u] = -1;
    for (int u = 0; u < n; u++)         // one BFS per component
        if (side[u] == -1 && !two_colour(u))
            return false;
    return true;
}

void test(const char *name, int nv, int m, int e[][2]) {
    n = nv;
    for (int u = 0; u < n; u++)
        deg[u] = 0;
    for (int i = 0; i < m; i++)
        add_edge(e[i][0], e[i][1]);
    printf("%s:\n", name);
    if (is_bipartite()) {
        printf("  bipartite, sides");
        for (int u = 0; u < n; u++)
            printf(" %d", side[u]);
        printf("\n");
    } else {
        printf("  not bipartite\n");
    }
}

int main(void) {
    int house[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {2, 4}, {3, 5}, {4, 5}};
    int tri[][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 1}, {3, 4}};
    test("house", 6, 7, house);
    test("triangle with a tail", 5, 5, tri);
    return 0;
}
```

```text output-of="bipartite.c"
house:
  bipartite, sides 0 1 1 0 0 1
triangle with a tail:
  edge 2-3 has both ends on side 0
  not bipartite
```

</details>

DFS colours a graph just as well, giving each child the opposite side of its parent; only the clash test matters. With three colours the problem changes. Two-colouring is easy because the colour of one vertex forces all its neighbours, but with three colours a vertex leaves two choices, and deciding whether a graph can be three-coloured is [NP-complete](/p-np-and-intractability#gallery).

> [!STRUX] Practice in Strux
> - [Cycle (undirected)](strux:topic/cycle-undirected) has presets with and without a cycle; predict which edge the search reports before you play.
> - [Connected components](strux:topic/components) labels the components one traversal at a time; count them before the run starts.

<Quiz id="q6" />

## Grids as graphs {#grids}

Many interview problems hide a graph in a grid. Each cell is a vertex, adjacent to the cells above, below, left and right of it. Nobody builds adjacency lists for such a graph: the neighbours are computed from the coordinates with a bounds check, and the visited mark is often stored in the grid itself. A grid of $R$ rows and $C$ columns has $RC$ vertices and fewer than $2RC$ edges, so a traversal takes $\Theta(RC)$ time.

### Flood fill and counting islands {#flood-fill}

**Flood fill** is the paint bucket of a drawing program: starting from one cell, change every cell reachable through cells of the same colour. It is the component labelling of the previous sections on a grid. Counting the islands in a map of land (1) and water (0) is the components loop: scan the cells, and every time a land cell is found, count a new island and flood it so that none of its cells is counted again.

```c id="fill-fn"
// sink the island that holds (r, c) and return its area
int fill(int g[R][C], int r, int c) {
    if (r < 0 || r >= R || c < 0 || c >= C || g[r][c] != 1)
        return 0;
    g[r][c] = 0;                        // mark the cell by changing it
    return 1 + fill(g, r - 1, c) + fill(g, r + 1, c)
             + fill(g, r, c - 1) + fill(g, r, c + 1);
}
```

The calling loop counts how often a scan meets a cell that still holds 1, and keeps the largest area that `fill` returns. On the 4 by 5 map on the left of Figure 5 it finds 3 islands with areas 3, 5 and 1. Diagonal neighbours do not count, so the cell at row 3, column 1 is an island of its own, although it touches the middle island at a corner.

Recursive flood fill has the depth problem of every recursive DFS. On a grid that is all land, the recursion can grow as deep as the number of cells, a million frames for a 1000 by 1000 grid, which is far more than a typical call stack holds. Production code and careful interview answers flood with an explicit stack or a queue instead; either marks every cell of the island.

> [!DEEPER] Going deeper
>
> - **How much stack.** On Linux the main thread of a program gets a stack of 8 MiB by default. A frame of `fill` holds its arguments, a return address and saved registers, several dozen bytes, so a recursion a million calls deep needs tens of megabytes and ends in a segmentation fault.
> - **Modifying the input.** Sinking land cells destroys the map. When the caller needs it afterwards, use a separate visited array of $RC$ bytes, or restore the cells when done.

### Multi-source BFS {#multi-source}

Rotting oranges is the standard example. A box holds fresh oranges (1), rotten oranges (2) and empty cells (0). Each minute, every fresh orange next to a rotten one rots. How many minutes pass until no fresh orange remains, or does some orange stay fresh forever?

One BFS per rotten orange, taking for each cell the smallest time any of them gives, works but repeats the whole search once per source. **Multi-source BFS** does it in one pass. Put every rotten orange into the queue at time 0 before the search starts, and then run BFS as usual. The queue releases all cells at time 0, then all cells at time 1, and so on, exactly like the layers of a single-source search, so each fresh orange is reached first from its nearest rotten one. The cleanest way to see this is to add an imaginary source joined to every rotten orange: an ordinary BFS from it reaches each rotten orange in one step, and every other time is one more than the multi-source time. The [nearest 1 in a grid](/dsa-queues#multi-source-bfs) problem is the same search with the 1-cells as sources.

```c id="rot-fn"
    while (front < rear) {
        int r = qr[front], c = qc[front++];
        for (int d = 0; d < 4; d++) {
            int y = r + dr[d], x = c + dc[d];
            if (y >= 0 && y < R && x >= 0 && x < C && g[y][x] == 1) {
                g[y][x] = 2;            // rotten from now on: marked on enqueue
                t[y][x] = *minutes = t[r][c] + 1;
                fresh--;
                qr[rear] = y;
                qc[rear++] = x;
            }
        }
    }
    return fresh == 0;
```

Before this loop the function counts the fresh oranges and enqueues every rotten one with time 0. The time of the last cell to rot is the answer, and the count of fresh oranges tells whether any was never reached. In the box on the right of Figure 5, two rotten oranges at opposite corners start the search, and the last orange to rot is the one in the top-right corner, after 5 minutes. The empty cells force detours: its nearest rotten orange is the one in the bottom-right corner, 5 steps away, while the top-left one is 8 steps away.

![Left: a grid of 4 rows and 5 columns of land and water. Flood fill finds three islands, shaded differently: one of area 3 in the top-left corner (row 0, columns 0 and 1, and row 1, column 0), one of area 5 in the middle (row 1, columns 3 and 4, row 2, columns 2 and 3, and row 3, column 3), and one of area 1 at row 3, column 1. Right: a 4 by 5 box of oranges with two rotten ones, at the top-left and bottom-right corners, marked 0. Each fresh orange shows the minute it rots. Row 0 reads 0, 1, 2, empty, 5; row 1 reads 1, 2, empty, 3, 4; row 2 reads empty, 3, 3, 2, empty; row 3 reads empty, empty, empty, 1, 0. Grey cells are empty.](figures/grids.svg)

*Figure 5. Flood fill counts three islands (left). Multi-source BFS gives the minute each orange rots (right).*

<details><summary>Full program</summary>

```c title="grid.c"
#include <stdbool.h>
#include <stdio.h>

#define R 4
#define C 5

const int dr[4] = {-1, 1, 0, 0}, dc[4] = {0, 0, -1, 1};

// sink the island that holds (r, c) and return its area
int fill(int g[R][C], int r, int c) {
    if (r < 0 || r >= R || c < 0 || c >= C || g[r][c] != 1)
        return 0;
    g[r][c] = 0;                        // mark the cell by changing it
    return 1 + fill(g, r - 1, c) + fill(g, r + 1, c)
             + fill(g, r, c - 1) + fill(g, r, c + 1);
}

int islands(int g[R][C], int *largest) {
    int count = 0;
    *largest = 0;
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++)
            if (g[r][c] == 1) {         // a new island starts here
                int area = fill(g, r, c);
                count++;
                if (area > *largest)
                    *largest = area;
            }
    return count;
}

// minutes until no orange is fresh; false if some fresh orange is never reached
bool rot(int g[R][C], int t[R][C], int *minutes) {
    int qr[R * C], qc[R * C], front = 0, rear = 0, fresh = 0;
    *minutes = 0;
    for (int r = 0; r < R; r++)
        for (int c = 0; c < C; c++) {
            t[r][c] = -1;
            if (g[r][c] == 2) {         // every rotten orange is a source
                t[r][c] = 0;
                qr[rear] = r;
                qc[rear++] = c;
            }
            fresh += g[r][c] == 1;
        }
    while (front < rear) {
        int r = qr[front], c = qc[front++];
        for (int d = 0; d < 4; d++) {
            int y = r + dr[d], x = c + dc[d];
            if (y >= 0 && y < R && x >= 0 && x < C && g[y][x] == 1) {
                g[y][x] = 2;            // rotten from now on: marked on enqueue
                t[y][x] = *minutes = t[r][c] + 1;
                fresh--;
                qr[rear] = y;
                qc[rear++] = x;
            }
        }
    }
    return fresh == 0;
}

int main(void) {
    int land[R][C] = {{1, 1, 0, 0, 0}, {1, 0, 0, 1, 1}, {0, 0, 1, 1, 0}, {0, 1, 0, 1, 0}};
    int box[R][C] = {{2, 1, 1, 0, 1}, {1, 1, 0, 1, 1}, {0, 1, 1, 1, 0}, {0, 0, 0, 1, 2}};
    int largest, t[R][C], minutes;
    int count = islands(land, &largest);    // call first: argument order is unspecified
    printf("islands: %d, largest area: %d\n", count, largest);
    if (rot(box, t, &minutes))
        printf("all rotten after %d minutes\n", minutes);
    for (int r = 0; r < R; r++) {
        for (int c = 0; c < C; c++) {
            if (t[r][c] < 0)
                printf("  .");          // no orange ever rots here
            else
                printf("%3d", t[r][c]);
        }
        printf("\n");
    }
    return 0;
}
```

```text output-of="grid.c"
islands: 3, largest area: 5
all rotten after 5 minutes
  0  1  2  .  5
  1  2  .  3  4
  .  3  3  2  .
  .  .  .  1  0
```

</details>

<Quiz id="q7" />

## Choosing between BFS and DFS {#bfs-or-dfs}

Both searches visit the same vertices in $\Theta(V + E)$ time, so the choice depends on the order and on what the search must record.

| need | use | why |
|---|---|---|
| fewest edges to a vertex, minimum moves, spreading by minutes | BFS | it reaches vertices in order of distance |
| cycles, back edges, topological order, nesting | DFS | timestamps and colours describe the call stack |
| reachability, components, flood fill, bipartite test | either | only the set of reached vertices matters |
| a very deep graph, such as a long path | BFS or a stack-based DFS | recursion depth grows with the path |
| a very wide graph, such as a star | DFS | the BFS queue holds a whole layer at once |

BFS stores the current layer and DFS the current path, so their memory can differ greatly. When the answer is "the nearest" anything, BFS is the safe default, since DFS finds some path with no guarantee that it is short.

## Interview questions {#interview}

Each classic traversal question is a pattern from this chapter with a small change.

- **Number of Islands** (LeetCode 200) and **Max Area of Island** (LeetCode 695) are the [flood fill](#flood-fill) loop: count the floods, or keep the largest area. **Flood Fill** (LeetCode 733) is one flood that changes colour; when the new colour equals the old one, return at once, or the search never sees a cell as already done.
- **Rotting Oranges** (LeetCode 994) and **01 Matrix** (LeetCode 542) are [multi-source BFS](#multi-source); in 01 Matrix the sources are the 0-cells.
- **Is Graph Bipartite?** (LeetCode 785) is the [two-colouring](#bipartite); its input may have several components, so the outer loop matters.
- **Find if Path Exists in Graph** (LeetCode 1971) builds adjacency lists from an edge list and runs any traversal from the source.
- **Island Perimeter** (LeetCode 463) looks like a flood fill but needs none: every land cell adds 4 and every pair of adjacent land cells removes 2.
- **Word Search** (LeetCode 79) looks like a grid DFS, but a cell may be used again on a different path, so the mark must be removed when the search backs up. That is [backtracking](/backtracking#word-search), with exponential worst-case time.

**Problem 1 (Clone Graph, LeetCode 133).** Each node of a connected undirected graph holds a value and an array of pointers to its neighbours. Given one node, return a deep copy of the whole graph.

> [!SOLUTION] Show solution
>
> 1. Keep a map from each original node to its copy. With values from 1 to $n$, an array of $n$ pointers indexed by value is enough.
> 2. Copy the given node, record it in the map, and put the original into a queue.
> 3. Dequeue a node $u$. For each neighbour $v$, if $v$ has no copy yet, create the copy, record it and enqueue $v$. Then append the copy of $v$ to the neighbour array of the copy of $u$.
> 4. When the queue is empty, return the copy of the given node.
>
> The map plays the role of the visited mark: a node is copied the first time it is seen, which is marking on enqueue. Each node is copied once and every entry of every neighbour array is copied once, so the time is $\Theta(V + E)$ and the extra space is $\Theta(V)$.

**Problem 2 (Pacific Atlantic Water Flow, LeetCode 417).** A grid gives the height of each cell. Water flows from a cell to a side neighbour of equal or lower height. The Pacific touches the top and left edges and the Atlantic the bottom and right edges. Which cells can send water to both oceans?

> [!SOLUTION] Show solution
>
> 1. Searching downhill from every cell would repeat the work once per cell. Reverse the question: which cells can the Pacific reach by climbing to equal or higher neighbours?
> 2. Run one multi-source search with every cell of the top row and the left column as a source. Move from a cell to a neighbour only if the neighbour is at least as high. Mark everything reached as Pacific.
> 3. Run the same search from the bottom row and the right column, marking Atlantic.
> 4. Report the cells marked twice.
>
> Each search visits each cell at most once, so the time is $\Theta(RC)$, compared with $\Theta((RC)^2)$ for one search per cell. BFS or DFS both work, since only reachability matters.

<Quiz id="q8" />

The next chapter turns to directed graphs, where the finish times of DFS give a [topological order](/topological-sort-and-scc#dfs-order) and the back edges reveal the cycles that make such an order impossible. As a last exercise for this one, run the stack version of DFS on the directed house with the two extra arcs and check that it visits 0, 1, 3, 5, 2, 4, the discovery order of Figure 3.
