---
title: "Topological Sort, Round 2, 5: Pruning Leaves to Collect Coins"
slug: "topological-sort-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the shortest round trip through a tree that collects every coin within two steps, by peeling leaves the way Kahn's algorithm peels vertices of in-degree zero. Covers the brute force over standing sets, the two peeling phases, the trace and the cost."
tags: [data-structures, algorithms, interview-problems, topological-sort, c]
series: "Data Structures and Algorithms"
series_order: 304
teaches: [lc2603-collect-coins-in-a-tree]
mentions: [dag, topological-sort-dfs, kahn-algorithm, cycle-detection-directed]
prerequisites: [topological-sort-and-scc, topological-sort-problems-4]
merged_from: []
---

[Kahn's algorithm](/topological-sort-and-scc#kahn) repeatedly takes a vertex with nothing left in front of it, removes it and lowers the counts of its neighbours. The [previous chapter](/topological-sort-problems-4) carried a start and finish time along that order. This chapter uses the same removal loop on an undirected tree, where the count is the plain degree and the vertices that can be removed are the leaves, the junctions with exactly one path.

A tree with at least two vertices always has a leaf, so peeling never gets stuck, and removing a leaf leaves a smaller tree. Two peeling styles appear. In the cascade style, a queue receives every vertex that becomes a leaf, and the loop runs until the queue is empty. In the layer style, all the current leaves are collected first and removed together, and then the leaves of the smaller tree are looked at. The one problem below needs both: the cascade to throw away what is useless and two layers to use up a reach of two steps.

## Shortest round trip that picks up every coin, reaching 2 steps away {#lc2603}

Practise it on LeetCode: 2603. Collect Coins in a Tree.

A park has $n$ junctions numbered from 0, joined by $n - 1$ paths so that there is exactly one way between any two junctions. Some junctions hold a coin. You choose any junction to start at. Standing at a junction, you can pick up every coin that is at most two paths away from it. Walking along one path costs one, and you must finish where you started. The function `collect_coins` returns the smallest total number of path walks that picks up every coin.

Our example is a park with 10 junctions and these paths: 0-1, 1-2, 2-3, 3-4, 4-5, 5-6, 2-7, 7-8 and 1-9. Junctions 0, 6 and 8 hold coins. Junctions 0 to 6 form a long spine, junctions 7 and 8 hang from junction 2, and junction 9 hangs from junction 1.

Try standing at junction 2. Junction 0 is two paths away through junction 1, and junction 8 is two paths away through junction 7, so both coins are picked up. The coin at junction 6 is four paths away and stays. Walking 2-3-4 and standing at junction 4 reaches junction 6 through junction 5. The trip is 2, 3, 4 and back, which is 4 path walks, and the answer for this park is 4.

### Brute force {#lc2603-brute}

Whatever route you take, the junctions you stand on form a connected set $S$, because you walk from one to the next. A closed walk that visits every junction of a connected set $S$ in a tree has to cross each path inside $S$ twice, once out and once back, and a depth-first tour achieves exactly that. So its cost is $2(|S| - 1)$.

The brute force therefore tries every non-empty set $S$ of junctions. It keeps the connected ones, checks that every coin lies within two paths of some junction of $S$, and takes the smallest $2(|S| - 1)$. Distances come from a breadth-first search started at every junction. For our park there are 1023 non-empty sets. In general there are $2^n - 1$ of them and each costs about $n^2$ work to check, so the total grows like $2^n n^2$. A park with 30 junctions already has over a billion sets, and the problem allows parks with 30,000 junctions.

<details><summary>Brute force program</summary>

```c title="collect_coins_brute.c"
/* collect_coins_brute.c: brute force straight from the definition. Try every
   set S of junctions you could stand on: it must be connected (a tour visits
   it with 2 (|S| - 1) edge walks) and every coin must be within 2 steps of
   some junction of S. The smallest such S gives the answer. 2^n sets, each
   checked in Theta(n^2): hopeless beyond about 20 junctions. */
#include <stdio.h>

#define MAXV 64
#define BMAX 16         /* junctions the brute force can handle */

int b_dist[BMAX][BMAX];
int b_adj[BMAX][BMAX];
int b_q[BMAX], b_seen[BMAX];

/* distances in the tree by a BFS from every junction */
static void b_distances(int n)
{
    int s, i, j, u, front, rear;
    for (s = 0; s < n; s++) {
        for (i = 0; i < n; i++)
            b_dist[s][i] = -1;
        b_dist[s][s] = 0;
        front = rear = 0;
        b_q[rear++] = s;
        while (front < rear) {
            u = b_q[front++];
            for (j = 0; j < n; j++)
                if (b_adj[u][j] && b_dist[s][j] == -1) {
                    b_dist[s][j] = b_dist[s][u] + 1;
                    b_q[rear++] = j;
                }
        }
    }
}

/* is the set of junctions in mask connected? */
static int b_connected(int n, int mask)
{
    int i, j, u, front = 0, rear = 0, count = 0, total = 0;
    for (i = 0; i < n; i++) {
        b_seen[i] = 0;
        total += (mask >> i) & 1;
    }
    for (i = 0; i < n; i++)
        if ((mask >> i) & 1)
            break;
    b_seen[i] = 1;
    b_q[rear++] = i;
    while (front < rear) {
        u = b_q[front++];
        count++;
        for (j = 0; j < n; j++)
            if (b_adj[u][j] && ((mask >> j) & 1) && !b_seen[j]) {
                b_seen[j] = 1;
                b_q[rear++] = j;
            }
    }
    return count == total;
}

int collect_coins_brute(int n, const int coin[], int edges[][2])
{
    int i, j, e, mask, best = -1, size, ok;
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            b_adj[i][j] = 0;
    for (e = 0; e < n - 1; e++) {
        b_adj[edges[e][0]][edges[e][1]] = 1;
        b_adj[edges[e][1]][edges[e][0]] = 1;
    }
    b_distances(n);
    for (mask = 1; mask < (1 << n); mask++) {
        size = 0;
        for (i = 0; i < n; i++)
            size += (mask >> i) & 1;
        if (best != -1 && 2 * (size - 1) >= best)
            continue;
        if (!b_connected(n, mask))
            continue;
        ok = 1;
        for (i = 0; i < n && ok; i++) {
            if (!coin[i])
                continue;
            ok = 0;
            for (j = 0; j < n; j++)
                if (((mask >> j) & 1) && b_dist[j][i] <= 2)
                    ok = 1;
        }
        if (ok)
            best = 2 * (size - 1);
    }
    return best;
}

static void show_brute(const char *name, int n, const int coin[], int edges[][2])
{
    int i;
    printf("%s, coins at", name);
    for (i = 0; i < n; i++)
        if (coin[i])
            printf(" %d", i);
    printf(": %d edge walks\n", collect_coins_brute(n, coin, edges));
}

int main(void)
{
    int t[9][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5},
                   {5, 6}, {2, 7}, {7, 8}, {1, 9}};
    int c1[10] = {1, 0, 0, 0, 0, 0, 1, 0, 1, 0};
    int c2[10] = {1, 0, 0, 0, 0, 0, 1, 0, 0, 0};
    int c3[10] = {0, 0, 0, 0, 0, 0, 1, 0, 0, 0};
    int c4[10] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    show_brute("10 junctions", 10, c1, t);
    show_brute("10 junctions", 10, c2, t);
    show_brute("10 junctions", 10, c3, t);
    show_brute("10 junctions", 10, c4, t);
    return 0;
}
```

```text output-of="collect_coins_brute.c"
10 junctions, coins at 0 6 8: 4 edge walks
10 junctions, coins at 0 6: 4 edge walks
10 junctions, coins at 6: 0 edge walks
10 junctions, coins at 0 1 2 3 4 5 6 7 8 9: 4 edge walks
```

</details>

### The key observation {#lc2603-idea}

Ask which junctions we never need to visit.

A leaf without a coin is useless. Standing on it helps nobody, since the only thing it could do is pick up coins that a neighbour can also pick up, and walking out to it costs two path walks. We cut it. Cutting it lowers the degree of its neighbour, which may now be a leaf without a coin, and then that one is useless too. This is a cascade, and a queue handles it exactly as in Kahn's algorithm. When the cascade ends, every leaf of the remaining tree holds a coin.

The second observation uses the reach of two. A coin on a leaf can be picked up from two paths inside the tree, so we do not have to walk out to that leaf or to the junction next to it. We remove the current leaves, which is one layer, and remove the leaves of what is left, which is a second layer. Layers have to be removed one at a time. If we cascaded here, a long arm of the tree would melt away completely, although a coin at its far end needs us to go within two steps of it.

What remains after the two layers is the set of junctions we must stand on. Every removed junction with a coin is within two paths of a remaining junction, because each layer moves one step toward the remaining part. Conversely, every leaf of the remaining tree had, before the peeling, a path of two steps leading outward to a coin that can only be reached from that leaf or from beyond it. So the walk must reach every leaf of the remaining tree, and a closed walk that reaches all the leaves of a tree covers every path between them twice. The answer is twice the number of paths that remain, which is $2(m - 1)$ for $m$ remaining junctions. If one junction or none remains, nothing needs to be walked and the answer is 0.

<Quiz id="q1" />

### The solution in C {#lc2603-code}

The tree is stored with three arrays: `head[u]` holds the first half edge of junction `u`, `nxt[e]` the next half edge of the same junction, and `to[e]` the junction the half edge leads to. Each path becomes two half edges, numbered `2e` and `2e + 1`, and `add_edge` also counts the degree of the junction it starts from. The array `alive[u]` says whether `u` is still in the tree, and `left` counts the junctions still alive. The first block is the helper and the setup.

```c id="lc2603-core"
void add_edge(int u, int v, int e)
{
    to[e] = v;
    nxt[e] = head[u];
    head[u] = e;
    deg[u]++;
}

int collect_coins(int n, const int coin[],
                  int edge[][2])
{
    int i, u, v, e, front = 0, rear = 0, left = n;
    int round, cnt;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        deg[i] = 0;
        alive[i] = 1;
    }
    for (e = 0; e < n - 1; e++) {
        add_edge(edge[e][0], edge[e][1], 2 * e);
        add_edge(edge[e][1], edge[e][0], 2 * e + 1);
    }
```

Step one is the cascade. The queue starts with every junction that is a leaf (degree at most one, which also covers a lone junction) and holds no coin. When a junction is removed, each living neighbour loses one degree, and a neighbour whose degree just reached one joins the queue if it holds no coin. A leaf that holds a coin stays, since step two needs it.

```c id="lc2603-core-2"
    /* 1: coinless leaves go, and whatever becomes
       a coinless leaf after them */
    for (i = 0; i < n; i++)
        if (deg[i] <= 1 && !coin[i])
            queue[rear++] = i;
    while (front < rear) {
        u = queue[front++];
        alive[u] = 0;
        left--;
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            if (!alive[v])
                continue;
            if (--deg[v] == 1 && !coin[v])
                queue[rear++] = v;
        }
    }
```

Step two removes two layers. The leaves of the current tree are collected into `leaves` first and removed afterwards, so a junction that becomes a leaf during the removal waits for the next round. The last line turns the number of junctions that remain into the answer.

```c id="lc2603-core-3"
    /* 2: two layers of leaves go, layer by layer */
    for (round = 0; round < 2; round++) {
        cnt = 0;
        for (i = 0; i < n; i++)
            if (alive[i] && deg[i] <= 1)
                leaves[cnt++] = i;
        for (i = 0; i < cnt; i++) {
            u = leaves[i];
            alive[u] = 0;
            left--;
            for (e = head[u]; e != -1; e = nxt[e])
                if (alive[to[e]])
                    deg[to[e]]--;
        }
    }
    return left <= 1 ? 0 : 2 * (left - 1);
}
```


<details><summary>Full program</summary>

```c title="collect_coins.c"
/* collect_coins.c: a tree of n junctions (edges u-v), coin[i] = 1 if junction i
   has a coin. Start anywhere, pick up every coin within 2 steps of where you
   stand, walk along edges, come back to the start: fewest edge walks.
   Peel coinless leaves (cascade), then peel two layers of leaves; the answer
   is twice the edges that remain. */
#include <stdio.h>

#define MAXV 64

/* adjacency in arrays: head[u], nxt[e], to[e] (two
   half edges per tree edge); deg[u] = living
   neighbours; alive[u] = still in the tree */
int head[MAXV], nxt[2 * MAXV], to[2 * MAXV];
int deg[MAXV], alive[MAXV];
int queue[MAXV], leaves[MAXV];

void add_edge(int u, int v, int e)
{
    to[e] = v;
    nxt[e] = head[u];
    head[u] = e;
    deg[u]++;
}

int collect_coins(int n, const int coin[],
                  int edge[][2])
{
    int i, u, v, e, front = 0, rear = 0, left = n;
    int round, cnt;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        deg[i] = 0;
        alive[i] = 1;
    }
    for (e = 0; e < n - 1; e++) {
        add_edge(edge[e][0], edge[e][1], 2 * e);
        add_edge(edge[e][1], edge[e][0], 2 * e + 1);
    }
    /* 1: coinless leaves go, and whatever becomes
       a coinless leaf after them */
    for (i = 0; i < n; i++)
        if (deg[i] <= 1 && !coin[i])
            queue[rear++] = i;
    while (front < rear) {
        u = queue[front++];
        alive[u] = 0;
        left--;
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            if (!alive[v])
                continue;
            if (--deg[v] == 1 && !coin[v])
                queue[rear++] = v;
        }
    }
    /* 2: two layers of leaves go, layer by layer */
    for (round = 0; round < 2; round++) {
        cnt = 0;
        for (i = 0; i < n; i++)
            if (alive[i] && deg[i] <= 1)
                leaves[cnt++] = i;
        for (i = 0; i < cnt; i++) {
            u = leaves[i];
            alive[u] = 0;
            left--;
            for (e = head[u]; e != -1; e = nxt[e])
                if (alive[to[e]])
                    deg[to[e]]--;
        }
    }
    return left <= 1 ? 0 : 2 * (left - 1);
}

static void show(const char *name, int n, const int coin[], int edges[][2])
{
    int i;
    printf("%s, coins at", name);
    for (i = 0; i < n; i++)
        if (coin[i])
            printf(" %d", i);
    printf(": %d edge walks\n", collect_coins(n, coin, edges));
}

int main(void)
{
    int t[9][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5},
                   {5, 6}, {2, 7}, {7, 8}, {1, 9}};
    int c1[10] = {1, 0, 0, 0, 0, 0, 1, 0, 1, 0};
    int c2[10] = {1, 0, 0, 0, 0, 0, 1, 0, 0, 0};
    int c3[10] = {0, 0, 0, 0, 0, 0, 1, 0, 0, 0};
    int c4[10] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    show("10 junctions", 10, c1, t);
    show("10 junctions", 10, c2, t);
    show("10 junctions", 10, c3, t);
    show("10 junctions", 10, c4, t);
    return 0;
}
```

</details>

```text id="lc2603-out" output-of="collect_coins.c"
10 junctions, coins at 0 6 8: 4 edge walks
10 junctions, coins at 0 6: 4 edge walks
10 junctions, coins at 6: 0 edge walks
10 junctions, coins at 0 1 2 3 4 5 6 7 8 9: 4 edge walks
```

<SeeLink src="verify/see/collect_coins.c" output="lc2603-out" label="Step through this in See" />

### Trace on our example {#lc2603-trace}

The first line of the trace lists the degrees of junctions 0 to 9. Junctions 0, 6, 8 and 9 have degree 1, so they are the leaves. Junction 9 holds no coin, so it enters the queue.

Step one removes junction 9 and leaves 9 junctions. The degree of junction 1 drops from 3 to 2. Junction 1 is not a leaf, so the cascade stops after one removal. Every leaf of the remaining tree now holds a coin.

Step two, layer one. The leaves are junctions 0, 6 and 8, and all three are collected before any is removed. Removing them leaves 8, then 7, then 6 junctions. The degree of junction 1 becomes 1, the degree of junction 5 becomes 1 and the degree of junction 7 becomes 1. Junctions 1, 5 and 7 are leaves now, but they were not leaves while the layer was collected, so they wait.

Step two, layer two. The leaves are junctions 1, 5 and 7. Removing them leaves 5, then 4, then 3 junctions. The junctions 2, 3 and 4 remain, joined by 2 paths, so the answer is 2 x 2 = 4. This matches the brute force, which found the set {2, 3, 4} as the smallest standing set.

<details><summary>Trace of the run</summary>

```text id="lc2603-trace" output-of="collect_coins_trace.c"
10 junctions, edges 0-1 1-2 2-3 3-4 4-5 5-6 2-7 7-8 1-9, coins at 0 6 8
degrees: 1 3 3 2 2 2 1 2 1 1
step 1: coinless leaves
  9 is a leaf without a coin: into the queue
  remove 9 (left 9): deg[1] -> 2
    alive: 0 1 2 3 4 5 6 7 8   deg: 1 2 3 2 2 2 1 2 1 -
step 2: two layers of leaves
  layer 1, leaves now: 0 6 8
  remove 0 (left 8): deg[1] -> 1
  remove 6 (left 7): deg[5] -> 1
  remove 8 (left 6): deg[7] -> 1
    alive: 1 2 3 4 5 7   deg: - 1 3 2 2 1 - 1 - -
  layer 2, leaves now: 1 5 7
  remove 1 (left 5): deg[2] -> 2
  remove 5 (left 4): deg[4] -> 1
  remove 7 (left 3): deg[2] -> 1
    alive: 2 3 4   deg: - - 1 2 1 - - - - -
left 3 junctions, 2 edges: answer 2 x 2 = 4 edge walks
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc2603-cost}

Every junction enters the queue at most once and is removed at most once, and every half edge is looked at once when its junction is removed. Step one therefore costs $O(n)$. Step two runs two rounds, and each round scans all $n$ junctions to collect the leaves and then looks at the half edges of the removed ones, so it also costs $O(n)$. The total is $O(n)$ time, which for 30,000 junctions is a few hundred thousand simple operations. The arrays `head`, `deg`, `alive`, `queue` and `leaves` have one entry per junction and `nxt` and `to` have two entries per path, so the space is $O(n)$ as well. Compared with the brute force's $2^n n^2$ this is the difference between impossible and instant.

Edge cases. With no coins at all, the cascade removes every junction, including the last one, because a lone junction has degree 0 and counts as a leaf. In our second program run the only coin is at junction 6. The cascade eats everything else, step two removes junction 6, and the answer is 0. With a single junction holding a coin, step two removes it and the answer is 0. With coins at every junction, step one removes nothing and the peeling leaves the same 3 junctions as in the trace, so the answer is again 4. The test `left <= 1` matters: when no junction remains, the formula $2(m - 1)$ would give $-2$.

> [!NOTE] Interview corner
> What to say aloud: "A leaf without a coin is never worth visiting, so I cut those first and keep cutting while new coinless leaves appear, which is Kahn's algorithm with the degree as the count. Then a reach of two means I do not need the last two layers of the tree, so I peel exactly two layers, collecting each layer before removing it. What remains is connected, and a closed walk over it costs twice its paths."
>
> Usual follow-ups: how does the solution change if the reach is $k$ steps (peel $k$ layers in the second phase), why the answer is twice the edges (a closed walk in a tree crosses every edge on it twice), how to do it with a depth-first search (compute for each subtree the depth of its deepest coin and keep the subtree only if that depth is at least two), and what the cost is (linear).
>
> Classic mistakes: cascading in step two, which removes whole arms that still have coins; removing leaves while collecting them, so the second layer is contaminated by the first; forgetting that a lone junction counts as a leaf; and returning $2(m - 1)$ when $m$ is 0.

<Quiz id="q3" />

<Quiz id="q4" />

## Changing the reach {#reach}

Both steps are ordinary leaf peeling, so the solution adapts easily. If the coins could be picked up from three paths away, step two would peel three layers, which is a change of the loop bound in the code above. If coins could only be picked up on the spot, no layer would be peeled and the answer would be twice the number of paths of the smallest subtree holding every coin.

As an exercise, take the park in this chapter with the coins on junctions 0, 6 and 8 and a reach of three. Peel three layers after the cascade and decide whether the answer changes, then confirm it by walking the trip yourself.

<Quiz id="q5" />
