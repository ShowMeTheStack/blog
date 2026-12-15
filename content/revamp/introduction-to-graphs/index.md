---
title: "Graphs: Definitions and Representations"
slug: "introduction-to-graphs"
date: "2024-09-25T18:51:08.521Z"
updated: "2026-12-14"
description: "The vocabulary of graphs (directed and weighted edges, degrees and the handshake lemma, walks, paths and cycles, components, subgraphs and trees) and the four ways to store a graph in C, with the cost of each."
tags: [data-structures, algorithms, graphs, adjacency-matrix, adjacency-list, handshake-lemma, trees]
series: "dsa"
series_order: 39
teaches: [graph-definitions, directed-vs-undirected, weighted-graphs, in-out-degree, handshake-lemma, walk-trail-path-cycle-circuit, connected-components, subgraph-vs-induced-subgraph, trees-and-forests-as-graphs, adjacency-matrix, adjacency-list, incidence-matrix, edge-list, representation-tradeoffs]
mentions: [big-theta, space-complexity, insert-at-head, self-referential-struct, dynamic-array, tree-terminology, n-minus-1-edges, bfs, dfs-recursive, finding-connected-components, union-find, strongly-connected-components, dag, kruskal, prim, dijkstra-array, negative-edges-and-bellman-ford, resource-allocation-graph]
prerequisites: [introduction-to-linked-lists, introduction-to-trees, performance-of-algorithms]
merged_from: [introduction-to-graphs]
---

