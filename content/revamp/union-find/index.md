---
title: "Union-Find: Disjoint Sets with Union by Rank and Path Compression"
slug: "union-find"
date: "2026-12-14"
updated: "2026-12-14"
description: "Union-find keeps elements in disjoint groups and answers whether two of them are in the same group while groups keep merging. This chapter builds it from quick-find and quick-union to union by rank with path compression, explains the inverse Ackermann bound, and solves the classic interview problems with it."
tags: [data-structures, algorithms, union-find, disjoint-sets, graphs, connected-components, c]
series: "Data Structures and Algorithms"
series_order: 42
teaches: [union-find, disjoint-set-adt, quick-find-vs-quick-union, union-by-rank, path-compression, inverse-ackermann-bound, union-find-applications]
mentions: [connected-components, finding-connected-components, cycle-detection-undirected, strongly-connected-components, kruskal, minimum-spanning-tree, amortized-analysis, height-depth-level, recursion-stack-space, hash-set-hash-map-applications, strux-workbench]
prerequisites: [introduction-to-graphs, graph-traversal, dynamic-arrays-and-amortized-analysis]
merged_from: []
---

A network grows one cable at a time, and between the new cables someone keeps asking whether two particular computers can already reach each other. [Graph traversal](/graph-traversal) answers one such question with a breadth-first or depth-first search, but a search may visit the whole graph, and its answer is out of date as soon as the next cable is plugged in. The union-find structure, also called a disjoint-set forest, answers the same questions while the graph grows. It remembers only which group each element belongs to, and with two small ideas, union by rank and path compression, each operation costs a small constant on average for any input a computer can hold.

