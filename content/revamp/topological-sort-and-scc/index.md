---
title: "Directed Graphs: Topological Sort, Cycles and Strongly Connected Components"
slug: "topological-sort-and-scc"
date: "2026-12-14"
updated: "2026-12-14"
description: "A topological order lists the vertices of a directed graph so that every edge points forwards, and it exists exactly when the graph has no cycle. This chapter computes it with Kahn's algorithm and with depth-first search, detects directed cycles with three colours, and splits any directed graph into strongly connected components with Kosaraju's algorithm."
tags: [data-structures, algorithms, graphs, directed-graphs, topological-sort, cycle-detection, strongly-connected-components, c]
series: "Data Structures and Algorithms"
series_order: 41
teaches: [dag, topological-sort-dfs, kahn-algorithm, cycle-detection-directed, strongly-connected-components, kosaraju, tarjan-scc, condensation-dag, course-schedule-application]
mentions: [directed-vs-undirected, in-out-degree, adjacency-matrix, adjacency-list, queue-adt, dfs-recursive, dfs-iterative, dfs-timestamps-edge-classification, cycle-detection-undirected, union-find, dag-shortest-paths, wait-for-graph, priority-queue-adt, recursion-stack-space, strux-workbench]
prerequisites: [introduction-to-graphs, graph-traversal, introduction-to-queues]
merged_from: []
---