A road map, a group of friends, the pages of the web and the courses of a degree with their prerequisites all have the same shape: a set of things, and connections between pairs of them. A graph is the data structure for that shape. Once a problem is drawn as a graph, one toolbox of algorithms applies to it. [Graph traversal](/graph-traversal) finds everything that can be reached, [shortest-path algorithms](/shortest-paths) find the best route, and [minimum spanning trees](/minimum-spanning-trees) find the cheapest way to connect everything. Operating systems draw graphs too: a [resource-allocation graph](/deadlock#rag) shows which process waits for which resource.

This chapter fixes the vocabulary that those algorithms use, and then stores one small graph in memory in four different ways, with the cost of each.

**Prerequisites:** [singly linked lists](/introduction-to-linked-lists) for the nodes and pointers of adjacency lists, [trees](/introduction-to-trees) for tree vocabulary, and [asymptotic analysis](/performance-of-algorithms) for the $\Theta$ notation of the costs.

## Vertices and edges {#definitions}

A **graph** $G = (V, E)$ consists of a set $V$ of **vertices** (also called nodes) and a set $E$ of **edges**. Each edge joins two vertices, its **endpoints**. Two vertices joined by an edge are **adjacent**, or **neighbours**, and the edge is **incident** to both of them. Programs number the vertices from 0, so that a vertex can index an array. In cost formulas the letters $V$ and $E$ also stand for the number of vertices and the number of edges, so $\Theta(V + E)$ means time proportional to $|V| + |E|$.

The running example of this chapter is the **house graph** on the left of Figure 1. It has six vertices and seven edges:

$$
\begin{aligned}
V &= \{0, 1, 2, 3, 4, 5\},\\
E &= \bigl\{\{0,1\}, \{0,2\}, \{1,3\}, \{2,3\},\\
  &\qquad \{2,4\}, \{3,5\}, \{4,5\}\bigr\}.
\end{aligned}
$$

![Left: six vertices 0 to 5 joined by seven undirected edges 0-1, 0-2, 1-3, 2-3, 2-4, 3-5 and 4-5, with the degree of each vertex beside it: 2, 2, 3, 3, 2 and 2. Right: the same picture with every edge turned into an arrow from the smaller number to the larger, and beside each vertex its in-degree and out-degree: in 0 and out 2 at vertex 0, in 1 and out 1 at 1, in 1 and out 2 at 2, in 2 and out 1 at 3, in 1 and out 1 at 4, and in 2 and out 0 at 5.](figures/house.svg)

*Figure 1. The house graph, undirected with the degrees (left) and directed with the in-degrees and out-degrees (right).*

A **simple graph** has at most one edge between two vertices and no edge from a vertex to itself. An edge from a vertex to itself is a **self-loop**, and two or more edges between the same pair are **parallel edges**. A graph that allows them is a **multigraph**. Graphs in this series are simple unless a section says otherwise.

The number of edges of a simple graph is limited. Each edge is a pair of distinct vertices, so there are at most

$$
\binom{V}{2} = \frac{V(V-1)}{2}
$$

edges. The graph that has all of them is the **complete graph** $K_V$. For six vertices that is 15 edges, of which the house uses 7. A graph whose number of edges is close to the maximum is called **dense**, and one with only $O(V)$ edges is called **sparse**. A road map is sparse, since each junction meets only a handful of roads. Density decides how a graph should be stored.

## Directed and undirected graphs {#directed}

In an **undirected graph**, an edge is an unordered pair $\{u, v\}$, and it can be used in both directions. Friendship on a social network and a two-way road work this way. In a **directed graph**, or **digraph**, each edge is an ordered pair $(u, v)$, drawn as an arrow from its **tail** $u$ to its **head** $v$. Directed edges are also called **arcs**. Following an account, a hyperlink, a one-way street, and "course $u$ must be taken before course $v$" are all directed. The arc $(u, v)$ says nothing about $(v, u)$, so a connection that works both ways takes two arcs.

A simple digraph has at most $V(V-1)$ arcs, twice the undirected bound, because $(u, v)$ and $(v, u)$ are different arcs. The right half of Figure 1 is the **directed house**: each edge of the house now points from its smaller endpoint to its larger one.

An undirected graph can always be treated as a directed graph with two arcs, one each way, for every edge, and the adjacency matrix and lists store an undirected edge in exactly that way, at twice the memory of an arc.

## Weighted graphs {#weighted}

A **weighted graph** carries a number $w(e)$ on every edge: the length of a road, the price of a flight, the delay of a network link. The **weight** of a route is the sum of the weights of its edges. Weights may be zero or negative (a refund, a drop in height), and [shortest-path algorithms](/shortest-paths#negative-edges) have to treat negative weights with care.

An unweighted graph behaves like a weighted graph in which every edge weighs 1, so the length of a route is its number of edges. That is why [breadth-first search](/graph-traversal#bfs-shortest) finds shortest routes in an unweighted graph but not in a weighted one. How each representation stores weights is explained in [storing weights](#storing-weights).

## Degree and the handshake lemma {#degree}

The **degree** $\deg(v)$ of a vertex $v$ in an undirected graph is the number of edges incident to it. A self-loop counts twice, because it touches $v$ at both of its ends. A vertex of degree 0 is **isolated**, and a vertex of degree 1 is a **leaf** (or pendant vertex). In the house, vertices 2 and 3 have degree 3, and the other four vertices have degree 2.

The degrees of the house add up to

$$
2 + 2 + 3 + 3 + 2 + 2 = 14,
$$

which is exactly twice its 7 edges. This holds in every graph.

> [!THEOREM] Handshake lemma
> In every undirected graph, $\displaystyle\sum_{v \in V} \deg(v) = 2|E|$.

> [!PROOF]
> Count the pairs (vertex, edge) in which the edge touches the vertex. Counting vertex by vertex gives the sum of the degrees. Counting edge by edge gives two pairs per edge, one for each end; a self-loop gives two pairs as well, which is why its vertex counts it twice. Both counts describe the same set of pairs, so they are equal.

The name comes from a party: if every guest reports how many hands they shook, the reports add up to twice the number of handshakes. Since the sum is even, and a sum of integers is even only when it has an even number of odd terms, **every graph has an even number of vertices of odd degree**. In the house, the odd vertices are 2 and 3.

In a directed graph, each vertex has an **in-degree** $\deg^-(v)$, the number of arcs that enter it, and an **out-degree** $\deg^+(v)$, the number of arcs that leave it. Every arc leaves exactly one vertex and enters exactly one, so

$$
\sum_{v \in V} \deg^-(v) = \sum_{v \in V} \deg^+(v) = |E|.
$$

In the directed house, the in-degrees 0, 1, 1, 2, 1, 2 and the out-degrees 2, 1, 2, 1, 1, 0 each add up to 7. Vertex 0 has in-degree 0, which makes it a **source**, and vertex 5 has out-degree 0, which makes it a **sink**.

Computing every degree needs only the list of edges. The program below stores the house as an **edge list**, an array of pairs that gets its own section later, and adds one to the counter at each end of every edge.

```c title="degrees.c"
#include <stdio.h>

struct edge { int u, v; };

// deg[x] = the number of edges that touch x
void degrees(int n, int m, const struct edge e[], int deg[]) {
    for (int i = 0; i < n; i++)
        deg[i] = 0;
    for (int i = 0; i < m; i++) {
        deg[e[i].u]++;
        deg[e[i].v]++;
    }
}

int main(void) {
    struct edge house[] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {2, 4}, {3, 5}, {4, 5}};
    int n = 6, m = 7, deg[6], sum = 0;
    degrees(n, m, house, deg);
    for (int x = 0; x < n; x++) {
        printf("deg(%d) = %d\n", x, deg[x]);
        sum += deg[x];
    }
    printf("sum = %d, edges = %d\n", sum, m);
    return 0;
}
```

```text output-of="degrees.c"
deg(0) = 2
deg(1) = 2
deg(2) = 3
deg(3) = 3
deg(4) = 2
deg(5) = 2
sum = 14, edges = 7
```

<StruxReplay input="verify/strux/graph-degrees.json" label="Watch the degrees being counted in Strux" />

The first loop clears $V$ counters and the second visits each of the $E$ edges once, so all the degrees together cost $\Theta(V + E)$ time. For a directed graph, the same loop with `out[e[i].u]++` and `in[e[i].v]++` gives both kinds of degree.

**Problem.** At a party of 7 people, can every person shake hands with exactly 3 of the others?

> [!SOLUTION] Show solution
>
> 1. Draw one vertex per person and one edge per handshake. The question asks for a simple graph with 7 vertices, all of degree 3.
> 2. The degrees of such a graph would add up to
>
>    $$
>    7 \times 3 = 21,
>    $$
>
>    an odd number.
> 3. By the handshake lemma the sum of the degrees is $2|E|$, which is even. So no such party exists.
> 4. With 8 people it is possible. Put them at the corners of a cube and let each shake hands with the 3 people at the other ends of the cube's edges at that corner. There are $8 \times 3 / 2 = 12$ handshakes, one per edge of the cube.

<Quiz id="q1" />

## Walks, trails, paths, cycles and circuits {#walks}

Several words describe a route through a graph, and they differ in what the route may repeat. Textbooks do not all use the same names, so this section fixes the ones this series uses.

A **walk** of length $k$ is a sequence of vertices $v_0, v_1, \dots, v_k$ in which each consecutive pair is joined by an edge; in a digraph, by an arc from $v_i$ to $v_{i+1}$. The length counts edges, so a single vertex is a walk of length 0. A walk is **closed** if $k \ge 1$ and $v_0 = v_k$. The other four words restrict what may repeat.

| name | vertices may repeat | edges may repeat | closed |
|---|---|---|---|
| walk | yes | yes | either |
| trail | yes | no | either |
| path | no | no | no |
| circuit | yes | no | yes |
| cycle | only the start, at the end | no | yes |

A **trail** never uses an edge twice. A **path** never visits a vertex twice, and therefore never uses an edge twice either. A **circuit** is a closed trail. A **cycle** is a circuit whose only repeated vertex is the start, which it returns to at the end. In a simple undirected graph, a cycle has length at least 3, because the closed walk 0, 1, 0 uses the edge $\{0, 1\}$ twice. In a digraph, the arcs $(u, v)$ and $(v, u)$ form a cycle of length 2. A graph with no cycle is **acyclic**.

Here is one example of each on the house.

- 0, 1, 3, 2, 0, 1 is a walk of length 5. It is not a trail, because it uses the edge $\{0, 1\}$ twice.
- 0, 1, 3, 2, 4, 5, 3 is a trail of length 6. It is not a path, because it visits vertex 3 twice.
- 0, 1, 3, 5 is a path of length 3.
- 0, 1, 3, 2, 0 is a cycle of length 4.

Every circuit in the house is a cycle. A closed trail that passes through a vertex twice arrives and leaves twice, so it uses four different edges at that vertex, and no vertex of the house has degree 4. The bow tie of Figure 2 has a vertex of degree 4. The closed trail 0, 1, 2, 3, 4, 2, 0 uses each of its six edges once and passes through vertex 2 twice, so it is a circuit but not a cycle.

![Five vertices: a triangle 0, 1, 2 on the left and a triangle 2, 3, 4 on the right, sharing vertex 2. Arrows numbered 1 to 6 follow the closed trail 0, 1, 2, 3, 4, 2, 0, which uses each of the six edges once and passes through vertex 2 twice.](figures/circuit.svg)

*Figure 2. A circuit that is not a cycle: the numbered arrows use every edge once and pass through vertex 2 twice.*

One fact about walks is used constantly: **every walk from $u$ to $v$ contains a path from $u$ to $v$**. If a walk visits some vertex twice, cut out everything between the two visits. What remains is a shorter walk with the same ends. Repeat until no vertex repeats, and the result is a path. So "$v$ can be reached from $u$" means the same thing for walks and for paths, and a shortest walk between two vertices is always a path.

> [!DEEPER] Going deeper
> - **Other names.** Some textbooks, including CLRS, say "path" for what this chapter calls a walk and "simple path" for a path, and some call a circuit a "closed trail" or a "tour". When you read a problem statement, check which meaning it uses.
> - **Euler circuits.** A circuit that uses every edge of a connected graph exactly once exists exactly when every vertex has even degree, as Euler noted for the seven bridges of Königsberg. A trail that uses every edge once and is not closed exists exactly when there are two odd vertices, and it runs from one to the other. The handshake lemma explains why the count is never one. The house has the odd vertices 2 and 3, so it has no Euler circuit, but it has the trail 2, 0, 1, 3, 2, 4, 5, 3.
> - **Hamiltonian cycles.** A cycle that visits every vertex once (the house has 0, 1, 3, 5, 4, 2, 0) sounds like the same kind of question. It is very different: Euler's condition is checked in $\Theta(V + E)$ time, while deciding whether a Hamiltonian cycle exists is [NP-complete](/p-np-and-intractability#gallery), and no polynomial-time algorithm for it is known.

<Quiz id="q2" />

## Connected graphs and components {#components}

A vertex $v$ is **reachable** from $u$ if there is a path from $u$ to $v$. An undirected graph is **connected** if every vertex is reachable from every other vertex.

In an undirected graph, reachability is an equivalence relation. Every vertex reaches itself by a path of length 0. A path from $u$ to $v$, read backwards, goes from $v$ to $u$. And a path from $u$ to $v$ followed by a path from $v$ to $w$ is a walk from $u$ to $w$, which contains a path. So reachability splits the vertices into classes. A **connected component** is one class together with all the edges between its vertices. Equivalently, it is a maximal connected subgraph, one that cannot grow and stay connected. An isolated vertex is a component by itself.

The graph of Figure 3 has 7 vertices, 5 edges and 3 components, with the vertex sets $\{0, 1, 2\}$, $\{3, 4, 5\}$ and $\{6\}$. The house is connected, so it has a single component.

![Seven vertices. Vertices 0, 1 and 2 form a triangle, vertices 3, 4 and 5 form a path 3-4-5, and vertex 6 has no edges. A dashed box surrounds each of the three components.](figures/components.svg)

*Figure 3. A graph with three connected components, each in a dashed box.*

No edge joins two different components. A traversal started at any vertex therefore reaches exactly that vertex's component, which is how [graph traversal](/graph-traversal#components) finds all the components in $\Theta(V + E)$ time. [Union-find](/union-find) finds them while the edges arrive one at a time.

Connectivity has two versions in a digraph. A digraph is **strongly connected** if every vertex can reach every other vertex along the arrows, and **weakly connected** if it is connected when the arrows are ignored. The directed house is weakly connected but not strongly connected, because no arc leaves vertex 5 and no arc enters vertex 0. The pieces of a digraph in which everything reaches everything are its [strongly connected components](/topological-sort-and-scc#scc).

> [!DEEPER] Going deeper
> A classic interview fact: a simple graph with $V$ vertices and more than $\binom{V-1}{2}$ edges must be connected. Suppose it is not. Then one component has some number $k$ of vertices, with $1 \le k \le V - 1$, and no edge joins those $k$ vertices to the other $V - k$. There are at most
>
> $$
> \binom{k}{2} + \binom{V-k}{2}
> $$
>
> edges. This is a convex function of $k$, so it is largest at the ends of the range, $k = 1$ or $k = V - 1$, where it equals $\binom{V-1}{2}$. The bound is tight: a complete graph on $V - 1$ vertices plus one isolated vertex has exactly $\binom{V-1}{2}$ edges and is not connected. With 6 vertices, 10 edges still allow a disconnected graph, and any 11 edges force a connected one.

## Subgraphs and induced subgraphs {#subgraphs}

A **subgraph** of $G = (V, E)$ is a graph $H = (V', E')$ with $V' \subseteq V$ and $E' \subseteq E$ in which every edge of $E'$ has both endpoints in $V'$. In words: drop some vertices together with the edges at them, and then drop any further edges you like. A **spanning subgraph** keeps every vertex, $V' = V$.

The subgraph **induced** by a set of vertices $S$, written $G[S]$, has the vertex set $S$ and every edge of $G$ whose two endpoints are both in $S$. Among all the subgraphs with the vertex set $S$, it is the only one that drops no edge it could keep. A problem that speaks of "the subgraph on these vertices" usually means the induced one, and properties such as "these vertices are all adjacent to each other" (a clique) are properties of induced subgraphs.

Figure 4 shows three subgraphs of the house. The left one has the vertices 0, 1, 2, 3 and only the edges $\{0, 1\}$ and $\{1, 3\}$. It is a subgraph but not an induced one, because it leaves out $\{0, 2\}$ and $\{2, 3\}$ although both ends of each are present. The middle one is the induced subgraph $G[\{0, 1, 2, 3\}]$, which is the cycle 0, 1, 3, 2, 0. If the induced subgraph on $S$ has $k$ edges, then $S$ carries $2^k$ subgraphs, one for each choice of edges to keep, and exactly one of them is induced. For $S = \{0, 1, 2, 3\}$ that gives $2^4 = 16$ subgraphs. The right one is a spanning tree, the subject of the next section.

![Three copies of the house graph. Left, a subgraph: vertices 0, 1, 2, 3 with only the edges 0-1 and 1-3. Middle, the subgraph induced by 0, 1, 2, 3: it keeps every edge between them, 0-1, 0-2, 1-3 and 2-3. Right, a spanning tree: all six vertices with the five edges 0-1, 0-2, 1-3, 2-4 and 3-5. Faded dashed lines and circles are the parts of the house that each subgraph leaves out.](figures/subgraphs.svg)

*Figure 4. Three subgraphs of the house: a subgraph that is not induced, the subgraph induced by 0, 1, 2, 3, and a spanning tree.*

<Quiz id="q3" />

## Trees and forests {#trees}

As a graph, a **tree** is a connected, acyclic, undirected graph, and a **forest** is an acyclic undirected graph, so each of its components is a tree. The rooted trees of [the trees chapter](/introduction-to-trees) are trees in this sense with one vertex chosen as the root, which gives every edge a parent end and a child end. A graph tree has no root until an algorithm picks one.

Trees are the connected graphs with the fewest edges. To see why, build a graph by adding its $E$ edges one at a time to $V$ isolated vertices, and watch the number of components. At the start there are $V$ components. An edge whose ends lie in different components merges those two, so the count drops by 1. An edge whose ends lie in the same component leaves the count unchanged, and it closes a cycle, because its ends were already joined by a path. Conversely, every cycle of the final graph contains such an edge: the last of its edges to be added had its ends joined already by the rest of the cycle. Two facts follow.

- A graph with $V$ vertices and $E$ edges has at least $V - E$ components. So a connected graph has at least $V - 1$ edges.
- A graph is acyclic exactly when every edge merged two components. So a forest with $c$ components has exactly $V - c$ edges.

> [!THEOREM] Characterizations of trees
> For an undirected graph $G$ with $V$ vertices, the following statements are equivalent.
>
> 1. $G$ is connected and acyclic.
> 2. $G$ is connected and has $V - 1$ edges.
> 3. $G$ is acyclic and has $V - 1$ edges.
> 4. There is exactly one path between every two vertices of $G$.

> [!PROOF]
> If $G$ is acyclic, it has $E = V - c$ edges, where $c$ is the number of components. So an acyclic graph is connected ($c = 1$) exactly when $E = V - 1$, which shows that 1, 2 and 3 are equivalent when acyclicity is given. For 2 implies 1: if a connected graph with $V - 1$ edges had a cycle, at least one edge would have merged nothing, so the other $V - 2$ edges would leave at least $2$ components, which contradicts connectivity. For 4: a connected graph has at least one path between any two vertices, and two different paths from $u$ to $v$ contain a cycle; conversely, two vertices on a cycle are joined by two different paths, one each way round.

Three consequences are used again and again, for example by [minimum spanning trees](/minimum-spanning-trees).

1. Every connected graph has a **spanning tree**, a spanning subgraph that is a tree, and it has exactly $V - 1$ edges. To find one, repeatedly delete an edge of some cycle. The graph stays connected, because the rest of the cycle still joins the two ends of the deleted edge.
2. Adding any edge $\{u, v\}$ to a tree creates exactly one cycle: the new edge followed by the unique tree path from $v$ back to $u$.
3. Removing any edge from a tree leaves exactly two components. The result is a forest with $V - 2$ edges, and a forest has $V - E$ components.

The house has 6 vertices, so each of its spanning trees has 5 of the 7 edges. The right panel of Figure 4 drops $\{2, 3\}$ and $\{4, 5\}$. Putting $\{4, 5\}$ back closes exactly one cycle, the edge followed by the tree path from 5 to 4, which gives 4, 5, 3, 1, 0, 2, 4.

<Quiz id="q4" />

## The adjacency matrix {#matrix}

The rest of the chapter stores graphs in memory. All four representations below store the same house, and each makes some questions cheap and others slow.

The **adjacency matrix** of a graph with $V$ vertices is a $V \times V$ array in which $A[u][v] = 1$ if there is an edge from $u$ to $v$, and $A[u][v] = 0$ otherwise. In an undirected graph each edge sets two cells, $A[u][v]$ and $A[v][u]$, so the matrix is symmetric about its main diagonal, and the diagonal is all 0 when there are no self-loops. Row $u$ marks the neighbours of $u$, so the sum of row $u$ is $\deg(u)$. In a digraph, the row sum is the out-degree and the column sum is the in-degree. The house matrix on the left of Figure 5 has 36 cells, of which 14 are 1: two for each edge, which is the handshake lemma once more.

![Left: a 6 by 6 grid of 0s and 1s with rows and columns numbered 0 to 5. Row 2 is shaded and reads 1 0 0 1 1 0; the cell in row 2, column 4 is darker. The grid is symmetric about its diagonal and has 14 ones. Right: six list heads 0 to 5, each followed by its neighbours in boxes joined by arrows: 0 has 2, 1; 1 has 3, 0; 2 has 4, 3, 0 (shaded); 3 has 5, 2, 1; 4 has 5, 2; 5 has 4, 3. Each list is in reverse order of insertion because every new entry goes on the front.](figures/representations.svg)

*Figure 5. The house as an adjacency matrix (left) and as adjacency lists (right). Row 2 and the list of vertex 2 hold the same neighbours, 0, 3 and 4.*

The program builds the matrix as Strux does. The edges arrive as two arrays, `from[]` and `to[]`, and each edge sets its cell and, in an undirected graph, the mirror cell. The program then prints each row with its sum and tests two pairs of vertices.

```c title="matrix.c"
#include <stdio.h>
int adj[10][10];   // a global array starts as all zeros: no edges yet

void build_matrix(int m, const int from[], const int to[], int directed) {
    for (int i = 0; i < m; i++) {
        adj[from[i]][to[i]] = 1;
        if (!directed)
            adj[to[i]][from[i]] = 1;
    }
}

int main(void) {
    int from[] = {0, 0, 1, 2, 2, 3, 4}, to[] = {1, 2, 3, 3, 4, 5, 5};
    build_matrix(7, from, to, 0);
    for (int u = 0; u < 6; u++) {
        int deg = 0;
        for (int v = 0; v < 6; v++) {
            printf("%d ", adj[u][v]);
            deg += adj[u][v];
        }
        printf("| %d\n", deg);
    }
    printf("edge 2-4: %d, edge 1-2: %d\n", adj[2][4], adj[1][2]);
    return 0;
}
```

```text output-of="matrix.c"
0 1 1 0 0 0 | 2
1 0 0 1 0 0 | 2
1 0 0 1 1 0 | 3
0 1 1 0 0 1 | 3
0 0 1 0 0 1 | 2
0 0 0 1 1 0 | 2
edge 2-4: 1, edge 1-2: 0
```

<StruxReplay input="verify/strux/graph-matrix-house.json" label="Watch the matrix fill up in Strux" />

The costs follow from the layout.

- **Space** is $\Theta(V^2)$, however few edges there are.
- **Is $\{u, v\}$ an edge?** One cell, $\Theta(1)$: the program reads `adj[2][4]` and `adj[1][2]` directly.
- **List the neighbours of $u$.** A whole row, $\Theta(V)$, even when $u$ has a single neighbour. Visiting every edge of the graph therefore costs $\Theta(V^2)$.
- **Add or remove an edge** in $\Theta(1)$. **Add a vertex**: the array must grow by a row and a column, which means copying it, $\Theta(V^2)$.

> [!DEEPER] Going deeper
> - **Bits instead of ints.** One bit per cell packs 8 cells into a byte. For 1000 vertices that is 125,000 bytes, where a matrix of 4-byte ints needs 4,000,000.
> - **Powers of the matrix count walks.** The entry $(A^k)[u][v]$ is the number of walks of length $k$ from $u$ to $v$. A walk of length $k + 1$ is a walk of length $k$ to some vertex $w$ followed by an edge from $w$ to $v$, so $(A^{k+1})[u][v] = \sum_w (A^k)[u][w]\,A[w][v]$, which is exactly the matrix product. In the house, $(A^2)[0][3] = 2$ counts the walks 0, 1, 3 and 0, 2, 3, and the diagonal of $A^2$ holds the degrees. Each triangle of an undirected graph gives 6 closed walks of length 3 (three starting points, two directions), so the number of triangles is $\operatorname{tr}(A^3)/6$, which is 0 for the house.

<Quiz id="q5" />

## Adjacency lists {#lists}

The **adjacency-list** representation keeps an array of $V$ list heads. The list of $u$ holds one entry for each neighbour of $u$, or for each arc leaving $u$ in a digraph. An undirected edge $\{u, v\}$ puts $v$ into the list of $u$ and $u$ into the list of $v$, so the lists of an undirected graph hold $2E$ entries in total, and those of a digraph hold $E$. The space is $\Theta(V + E)$.

Each list is a [singly linked list](/introduction-to-linked-lists#insert-front), and a new entry goes on the front in $\Theta(1)$ time, whatever the length of the list. Strux builds its lists the same way, so each list comes out in the reverse of the order in which its edges arrived. The key part of the program:

```c id="add-arc"
// one entry in a vertex's list: a neighbour, and the next entry
struct adjnode {
    int v;
    struct adjnode *next;
};

struct adjnode *head[MAXV];   // head[u] == NULL: u has no neighbours yet

// put v on the front of u's list
void add_arc(int u, int v) {
    struct adjnode *a = malloc(sizeof *a);
    if (a == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    a->v = v;
    a->next = head[u];
    head[u] = a;
}
```

The full program builds the lists of the directed house, prints them, prints the size of one entry, and frees every node.

<details><summary>Full program</summary>

```c title="lists.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXV 10

// one entry in a vertex's list: a neighbour, and the next entry
struct adjnode {
    int v;
    struct adjnode *next;
};

struct adjnode *head[MAXV];   // head[u] == NULL: u has no neighbours yet

// put v on the front of u's list
void add_arc(int u, int v) {
    struct adjnode *a = malloc(sizeof *a);
    if (a == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    a->v = v;
    a->next = head[u];
    head[u] = a;
}

void print_lists(int n) {
    for (int u = 0; u < n; u++) {
        printf("%d:", u);
        for (struct adjnode *p = head[u]; p != NULL; p = p->next)
            printf(" %d", p->v);
        printf("\n");
    }
}

void free_lists(int n) {
    for (int u = 0; u < n; u++) {
        while (head[u] != NULL) {
            struct adjnode *dead = head[u];
            head[u] = dead->next;
            free(dead);
        }
    }
}

int main(void) {
    int from[] = {0, 0, 1, 2, 2, 3, 4}, to[] = {1, 2, 3, 3, 4, 5, 5};
    int n = 6, m = 7;
    for (int i = 0; i < m; i++)
        add_arc(from[i], to[i]);   // directed: one entry per edge
    print_lists(n);
    printf("%d entries of %zu bytes\n", m, sizeof(struct adjnode));
    free_lists(n);
    return 0;
}
```

</details>

```text output-of="lists.c"
0: 2 1
1: 3
2: 4 3
3: 5
4: 5
5:
7 entries of 16 bytes
```

<StruxReplay input="verify/strux/graph-list-directed.json" label="Watch the lists being built in Strux" />

The list of 0 reads 2, 1 because the arc $(0, 1)$ went in first and $(0, 2)$ was then put in front of it. The length of each list is the out-degree of its vertex. The in-degree is not stored anywhere: finding it means scanning all the lists, $\Theta(V + E)$, unless the program also keeps the lists of the reversed graph. Each entry here takes 16 bytes on a typical 64-bit machine: 4 for `v`, 4 bytes of padding, and 8 for the pointer.

- **List the neighbours of $u$** in $\Theta(\deg(u))$. A traversal that lists the neighbours of every vertex once therefore costs $\Theta(V + E)$ with lists and $\Theta(V^2)$ with a matrix, and that difference is the main reason lists are the default.
- **Is $\{u, v\}$ an edge?** Scan the list of $u$: $\Theta(\deg(u))$, which is $\Theta(V)$ in the worst case.
- **Add an edge** in $\Theta(1)$. **Remove an edge** in $\Theta(\deg(u) + \deg(v))$, to find its two entries first (only $\Theta(\deg(u))$ for an arc).

> [!DEEPER] Going deeper
> Real programs often replace the linked lists by arrays, which avoids one `malloc` per entry and keeps neighbours next to each other in memory, where the cache reads them fast. A [dynamic array](/dynamic-arrays-and-amortized-analysis) per vertex allows edges to be added later. For a graph that never changes, the **compressed sparse row** layout uses just two arrays: `adj` holds all the neighbour lists one after another, and `start[u]` is the index where the list of $u$ begins, with $V + 1$ entries so that the list of $u$ ends just before `start[u + 1]`. The array `start` is the running sum of the degrees. For the undirected house with sorted lists, $\text{start} = (0, 2, 4, 7, 10, 12, 14)$ and $\text{adj} = (1, 2, 0, 3, 0, 3, 4, 1, 2, 5, 2, 5, 3, 4)$.

<Quiz id="q6" />

## The incidence matrix {#incidence}

The **incidence matrix** has one row per vertex and one column per edge, $V \times E$ cells in all. The entry in row $x$ and column $i$ is nonzero when edge $i$ touches vertex $x$. In an undirected graph each column has two 1s, one at each end, so the sum of row $x$ is $\deg(x)$. In a digraph the column of an arc has 1 at its tail and $-1$ at its head. This is the convention of Strux and of the program below; some books use the opposite signs.

```c id="incidence-key"
// inc[x][i] is not 0 when edge i touches vertex x: 1 at both ends, or
// for a directed edge 1 where it leaves and -1 where it arrives
int inc[MAXV][MAXE];

void build_incidence(int m, const int from[], const int to[], int directed) {
    for (int i = 0; i < m; i++) {
        inc[from[i]][i] = 1;
        inc[to[i]][i] = directed ? -1 : 1;
    }
}

// print the vertices that x's edges lead to
void neighbours(int n, int m, int x) {
    for (int i = 0; i < m; i++)                 // every edge of x ...
        if (inc[x][i] == 1)
            for (int w = 0; w < n; w++)         // ... and its other end
                if (w != x && inc[w][i] != 0)
                    printf(" %d", w);
}
```

<details><summary>Full program</summary>

```c title="incidence.c"
#include <stdio.h>

#define MAXV 10
#define MAXE 16

// inc[x][i] is not 0 when edge i touches vertex x: 1 at both ends, or
// for a directed edge 1 where it leaves and -1 where it arrives
int inc[MAXV][MAXE];

void build_incidence(int m, const int from[], const int to[], int directed) {
    for (int i = 0; i < m; i++) {
        inc[from[i]][i] = 1;
        inc[to[i]][i] = directed ? -1 : 1;
    }
}

// print the vertices that x's edges lead to
void neighbours(int n, int m, int x) {
    for (int i = 0; i < m; i++)                 // every edge of x ...
        if (inc[x][i] == 1)
            for (int w = 0; w < n; w++)         // ... and its other end
                if (w != x && inc[w][i] != 0)
                    printf(" %d", w);
}

int main(void) {
    int from[] = {0, 0, 1, 2, 2, 3, 4}, to[] = {1, 2, 3, 3, 4, 5, 5};
    int n = 6, m = 7;
    build_incidence(m, from, to, 0);
    for (int v = 0; v < n; v++) {
        for (int i = 0; i < m; i++)
            printf("%2d", inc[v][i]);
        printf("\n");
    }
    printf("neighbours of 2:");
    neighbours(n, m, 2);
    printf("\n");
    return 0;
}
```

</details>

```text output-of="incidence.c"
 1 1 0 0 0 0 0
 1 0 1 0 0 0 0
 0 1 0 1 1 0 0
 0 0 1 1 0 1 0
 0 0 0 0 1 0 1
 0 0 0 0 0 1 1
neighbours of 2: 0 3 4
```

The columns follow the order of the edges, so column 2 is the edge $\{1, 3\}$ and has its two 1s in rows 1 and 3. The house needs 42 cells for 14 nonzero entries. Finding the neighbours of $x$ takes two scans: along row $x$ for the edges of $x$, then down each such column for its other end, $\Theta(E + \deg(x) \cdot V)$ time. An edge test also costs $\Theta(E)$. On every question this chapter asks, the incidence matrix is slower than the lists and larger than the adjacency matrix once $E > V$.

Its strength is that every edge has its own column. Parallel edges are simply different columns, so it stores a multigraph unchanged, which a matrix of 0s and 1s cannot do, and it suits questions about edges, such as the currents in the wires of a circuit.

> [!DEEPER] Going deeper
> Multiplying the incidence matrix $B$ of a graph by its transpose gives the degrees and the adjacency matrix together. For the undirected version with entries 0 and 1, $BB^{\mathsf T} = D + A$, where $D$ holds the degrees on its diagonal. With the signs $\pm 1$ of an arbitrary orientation, $BB^{\mathsf T} = D - A$, the **Laplacian** of the graph. Kirchhoff's matrix-tree theorem says that deleting any one row and the same column of the Laplacian leaves a matrix whose determinant is the number of spanning trees. For the house it is 15.

## Edge lists {#edge-list}

An **edge list** is just an array of the $E$ edges, each stored as a pair `(u, v)`, or as a triple with a weight. The space is $\Theta(E)$, the smallest of all, but nothing is indexed by vertex. Listing the neighbours of one vertex or testing one pair means reading the whole array, $\Theta(E)$.

Edge lists are still the usual input format, a file with one edge per line or the `edges` array of an interview problem, and some algorithms want exactly this form. [Kruskal's algorithm](/minimum-spanning-trees) sorts the edges by weight, and the [Bellman-Ford algorithm](/shortest-paths#bellman-ford) relaxes every edge in every round, and neither needs to find the neighbours of a vertex. The programs of this chapter all start from an edge list, either an array of `struct edge` or the two arrays `from[]` and `to[]`, and turn it into the representation they need in one pass over the edges.

## Choosing a representation {#tradeoffs}

The table gathers the costs. Here $\deg(u)$ is the degree of $u$, or its out-degree in a digraph.

| question | adjacency matrix | adjacency lists | incidence matrix | edge list |
|---|---|---|---|---|
| space | $\Theta(V^2)$ | $\Theta(V + E)$ | $\Theta(VE)$ | $\Theta(E)$ |
| is $\{u, v\}$ an edge? | $\Theta(1)$ | $\Theta(\deg(u))$ | $\Theta(E)$ | $\Theta(E)$ |
| neighbours of $u$ | $\Theta(V)$ | $\Theta(\deg(u))$ | $\Theta(E + \deg(u)\,V)$ | $\Theta(E)$ |
| visit every edge | $\Theta(V^2)$ | $\Theta(V + E)$ | $\Theta(VE)$ | $\Theta(E)$ |
| add an edge | $\Theta(1)$ | $\Theta(1)$ | $\Theta(V)$ | $\Theta(1)$ |

Friendly numbers make the space column concrete. Take an undirected graph with $V = 1000$ vertices and $E = 3000$ edges, so each vertex has 6 neighbours on average, and use 4-byte ints and 8-byte pointers.

- The adjacency matrix has $1000^2 = 1{,}000{,}000$ cells, or 4,000,000 bytes. Only 6000 of the cells are 1, which is 0.6%.
- The adjacency lists have 1000 heads and $2 \times 3000 = 6000$ entries of 16 bytes, so $8000 + 96{,}000 = 104{,}000$ bytes.
- The incidence matrix has $1000 \times 3000 = 3{,}000{,}000$ cells, or 12,000,000 bytes.
- The edge list has 3000 pairs of 8 bytes, or 24,000 bytes.

The lists stay smaller than a matrix of ints until $8V + 32E = 4V^2$, which for 1000 vertices is at $E = 124{,}750$ edges, about a quarter of the 499,500 possible ones. Most graphs met in practice, such as road maps, the web and social networks, are far sparser than that.

These numbers give the usual advice.

- **Adjacency lists** are the default. Traversals, [topological sorting](/topological-sort-and-scc#kahn), [Dijkstra's algorithm with a heap](/shortest-paths#dijkstra-heap) and most other graph algorithms spend their time listing neighbours.
- **An adjacency matrix** fits dense graphs, small graphs, and algorithms that test pairs of vertices, such as [Floyd-Warshall](/shortest-paths#floyd-warshall) and the array versions of Dijkstra's and Prim's algorithms.
- **An edge list** fits input, output, and algorithms that process edges in some order, such as Kruskal's and Bellman-Ford.
- **An incidence matrix** fits multigraphs and computations about edges, and is rarely used in programs for its space.

### Storing weights {#storing-weights}

Every representation can carry weights. In an adjacency matrix the cell holds the weight instead of a 1. Then a value is needed for "no edge", and 0 does not work when 0 is a legal weight. Either use a value that no real weight can take, such as `INT_MAX` for "infinitely far", which suits shortest-path algorithms (they must then avoid adding to it), or keep a separate matrix of 0s and 1s. Adjacency-list entries get a weight field next to the neighbour, as in `struct adjnode { int v, w; ... }`. An edge list stores triples `(u, v, w)`. An incidence matrix, like an edge list, can keep the weights in a separate array indexed by edge number.

> [!STRUX] Practice in Strux
> - [Adjacency matrix vs Adjacency lists](strux:compare/graph-matrix,graph-list) builds both from the same edges; type the house edges and compare the cells set with the nodes allocated.
> - [Incidence matrix](strux:topic/graph-incidence) has presets for the house, a directed graph and a star; predict the neighbours it prints before you play.
> - [Edge list and degrees](strux:topic/graph-edgelist) counts degrees on its presets; check the handshake lemma on the star and the tree.

<Quiz id="q7" />

## Interview questions {#interview}

**Matrix or lists for a sparse graph?** Adjacency lists, for two reasons. They take $\Theta(V + E)$ space instead of $\Theta(V^2)$, and they list the neighbours of $u$ in $\Theta(\deg(u))$, which makes a whole traversal $\Theta(V + E)$. A good answer also names the one thing a matrix does better, the $\Theta(1)$ edge test, and how to get it back with less memory: keep a [hash set](/hashing) of neighbours per vertex, which gives expected $\Theta(1)$ edge tests in $\Theta(V + E)$ space.

**Problem (LeetCode 997, Find the Town Judge).** A town has $n$ people labelled 1 to $n$. The array `trust` holds pairs $[a, b]$ meaning that $a$ trusts $b$. The town judge trusts nobody and is trusted by everybody else. Return the judge's label, or $-1$ if there is none. For example, with $n = 3$ and the pairs $[1, 3]$ and $[2, 3]$, the judge is 3.

> [!SOLUTION] Show solution
>
> 1. Read each pair $[a, b]$ as an arc $a \to b$. The judge is a vertex with out-degree 0 and in-degree $n - 1$, and `trust` is an edge list.
> 2. One pass over the edge list computes, for every person, the score
>
>    $$
>    s(v) = \deg^-(v) - \deg^+(v).
>    $$
>
>    Each pair adds 1 to the score of $b$ and subtracts 1 from the score of $a$.
> 3. Since $\deg^-(v) \le n - 1$ (nobody trusts themselves, and pairs are distinct) and $\deg^+(v) \ge 0$, the score equals $n - 1$ exactly when the in-degree is $n - 1$ and the out-degree is 0. So the judge is the vertex with score $n - 1$, if any.
> 4. In the example, the scores of 1, 2 and 3 are $-1$, $-1$ and $2 = n - 1$, so the judge is 3.
> 5. The pass over the pairs and the scan of the scores take $\Theta(n + E)$ time and $\Theta(n)$ space. No adjacency structure is needed. There can never be two judges, because each would have to trust the other.

**LeetCode 1791, Find Center of Star Graph.** A star on $n$ vertices has one center joined to each of the other $n - 1$ vertices, and those are all its edges. The center has degree $n - 1$ and every other vertex has degree 1. The degree loop of this chapter finds it in $\Theta(n)$, but every edge contains the center, so the endpoint shared by the first two edges is the answer in $\Theta(1)$.

**LeetCode 1971 and 133.** Find if Path Exists in Graph gives an edge list and asks whether one vertex reaches another: build adjacency lists in $\Theta(V + E)$ and run a [traversal](/graph-traversal#bfs), or join the edges with [union-find](/union-find#applications). Clone Graph gives adjacency lists of node objects and asks for a deep copy, which needs [a traversal and a map from each old node to its copy](/graph-traversal#interview).

The next chapter, [graph traversal](/graph-traversal), runs breadth-first and depth-first search on the same house graph, using the adjacency matrix and lists built here.