The chapter builds the structure in the order the ideas appeared: an array that answers queries quickly but merges slowly, a forest of parent pointers that merges cheaply but can degrade into a long chain, and the two repairs that keep the trees flat. It then states how fast the result is and uses it on the classic interview problems: counting components, finding the cable that closes a cycle, merging accounts and checking equations. [Kruskal's algorithm](/minimum-spanning-trees) for minimum spanning trees is built on the same structure.

**Prerequisites:** [Graphs](/introduction-to-graphs) for vertices, edges and connected components, [graph traversal](/graph-traversal) for finding components with a depth-first search, and [amortized analysis](/dynamic-arrays-and-amortized-analysis) for costs averaged over a sequence of operations. The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## Connectivity in a growing graph {#growing-graph}

Take seven computers numbered `0` to `6` and six cables: `0-1`, `1-2`, `2-0`, `3-4`, `4-5` and `5-6`. Two computers can exchange messages when a path of cables joins them, so the question "can `a` reach `b`?" asks whether `a` and `b` lie in the same connected component.

If all the cables are known in advance, a depth-first search from each vertex that is not yet labelled gives every vertex a component number, and the question becomes `comp[a] == comp[b]`, a single comparison. On this network the search finds two components, the triangle `0, 1, 2` and the path `3, 4, 5, 6`.

<StruxReplay input="verify/strux/components-two.json" label="Watch the components being labelled in Strux" />

The labels are only correct for the graph they were computed on. When cables arrive one at a time with questions in between, every new cable can merge two components and invalidate the labels. Running the search again after each cable costs $\Theta(n + m)$ for $n$ vertices and $m$ edges, so $q$ rounds of "add a cable, then ask" cost $\Theta(q(n + m))$, which is quadratic when $q$ is about $n$.

Union-find handles this online setting. Each new cable becomes one **union** operation and each question two **find** operations, and with the techniques of this chapter both cost almost constant time. It gives up two things in exchange: it can only merge groups, never split them, so a removed cable cannot be handled, and it says whether a path exists without producing the path itself.

## The disjoint-set ADT {#adt}

A collection of sets is **disjoint** when no element belongs to two of them. Union-find maintains a **partition** of the elements $0, 1, \dots, n-1$: disjoint sets that together contain every element. Each set is named by one of its own members, its **representative**.

The abstract data type has three operations.

- `make_sets(n)` puts every element in a set of its own, so there are $n$ sets.
- `find(x)` returns the representative of the set that contains `x`.
- `unite(a, b)` replaces the set of `a` and the set of `b` by their union. If `a` and `b` are already in the same set, nothing changes. The textbook name of this operation is union, but `union` is a keyword in C, so the code calls it `unite`.

Two elements are in the same set exactly when `find(a) == find(b)`. Which member serves as representative is up to the implementation, and it can change when a union merges the set with another one. A program should therefore compare the results of two finds made after the last union, and never store a representative to compare with later.

Every union that joins two different sets lowers the number of sets by one, while a union inside one set changes nothing. Starting from $n$ singletons, $k$ unions that each join two different sets leave exactly $n - k$ sets. On the network above, five cables join different components and the cable `2-0` connects two computers that are already connected, so $7 - 5 = 2$ sets remain, the two components found by the search.

The relation "in the same set" is reflexive, symmetric and transitive, which makes it an equivalence relation, and the sets are its equivalence classes. Union-find fits any problem in which such a relation is built up from pairwise facts: two computers joined by a cable, two accounts that share an email address, two variables declared equal.

<Quiz id="q1" />

## Quick-find: one label per element {#quick-find}

The most direct representation stores, for every element, the name of its set. In an array `id`, `id[x]` is the set name of `x`, so `find(x)` is a single array read. To unite the sets of `a` and `b`, every element whose label equals `id[a]` receives the label `id[b]`, and finding those elements requires a scan of the whole array.

The program below starts with eight singletons and performs six unions. Each call to `unite` scans all eight entries.

```c title="quickfind.c"
#include <stdio.h>

#define N 8

int id[N];   /* id[x] names the set that x belongs to */

int find(int x) { return id[x]; }

void unite(int a, int b)
{
    int ida = id[a], idb = id[b];
    for (int x = 0; x < N; x++)   /* relabel all of a's set */
        if (id[x] == ida)
            id[x] = idb;
}

int main(void)
{
    for (int x = 0; x < N; x++)
        id[x] = x;
    int op[][2] = {{0, 1}, {2, 3}, {0, 2}, {4, 5}, {6, 7}, {4, 6}};
    for (int k = 0; k < 6; k++)
        unite(op[k][0], op[k][1]);
    printf("id:");
    for (int x = 0; x < N; x++)
        printf(" %d", id[x]);
    printf("\n1 and 3: %s\n", find(1) == find(3) ? "same" : "apart");
    printf("0 and 5: %s\n", find(0) == find(5) ? "same" : "apart");
    return 0;
}
```

```text output-of="quickfind.c"
id: 3 3 3 3 7 7 7 7
1 and 3: same
0 and 5: apart
```

The unions leave two sets, labelled `3` and `7`, as the top of Figure 1 shows. A find takes $\Theta(1)$ time, but every union reads all $n$ entries, whether its set is large or small. Merging $n$ elements into a single set takes $n - 1$ unions and therefore $n(n-1)$ array reads, which is 999,000 reads for 1000 elements and nearly a million million for a million elements. Quick-find is fine for a few hundred elements and far too slow for a large graph.

## Quick-union: a forest of parent pointers {#quick-union}

Quick-union makes the union cheap by storing each set as a tree. Every element keeps a pointer to its parent in an array `parent`, and the root of each tree is its own parent and serves as the representative. A find starts at `x` and follows parent pointers until it reaches an element `r` with `parent[r] == r`. A union finds the two roots and makes one of them the child of the other, which is a single array write, and the rest of that tree moves along without being touched.

![Top: an array id with entries 3 3 3 3 7 7 7 7 for elements 0 to 7. Middle: an array parent with entries 1 3 3 3 5 7 7 7. Bottom: the forest drawn from parent. In the left tree, element 0 points to 1, and 1 and 2 point to the root 3. In the right tree, element 4 points to 5, and 5 and 6 point to the root 7.](figures/two-representations.svg)

*Figure 1. The same two sets after the same six unions, stored by quick-find (top) and by quick-union (bottom).*

The bottom of Figure 1 shows the forest after the six unions of `quickfind.c`, with the simplest linking rule: the root of `a`'s tree becomes a child of the root of `b`'s tree. Both representations describe the same sets, but in quick-union only roots carry a set's name, so `parent[0]` is `1` although the representative of `0` is `3`.

A union now costs two finds and one write, and a find costs one step per link on the path from `x` to its root. Nothing limits the length of that path. Consider the unions `unite(0, i)` for $i = 1, 2, \dots, n-1$. Each union hangs the current root of `0`'s tree under the new element `i`, so the trees grow into a chain $0 \to 1 \to \dots \to n-1$. During the union with `i`, the find from `0` climbs $i - 1$ links, and building the chain costs

$$
\begin{aligned}
0 + 1 + \dots + (n-2) &= \frac{(n-1)(n-2)}{2}
\end{aligned}
$$

links in total: 21 for eight elements, as on the left of Figure 2, and 498,501 for 1000 elements. Every later `find(0)` on the chain of 1000 elements climbs 999 links. A find can therefore cost $\Theta(n)$, and a sequence of $m$ operations can cost $\Theta(mn)$, no better than quick-find. Which root goes under which is the decision that matters.

![Two forests for the same unions, unite(0, i) for i from 1 to 7. Left, naive linking: a vertical chain in which 0 points to 1, 1 to 2, and so on up to the root 7, with the note that find(0) follows 7 links. Right, union by rank: the root 0 with the seven other elements hanging directly under it, with the note that every find follows at most 1 link.](figures/chain-vs-star.svg)

*Figure 2. The same seven unions with naive linking (left) and with union by rank (right).*

<Quiz id="q2" />

## Union by rank {#union-by-rank}

A chain appears when a tall tree is hung under a short one. Union by rank always hangs the shorter tree under the taller one, so the height of the result is the larger of the two heights, and it grows by one only when two trees of equal height meet.

To know which tree is taller without measuring it, every root `r` keeps a number `rank[r]`. Rank counts links: a single element has rank 0, and as long as no path compression happens, the rank of a root is the number of links on the longest path from a leaf up to it. That is one less than the height of the tree as this series counts it, in nodes (see [trees](/introduction-to-trees)). The union compares the ranks of the two roots, `ra` and `rb`.

- If `rank[ra] < rank[rb]`, root `ra` goes under `rb`, and no rank changes.
- If `rank[ra] > rank[rb]`, root `rb` goes under `ra`, and no rank changes.
- If the ranks are equal, either root may go under the other. The code puts `rb` under `ra` and adds one to `rank[ra]`. This is the only place where a rank grows.

```c id="uf-unite"
void unite(int a, int b)
{
    int ra = find(a);
    int rb = find(b);
    if (ra == rb)
        return;             /* already in one set */
    if (rank[ra] < rank[rb])
        parent[ra] = rb;    /* lower tree under higher */
    else if (rank[ra] > rank[rb])
        parent[rb] = ra;
    else {
        parent[rb] = ra;    /* equal: one level taller */
        rank[ra]++;
    }
}
```

Run on the unions `unite(0, i)` from the previous section, the first union meets two trees of rank 0, so `1` goes under `0` and `rank[0]` becomes 1. Every later element `i` arrives as a tree of rank 0 and goes under `0`. The result is the star on the right of Figure 2, in which every find follows at most one link.

The table traces six elements through five unions. Each row names the two roots that the finds return, with their ranks in parentheses, and the array `parent` after the union.

| Operation | Roots (ranks) | Result | `parent` after |
|:--|:--|:--|:--|
| `unite(0, 1)` | `0` (0), `1` (0) | equal: `1` under `0`, rank of `0` becomes 1 | `0 0 2 3 4 5` |
| `unite(0, 2)` | `0` (1), `2` (0) | `2` under `0` | `0 0 0 3 4 5` |
| `unite(3, 0)` | `3` (0), `0` (1) | `3` under `0` | `0 0 0 0 4 5` |
| `unite(4, 5)` | `4` (0), `5` (0) | equal: `5` under `4`, rank of `4` becomes 1 | `0 0 0 0 4 4` |
| `unite(5, 3)` | `4` (1), `0` (1) | equal: `0` under `4`, rank of `4` becomes 2 | `4 0 0 0 4 4` |

In the third row `unite(3, 0)` names the singleton first, yet `3` goes under `0`, because the ranks decide and the order of the arguments does not. In the last row the finds of `5` and `3` return the roots `4` and `0`, and it is these two roots that are joined. The final tree has root `4` with rank 2, and its longest path, from `1` through `0` to `4`, has two links.

<StruxReplay input="verify/strux/uf-rank.json" label="Watch the ranks decide in Strux" />

> [!THEOREM] Rank and size
>
> Under union by rank, a root of rank $r$ has at least $2^r$ elements in its tree. Hence every rank is at most $\lfloor \log_2 n \rfloor$, and every find follows at most $\lfloor \log_2 n \rfloor$ links.

The proof is an induction on the unions. A single element has rank 0 and $2^0 = 1$ element. A union that hangs a lower-ranked root under a higher one adds elements to the higher tree and leaves its rank alone, so the claim still holds. A union of two roots that both have rank $r$ produces rank $r + 1$, and the new tree holds at least $2^r + 2^r = 2^{r+1}$ elements. Since a tree cannot hold more than $n$ elements, $2^r \le n$, so $r \le \log_2 n$. The ranks also grow by at least one at every step from a child to its parent, so a path from any element up to its root has at most $\lfloor \log_2 n \rfloor$ links. For a million elements that is at most 19 links per find.

The bound is reached. Join `0` with `1` and `2` with `3`, then the two pairs, then build the same tree of four on `4` to `7`, and join the two trees of four. Every union meets two equal ranks, and the result is the tree of rank 3 at the bottom of Figure 3, with $2^3 = 8$ elements and element `7` three links below the root.

![Four trees built by joining equal ranks. Rank 0: the single element 0. Rank 1: element 1 under 0, two elements. Rank 2: 1 and 2 under 0 with 3 under 2, four elements. Rank 3: eight elements, with 1, 2 and 4 under the root 0, 3 under 2, 5 and 6 under 4, and 7 under 6.](figures/rank-doubling.svg)

*Figure 3. A rank grows only when two trees of equal rank meet, so the number of elements at least doubles with each rank.*

**Union by size** is an equally good rule. Each root records the number of elements in its tree, the smaller tree goes under the larger, and the sizes add. An element moves one level further from its root only when its tree is hung under one at least as large, so the size of its tree at least doubles each time, and again no path is longer than $\log_2 n$. Sizes are useful in problems that ask how large the biggest group is.

<Quiz id="q3" />

<Quiz id="q4" />

## Path compression {#path-compression}

Union by rank keeps every path at most $\log_2 n$ links long. Path compression shortens the paths further, using work that a find already does. A find from `x` visits every element on the path from `x` to the root, so on the way back it can make each of them a direct child of the root. The recursive version is three lines long:

```c id="uf-find"
int find(int x)
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);  /* path compression */
    return parent[x];
}
```

When `x` is not a root, the call asks for the root of `x`'s parent, stores that root in `parent[x]`, and returns it. Every element on the path receives the root as its new parent.

The running example is the tree of rank 3 from Figure 3, built by seven unions on eight elements. `find(7)` climbs `7 → 6 → 4 → 0`, three links, and on the way back sets `parent[7]` and `parent[6]` to `0`; `parent[4]` already was `0`. Then `find(5)` climbs `5 → 4 → 0`, two links, and hangs `5` directly under `0`. A second `find(7)` now takes a single link. The program below performs the seven unions and the two finds and prints both arrays before and after the finds.

![Two trees. Top, before: root 0 with children 1, 2 and 4; 3 under 2; 5 and 6 under 4; 7 under 6. The path 7, 6, 4, 0 is highlighted. Bottom, after find(7) and find(5): root 0 with children 1, 2, 4, 5, 6 and 7, and 3 still under 2. The new links of 5, 6 and 7 are highlighted.](figures/compression.svg)

*Figure 4. Two finds flatten the tree of rank 3. Every element on a find's path ends up directly under the root.*

<details><summary>Full program</summary>

```c title="uf.c"
#include <stdio.h>

#define MAXV 10

int parent[MAXV];   /* the node above x; a root is its own parent */
int rank[MAXV];     /* for a root: bound on its height in links */

void make_sets(int n)
{
    for (int x = 0; x < n; x++) {
        parent[x] = x;
        rank[x] = 0;
    }
}

int find(int x)
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);  /* path compression */
    return parent[x];
}

void unite(int a, int b)
{
    int ra = find(a);
    int rb = find(b);
    if (ra == rb)
        return;             /* already in one set */
    if (rank[ra] < rank[rb])
        parent[ra] = rb;    /* lower tree under higher */
    else if (rank[ra] > rank[rb])
        parent[rb] = ra;
    else {
        parent[rb] = ra;    /* equal: one level taller */
        rank[ra]++;
    }
}

void show(int n)
{
    printf("parent:");
    for (int x = 0; x < n; x++)
        printf(" %d", parent[x]);
    printf("\nrank:  ");
    for (int x = 0; x < n; x++)
        printf(" %d", rank[x]);
    printf("\n");
}

int main(void)
{
    make_sets(8);
    unite(0, 1);
    unite(2, 3);
    unite(0, 2);
    unite(4, 5);
    unite(6, 7);
    unite(4, 6);
    unite(0, 4);
    show(8);
    printf("find(7) = %d\n", find(7));
    printf("find(5) = %d\n", find(5));
    show(8);
    return 0;
}
```

</details>

```text output-of="uf.c"
parent: 0 0 0 2 0 4 4 6
rank:   3 0 1 0 2 0 1 0
find(7) = 0
find(5) = 0
parent: 0 0 0 2 0 0 0 0
rank:   3 0 1 0 2 0 1 0
```

<StruxReplay input="verify/strux/uf-tall-compress.json" label="Watch the two finds compress the path in Strux" />

Path compression never updates a rank. After the two finds, `rank[0]` is still 3, although the longest path in the tree, `3 → 2 → 0`, now has two links, and `rank[4]` is still 2, although `4` has become a leaf. The rank of a non-root never matters again, because unions compare only the ranks of roots. The rank of a root becomes an upper bound on the number of links on the longest path in its tree, which is all that union by rank needs, and the theorem above still holds because compression changes neither the ranks nor the elements of any tree. This is why the field is called rank and not height.

Path compression only changes the shape of the trees. Every element stays in its set, and every set keeps its root.

The recursion in `find` is as deep as the path is long. With union by rank, that is at most $\lfloor \log_2 n \rfloor + 1$ calls, 20 for a million elements, which is harmless. Path compression without union by rank allows a chain of a million elements to form, and the first find from its bottom would make a million nested calls and could overflow the [call stack](/performance-of-algorithms#stack-space). Iterative versions avoid recursion entirely.

> [!DEEPER] Going deeper: finding without recursion
>
> **Two passes.** The first loop climbs to the root, and the second walks the path again and points every element at the root.
>
> **Path halving** needs one pass. Every element on the path is pointed at its grandparent, and the walk then jumps to that grandparent:
>
> ```c id="halving"
> int find(int x)
> {
>     while (parent[x] != x) {
>         parent[x] = parent[parent[x]];   /* skip one level */
>         x = parent[x];
>     }
>     return x;
> }
> ```
>
> On the chain `0 → 1 → … → 7`, one call `find(0)` leaves `parent` as `2 2 4 4 6 6 7 7`, so `0` is now four links from the root instead of seven. **Path splitting** is the same idea with `x` stepping to its old parent, so that every element on the path, not only every second one, gets its grandparent as parent. Tarjan and van Leeuwen showed that halving and splitting, combined with union by rank or by size, give the same bound as full compression.

> [!STRUX] Practice in Strux
> - [Union-find](strux:topic/union-find) has four presets; on "Finds on a path", predict which parent each element on the path will have before you play the find.
> - [Union-find in the graphs course](strux:course/graphs/10) shows the topic with a note on what to watch at each step.
> - [Union-find against Kruskal's algorithm](strux:compare/union-find,kruskal) puts the structure next to the algorithm that uses it; play Kruskal and watch it skip every edge whose two ends already have the same root.

<Quiz id="q5" />

## How fast it is: the inverse Ackermann bound {#inverse-ackermann}

With union by rank alone, each operation costs $O(\log n)$. With path compression alone, a long sequence of operations costs $O(\log n)$ per operation on average, although a single find can still climb a long chain. Combined, the two do much better.

> [!THEOREM] Tarjan's bound
>
> With union by rank and path compression, any sequence of $m$ operations on $n$ elements, $n$ of them `make_set` and the others finds and unions, takes $O(m\,\alpha(n))$ time in total. The function $\alpha$ is the inverse of Ackermann's function.

The function $\alpha(n)$ grows so slowly that it is at most 4 for every $n$ that could ever be stored. One common definition uses a sequence of functions in which each one repeats the previous one:

$$
\begin{aligned}
A_0(j) &= j + 1,\\
A_k(j) &= A_{k-1} \text{ applied } j + 1 \text{ times to } j.
\end{aligned}
$$

So $A_1(j) = 2j + 1$ and $A_2(j) = 2^{j+1}(j+1) - 1$. Starting from $j = 1$, the values climb as $A_0(1) = 2$, $A_1(1) = 3$, $A_2(1) = 7$ and $A_3(1) = A_2(7) = 2047$. The next one, $A_4(1) = A_3(2047)$, is larger than $A_2(2047)$, which already exceeds $2^{2048}$, a number with 617 decimal digits. The inverse is

$$
\alpha(n) = \min\{\, k : A_k(1) \ge n \,\},
$$

and its values are listed below.

| $n$ | $\alpha(n)$ |
|:--|:--|
| 0 to 2 | 0 |
| 3 | 1 |
| 4 to 7 | 2 |
| 8 to 2047 | 3 |
| 2048 up to $A_4(1)$ | 4 |

For all practical purposes each operation therefore costs a constant, but the bound is an [amortized](/dynamic-arrays-and-amortized-analysis#one-versus-many) one. A single find can still follow about $\log_2 n$ links, as `find(7)` followed three links in the tree of eight elements. What the theorem guarantees is that such expensive finds flatten the trees, so they cannot happen often, and the total over the whole sequence stays below a constant times $m\,\alpha(n)$.

Hopcroft and Ullman had earlier proved a slightly weaker bound that is easier to picture. It uses the iterated logarithm $\log^* n$, the number of times $\log_2$ must be applied to $n$ before the result drops to 1 or below. Since $2^{65536}$ goes to 65,536, then 16, 4, 2 and 1 in five steps, $\log^* n \le 5$ for every $n \le 2^{65536}$, and with both techniques $m$ operations take $O(m \log^* n)$ time. Interviews usually expect the statement "amortized $O(\alpha(n))$ per operation, effectively constant" together with the reason that either technique alone gives only a logarithm.

> [!DEEPER] Going deeper: why the iterated logarithm appears
>
> Four facts carry the $O(m \log^* n)$ proof.
>
> 1. Ranks strictly increase along every path from an element up to its root, and compression keeps this true, because it only gives an element a parent of higher rank.
> 2. By the theorem on rank and size, at most $n / 2^r$ elements ever get rank $r$.
> 3. Split the ranks into blocks $\{0\}$, $\{1\}$, $\{2\}$, $\{3, 4\}$, $\{5, \dots, 16\}$, $\{17, \dots, 65536\}$ and so on, where a block that starts at $k + 1$ ends at $2^k$. Ranks never exceed $\log_2 n$, so there are at most about $\log^* n$ blocks.
> 4. Charge every link that a find follows. A link to a parent in a different block, or to the root, is charged to the find, at most one per block plus one, so $O(\log^* n)$ per find. Any other link is charged to the element at its lower end. Each such charge gives that element a parent of strictly higher rank, so after at most $2^k$ charges its parent lies in a higher block and the element is never charged again inside this block. At most $n/2^k$ elements have ranks in the block that ends at $2^k$, so that block receives at most $n$ charges, and all blocks together $O(n \log^* n)$.
>
> Tarjan sharpened the same idea to $O(m\,\alpha(n))$ and showed that this structure cannot do better. Fredman and Saks later proved that no data structure for the problem can beat amortized $\Theta(\alpha(n))$ per operation in the cell-probe model, so the bound is optimal.

<Quiz id="q6" />

## Applications {#applications}

Every use of union-find has the same shape: decide what the elements are, call `unite` for every fact that says two elements belong together, and answer questions with `find`. The structure itself fits in two arrays of $n$ integers. Elements that are not the numbers $0$ to $n - 1$, such as strings or grid cells, are first mapped to indices, with a [hash map](/hashing) or with the formula `r * cols + c` for row `r` and column `c` of a grid.

**Components and cycles in an undirected graph.** The program below adds the six cables of the first section in order. Its `unite` differs from the earlier one only in returning `true` when it joined two different sets, so the program can count components as $n$ minus the successful unions. A union that finds both ends already in one set has found a cable that closes a cycle.

```c id="network-main"
int main(void)
{
    int n = 7;
    int cable[][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 6}};
    int m = sizeof cable / sizeof cable[0];
    make_sets(n);
    int parts = n;
    for (int k = 0; k < m; k++) {
        int a = cable[k][0], b = cable[k][1];
        if (unite(a, b))
            parts--;
        else
            printf("%d-%d closes a cycle\n", a, b);
    }
    printf("%d components\n", parts);
    printf("0 and 2: %s\n", find(0) == find(2) ? "connected" : "apart");
    printf("2 and 3: %s\n", find(2) == find(3) ? "connected" : "apart");
    return 0;
}
```

<details><summary>Full program</summary>

```c title="network.c"
#include <stdbool.h>
#include <stdio.h>

#define MAXV 10

int parent[MAXV];
int rank[MAXV];

void make_sets(int n)
{
    for (int x = 0; x < n; x++) {
        parent[x] = x;
        rank[x] = 0;
    }
}

int find(int x)
{
    if (parent[x] != x)
        parent[x] = find(parent[x]);
    return parent[x];
}

/* returns true if a and b were in different sets */
bool unite(int a, int b)
{
    int ra = find(a);
    int rb = find(b);
    if (ra == rb)
        return false;
    if (rank[ra] < rank[rb])
        parent[ra] = rb;
    else if (rank[ra] > rank[rb])
        parent[rb] = ra;
    else {
        parent[rb] = ra;
        rank[ra]++;
    }
    return true;
}

int main(void)
{
    int n = 7;
    int cable[][2] = {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 6}};
    int m = sizeof cable / sizeof cable[0];
    make_sets(n);
    int parts = n;
    for (int k = 0; k < m; k++) {
        int a = cable[k][0], b = cable[k][1];
        if (unite(a, b))
            parts--;
        else
            printf("%d-%d closes a cycle\n", a, b);
    }
    printf("%d components\n", parts);
    printf("0 and 2: %s\n", find(0) == find(2) ? "connected" : "apart");
    printf("2 and 3: %s\n", find(2) == find(3) ? "connected" : "apart");
    return 0;
}
```

</details>

```text output-of="network.c"
2-0 closes a cycle
2 components
0 and 2: connected
2 and 3: apart
```

The count agrees with the depth-first search of the first section. The two methods suit different situations. The search labels a fixed graph in one pass of $\Theta(n + m)$ and can also return the paths. Union-find accepts the edges in any order, one at a time, answers questions between them, and finds a cycle at the very edge that closes it.

**Only undirected graphs.** The cycle test relies on the edges having no direction. In the directed graph with edges `0 → 1`, `0 → 2` and `1 → 2`, the third edge finds `1` and `2` already in one set, yet the graph has no directed cycle, because no edge leads back to `0`. Directed graphs need the three-colour depth-first search or Kahn's algorithm from [topological sorting](/topological-sort-and-scc), and their reachability is not an equivalence relation, since `a` reaching `b` does not mean that `b` reaches `a`.

**Kruskal's algorithm.** To build a minimum spanning tree, [Kruskal's algorithm](/minimum-spanning-trees#kruskal) sorts the edges by weight and takes each edge whose `unite` succeeds, skipping the edges that would close a cycle. With union-find the edge tests cost $O(m\,\alpha(n))$ in total, so sorting the edges, at $O(m \log m)$, dominates the running time.

**Grids.** In a grid of land and water cells, each land cell is an element and each pair of neighbouring land cells is a union. The number of islands is the number of land cells minus the successful unions, the same count that a [flood fill](/graph-traversal) produces. Union-find is the better choice when cells turn into land one at a time and the count is wanted after each change.

<Quiz id="q7" />

## Interview problems {#interview}

The following problems are standard. Each solution uses the `find` and `unite` of this chapter, with `unite` returning whether it joined two sets.

**Problem 1 (LeetCode 547, Number of Provinces).** An $n \times n$ matrix states for every pair of cities whether they are directly connected. A province is a group of cities connected directly or through other cities. Count the provinces.

> [!SOLUTION] Show solution
>
> 1. Start with `make_sets(n)` and a counter `provinces = n`.
> 2. For every pair $i < j$ with a connection, call `unite(i, j)` and lower the counter by one when it returns true.
> 3. Return the counter. Reading the matrix costs $\Theta(n^2)$, and the at most $n^2/2$ calls to `unite` cost $O(n^2\,\alpha(n))$ in total, which is effectively $\Theta(n^2)$. A depth-first search over the matrix gives the same answer in $\Theta(n^2)$.

**Problem 2 (LeetCode 684, Redundant Connection).** A tree on $n$ vertices received one extra edge, so the graph has exactly one cycle. Return an edge whose removal leaves a tree; if several edges qualify, return the one that appears last in the input.

> [!SOLUTION] Show solution
>
> 1. Process the edges in input order with `unite`.
> 2. The first edge whose `unite` returns false joins two vertices that the earlier edges already connect, so it closes the cycle. Return it.
> 3. Every edge whose removal leaves a tree lies on the cycle, and the returned edge is the cycle edge that comes last in the input, because the cycle cannot close before its last edge arrives. The cost is $O(n\,\alpha(n))$.

**Problem 3 (LeetCode 990, Satisfiability of Equality Equations).** Each equation has the form `a==b` or `a!=b` for lowercase letters. Decide whether integers can be assigned to the letters so that all equations hold.

> [!SOLUTION] Show solution
>
> 1. Use 26 elements, one per letter.
> 2. First pass: for every equation `x==y`, call `unite(x, y)`.
> 3. Second pass: for every equation `x!=y`, return false if `find(x) == find(y)`.
> 4. Return true; giving each set its own integer satisfies everything. The two passes matter, because an inequality early in the list may be contradicted only by equalities that come later: for `a==b`, `b!=c`, `c==a`, a single pass would accept `b!=c` before `c==a` links `c` to `b`.

**Problem 4 (LeetCode 721, Accounts Merge).** Each account is a name followed by email addresses. Two accounts belong to the same person exactly when they share an address, and people with the same name can be different people. Merge the accounts and list each person's addresses in sorted order.

> [!SOLUTION] Show solution
>
> 1. Give every distinct address an index with a hash map, and remember the name of the account where it first appeared.
> 2. For each account, unite its first address with each of its other addresses.
> 3. Group the addresses by `find`, sort each group, and put the remembered name in front.
> 4. Names are never united, so two people called John who share no address stay apart. With $E$ addresses in total, the unions cost $O(E\,\alpha(E))$ and the sorting $O(E \log E)$.

**Problem 5 (LeetCode 1319, Number of Operations to Make Network Connected).** There are $n$ computers and a list of cables. A cable may be unplugged and used to join two other computers. Return the least number of moves that connects all computers, or $-1$ if it cannot be done.

> [!SOLUTION] Show solution
>
> 1. Connecting $n$ computers needs at least $n - 1$ cables, so return $-1$ when the number of cables $m$ is smaller.
> 2. Otherwise count the components $c$ with union-find. The successful unions use $n - c$ cables, so the other $m - (n - c)$ cables close cycles and are spare. Since $m \ge n - 1$, there are at least $c - 1$ spare cables, and joining $c$ components needs exactly $c - 1$ moves, one spare cable per move.
> 3. On the network of this chapter there are 7 computers and 6 cables, so enough cables exist. The 2 components need $2 - 1 = 1$ move, for example the spare cable `2-0` replugged as `2-3`.

**Problem 6 (implement union-find with path compression).** This is the code of `uf.c`. The usual follow-up questions are why union by rank is needed as well (compression alone still allows a slow first find on a long chain, and only both together give the $\alpha(n)$ bound), whether rank equals height after compression (it does not, it is an upper bound on the longest path in links), how deep the recursion can go ($\lfloor \log_2 n \rfloor + 1$ calls with union by rank) and how elements that are strings are handled (map them to indices first).

<Quiz id="q8" />

The next place this structure appears is [Kruskal's algorithm](/minimum-spanning-trees#kruskal), where union-find decides, edge by edge, whether a cheap edge joins two separate trees or would close a cycle.

## Sources {#sources}

- B. A. Galler and M. J. Fischer, "An improved equivalence algorithm", Communications of the ACM, 1964, introduced the forest of parent pointers.
- J. E. Hopcroft and J. D. Ullman, "Set merging algorithms", SIAM Journal on Computing, 1973, proved the $O(m \log^* n)$ bound.
- R. E. Tarjan, "Efficiency of a good but not linear set union algorithm", Journal of the ACM, 1975, proved the $O(m\,\alpha(n))$ bound.
- R. E. Tarjan and J. van Leeuwen, "Worst-case analysis of set union algorithms", Journal of the ACM, 1984, analysed path halving, path splitting and compression without union by rank.
- M. L. Fredman and M. E. Saks, "The cell probe complexity of dynamic data structures", Proceedings of the ACM Symposium on Theory of Computing, 1989, proved the matching lower bound.
- T. H. Cormen, C. E. Leiserson, R. L. Rivest and C. Stein, Introduction to Algorithms, chapter "Data Structures for Disjoint Sets", for the definition of $A_k$ and $\alpha$ used here.