A degree programme lists prerequisites: Data Structures needs Programming in C, and Algorithms needs Data Structures. [A build tool](/my-c-file-is-too-big-multifile-source-compilation#incremental-builds) compiles a file only after the files it depends on, and [a package manager](/java-build-tools-maven-gradle#transitive) installs a library only after the libraries it needs. Each of these is a directed graph in which an edge $u \to v$ says that $u$ must come before $v$, and each asks the same question: in what order can everything be done?

This chapter answers the question with two algorithms for topological sorting. The first repeatedly removes a vertex that has no remaining prerequisites, and the second reads the order off a depth-first search. Both also detect the one obstacle to an order, a directed cycle. The second half of the chapter splits any directed graph into strongly connected components, the groups in which every vertex can reach every other, and shows that the components themselves always form a graph without cycles.

**Prerequisites:** [Graphs](/introduction-to-graphs) for directed graphs, in-degrees and adjacency matrices and lists, [graph traversal](/graph-traversal#dfs) for depth-first search and finishing times, and [queues](/introduction-to-queues). The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## Directed acyclic graphs and topological orders {#dag}

Take six tasks numbered 0 to 5 with seven dependencies: $3 \to 0$, $3 \to 1$, $0 \to 2$, $1 \to 2$, $2 \to 5$, $4 \to 1$ and $4 \to 5$. An edge $u \to v$ means that task $u$ must be finished before task $v$ starts. Drawn as they come, the edges cross each other, and it is not obvious where to begin.

> [!DEFINITION] Topological order
> A **topological order** of a directed graph lists every vertex exactly once, so that for every edge $u \to v$ the vertex $u$ comes before $v$. A **directed acyclic graph**, or **DAG**, is a directed graph with no directed cycle.

The order 3, 4, 0, 1, 2, 5 is a topological order of the six tasks. Figure 1 places the vertices on a line in that order, and every edge then points to the right.

![Top: six vertices with the edges 3 to 0, 3 to 1, 0 to 2, 1 to 2, 2 to 5, 4 to 1 and 4 to 5, drawn as they come, with crossing edges. Bottom: the same graph with the vertices on a line in the order 3, 4, 0, 1, 2, 5; every edge is an arc that points from left to right.](figures/tangled.svg)

*Figure 1. The six-task graph and one of its topological orders. On the line, every edge points forwards.*

A topological order is rarely unique. This graph has exactly 5 of them. The last two places always hold 2 and then 5. Among 3, 4, 0 and 1, vertex 1 needs both 3 and 4, and vertex 0 needs only 3. If 4 comes first, 3 must come next, and 0 and 1 follow in either order, which gives 2 orders. If 3 comes first, the remaining 4, 0 and 1 only need 4 before 1, which allows 3 arrangements. That makes 5. The order is unique exactly when every two consecutive vertices in it are joined by an edge. If two consecutive vertices $x, y$ had no edge between them, swapping them would give a second valid order, and if every consecutive pair is an edge, the order is forced by a path through all the vertices.

> [!THEOREM] When a topological order exists
> A directed graph has a topological order if and only if it is a DAG.

> [!PROOF]
> Suppose the graph has a cycle $v_1 \to v_2 \to \dots \to v_k \to v_1$. An order would have to put $v_1$ before $v_2$, $v_2$ before $v_3$, and so on up to $v_k$ before $v_1$, so $v_1$ would come before itself. No order exists.
>
> Now suppose the graph is a DAG. It has a vertex with in-degree 0, a **[source](/introduction-to-graphs#degree)**: start anywhere and keep stepping backwards along an incoming edge. If every vertex had an incoming edge, the walk could go on for $n + 1$ steps and would meet some vertex twice, and the part of the walk between the two visits is a cycle. So the walk stops at a source. Put that source first and delete it with its edges. What remains is still a DAG, so it has a source too, and repeating the step $n$ times lists every vertex with all edges pointing forwards.

The second half of the proof is already an algorithm, and it is the first one in this chapter.

<Quiz id="q1" />

## Kahn's algorithm {#kahn}

Kahn's algorithm keeps, for every vertex, its **in-degree** among the vertices not yet placed: the number of edges that still come into it. A vertex whose count is 0 waits for nobody. All such vertices go into a queue. The algorithm then repeats one step until the queue is empty: take a vertex out of the queue, append it to the order, and delete its outgoing edges by lowering the count of each successor by one. A successor whose count drops to 0 joins the queue.

On the six-task graph the in-degrees of vertices 0 to 5 start as 1, 2, 2, 0, 0, 2, so the queue starts with 3 and 4. The table shows every step; a vertex is freed when its count reaches 0.

| Take | Deleted | Freed | Queue |
|---|---|---|---|
| 3 | 3 → 0, 3 → 1 | 0 | 4, 0 |
| 4 | 4 → 1, 4 → 5 | 1 | 0, 1 |
| 0 | 0 → 2 | none | 1 |
| 1 | 1 → 2 | 2 | 2 |
| 2 | 2 → 5 | 5 | 5 |
| 5 | none | none | empty |

The vertices leave the queue in the order 3, 4, 0, 1, 2, 5, the order of Figure 1. The function below stores the graph as an adjacency matrix, with `adj[u][v]` equal to 1 for an edge $u \to v$, and returns how many vertices it placed.

```c id="kahn-core"
// fill topo[] so that every edge points forwards; return how many
// vertices were placed (fewer than n means there is a cycle)
int topo_kahn(int n, int topo[])
{
    int indeg[MAXV] = {0}, queue[MAXV];
    int front = 0, rear = 0, done = 0;
    for (int u = 0; u < n; u++)
        for (int v = 0; v < n; v++)
            if (adj[u][v])
                indeg[v]++;
    for (int v = 0; v < n; v++)
        if (indeg[v] == 0)
            queue[rear++] = v;
    while (front < rear) {
        int u = queue[front++];
        topo[done++] = u;
        for (int v = 0; v < n; v++)
            if (adj[u][v] && --indeg[v] == 0)
                queue[rear++] = v;
    }
    return done;
}
```

<details><summary>Full program</summary>

```c title="kahn.c"
#include <stdio.h>

#define MAXV 10

int adj[MAXV][MAXV];   // adj[u][v] is 1 when there is an edge u -> v

void load(int n, int m, const int e[][2])
{
    for (int u = 0; u < n; u++)
        for (int v = 0; v < n; v++)
            adj[u][v] = 0;
    for (int i = 0; i < m; i++)
        adj[e[i][0]][e[i][1]] = 1;
}

// fill topo[] so that every edge points forwards; return how many
// vertices were placed (fewer than n means there is a cycle)
int topo_kahn(int n, int topo[])
{
    int indeg[MAXV] = {0}, queue[MAXV];
    int front = 0, rear = 0, done = 0;
    for (int u = 0; u < n; u++)
        for (int v = 0; v < n; v++)
            if (adj[u][v])
                indeg[v]++;
    for (int v = 0; v < n; v++)
        if (indeg[v] == 0)
            queue[rear++] = v;
    while (front < rear) {
        int u = queue[front++];
        topo[done++] = u;
        for (int v = 0; v < n; v++)
            if (adj[u][v] && --indeg[v] == 0)
                queue[rear++] = v;
    }
    return done;
}

void run(int n, int m, const int e[][2])
{
    int topo[MAXV];
    load(n, m, e);
    int done = topo_kahn(n, topo);
    for (int i = 0; i < done; i++)
        printf(i ? " %d" : "%d", topo[i]);
    printf("\n%d of %d placed\n", done, n);
}

int main(void)
{
    const int tangled[][2] = {{3, 0}, {3, 1}, {0, 2}, {1, 2}, {2, 5}, {4, 1}, {4, 5}};
    const int looped[][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 1}, {0, 4}, {4, 5}};
    run(6, 7, tangled);
    run(6, 6, looped);
    return 0;
}
```

</details>

```text output-of="kahn.c"
3 4 0 1 2 5
6 of 6 placed
0 4 5
3 of 6 placed
```

The first two lines are the six-task graph. The second graph, called the looped graph from here on, has the edges $0 \to 1$, $1 \to 2$, $2 \to 3$, $3 \to 1$, $0 \to 4$ and $4 \to 5$, and contains the cycle $1 \to 2 \to 3 \to 1$. Kahn's algorithm places 0, 4 and 5, and then the queue runs empty with 3 of the 6 vertices left over.

<StruxReplay input="verify/strux/kahn-tangled.json" label="Watch Kahn's algorithm order the six tasks in Strux" />

**The count is a cycle test.** Kahn's algorithm places all $n$ vertices exactly when the graph is a DAG. If there is a cycle and some of its vertices were placed, look at the first of them when it entered the queue. Its predecessor on the cycle was not placed yet, so the edge from it was still counted and the count could not have been 0. So no vertex of a cycle is ever placed. Conversely, if the queue runs empty with vertices left, every leftover vertex still has an incoming edge, and that edge comes from another leftover, because edges from placed vertices were deleted. Walking backwards inside the leftovers must repeat a vertex, which closes a cycle. Every leftover lies on a cycle or can be reached from one, as 1, 2 and 3 do in the looped graph.

**Cost.** With adjacency lists, counting the in-degrees reads every edge once, every vertex enters and leaves the queue once, and every edge is deleted once, when its tail leaves the queue. The time is $\Theta(V + E)$ for $V$ vertices and $E$ edges, and the counts and the queue take $\Theta(V)$ extra space. The matrix version above scans a whole row for each vertex and takes $\Theta(V^2)$ time, which suits small graphs and is the version Strux animates. The program in [the course schedule section](#course-schedule) uses lists.

When several vertices wait in the queue, any of them may go next. A queue gives the order above, and a stack would give another valid order. A [priority queue](/heaps-priority-queues-and-heapsort#pq-adt) that always releases the smallest label gives the lexicographically smallest topological order, at a cost of $O(V \log V + E)$ with a binary heap, because each vertex enters and leaves the heap once and each edge only lowers a count.

<Quiz id="q2" />

## Topological order from depth-first finishing times {#dfs-order}

A depth-first search calls `visit(u)`, which marks $u$, visits each unvisited successor in turn, and then **finishes** $u$, the moment at which [the DFS of the previous chapter](/graph-traversal#dfs) records a finish time. A vertex finishes only after everything reachable from it through unvisited vertices has finished. In a DAG this gives a second way to sort.

> [!THEOREM] Finishing times in a DAG
> In a DAG, for every edge $u \to v$, the vertex $v$ finishes before $u$. Listing the vertices in reverse order of finishing therefore gives a topological order.

> [!PROOF]
> Look at the moment the search at $u$ examines the edge $u \to v$. If $v$ has not been reached, the search visits $v$ inside the call for $u$, so $v$ finishes first. If $v$ has already finished, it finished first. The remaining case is that $v$ has been reached but not finished. Then $v$ is an ancestor of $u$ in the current chain of calls, so there is a path from $v$ to $u$, and with the edge $u \to v$ it closes a cycle. A DAG has none, so this case cannot happen.

The function below records each vertex when it finishes and then prints the record backwards. Pushing finished vertices onto a stack and popping them all gives the same order.

```c id="topo-dfs-core"
void visit(int n, int u)
{
    visited[u] = 1;
    for (int v = 0; v < n; v++)
        if (adj[u][v] && !visited[v])
            visit(n, v);
    order[count++] = u;   // every vertex u points to is already finished
}

// print a topological order: the reverse of the finishing order
void topo_dfs(int n)
{
    for (int u = 0; u < n; u++)
        if (!visited[u])
            visit(n, u);
    printf("finish order:");
    for (int i = 0; i < count; i++)
        printf(" %d", order[i]);
    printf("\ntopological order:");
    while (count > 0)
        printf(" %d", order[--count]);
    printf("\n");
}
```

<details><summary>Full program</summary>

```c title="topo_dfs.c"
#include <stdio.h>

#define MAXV 10

int adj[MAXV][MAXV];   // adj[u][v] is 1 when there is an edge u -> v
int visited[MAXV];
int order[MAXV];       // vertices in the order they finish
int count = 0;

void visit(int n, int u)
{
    visited[u] = 1;
    for (int v = 0; v < n; v++)
        if (adj[u][v] && !visited[v])
            visit(n, v);
    order[count++] = u;   // every vertex u points to is already finished
}

// print a topological order: the reverse of the finishing order
void topo_dfs(int n)
{
    for (int u = 0; u < n; u++)
        if (!visited[u])
            visit(n, u);
    printf("finish order:");
    for (int i = 0; i < count; i++)
        printf(" %d", order[i]);
    printf("\ntopological order:");
    while (count > 0)
        printf(" %d", order[--count]);
    printf("\n");
}

int main(void)
{
    const int e[][2] = {{3, 0}, {3, 1}, {0, 2}, {1, 2}, {2, 5}, {4, 1}, {4, 5}};
    for (int i = 0; i < 7; i++)
        adj[e[i][0]][e[i][1]] = 1;
    topo_dfs(6);
    return 0;
}
```

</details>

```text output-of="topo_dfs.c"
finish order: 5 2 0 1 3 4
topological order: 4 3 1 0 2 5
```

The search from 0 goes to 2 and then to 5. Vertex 5 has no successors and finishes first, then 2, then 0. The search from 1 finds its only successor 2 already finished, so 1 finishes at once, and 3 and 4 follow in the same way. Read backwards, the record gives 4, 3, 1, 0, 2, 5, another of the five orders of the graph.

<StruxReplay input="verify/strux/topo-dfs-tangled.json" label="Watch the finishing order in Strux" />

Two mistakes are common with this method. The first is to use the order in which the search first reaches the vertices. On the six-task graph that order is 0, 2, 5, 1, 3, 4, and the edge $1 \to 2$ points backwards in it. Only the finishing order, reversed, is safe.

The second is to forget that the theorem assumes a DAG. The procedure prints an order for any graph. On the looped graph it prints 0, 4, 5, 1, 2, 3, in which the edge $3 \to 1$ points backwards, and nothing in the output warns about it. Combine it with the cycle test of the next section, or use Kahn's count.

Both methods take $\Theta(V + E)$ time with adjacency lists. The recursive search can go as deep as $V$ calls on a long chain of dependencies, which may overflow the call stack for large graphs; Kahn's algorithm has no recursion at all, and the [iterative depth-first search](/graph-traversal#dfs-iterative) is the other way out.

<Quiz id="q3" />

## Detecting a cycle in a directed graph {#cycle}

In an undirected graph, [a depth-first search finds a cycle](/graph-traversal#cycle-undirected) exactly when it meets an already visited vertex other than the parent it came from. In a directed graph that test gives false alarms. Take the diamond with edges $0 \to 1$, $0 \to 2$, $1 \to 3$, $2 \to 3$ and $3 \to 4$. The search from 0 reaches 3 through 1, finishes 4 and 3, returns to 0, and then reaches 3 again through 2. Vertex 3 is visited and is not the parent of 2, yet the graph has no cycle: two paths lead into 3, and nothing leads back.

What matters is whether the visited vertex is still on the current chain of calls. The search therefore gives every vertex one of the three colours of [depth-first search](/graph-traversal#dfs):

- **white**: not reached yet;
- **grey**: reached, and its call is still running, so it lies on the current path;
- **black**: finished, so everything reachable from it has been explored.

> [!THEOREM] Back edges and cycles
> A directed graph has a cycle if and only if a depth-first search finds an edge $u \to v$ whose head $v$ is grey. Such an edge is a **back edge**, as in [the edge classes](/graph-traversal#edge-classes) of depth-first search.

> [!PROOF]
> If $v$ is grey when the search at $u$ examines $u \to v$, then $v$ is an ancestor of $u$, so the chain of calls from $v$ down to $u$ followed by the edge $u \to v$ is a cycle.
>
> Conversely, suppose there is a cycle, and let $v$ be the first of its vertices that the search reaches. At that moment all other vertices of the cycle are white, and following the cycle from $v$ reaches each of them through white vertices. By the white-path property of [depth-first search](/graph-traversal#edge-classes), all of them are reached and finished before $v$ finishes. In particular the vertex $u$ just before $v$ on the cycle examines its edge $u \to v$ while $v$ is still grey.

Figure 2 shows both situations. In the looped graph the search turns 0, 1, 2 and 3 grey, and at 3 the edge $3 \to 1$ reaches grey 1. In the diamond, the edge $2 \to 3$ reaches 3 after 3 has turned black, which only means that 3 was finished along another path.

![Top: the graph with edges 0 to 1, 1 to 2, 2 to 3, 3 to 1, 0 to 4 and 4 to 5 while the search is at vertex 3. Vertices 0, 1, 2 and 3 are grey, 4 and 5 are white, and the edge 3 to 1 is red because it reaches the grey vertex 1: a cycle. Bottom: the diamond with edges 0 to 1, 0 to 2, 1 to 3, 2 to 3 and 3 to 4 while the search is at vertex 2. Vertices 0 and 2 are grey, 1, 3 and 4 are black, and the blue edge 2 to 3 reaches the black vertex 3, which is not a cycle.](figures/colours.svg)

*Figure 2. An edge to a grey vertex closes a cycle. An edge to a black vertex does not.*

The function `cyclic` searches from $u$ and returns 1 as soon as it meets a grey vertex. The function `has_cycle` starts it from every vertex that is still white, because a cycle need not be reachable from vertex 0.

```c id="cycle-core"
int cyclic(int n, int u)
{
    colour[u] = GREY;
    for (int v = 0; v < n; v++)
        if (adj[u][v]) {
            if (colour[v] == GREY)
                return 1;                  // back edge: v is on the path
            if (colour[v] == WHITE && cyclic(n, v))
                return 1;
        }
    colour[u] = BLACK;
    return 0;
}

int has_cycle(int n)
{
    for (int u = 0; u < n; u++)
        if (colour[u] == WHITE && cyclic(n, u))
            return 1;
    return 0;
}
```

<details><summary>Full program</summary>

```c title="cycle.c"
#include <stdio.h>

#define MAXV 10
#define WHITE 0   // not reached yet
#define GREY  1   // on the current path
#define BLACK 2   // finished: nothing below it leads back

int adj[MAXV][MAXV];   // adj[u][v] is 1 when there is an edge u -> v
int colour[MAXV];

int cyclic(int n, int u)
{
    colour[u] = GREY;
    for (int v = 0; v < n; v++)
        if (adj[u][v]) {
            if (colour[v] == GREY)
                return 1;                  // back edge: v is on the path
            if (colour[v] == WHITE && cyclic(n, v))
                return 1;
        }
    colour[u] = BLACK;
    return 0;
}

int has_cycle(int n)
{
    for (int u = 0; u < n; u++)
        if (colour[u] == WHITE && cyclic(n, u))
            return 1;
    return 0;
}

void test(const char *name, int n, int m, const int e[][2])
{
    for (int u = 0; u < n; u++) {
        colour[u] = WHITE;
        for (int v = 0; v < n; v++)
            adj[u][v] = 0;
    }
    for (int i = 0; i < m; i++)
        adj[e[i][0]][e[i][1]] = 1;
    printf("%s: %s\n", name, has_cycle(n) ? "cycle" : "no cycle");
}

int main(void)
{
    const int looped[][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 1}, {0, 4}, {4, 5}};
    const int diamond[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {3, 4}};
    const int tangled[][2] = {{3, 0}, {3, 1}, {0, 2}, {1, 2}, {2, 5}, {4, 1}, {4, 5}};
    test("looped", 6, 6, looped);
    test("diamond", 5, 5, diamond);
    test("tangled", 6, 7, tangled);
    return 0;
}
```

```text output-of="cycle.c"
looped: cycle
diamond: no cycle
tangled: no cycle
```

</details>

The full program tests three graphs and prints `looped: cycle`, `diamond: no cycle` and `tangled: no cycle`, in agreement with Kahn's count for the first and the last.

<StruxReplay input="verify/strux/cycle-directed-ring.json" label="Watch the three colours find the cycle in Strux" />

To report the cycle as well, record `parent[v] = u` whenever the search goes from $u$ down to $v$. When a back edge $u \to v$ appears, follow the parents from $u$ until $v$. In the looped graph the walk from 3 gives 3, 2, 1, so the cycle is $1 \to 2 \to 3 \to 1$.

Kahn's count and the three colours both detect a cycle in $\Theta(V + E)$ time. Kahn's algorithm needs no recursion and produces an order at the same time. The colours can name an actual cycle, and they extend to the safe-states problem in [the interview section](#interview). [Union-find](/union-find#applications) detects cycles only in undirected graphs: it would report a cycle in the diamond, because it ignores the direction of the edges.

> [!STRUX] Practice in Strux
> - [Topological order (Kahn) against topological order (DFS)](strux:compare/topo-kahn,topo-dfs) runs both methods side by side; load the Tangled preset in each and compare the two orders with the ones above.
> - [Cycle (directed) against cycle (undirected)](strux:compare/cycle-directed,cycle-undirected) shows the two tests next to each other; load a graph with a vertex reached along two paths and see which test raises an alarm.

<Quiz id="q4" />

## Course schedule {#course-schedule}

The best-known form of this chapter is course scheduling. There are $n$ courses numbered from 0 to $n - 1$, and a list of pairs $[a, b]$, each meaning that course $b$ must be taken before course $a$. The first question is whether all courses can be finished. The second asks for one valid order, or an empty array if there is none.

Both are topological sorting. Each pair $[a, b]$ becomes the edge $b \to a$, from the prerequisite to the course that needs it. The first question asks whether the graph is a DAG, and the second asks for Kahn's order. Getting the direction of the edge wrong is the classic bug. Reversing every edge keeps every cycle, so the answer to the first question stays correct, but the order for the second comes out backwards.

The program below stores the graph as adjacency lists in three arrays. Edge $i$ goes to `to[i]`, `nxt[i]` is the next edge in the same list, and `head[b]` is the first edge leaving $b$. Each new edge is inserted at the front of its list.

```c id="schedule-core"
int find_order(int n, int m, const int p[][2], int order[])
{
    int indeg[MAXN] = {0}, queue[MAXN], front = 0, rear = 0, done = 0;
    for (int v = 0; v < n; v++)
        head[v] = -1;
    for (int i = 0; i < m; i++) {     // p[i] = {a, b}: the edge b -> a
        int a = p[i][0], b = p[i][1];
        to[i] = a;
        nxt[i] = head[b];             // edge i goes to the front of b's list
        head[b] = i;
        indeg[a]++;
    }
    for (int v = 0; v < n; v++)
        if (indeg[v] == 0)
            queue[rear++] = v;
    while (front < rear) {
        int u = queue[front++];
        order[done++] = u;
        for (int i = head[u]; i != -1; i = nxt[i])
            if (--indeg[to[i]] == 0)
                queue[rear++] = to[i];
    }
    return done == n;                 // false: a cycle left courses out
}
```

<details><summary>Full program</summary>

```c title="schedule.c"
#include <stdio.h>

#define MAXN 100
#define MAXE 1000

int head[MAXN], nxt[MAXE], to[MAXE];   // adjacency lists in arrays

int find_order(int n, int m, const int p[][2], int order[])
{
    int indeg[MAXN] = {0}, queue[MAXN], front = 0, rear = 0, done = 0;
    for (int v = 0; v < n; v++)
        head[v] = -1;
    for (int i = 0; i < m; i++) {     // p[i] = {a, b}: the edge b -> a
        int a = p[i][0], b = p[i][1];
        to[i] = a;
        nxt[i] = head[b];             // edge i goes to the front of b's list
        head[b] = i;
        indeg[a]++;
    }
    for (int v = 0; v < n; v++)
        if (indeg[v] == 0)
            queue[rear++] = v;
    while (front < rear) {
        int u = queue[front++];
        order[done++] = u;
        for (int i = head[u]; i != -1; i = nxt[i])
            if (--indeg[to[i]] == 0)
                queue[rear++] = to[i];
    }
    return done == n;                 // false: a cycle left courses out
}

void plan(int n, int m, const int p[][2])
{
    int order[MAXN];
    if (!find_order(n, m, p, order)) {
        printf("impossible: the prerequisites contain a cycle\n");
        return;
    }
    for (int i = 0; i < n; i++)
        printf(i ? " %d" : "%d", order[i]);
    printf("\n");
}

int main(void)
{
    const int seven[][2] = {{2, 0}, {2, 1}, {3, 1}, {4, 2}, {4, 3}, {5, 3}, {6, 4}, {6, 5}};
    const int two[][2] = {{1, 0}, {0, 1}};
    plan(7, 8, seven);
    plan(2, 2, two);
    return 0;
}
```

```text output-of="schedule.c"
0 1 3 2 5 4 6
impossible: the prerequisites contain a cycle
```

</details>

The first plan has 7 courses and the pairs $[2, 0]$, $[2, 1]$, $[3, 1]$, $[4, 2]$, $[4, 3]$, $[5, 3]$, $[6, 4]$ and $[6, 5]$, and the program prints the order 0, 1, 3, 2, 5, 4, 6. Course 3 comes out before course 2 because the list of 1 holds the edge to 3 in front of the edge to 2, the later edge having been inserted at the front. The second plan has 2 courses that each require the other, and the program reports it as impossible. The work is $\Theta(n + m)$ for $n$ courses and $m$ pairs, the bound of Kahn's algorithm with lists.

**Problem.** In the seven-course plan, a student may take any number of courses in one semester, provided all their prerequisites were passed in earlier semesters. What is the smallest number of semesters?

> [!SOLUTION] Show solution
>
> 1. Run Kahn's algorithm one layer at a time: a semester takes every course whose count is 0 at its start. The first semester takes 0 and 1, the courses with no prerequisites.
> 2. Deleting their edges brings 2 and 3 to 0, so the second semester takes 2 and 3. That brings 4 and 5 to 0 for the third semester, and 6 for the fourth.
> 3. No plan can do better, because the path $0 \to 2 \to 4 \to 6$ holds 4 courses that must go in 4 different semesters. In general the number of layers equals the number of vertices on a longest path.
> 4. The answer is 4 semesters. If each course also had a duration, the time needed would be the length of the longest path weighted by those durations.

<Quiz id="q5" />

## Strongly connected components {#scc}

A cycle prevents a topological order, but it does not leave the graph without structure. Two vertices $u$ and $v$ are **strongly connected** when there is a path from $u$ to $v$ and a path from $v$ to $u$. Every vertex is strongly connected to itself through the path of length zero. The relation is symmetric by definition, and transitive, because two paths can be joined end to end. It is therefore an equivalence relation, and it splits the vertices into classes, the **strongly connected components** (SCCs). A graph with a single component is called strongly connected, as in [the graphs chapter](/introduction-to-graphs#components).

The running example has 8 vertices and 11 edges: $0 \to 1$, $1 \to 2$, $2 \to 0$, $1 \to 3$, $3 \to 4$, $4 \to 5$, $5 \to 3$, $5 \to 6$, $6 \to 7$, $7 \to 6$ and $2 \to 6$. The cycle $0 \to 1 \to 2 \to 0$ makes A = {0, 1, 2} one component, the cycle $3 \to 4 \to 5 \to 3$ makes B = {3, 4, 5} another, and C = {6, 7} is the third. The edges $1 \to 3$, $2 \to 6$ and $5 \to 6$ run between components, and none of them can be followed back. In a DAG, by contrast, every vertex is a component on its own.

![Top: eight vertices with the edges 0 to 1, 1 to 2, 2 to 0, 1 to 3, 3 to 4, 4 to 5, 5 to 3, 5 to 6, 6 to 7, 7 to 6 and 2 to 6. Three boxes mark the strongly connected components A = {0, 1, 2}, B = {3, 4, 5} and C = {6, 7}. Bottom: the condensation, one node per component, with edges A to B, A to C and B to C; it has no cycle.](figures/scc.svg)

*Figure 3. Three strongly connected components, and the condensation that joins them.*

The **condensation** of a graph has one node per component and an edge from component X to component Y whenever some edge of the graph goes from a vertex of X to a vertex of Y. Here it has the edges A → B, A → C and B → C.

> [!THEOREM] The condensation is a DAG
> For every directed graph, the condensation has no cycle.

> [!PROOF]
> Suppose the condensation had a cycle $X_1 \to X_2 \to \dots \to X_k \to X_1$ of distinct components. Every vertex of $X_1$ reaches every vertex of $X_2$ along the edge between them, and so on around the cycle, so every vertex of these components reaches every other. They would all be one component, which contradicts the assumption that they are distinct.

Every directed graph is therefore a DAG of strongly connected pieces, and everything in this chapter about DAGs applies to the condensation. In an operating system's [wait-for graph](/deadlock-detection-and-recovery#wait-for-graph), the processes that wait on each other in a circle form a component with more than one vertex. A compiler groups functions that call each other in a circle into one component and analyses the components callees first, in reverse topological order of the call graph's condensation, so that every function called from a component is summarised before it.

<Quiz id="q6" />

## Kosaraju's algorithm {#kosaraju}

Searching forwards and backwards from every vertex would find the components in $\Theta(V(V + E))$ time. Kosaraju's algorithm needs only two depth-first searches.

1. **Pass 1.** Run a depth-first search over the whole graph and record the vertices in the order they finish.
2. **Reverse.** Form the **transpose** $G^T$, the graph with every edge reversed. It has the same components, because reversing a pair of paths between $u$ and $v$ gives a pair again.
3. **Pass 2.** Take the vertices in reverse finishing order. From each vertex that has no component yet, search $G^T$ and give every vertex reached that has no component yet the next component number.

On the example, pass 1 starts at 0 and goes to 1 and then to 2. The edge $2 \to 0$ leads to a visited vertex, so the search follows $2 \to 6 \to 7$; 7 finishes, then 6, then 2. Back at 1, the search follows $1 \to 3 \to 4 \to 5$. The edges of 5 lead to visited vertices, so 5, 4 and 3 finish, then 1, then 0. The finishing order is 7, 6, 2, 5, 4, 3, 1, 0.

Pass 2 starts at 0, the last vertex to finish. In $G^T$ it reaches 2, because the graph has $2 \to 0$, and from 2 it reaches 1, so it paints A = {0, 1, 2}. The next vertex without a component in reverse finishing order is 3. The search from 3 reaches 5 and 4. Its reversed edge to 1 leads into A, which is already painted, so it paints only B. The last search starts at 6, reaches 7, and finds 2 and 5 painted, so it paints C.

![The eight-vertex graph with every edge reversed. Pass 2 takes vertices in the reverse of the finishing order 7, 6, 2, 5, 4, 3, 1, 0. The search from 0 paints A = {0, 1, 2}, because in the reversed graph no edge leaves A. The search from 3 paints B = {3, 4, 5}; its reversed edge 3 to 1 leads into A, which is already painted, so it is dashed. The search from 6 paints C = {6, 7}; its reversed edges to 2 and 5 are dashed for the same reason.](figures/kosaraju.svg)

*Figure 4. Pass 2 on the reversed graph. Each search stays inside one component, because every reversed edge that leaves it leads into a component painted earlier.*

**Why it works.** For a component X, let $f(X)$ be the latest finishing time of any vertex in X.

> [!THEOREM] Finishing times of components
> If an edge goes from component X to a different component Y, then $f(X) > f(Y)$.

> [!PROOF]
> Suppose the search reaches X first, at a vertex $x$. At that moment every other vertex of X and every vertex of Y is white and reachable from $x$, so all of them finish before $x$. Then $f(X)$ is the finishing time of $x$, which is later than $f(Y)$.
>
> Suppose instead that the search reaches Y first. No path leads from Y back to X, since X and Y would otherwise be one component. So the search that enters Y finishes all of Y while X is still white, and every vertex of X finishes later.

The vertex that finishes last therefore lies in a component that no edge enters from another component, a source of the condensation. In $G^T$ that component is a sink: no edge leaves it, so the search from that vertex paints exactly that component. Painted vertices then behave as if deleted, the next search starts in a source of what remains, and its reversed edges that leave it lead only into painted components. The components come out in topological order of the condensation: A, B, C.

The theorem is about the latest finishing time in each component, and single vertices can be out of order. Vertex 2 of A finishes before 5, 4 and 3 of B, although A comes before B. This is why a tempting shortcut fails. Running pass 2 on the original graph in plain finishing order starts at 7 and correctly paints {6, 7}, but the next search starts at 2, reaches 0, 1, 3, 4 and 5, and merges A with B.

```c id="scc-core"
// pass 1: depth-first, recording each vertex as it finishes
void fill_order(int n, int u)
{
    visited[u] = 1;
    for (int v = 0; v < n; v++)
        if (adj[u][v] && !visited[v])
            fill_order(n, v);
    order[top++] = u;
}

// pass 2: follow edges backwards (adj[v][u] is v -> u, so u -> v reversed)
void collect(int n, int u, int c)
{
    comp[u] = c;
    for (int v = 0; v < n; v++)
        if (adj[v][u] && comp[v] == -1)
            collect(n, v, c);
}
```

With a matrix the transpose costs nothing: `collect` reads column $u$ of the matrix instead of row $u$. The function `scc` in the full program runs pass 1 from every unvisited vertex, sets every `comp` entry to -1, and then pops the finishing order, calling `collect` with a new number for each vertex that has no component yet.

<details><summary>Full program</summary>

```c title="scc.c"
#include <stdio.h>

#define MAXV 10

int adj[MAXV][MAXV];   // adj[u][v] is 1 when there is an edge u -> v
int visited[MAXV], comp[MAXV];
int order[MAXV], top = 0;   // vertices by finishing time

// pass 1: depth-first, recording each vertex as it finishes
void fill_order(int n, int u)
{
    visited[u] = 1;
    for (int v = 0; v < n; v++)
        if (adj[u][v] && !visited[v])
            fill_order(n, v);
    order[top++] = u;
}

// pass 2: follow edges backwards (adj[v][u] is v -> u, so u -> v reversed)
void collect(int n, int u, int c)
{
    comp[u] = c;
    for (int v = 0; v < n; v++)
        if (adj[v][u] && comp[v] == -1)
            collect(n, v, c);
}

int scc(int n)
{
    int c = 0;
    for (int u = 0; u < n; u++)
        if (!visited[u])
            fill_order(n, u);
    for (int u = 0; u < n; u++)
        comp[u] = -1;
    while (top > 0) {
        int u = order[--top];
        if (comp[u] == -1)
            collect(n, u, c++);
    }
    return c;
}

int main(void)
{
    const int e[][2] = {{0, 1}, {1, 2}, {2, 0}, {1, 3}, {3, 4}, {4, 5},
                        {5, 3}, {5, 6}, {6, 7}, {7, 6}, {2, 6}};
    const int n = 8, m = 11;
    for (int i = 0; i < m; i++)
        adj[e[i][0]][e[i][1]] = 1;
    int c = scc(n);
    printf("finish order:");
    for (int i = 0; i < n; i++)
        printf(" %d", order[i]);
    printf("\n%d strongly connected components\ncomp:", c);
    for (int u = 0; u < n; u++)
        printf(" %d", comp[u]);
    printf("\n");
    return 0;
}
```

</details>

```text output-of="scc.c"
finish order: 7 6 2 5 4 3 1 0
3 strongly connected components
comp: 0 0 0 1 1 1 2 2
```

<StruxReplay input="verify/strux/scc-three.json" label="Watch both passes of Kosaraju's algorithm in Strux" />

With adjacency lists, the two searches and the construction of the reversed lists take $\Theta(V + E)$ time, and the reversed lists take $\Theta(V + E)$ extra space. The matrix version takes $\Theta(V^2)$ time.

> [!DEEPER] Going deeper
> **Tarjan's algorithm** finds the components in a single depth-first search, in the function `strong` of the program below. Each vertex gets a discovery number `idx[u]` and a value `low[u]`, the smallest discovery number it can reach through its subtree and at most one edge to a vertex still on a stack of open vertices. Every reached vertex is pushed on that stack. When `low[u]` equals `idx[u]` after all edges of $u$ are examined, $u$ is the first vertex of its component, and the vertices above it on the stack, down to $u$ itself, form that component.
>
> <details><summary>Full program</summary>
>
> ```c title="tarjan.c"
> #include <stdio.h>
>
> #define MAXV 10
>
> int adj[MAXV][MAXV];   // adj[u][v] is 1 when there is an edge u -> v
> int idx[MAXV], low[MAXV], on_stack[MAXV], comp[MAXV];
> int stack[MAXV], sp = 0, counter = 0, ncomp = 0;
>
> void strong(int n, int u)
> {
>     idx[u] = low[u] = ++counter;          // idx 0 means not reached yet
>     stack[sp++] = u;
>     on_stack[u] = 1;
>     for (int v = 0; v < n; v++) {
>         if (!adj[u][v])
>             continue;
>         if (idx[v] == 0) {                // tree edge: search v first
>             strong(n, v);
>             if (low[v] < low[u])
>                 low[u] = low[v];
>         } else if (on_stack[v] && idx[v] < low[u])
>             low[u] = idx[v];              // edge back into the open component
>     }
>     if (low[u] == idx[u]) {               // u is the first vertex of a component
>         int w;
>         do {
>             w = stack[--sp];
>             on_stack[w] = 0;
>             comp[w] = ncomp;
>         } while (w != u);
>         ncomp++;
>     }
> }
>
> int main(void)
> {
>     const int e[][2] = {{0, 1}, {1, 2}, {2, 0}, {1, 3}, {3, 4}, {4, 5},
>                         {5, 3}, {5, 6}, {6, 7}, {7, 6}, {2, 6}};
>     const int n = 8, m = 11;
>     for (int i = 0; i < m; i++)
>         adj[e[i][0]][e[i][1]] = 1;
>     for (int u = 0; u < n; u++)
>         if (idx[u] == 0)
>             strong(n, u);
>     printf("%d strongly connected components\ncomp:", ncomp);
>     for (int u = 0; u < n; u++)
>         printf(" %d", comp[u]);
>     printf("\n");
>     return 0;
> }
> ```
>
> ```text output-of="tarjan.c"
> 3 strongly connected components
> comp: 2 2 2 1 1 1 0 0
> ```
>
> </details>
>
> On the example the program prints the component numbers 2 2 2 1 1 1 0 0 for vertices 0 to 7. C is closed first, then B, then A: Tarjan's algorithm finishes the components in reverse topological order of the condensation, the opposite of Kosaraju's. It saves the second pass and the transpose.
>
> A variant of the low values finds **bridges** in an undirected graph, the edges whose removal disconnects it. There `low[v]` is the smallest discovery number reachable from the subtree of $v$ using at most one non-tree edge, and the search must skip the edge back to the parent, which would otherwise always give `low[v] <= idx[u]`; no stack is needed. A tree edge $u - v$ is a bridge exactly when `low[v] > idx[u]`, because then nothing below $v$ reaches back to $u$ or above.
>
> Strongly connected components also solve **2-SAT**, the satisfiability of a formula made of clauses with two literals each. Each clause $(a \lor b)$ gives the implications $\lnot a \to b$ and $\lnot b \to a$, and the formula is satisfiable exactly when no variable lies in the same component as its negation. The general problem with three literals per clause is [NP-complete](/p-np-and-intractability#np-complete).

> [!STRUX] Practice in Strux
> - [Strongly connected components](strux:topic/scc) has the presets One ring, No cycles and Two loops; predict the number of components of each before playing, and check that the ring gives 1 component and the graph without cycles one per vertex.
> - [Strongly connected components against topological order (DFS)](strux:compare/scc,topo-dfs) runs both on one graph; load the six-task graph and see that every component is a single vertex.

<Quiz id="q7" />

## Two more uses of the tools {#interview}

Scheduling is solved [above](#course-schedule), and "detect a cycle in a directed graph" is the three-colour search or Kahn's count. Two more problems use the same tools.

**Problem.** Safe vertices: a vertex is terminal if it has no outgoing edges, and safe if every path that starts at it ends at a terminal vertex. Return the safe vertices in increasing order. Which vertices of the looped graph are safe, and how is the answer computed in general?

> [!SOLUTION] Show solution
>
> 1. A vertex is unsafe exactly when some path from it reaches a cycle, because a path can go round a cycle forever and never end.
> 2. Run the three-colour search from every white vertex, without stopping at the first cycle. When `cyclic` finds a back edge it returns at once, and every vertex on the current path stays grey forever. Those vertices all reach the cycle, so they are unsafe. A later search that meets a grey vertex also reaches a cycle and also stays grey.
> 3. The vertices that end black are exactly the safe ones. In the looped graph the search from 0 leaves 0, 1, 2 and 3 grey, and the search from 4 turns 5 and then 4 black, so the safe vertices are 4 and 5.
> 4. The work is $\Theta(V + E)$. Kahn's algorithm on the reversed graph gives the same set: starting from the terminal vertices, it repeatedly removes vertices all of whose successors have been removed.

**Problem.** The alphabet behind a sorted list: words in an unknown alphabet are given in sorted order, and the task is to find an order of the letters consistent with them. What order do the words "ba", "bc", "ac", "cab" give?

> [!SOLUTION] Show solution
>
> 1. Compare each word with the next one. The first position where they differ gives an edge from the letter of the first word to the letter of the second; later positions say nothing.
> 2. "ba" and "bc" first differ at a and c, so $a \to c$. "bc" and "ac" give $b \to a$. "ac" and "cab" give $a \to c$ again.
> 3. A topological sort of the letters b, a, c with these edges gives the alphabet "bac".
> 4. Two inputs have no answer. A cycle among the letters makes the sort fail. A word followed by its own proper prefix, such as "abc" before "ab", can never be sorted, and must be rejected before any edge is built.

<Quiz id="q8" />

> [!NOTE] Practice
> - [Can all tasks be finished?](/topological-sort-problems-1#lc207); [An order for the tasks](/topological-sort-problems-1#lc210)
> - [The alphabet behind a sorted list](/topological-sort-problems-3#lc269)
> - Harder: [Earliest finish of tasks with prerequisites, run in parallel](/topological-sort-problems-4#lc2050), and the other chapters of [this pattern](/topological-sort-problems-4).
> - Elsewhere: [Links whose failure splits the network](/graph-traversal-problems-6#lc1192)

A topological order is also the first step of other algorithms on DAGs. In [shortest paths](/shortest-paths#dag), relaxing the edges of each vertex in topological order finds every shortest distance in a DAG in one pass, even with negative edge weights.

The next chapter, [union-find](/union-find#growing-graph), returns to undirected graphs and keeps track of their connected components while edges keep arriving.
