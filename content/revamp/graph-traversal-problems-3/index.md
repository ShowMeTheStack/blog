---
title: "Graph Traversal 3: Two-Colouring a Graph and Splitting into Two Groups"
slug: "graph-traversal-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems about splitting into two sides: deciding whether a network can be coloured with two colours using a breadth-first search, and splitting people who dislike each other into two groups using a depth-first search. Both run in linear time."
tags: [data-structures, algorithms, interview-problems, graph-traversal, c]
series: "Data Structures and Algorithms"
series_order: 124
teaches: [lc785-is-graph-bipartite, lc886-possible-bipartition]
mentions: [bipartite-check]
prerequisites: [graph-traversal, graph-traversal-problems-2]
merged_from: []
---

The chapter on [graph traversal](/graph-traversal) showed that a breadth-first search visits a graph layer by layer with a queue, and that a mark on every visited vertex keeps each vertex to one visit. The [previous chapter](/graph-traversal-problems-2) used that walk to count the parts of a graph and to see what a set of keys can reach. This chapter uses the walk to give every vertex one of two labels. A graph is [bipartite](/graph-traversal#bipartite) when its vertices can be split into two sides so that every link joins the two sides, and a graph is bipartite exactly when it has no cycle of odd length.

The first problem asks whether a network given as neighbour lists can be split into two sides, and solves it with a breadth-first search. The second asks whether a crowd of people, given as a list of pairs who dislike each other, can be split into two groups, and solves it with a depth-first search on lists built from the pairs. Both problems are the same question, and either search solves either problem.

## Two sides for a network {#lc785}

Practise it on LeetCode: 785. Is Graph Bipartite?.

A network has $n$ vertices numbered from 0. For every vertex we are given the list of its neighbours, and a link between $a$ and $b$ appears in both lists. The task is to put every vertex on side 0 or side 1 so that every link joins a vertex of side 0 to a vertex of side 1, and to report the sides, or to report that no such split exists. A vertex without links may go on either side, and a vertex linked to itself can never be placed.

Our example has 7 vertices and the links `0-1 0-2 1-3 2-3 3-4 2-5`, and vertex 6 has no link at all. The neighbour lists are `0:[1 2]`, `1:[0 3]`, `2:[0 3 5]`, `3:[1 2 4]`, `4:[3]`, `5:[2]` and `6:[]`. The expected answer is the split with sides `0 1 1 0 1 0 0`, which puts vertices 0, 3, 5 and 6 on side 0 and vertices 1, 2 and 4 on side 1. A second network adds the link `1-2` to the first one. Vertices 0, 1 and 2 are then linked in pairs, a triangle, and three vertices that are all linked to each other cannot be spread over only two sides.

### Brute force {#lc785-brute}

The direct method is to try every split. Bit $u$ of a mask holds the side of vertex $u$, so the masks from 0 up to $2^n - 1$ cover every way of placing the $n$ vertices. For each mask the program looks at every link from both ends and checks that the two ends have different bits, and it keeps the first mask that passes. A mask costs $\Theta(n + m)$ to check, where $m$ is the number of links, so the whole search costs $\Theta(2^n (n + m))$. For our 7 vertices there are 128 masks, which is instant. For 30 vertices there are more than a billion masks, and for 100 vertices the search would not finish in any useful time. The brute force may print a different valid split from the fast solution, for instance with the sides swapped, because it takes the first mask that works. On our first network both programs print the same line.

<details><summary>Brute force program</summary>

```c title="two_sides_brute.c"
#include <stdio.h>

#define MAXN 12

/* Brute force: try every way of putting the n vertices
   on 2 sides (bit u of mask = side of u, 2^n masks) and
   check every link: its two ends must differ. Fills
   side[] with the first split that works. */
int two_sides_brute(int n, int adj[][MAXN], int deg[],
                    int side[])
{
    int mask, u, k, ok;
    for (mask = 0; mask < (1 << n); mask++) {
        ok = 1;
        for (u = 0; u < n && ok; u++)
            for (k = 0; k < deg[u]; k++)
                if (((mask >> u) & 1) ==
                    ((mask >> adj[u][k]) & 1)) {
                    ok = 0;
                    break;
                }
        if (ok) {
            for (u = 0; u < n; u++)
                side[u] = (mask >> u) & 1;
            return 1;
        }
    }
    return 0;
}

static void add_link(int adj[][MAXN], int deg[], int a, int b)
{
    adj[a][deg[a]++] = b;
    adj[b][deg[b]++] = a;
}

static void report(int n, int adj[][MAXN], int deg[])
{
    int side[MAXN], u;
    if (two_sides_brute(n, adj, deg, side)) {
        printf("sides");
        for (u = 0; u < n; u++)
            printf(" %d", side[u]);
        printf("\n");
    } else
        printf("not possible\n");
}

int main(void)
{
    int adj[MAXN][MAXN], deg[MAXN] = {0};
    add_link(adj, deg, 0, 1);
    add_link(adj, deg, 0, 2);
    add_link(adj, deg, 1, 3);
    add_link(adj, deg, 2, 3);
    add_link(adj, deg, 3, 4);
    add_link(adj, deg, 2, 5);
    printf("first network: ");
    report(7, adj, deg);
    add_link(adj, deg, 1, 2);
    printf("with link 1-2: ");
    report(7, adj, deg);
    return 0;
}
```

```text output-of="two_sides_brute.c"
first network: sides 0 1 1 0 1 0 0
with link 1-2: not possible
```

</details>

### The key observation {#lc785-idea}

Suppose vertex 0 goes on side 0. Every neighbour of 0 shares a link with it, so each neighbour is forced onto side 1. The neighbours of those vertices are forced onto side 0, and so on. Inside one connected part of the network there is no choice at all except the side of the first vertex. This gives a search with a queue: the start gets side 0, and every vertex discovered from a vertex $u$ gets the side opposite to $u$. A side array holds -1 for a vertex that has no side yet, so that the value 0 can mean side 0.

When the search looks at a neighbour that already has a side, that side must be the opposite one. If it is the same side as the current vertex, the link joins two vertices on one side, and since all sides were forced, no split can exist. The answer is then "not possible". A network may have several parts, and the walk from one start never leaves its part. An outer loop therefore starts a new search from every vertex that still has no side.

The clash is the signature of an odd cycle. A vertex that is reached by two routes of different parity closes a cycle of odd length with them, and going around such a cycle the sides alternate and come back wrong. If the search ends without a clash, every link was checked from both ends and joins two different sides.

### The solution in C {#lc785-code}

The function `paint` runs the search on one part, and `two_sides` supplies the starts. The listing below is the part of the program that prints a result; the full program in the box under it contains everything else. In `paint`, the first lines give the start vertex side 0 and put it in the queue. The loop takes the front vertex `u`, looks at each neighbour `v` and has two cases. If `v` has no side, it gets `1 - side[u]` and joins the queue. If `v` already has a side equal to the side of `u`, the function returns 0 at once. When the queue empties, every link of the part has been checked and the function returns 1. In `two_sides`, every entry of `side` starts at -1, the loop over all vertices starts `paint` at each vertex without a side, and any clash makes the whole answer 0.

```c id="lc785-core"
static void report(int n, int adj[][MAXN], int deg[])
{
    int side[MAXN], u;
    if (two_sides(n, adj, deg, side)) {
        printf("sides");
        for (u = 0; u < n; u++)
            printf(" %d", side[u]);
        printf("\n");
    } else
        printf("not possible\n");
}
```

<details><summary>Full program</summary>

```c title="two_sides.c"
#include <stdio.h>

#define MAXN 12   /* vertices 0..n-1 */

/* BFS from s: s goes on side 0, and every vertex it
   discovers goes on the side opposite its discoverer.
   Returns 0 when a link has both ends on one side. */
static int paint(int adj[][MAXN], int deg[],
                 int side[], int s)
{
    int queue[MAXN], qh = 0, qt = 0, u, v, k;
    side[s] = 0;
    queue[qt++] = s;
    while (qh < qt) {
        u = queue[qh++];
        for (k = 0; k < deg[u]; k++) {
            v = adj[u][k];
            if (side[v] == -1) {
                side[v] = 1 - side[u];
                queue[qt++] = v;
            } else if (side[v] == side[u])
                return 0;
        }
    }
    return 1;
}

/* n vertices 0..n-1; adj[u] holds the deg[u] neighbours
   of u (every link is listed from both ends). Puts each
   vertex on side 0 or 1 so that every link joins the
   two sides: fills side[] and returns 1, or returns 0
   when no such split exists. */
int two_sides(int n, int adj[][MAXN], int deg[],
              int side[])
{
    int u;
    for (u = 0; u < n; u++)
        side[u] = -1;
    for (u = 0; u < n; u++)
        if (side[u] == -1 &&
            !paint(adj, deg, side, u))
            return 0;
    return 1;
}

static void add_link(int adj[][MAXN], int deg[], int a, int b)
{
    adj[a][deg[a]++] = b;
    adj[b][deg[b]++] = a;
}

static void report(int n, int adj[][MAXN], int deg[])
{
    int side[MAXN], u;
    if (two_sides(n, adj, deg, side)) {
        printf("sides");
        for (u = 0; u < n; u++)
            printf(" %d", side[u]);
        printf("\n");
    } else
        printf("not possible\n");
}

int main(void)
{
    int adj[MAXN][MAXN], deg[MAXN] = {0};
    /* 7 vertices, links 0-1 0-2 1-3 2-3 3-4 2-5; 6 alone */
    add_link(adj, deg, 0, 1);
    add_link(adj, deg, 0, 2);
    add_link(adj, deg, 1, 3);
    add_link(adj, deg, 2, 3);
    add_link(adj, deg, 3, 4);
    add_link(adj, deg, 2, 5);
    printf("first network: ");
    report(7, adj, deg);
    add_link(adj, deg, 1, 2);      /* one more link: 1-2 */
    printf("with link 1-2: ");
    report(7, adj, deg);
    return 0;
}
```

</details>

```text id="lc785-out" output-of="two_sides.c"
first network: sides 0 1 1 0 1 0 0
with link 1-2: not possible
```

<SeeLink src="verify/see/two_sides.c" output="lc785-out" label="Step through this in See" />

<Quiz id="q1" />

### Trace on our example {#lc785-trace}

The trace below follows the first network and then the network with the extra link. The search starts at vertex 0 and gives it side 0. Taking 0 from the queue, the neighbours 1 and 2 have no side, so both get side 1 and the queue holds 1 and 2. Taking 1, the neighbour 0 is on side 0, which is fine, and the neighbour 3 has no side, so it gets side 0. Taking 2, its neighbours 0 and 3 are both on side 0, which is again fine. The vertex 3 has been reached by two routes, 0-1-3 and 0-2-3, of the same length, which is what a square needs, and the check confirms they agree. The neighbour 5 gets side 0. Taking 3, the neighbours 1 and 2 are on side 1 and the neighbour 4 gets side 1. Taking 5 and then 4 only finds neighbours that already have the opposite side, and the queue becomes empty.

The outer loop skips vertices 1 to 5, which already have sides, and starts a new part at vertex 6, which has no neighbours and gets side 0. The result is `0 1 1 0 1 0 0`, as the brute force found. With the link 1-2 added, the search goes the same way until vertex 1 is taken from the queue. Its neighbour 2 is already on side 1, the same side as 1, so the link 1-2 cannot cross and the function returns 0 before vertex 3 is even processed.

<details><summary>Trace of the run</summary>

```text id="lc785-trace" output-of="two_sides_trace.c"
first network: 7 vertices, links 0-1 0-2 1-3 2-3 3-4 2-5, vertex 6 alone
vertex 0 has no side: a new part begins
  start at 0: side[0] = 0, queue [0]
  take 0 (side 0) from the queue
    neighbour 1 has no side yet: side[1] = 1, queue it
    neighbour 2 has no side yet: side[2] = 1, queue it
    side [0 1 1 . . . .], queue [1 2]
  take 1 (side 1) from the queue
    neighbour 0 is already on side 0, fine
    neighbour 3 has no side yet: side[3] = 0, queue it
    side [0 1 1 0 . . .], queue [2 3]
  take 2 (side 1) from the queue
    neighbour 0 is already on side 0, fine
    neighbour 3 is already on side 0, fine
    neighbour 5 has no side yet: side[5] = 0, queue it
    side [0 1 1 0 . 0 .], queue [3 5]
  take 3 (side 0) from the queue
    neighbour 1 is already on side 1, fine
    neighbour 2 is already on side 1, fine
    neighbour 4 has no side yet: side[4] = 1, queue it
    side [0 1 1 0 1 0 .], queue [5 4]
  take 5 (side 0) from the queue
    neighbour 2 is already on side 1, fine
    side [0 1 1 0 1 0 .], queue [4]
  take 4 (side 1) from the queue
    neighbour 3 is already on side 0, fine
    side [0 1 1 0 1 0 .], queue []
vertex 1 is on side 1 already, skip
vertex 2 is on side 1 already, skip
vertex 3 is on side 0 already, skip
vertex 4 is on side 1 already, skip
vertex 5 is on side 0 already, skip
vertex 6 has no side: a new part begins
  start at 6: side[6] = 0, queue [6]
  take 6 (side 0) from the queue, no neighbours
    side [0 1 1 0 1 0 0], queue []
answer: sides 0 1 1 0 1 0 0
--- with one more link 1-2
vertex 0 has no side: a new part begins
  start at 0: side[0] = 0, queue [0]
  take 0 (side 0) from the queue
    neighbour 1 has no side yet: side[1] = 1, queue it
    neighbour 2 has no side yet: side[2] = 1, queue it
    side [0 1 1 . . . .], queue [1 2]
  take 1 (side 1) from the queue
    neighbour 0 is already on side 0, fine
    neighbour 3 has no side yet: side[3] = 0, queue it
    neighbour 2 is on side 1 too: the link 1-2 cannot cross, CLASH
answer: not possible
```

</details>

### Cost and edge cases {#lc785-cost}

Every vertex receives a side once and enters the queue once, which is $n$ steps. Every link is looked at twice, once from each end, which is $2m$ steps. The time is $\Theta(n + m)$. The side array and the queue hold $n$ entries each, so the extra space is $\Theta(n)$, the lists themselves being the input. The brute force needed $\Theta(2^n (n + m))$. If the network were stored as an adjacency matrix, scanning the neighbours of a vertex would cost $n$ cells, and the total would grow to $\Theta(n^2)$.

The edge cases that matter are these.

- One vertex and no links: the vertex gets side 0 and the answer is yes. With no vertices at all, both loops do not run and the function returns 1.
- Vertices without links: each one starts its own search and gets side 0, as vertex 6 did.
- A vertex linked to itself: when it is taken from the queue, its own neighbour has its own side, so the clash test fires. The answer is "not possible".
- The same link listed several times: every copy is checked against two different sides, so repeated links do no harm.
- Several parts: the outer loop gives each part its own start, and the parts do not influence each other.
- A square or any even cycle works. A triangle, or any cycle with an odd number of links, never does.

> [!NOTE] Interview corner
> **What to say aloud.** "Once one vertex is on side 0, its neighbours are forced onto side 1, theirs onto side 0, and so on, so inside one part there is no choice. I run a BFS with a side array that holds -1 for no side yet. A neighbour that already has the same side as the current vertex is a link that cannot cross, so the answer is no. An outer loop starts a search in every part. The time is $O(n + m)$ and the space is $O(n)$."
>
> **Follow-ups.** Why does a clash mean an odd cycle? The two routes to the clashing vertex have lengths of different parity, and together they close a cycle of odd length. Can a depth-first search do it instead? Yes, with the same rule, and the next problem does exactly that. Can three sides be used? Deciding that is a hard problem, so two sides is the easy special case. How would you print the odd cycle? Remember the parent of each vertex and walk back from both ends of the clashing link.
>
> **Classic mistakes.** Starting the search only at vertex 0 and forgetting the other parts. Using 0 both for side 0 and for no side yet, so that side-0 vertices look unvisited. Comparing only with neighbours that have just been discovered and never with a neighbour that already has a side, which is where the clash shows up. Answering "not possible" as soon as a vertex is reached a second time, which is fine whenever the two sides differ.

<Quiz id="q2" />

## Split people into two groups {#lc886}

Practise it on LeetCode: 886. Possible Bipartition.

There are $n$ people numbered from 1, and $m$ pairs of people who dislike each other. The task is to split everybody into two groups so that no two people who dislike each other share a group, and to report the groups, or to report that no split exists. A person who is in no pair may join either group, and a person who dislikes themselves makes the task impossible.

Our example has 6 people and the dislikes `1-2 1-3 2-4 4-5 3-6 5-6`. Following the dislikes from person 1 round gives the ring 1, 2, 4, 5, 6, 3 and back to 1, a ring of 6 people. The answer is group 0 with people 1, 4 and 6 and group 1 with people 2, 3 and 5. A second example has 5 people in a ring with the dislikes `1-2 2-3 3-4 4-5 5-1`. It has no solution: going round the ring the groups would alternate, and the fifth person would have to be in the same group as the first.

### Brute force {#lc886-brute}

Again the direct method tries every way of splitting the people. Bit $p$ of a mask is the group of person $p$. Because people are numbered from 1, bit 0 is unused, so the loop steps the mask by 2 and stops before the mask reaches `2 << n`, which gives $2^n$ masks. Each mask checks every pair, and the pair must have different bits. The cost is $\Theta(2^n m)$. For 6 people that is 64 masks, and for 30 people it is more than a billion.

<details><summary>Brute force program</summary>

```c title="two_groups_brute.c"
#include <stdio.h>

#define MAXN 12
#define MAXM 30

/* Brute force: try every way of putting the n people
   into 2 groups (bit p of mask = group of person p,
   bit 0 unused, so 2^n masks) and check every dislike
   pair: the two must differ. Fills grp[1..n] with the
   first split that works. */
int two_groups_brute(int n, int m, int dis[][2],
                     int grp[])
{
    int mask, p, k, ok;
    for (mask = 0; mask < (2 << n); mask += 2) {
        ok = 1;
        for (k = 0; k < m; k++)
            if (((mask >> dis[k][0]) & 1) ==
                ((mask >> dis[k][1]) & 1)) {
                ok = 0;
                break;
            }
        if (ok) {
            for (p = 1; p <= n; p++)
                grp[p] = (mask >> p) & 1;
            return 1;
        }
    }
    return 0;
}

static void report(int n, int m, int dis[][2])
{
    int grp[MAXN + 1], p, g;
    if (!two_groups_brute(n, m, dis, grp)) {
        printf("not possible\n");
        return;
    }
    for (g = 0; g < 2; g++) {
        printf("group %d:", g);
        for (p = 1; p <= n; p++)
            if (grp[p] == g)
                printf(" %d", p);
        printf(g == 0 ? ", " : "\n");
    }
}

int main(void)
{
    int dis[MAXM][2] = {
        {1, 2}, {1, 3}, {2, 4}, {4, 5}, {3, 6}, {5, 6}
    };
    int ring[MAXM][2] = {
        {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 1}
    };
    printf("6 people: ");
    report(6, 6, dis);
    printf("5 people in a ring: ");
    report(5, 5, ring);
    return 0;
}
```

```text output-of="two_groups_brute.c"
6 people: group 0: 1 4 6, group 1: 2 3 5
5 people in a ring: not possible
```

</details>

### The key observation {#lc886-idea}

This is the first problem again. People are the vertices, every dislike is a link, and the two groups are the two sides. Only the input differs, since we receive pairs instead of neighbour lists, so the first step is to build the lists. The program stores them in three arrays, `head`, `nxt` and `to`, which hold linked lists without pointers. Every pair gives two arrows, one from each person to the other. The arrow with number `k` goes from some person `a` to `to[k]`. It is put at the front of the list of `a`: `nxt[k]` takes the old first arrow of `a`, and `head[a]` becomes `k`. A list is read by starting at `head[a]` and following `nxt` until -1. Because each new arrow goes to the front, the arrows of a person come out in the reverse of the order in which the pairs were read.

The colouring is a depth-first search this time. The function `paint(p, g)` puts person `p` into group `g`. Then, for everybody `p` dislikes, a person who is already in group `g` is a clash, and a person without a group is painted with group `1 - g` by a recursive call. A loop over all people starts a search in every part. The rule and the theorem are those of the first problem: the split exists exactly when the dislikes contain no cycle of odd length.

### The solution in C {#lc886-code}

The graph lives in arrays at file level, so that `paint` needs only the person and the group. The function `arrow` stores one arrow. `paint` writes the group of `p`, then walks its list. The test `group[to[k]] == g` catches a clash, and `group[to[k]] == -1` leads to the recursive call with the opposite group. If the recursive call reports a clash, it is passed upward by returning 0. The function `two_groups` first clears `head` and `group`, then adds two arrows for every pair, then starts `paint` from every person without a group, and finally copies the groups into `grp`. The listing below shows the printing function, and the full program is in the box beneath it.

```c id="lc886-core"
static void report(int n, int m, int dis[][2])
{
    int grp[MAXN + 1], p, g;
    if (!two_groups(n, m, dis, grp)) {
        printf("not possible\n");
        return;
    }
    for (g = 0; g < 2; g++) {
        printf("group %d:", g);
        for (p = 1; p <= n; p++)
            if (grp[p] == g)
                printf(" %d", p);
        printf(g == 0 ? ", " : "\n");
    }
}
```

<details><summary>Full program</summary>

```c title="two_groups.c"
#include <stdio.h>

#define MAXN 12   /* people 1..n */
#define MAXM 30   /* dislike pairs; each gives 2 arrows */

static int head[MAXN + 1], nxt[2 * MAXM], to[2 * MAXM];
static int group[MAXN + 1];   /* -1 none yet, else 0 or 1 */

static void arrow(int a, int b, int k)
{
    to[k] = b;
    nxt[k] = head[a];
    head[a] = k;
}

/* DFS: p goes into group g, everyone p dislikes into
   group 1 - g, and so on. Returns 0 on a clash. */
static int paint(int p, int g)
{
    int k;
    group[p] = g;
    for (k = head[p]; k != -1; k = nxt[k]) {
        if (group[to[k]] == g)
            return 0;
        if (group[to[k]] == -1 &&
            !paint(to[k], 1 - g))
            return 0;
    }
    return 1;
}

/* dis[k] = {a, b}: persons a and b dislike each other.
   Can the n people be split into 2 groups so that
   nobody shares a group with a person they dislike?
   Fills grp[1..n] with 0 or 1 and returns 1, or
   returns 0 when no such split exists. */
int two_groups(int n, int m, int dis[][2], int grp[])
{
    int p, k;
    for (p = 1; p <= n; p++) {
        head[p] = -1;
        group[p] = -1;
    }
    for (k = 0; k < m; k++) {
        arrow(dis[k][0], dis[k][1], 2 * k);
        arrow(dis[k][1], dis[k][0], 2 * k + 1);
    }
    for (p = 1; p <= n; p++)
        if (group[p] == -1 && !paint(p, 0))
            return 0;
    for (p = 1; p <= n; p++)
        grp[p] = group[p];
    return 1;
}

static void report(int n, int m, int dis[][2])
{
    int grp[MAXN + 1], p, g;
    if (!two_groups(n, m, dis, grp)) {
        printf("not possible\n");
        return;
    }
    for (g = 0; g < 2; g++) {
        printf("group %d:", g);
        for (p = 1; p <= n; p++)
            if (grp[p] == g)
                printf(" %d", p);
        printf(g == 0 ? ", " : "\n");
    }
}

int main(void)
{
    int dis[MAXM][2] = {
        {1, 2}, {1, 3}, {2, 4}, {4, 5}, {3, 6}, {5, 6}
    };
    int ring[MAXM][2] = {
        {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 1}
    };
    printf("6 people: ");
    report(6, 6, dis);
    printf("5 people in a ring: ");
    report(5, 5, ring);
    return 0;
}
```

</details>

```text id="lc886-out" output-of="two_groups.c"
6 people: group 0: 1 4 6, group 1: 2 3 5
5 people in a ring: not possible
```

<SeeLink src="verify/see/two_groups.c" output="lc886-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc886-trace}

The trace follows the 6 people. The search starts at person 1 in group 0. The list of person 1 begins with person 3, because the arrow for the pair `1-3` was added after the one for `1-2`. So person 3 is painted with group 1. Person 3 dislikes 6, who gets group 0, and 6 dislikes 5, who gets group 1. Person 5 sees 6 in group 0, which is fine, and paints 4 with group 0. Person 4 dislikes 5, in the other group, and paints 2 with group 1. Person 2 looks at 4 and 1, and both are in group 0, which is fine. The calls return one after another, and the later checks all find people in the opposite group. The search went once round the ring in the order 1, 3, 6, 5, 4, 2, and every link that closed the ring was a check that succeeded.

The ring of 5 people goes the same way until the last step. Person 1 is in group 0, person 5 in group 1, person 4 in group 0, person 3 in group 1 and person 2 in group 0. Person 2 now looks at person 1, who is also in group 0, and the clash is reported. The five calls all return 0, and the answer is "not possible".

<details><summary>Trace of the run</summary>

```text id="lc886-trace" output-of="two_groups_trace.c"
6 people, dislikes 1-2 1-3 2-4 4-5 3-6 5-6
person 1 has no group: start with group 0
paint(1, 0): person 1 goes into group 0, group [0 . . . . .]
  1 dislikes 3: no group yet, so 3 must go into group 1
  paint(3, 1): person 3 goes into group 1, group [0 . 1 . . .]
    3 dislikes 6: no group yet, so 6 must go into group 0
    paint(6, 0): person 6 goes into group 0, group [0 . 1 . . 0]
      6 dislikes 5: no group yet, so 5 must go into group 1
      paint(5, 1): person 5 goes into group 1, group [0 . 1 . 1 0]
        5 dislikes 6: already in group 0, fine
        5 dislikes 4: no group yet, so 4 must go into group 0
        paint(4, 0): person 4 goes into group 0, group [0 . 1 0 1 0]
          4 dislikes 5: already in group 1, fine
          4 dislikes 2: no group yet, so 2 must go into group 1
          paint(2, 1): person 2 goes into group 1, group [0 1 1 0 1 0]
            2 dislikes 4: already in group 0, fine
            2 dislikes 1: already in group 0, fine
          back from paint(2, 1)
        back from paint(4, 0)
      back from paint(5, 1)
      6 dislikes 3: already in group 1, fine
    back from paint(6, 0)
    3 dislikes 1: already in group 0, fine
  back from paint(3, 1)
  1 dislikes 2: already in group 1, fine
back from paint(1, 0)
person 2 is in group 1 already, skip
person 3 is in group 1 already, skip
person 4 is in group 0 already, skip
person 5 is in group 1 already, skip
person 6 is in group 0 already, skip
answer: group [0 1 1 0 1 0]
--- 5 people in a ring, dislikes 1-2 2-3 3-4 4-5 5-1
person 1 has no group: start with group 0
paint(1, 0): person 1 goes into group 0, group [0 . . . .]
  1 dislikes 5: no group yet, so 5 must go into group 1
  paint(5, 1): person 5 goes into group 1, group [0 . . . 1]
    5 dislikes 1: already in group 0, fine
    5 dislikes 4: no group yet, so 4 must go into group 0
    paint(4, 0): person 4 goes into group 0, group [0 . . 0 1]
      4 dislikes 5: already in group 1, fine
      4 dislikes 3: no group yet, so 3 must go into group 1
      paint(3, 1): person 3 goes into group 1, group [0 . 1 0 1]
        3 dislikes 4: already in group 0, fine
        3 dislikes 2: no group yet, so 2 must go into group 0
        paint(2, 0): person 2 goes into group 0, group [0 0 1 0 1]
          2 dislikes 3: already in group 1, fine
          2 dislikes 1: but 1 is in group 0 too, CLASH
answer: not possible
```

</details>

### Cost and edge cases {#lc886-cost}

Building the arrows takes $2m$ steps, and the search paints every person once and walks every arrow once, which is another $n + 2m$ steps. The time is $\Theta(n + m)$. The arrays `head`, `nxt` and `to` and the group array take $\Theta(n + m)$ space, and the recursion can go as deep as $n$ calls if the people form one long chain, which adds $\Theta(n)$ of stack. The brute force costs $\Theta(2^n m)$.

The edge cases are these.

- One person, or people without any dislike: everybody is in group 0, and the answer is yes.
- A person who dislikes themselves, such as the pair `2-2`: the arrow leads back to the same person, who is already in group `g`, so the clash test fires.
- The same pair given twice: both copies are checked against different groups and the answer does not change.
- A triangle or a ring of 5 people: no. A ring of 6 people: yes.
- Separate pairs such as `1-2` and `3-4`: the loop over all people starts a search in each part.
- Numbering from 1: the arrays have one extra cell, and every loop runs from 1 to $n$. Using 0 as the first index is a common slip.

> [!NOTE] Interview corner
> **What to say aloud.** "People are vertices and every dislike is a link, so the two groups are the two sides of a bipartite graph. I build neighbour lists from the pairs, then run a DFS in which `paint(p, g)` puts `p` in group `g` and everyone `p` dislikes in group `1 - g`. A person already in group `g` is a clash. A loop over all people starts a search in every part. The time and the space are $O(n + m)$, and the answer is yes exactly when there is no odd cycle of dislikes."
>
> **Follow-ups.** The people are numbered from 1: use arrays of size $n + 1$, or subtract 1 once when the pairs are read. Can a BFS do it instead? Yes, the first problem's `paint` gives the same answer without recursion, which matters if the chain of dislikes is very long. How would you print an odd cycle when the answer is no? Keep the parent of each person and walk back from both ends of the clashing pair along the search path.
>
> **Classic mistakes.** Adding one arrow per pair instead of two, so that a clash is invisible from the other side. Testing for a clash only against people who have no group yet. Starting the search only at person 1, so that separate pairs are never checked. Forgetting to clear `head` and `group` between two calls.

<Quiz id="q4" />

## Two colours or an odd cycle {#odd-cycle}

Both problems ask whether a graph can be coloured with two colours so that every link joins two colours. A walk from a start vertex forces the colour of every vertex in its part, and the only way to fail is a link whose ends were forced to the same colour. That happens exactly when the graph has a cycle with an odd number of links. A breadth-first search with a queue and a depth-first search with recursion both do this in $\Theta(n + m)$ time, and the outer loop over all vertices handles graphs that fall apart into several parts. The input format decides only how much work comes first: neighbour lists can be used at once, while a list of pairs must first be turned into lists.

As an exercise, decide without running anything whether 7 people in a ring can be split into two groups, and then check what happens when one more person is added who dislikes only person 1.

<Quiz id="q5" />
