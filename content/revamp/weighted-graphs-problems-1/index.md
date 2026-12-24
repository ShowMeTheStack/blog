---
title: "Weighted Graphs 1: Signal Spread Time and Route with the Smallest Effort"
slug: "weighted-graphs-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems on graphs whose edges carry numbers: how long a news item takes to reach every city, and which route across a grid asks the least effort."
tags: [data-structures, algorithms, interview-problems, weighted-graphs, c]
series: "Data Structures and Algorithms"
series_order: 135
teaches: [lc743-network-delay-time, lc1631-path-with-minimum-effort]
mentions: [minimum-spanning-tree]
prerequisites: [minimum-spanning-trees]
merged_from: []
---

A weighted graph attaches a number to every edge: a travel time, a price, a height difference. The chapters on [Dijkstra's algorithm with a binary heap](/shortest-paths#dijkstra-heap) and on [Prim's and Kruskal's algorithms](/minimum-spanning-trees#kruskal) gave the toolkit. Dijkstra settles the closest unsettled vertex, relaxes its edges and keeps the candidates in a min-heap of (distance, vertex) pairs. [Prim](/minimum-spanning-trees#prim) runs the same loop with a different key, the cheapest edge into the growing tree. Kruskal sorts the edges by weight and uses union-find to skip an edge that would close a cycle.

Both problems below use the Dijkstra loop. The first uses it as it stands. In the second, the meaning of "distance" changes while the loop stays the same.

## How to recognise a weighted-graph problem {#recognise}

Look for numbers on the edges together with a question about the cheapest, fastest or smallest of something. The wording then points to a tool.

- One source, non-negative weights, and a question about the best way to reach one vertex or every vertex: Dijkstra.
- "When has everyone received it?" asks for the largest of the shortest distances, so run Dijkstra once and take the maximum.
- "The biggest step along the route must be small" is a bottleneck question. Dijkstra works with the maximum in place of the sum, and Kruskal works too, because a route with the smallest bottleneck exists inside the minimum spanning tree.
- "Connect everything as cheaply as possible" is a minimum spanning tree question.
- If every edge has the same weight, plain breadth-first search is enough. If some weights are negative, Dijkstra can fail and [Bellman-Ford](/shortest-paths#bellman-ford) is the tool. If the edges have no weights at all, the [graph traversal](/graph-traversal) chapter applies.

The first problem below is the second bullet, and the second problem is the third.

## When every city has heard {#lc743}

Practise it on LeetCode: 743. Network Delay Time.

A network has 5 cities, numbered 0 to 4. Cables are one-way, and each cable has a travel time. A news item starts in city 0 at time 0 and travels along every cable at once. Once a city has the news, it passes it on through all its outgoing cables. We want the time at which the last city hears the news, or -1 if some city never hears it.

Our example has six cables, written from>to:time. They are 0>1:4, 0>2:1, 2>1:2, 1>3:1, 2>3:5 and 3>4:3. City 1 can be reached directly in 4, but the route 0, 2, 1 takes only 1 + 2 = 3. City 3 can be reached through city 2 in 1 + 5 = 6, or through city 1 in 3 + 1 = 4. City 4 hears the news 3 after city 3 does, at time 7. The last city to hear it does so at time 7, so the answer is 7. If the cable 3>4 is removed, city 4 is unreachable and the answer is -1.

Each city hears the news at its shortest-path distance from city 0. The answer is therefore the largest of those distances, or -1 if one of them is infinite.

### Brute force {#lc743-brute}

The simplest idea is to keep a distance for every city, set to infinity except for the source, and to look at every cable again and again. A cable from a to b with time w improves city b whenever dist[a] + w is smaller than dist[b]. A shortest route has at most n - 1 cables, so n - 1 rounds over all m cables are enough. This is the Bellman-Ford method.

On our example that is 4 rounds of 6 cables, 24 checks. The cost is $O(n \cdot m)$ in general. For a network of 100 cities and 5000 cables it means 99 rounds of 5000 checks, about 495000 checks, and most of them find nothing to improve.

<details><summary>Brute force program</summary>

```c title="delay_brute.c"
/* delay_brute.c: keep relaxing every edge, n - 1 times over (Bellman-Ford style).
   Cost O(n * m): every round looks at every edge, even those that cannot improve anything. */
#include <stdio.h>

int network_delay_brute(int t[][3], int m, int n, int src)
{
    int dist[100], round, i, worst = 0;
    for (i = 0; i < n; i++)
        dist[i] = 1000000000;
    dist[src] = 0;
    for (round = 0; round < n - 1; round++)
        for (i = 0; i < m; i++)
            if (dist[t[i][0]] != 1000000000 && dist[t[i][0]] + t[i][2] < dist[t[i][1]])
                dist[t[i][1]] = dist[t[i][0]] + t[i][2];
    for (i = 0; i < n; i++) {
        if (dist[i] == 1000000000)
            return -1;
        if (dist[i] > worst)
            worst = dist[i];
    }
    return worst;
}

int main(void)
{
    int t[][3] = {{0, 1, 4}, {0, 2, 1}, {2, 1, 2}, {1, 3, 1}, {2, 3, 5}, {3, 4, 3}};
    printf("everyone hears at time %d\n", network_delay_brute(t, 6, 5, 0));
    return 0;
}
```

```text output-of="delay_brute.c"
everyone hears at time 7
```

</details>

### The key observation {#lc743-idea}

Dijkstra's proof needs one fact: when a route is extended by a cable, its time never decreases. Weights are not negative, so the unsettled city with the smallest tentative time cannot be reached any faster through another unsettled city, because that route would already be at least as long. This city's time is final.

So the algorithm repeats three steps. Take the unsettled city with the smallest time. Declare its time final. Offer every outgoing cable as an improvement to its neighbour. A min-heap of (time, city) pairs finds the smallest one in $O(\log m)$. When a city's time improves, the old pair stays in the heap; when it is popped later, its time is larger than the one in dist and it is skipped as stale. After the loop, dist holds every city's shortest time, and the answer is the largest entry.

### The solution in C {#lc743-code}

The cables are stored in arrays: head[u] is the most recent cable leaving u, and nxt links to the previous one, so the cables out of u form a chain. The function network_delay builds these chains, calls dijkstra, and reads the largest distance. The full listing, with the heap and dijkstra, follows the key function.

Cities that cannot be reached keep the distance INF, a billion, so the loop that reads dist returns -1 as soon as it sees one. Adjacent cables out of the same city are tried in the reverse of the order they were given, which is why the trace below looks at 0>2 before 0>1.

```c id="lc743-core"
/* t[i] = {from, to, time}: a one-way cable.
   Returns when the last city hears the news,
   or -1 if some city never does. */
int network_delay(int t[][3], int m, int n, int src)
{
    int i, worst = 0;
    for (i = 0; i < n; i++)
        head[i] = -1;
    for (i = 0; i < m; i++) {
        to[i] = t[i][1];
        cost[i] = t[i][2];
        nxt[i] = head[t[i][0]];
        head[t[i][0]] = i;
    }
    dijkstra(n, src);
    for (i = 0; i < n; i++) {
        if (dist[i] == INF)
            return -1;
        if (dist[i] > worst)
            worst = dist[i];
    }
    return worst;
}
```

<details><summary>Full program</summary>

```c title="delay.c"
/* delay.c: how long until every city hears the news. Dijkstra with a min-heap. */
#include <stdio.h>

#define MAXN 100
#define MAXE 6000
#define INF 1000000000

static int head[MAXN], nxt[MAXE], to[MAXE], cost[MAXE];   /* adjacency lists in arrays */
static int dist[MAXN];
static int hd[MAXE + 1], hv[MAXE + 1], hsize;             /* heap of (distance, vertex) */

static void push(int d, int v)
{
    int i = hsize++;
    while (i > 0 && hd[(i - 1) / 2] > d) {
        hd[i] = hd[(i - 1) / 2];
        hv[i] = hv[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    hd[i] = d;
    hv[i] = v;
}

static void pop(int *d, int *v)         /* removes the smallest distance */
{
    int ld, lv, i = 0, c;
    *d = hd[0];
    *v = hv[0];
    hsize--;
    ld = hd[hsize];
    lv = hv[hsize];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hsize)
            break;
        if (c + 1 < hsize && hd[c + 1] < hd[c])
            c++;
        if (hd[c] >= ld)
            break;
        hd[i] = hd[c];
        hv[i] = hv[c];
        i = c;
    }
    hd[i] = ld;
    hv[i] = lv;
}

/* dist[v] = the cheapest time from src to v
   (INF if v cannot be reached) */
void dijkstra(int n, int src)
{
    int i, u, v, d, e, nd;
    for (i = 0; i < n; i++)
        dist[i] = INF;
    dist[src] = 0;
    hsize = 0;
    push(0, src);
    while (hsize > 0) {
        pop(&d, &u);
        if (d > dist[u])
            continue;       /* an old entry */
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            nd = d + cost[e];
            if (nd < dist[v]) {   /* cheaper */
                dist[v] = nd;
                push(nd, v);
            }
        }
    }
}

/* t[i] = {from, to, time}: a one-way cable.
   Returns when the last city hears the news,
   or -1 if some city never does. */
int network_delay(int t[][3], int m, int n, int src)
{
    int i, worst = 0;
    for (i = 0; i < n; i++)
        head[i] = -1;
    for (i = 0; i < m; i++) {
        to[i] = t[i][1];
        cost[i] = t[i][2];
        nxt[i] = head[t[i][0]];
        head[t[i][0]] = i;
    }
    dijkstra(n, src);
    for (i = 0; i < n; i++) {
        if (dist[i] == INF)
            return -1;
        if (dist[i] > worst)
            worst = dist[i];
    }
    return worst;
}

int main(void)
{
    int t[][3] = {{0, 1, 4}, {0, 2, 1}, {2, 1, 2}, {1, 3, 1}, {2, 3, 5}, {3, 4, 3}};
    printf("everyone hears at time %d\n", network_delay(t, 6, 5, 0));
    return 0;
}
```

</details>

```text id="lc743-out" output-of="delay.c"
everyone hears at time 7
```

<SeeLink src="verify/see/delay.c" output="lc743-out" label="Step through this in See" />

### Trace on our example {#lc743-trace}

Each pop in the trace takes the smallest pair from the heap.

1. Pop 1 takes (0, city 0). City 0 is settled at 0. The cable 0>2 gives 1 and the cable 0>1 gives 4. Both are better than infinity, so both are pushed.
2. Pop 2 takes (1, city 2). Its cable 2>3 offers 1 + 5 = 6, and 2>1 offers 1 + 2 = 3. The offer of 3 beats the 4 that city 1 has, so dist[1] becomes 3. The pair (4, city 1) stays in the heap as a stale entry.
3. Pop 3 takes (3, city 1). The cable 1>3 offers 3 + 1 = 4, which beats 6, so city 3 improves to 4.
4. Pop 4 takes (4, city 1). The distance of city 1 is already 3, so this pair is stale and is skipped.
5. Pop 5 takes (4, city 3). The cable 3>4 gives city 4 the value 7.
6. Pop 6 takes (6, city 3), which is stale because city 3 has distance 4.
7. Pop 7 takes (7, city 4) and settles it. The heap is empty.

The final distances are 0, 3, 1, 4 and 7 for cities 0 to 4, and the largest is 7. Seven pops happened for six cables and one starting pair; two of them were stale.

<details><summary>Trace of the run</summary>

```text id="lc743-trace" output-of="delay_trace.c"
start: dist [0 inf inf inf inf] heap [(0,0)]
pop 1: (d=0, u=0) settle 0 at 0
   edge 0>2 cost 1: nd=1 vs dist[2]=inf -> better, push (1,2)
   dist [0 inf 1 inf inf] heap [(1,2)]
   edge 0>1 cost 4: nd=4 vs dist[1]=inf -> better, push (4,1)
   dist [0 4 1 inf inf] heap [(1,2) (4,1)]
pop 2: (d=1, u=2) settle 2 at 1
   edge 2>3 cost 5: nd=6 vs dist[3]=inf -> better, push (6,3)
   dist [0 4 1 6 inf] heap [(4,1) (6,3)]
   edge 2>1 cost 2: nd=3 vs dist[1]=4 -> better, push (3,1)
   dist [0 3 1 6 inf] heap [(3,1) (6,3) (4,1)]
pop 3: (d=3, u=1) settle 1 at 3
   edge 1>3 cost 1: nd=4 vs dist[3]=6 -> better, push (4,3)
   dist [0 3 1 4 inf] heap [(4,1) (6,3) (4,3)]
pop 4: (d=4, u=1) stale (dist[1] is 3), skip
pop 5: (d=4, u=3) settle 3 at 4
   edge 3>4 cost 3: nd=7 vs dist[4]=inf -> better, push (7,4)
   dist [0 3 1 4 7] heap [(6,3) (7,4)]
pop 6: (d=6, u=3) stale (dist[3] is 4), skip
pop 7: (d=7, u=4) settle 4 at 7
final: dist [0 3 1 4 7]
answer (largest dist) = 7
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc743-cost}

**Time.** Every cable is relaxed at most once, when its source city is settled, and each relaxation pushes at most one pair. So the heap sees at most m + 1 pushes and the same number of pops. Each costs $O(\log m)$, and when there are no parallel cables $m \le n^2$, so $\log m \le 2 \log n$. The total is $O(m \log n)$. For 100 cities and 5000 cables that is about 5000 pushes of roughly 13 steps each, around 65000 steps, against 495000 for the brute force.

**Space.** The arrays for the cables take $O(m)$, dist takes $O(n)$ and the heap holds at most $m + 1$ pairs, so the total is $O(n + m)$.

**Edge cases.**

- One city and no cables: the loop reads dist[0] = 0 and returns 0.
- A cable that points backwards, such as 1>0 when the news starts at 0, can leave a city unreachable. Two cities with only that cable give -1.
- Zero-time cables and self-loops are harmless. A self-loop never improves its own city, and a time of 0 is allowed because weights only need to be non-negative.
- Parallel cables between the same cities: the cheapest one wins, since the other offers are not better.
- Some city unreachable: -1, even though other cities have finite times. Taking the maximum of the finite ones would give a wrong answer.
- Overflow: INF is a billion and is never added to, because the code only relaxes from settled cities, whose distance is finite.
- Negative times are outside the problem. They break the proof above.

> [!NOTE] Interview corner
> **What to say aloud.** Each city hears the news at its shortest-path distance from the source, so the answer is the largest of these distances, or -1 if one is infinite. The weights are non-negative, so Dijkstra with a min-heap fits, in $O(m \log n)$ time. The brute force relaxes all edges $n - 1$ times in $O(n \cdot m)$.
>
> **Follow-ups.** Asked for the route itself, keep a parent array that is updated each time dist improves. With negative weights, move to Bellman-Ford. For a dense graph with many cables, an array scan for the closest city gives $O(n^2)$ and needs no heap. With few cables, a heap is better.
>
> **Classic mistakes.** Returning the sum of all distances instead of the maximum. Forgetting that unreachable cities give -1. Leaving out the stale check, which is still correct but slower. Using a visited flag that is set when a city is pushed instead of when it is popped, which can fix a city at a worse time. Reading a one-way cable in both directions.

<Quiz id="q2" />

## The route with the smallest effort {#lc1631}

Practise it on LeetCode: 1631. Path With Minimum Effort.

A grid has rows and columns of cells, and each cell has a height. You start in the top-left cell and want to reach the bottom-right cell, moving up, down, left or right. The effort of a route is the biggest height difference between two neighbouring cells along it. We want the smallest effort over all routes.

Our grid is 3 by 3:

```text
1 3 5
2 8 3
1 4 2
```

Along the top row and down the right column the heights are 1, 3, 5, 3, 2, with steps 2, 2, 2 and 1, so the effort is 2. Down the left column and along the bottom they are 1, 2, 1, 4, 2, with steps 1, 1, 3 and 2, so the effort is 3. Any route through the middle 8 has a step of at least 5. The smallest effort is 2. In the code the cells are numbered row by row, cell $v = r \cdot 3 + c$, from 0 to 8.

### Brute force {#lc1631-brute}

Try every route: a depth-first search walks every simple path from the top-left cell to the bottom-right cell, carries the biggest step so far, and keeps the smallest result at the target. One cut helps a little: when the biggest step on the way is no better than the best answer found, stop.

The number of simple paths grows very fast. A 3 by 3 grid has 12 corner-to-corner simple paths, a 4 by 4 grid has 184, a 5 by 5 grid has 8512 and a 6 by 6 grid has 1262816. The growth is exponential, so a grid of 100 by 100 is out of reach.

<details><summary>Brute force program</summary>

```c title="effort_brute.c"
/* effort_brute.c: try every route. A depth-first search walks every simple path from the
   top-left to the bottom-right cell, carrying the biggest step so far, and keeps the smallest
   of those. The number of paths explodes, so this is for small grids only. */
#include <stdio.h>

#define MAXC 100
#define BR 6                            /* the brute force handles grids up to 6 by 6 */
#define INF 1000000000

static int on_path[BR][BR];
static int answer;

static int step(int a, int b)
{
    return a > b ? a - b : b - a;
}

static void walk(int h[][MAXC], int rows, int cols, int r, int c, int worst)
{
    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};
    int k, nr, nc, w;
    if (worst >= answer)
        return;                         /* already no better than a route we know */
    if (r == rows - 1 && c == cols - 1) {
        answer = worst;
        return;
    }
    on_path[r][c] = 1;
    for (k = 0; k < 4; k++) {
        nr = r + dr[k];
        nc = c + dc[k];
        if (nr < 0 || nr >= rows || nc < 0 || nc >= cols || on_path[nr][nc])
            continue;
        w = step(h[r][c], h[nr][nc]);
        if (w < worst)
            w = worst;
        walk(h, rows, cols, nr, nc, w);
    }
    on_path[r][c] = 0;
}

int min_effort_brute(int h[][MAXC], int rows, int cols)
{
    int r, c;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            on_path[r][c] = 0;
    answer = INF;
    walk(h, rows, cols, 0, 0, 0);
    return answer;
}

int main(void)
{
    int h[3][MAXC] = {{1, 3, 5}, {2, 8, 3}, {1, 4, 2}};
    printf("smallest effort: %d\n", min_effort_brute(h, 3, 3));
    return 0;
}
```

```text output-of="effort_brute.c"
smallest effort: 2
```

</details>

### The key observation {#lc1631-idea}

The sum of the steps is replaced by their maximum. Dijkstra's proof only needs the cost of a route not to decrease when the route is extended. A sum never decreases when a non-negative step is added, and a maximum never decreases when another step is considered. The same loop therefore works.

Take the unsettled cell with the smallest effort so far. That value is final, because any other route to it would pass through a cell with a larger effort already. From it, offer each neighbour the value max(effort so far, this step). If the value is better than what the neighbour has, store it and push it into the heap. The only change from the first problem is the relaxation rule: a maximum where the sum was.

A second idea speeds it up. We only need the target cell, so the loop stops when the target is popped. Its effort is final at that point, and nothing in the heap can beat it.

<Quiz id="q3" />

### The solution in C {#lc1631-code}

The heap is the one from the first problem, now holding (effort, cell) pairs, and step(a, b) is the absolute difference of two heights. The array best[v] plays the role of dist[v]. The first block sets up best and the heap.

```c id="lc1631-core"
/* h[r][c] is the height of the cell in row r, column c; moves go up, down, left, right.
   The effort of a route is its biggest step between two neighbouring cells. Returns the
   smallest effort of any route from (0, 0) to (rows - 1, cols - 1). */
int min_effort(int h[][MAXC], int rows, int cols)
{
    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};
    int i, d, u, r, c, k, nr, nc, v, nd, target = rows * cols - 1;
    for (i = 0; i <= target; i++)
        best[i] = INF;
    best[0] = 0;
    hsize = 0;
    push(0, 0);
```

The main loop then does the work.

```c id="lc1631-core2"
    while (hsize > 0) {
        pop(&d, &u);
        if (d > best[u])
            continue;           /* an old pair */
        if (u == target)
            return d;           /* d is final */
        r = u / cols;
        c = u % cols;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= rows || nc < 0 || nc >= cols)
                continue;
            v = nr * cols + nc;
            nd = step(h[r][c], h[nr][nc]);
            if (nd < d)
                nd = d;         /* the biggest step so far */
            if (nd < best[v]) {
                best[v] = nd;
                push(nd, v);
            }
        }
    }
    return best[target];
}
```

The direction arrays dr and dc list the neighbours in the order up, down, left, right, and the bounds test skips cells outside the grid. The line that raises nd to d is the whole difference from the first problem. The early return when u equals target is a speed-up and does not change the answer.

<details><summary>Full program</summary>

```c title="effort.c"
/* effort.c: the route from the top-left cell to the bottom-right cell whose biggest height
   step is the smallest. Dijkstra with a min-heap, where a route's cost is its biggest step. */
#include <stdio.h>

#define MAXR 100
#define MAXC 100
#define MAXN (MAXR * MAXC)
#define INF 1000000000

static int best[MAXN];                              /* best[v]: smallest effort known for cell v */
static int hd[4 * MAXN + 1], hv[4 * MAXN + 1], hsize;   /* heap of (effort, cell) */

static void push(int d, int v)
{
    int i = hsize++;
    while (i > 0 && hd[(i - 1) / 2] > d) {
        hd[i] = hd[(i - 1) / 2];
        hv[i] = hv[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    hd[i] = d;
    hv[i] = v;
}

static void pop(int *d, int *v)         /* removes the smallest effort */
{
    int ld, lv, i = 0, c;
    *d = hd[0];
    *v = hv[0];
    hsize--;
    ld = hd[hsize];
    lv = hv[hsize];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hsize)
            break;
        if (c + 1 < hsize && hd[c + 1] < hd[c])
            c++;
        if (hd[c] >= ld)
            break;
        hd[i] = hd[c];
        hv[i] = hv[c];
        i = c;
    }
    hd[i] = ld;
    hv[i] = lv;
}

static int step(int a, int b)           /* the height difference, never negative */
{
    return a > b ? a - b : b - a;
}

/* h[r][c] is the height of the cell in row r, column c; moves go up, down, left, right.
   The effort of a route is its biggest step between two neighbouring cells. Returns the
   smallest effort of any route from (0, 0) to (rows - 1, cols - 1). */
int min_effort(int h[][MAXC], int rows, int cols)
{
    static const int dr[4] = {-1, 1, 0, 0};
    static const int dc[4] = {0, 0, -1, 1};
    int i, d, u, r, c, k, nr, nc, v, nd, target = rows * cols - 1;
    for (i = 0; i <= target; i++)
        best[i] = INF;
    best[0] = 0;
    hsize = 0;
    push(0, 0);
    while (hsize > 0) {
        pop(&d, &u);
        if (d > best[u])
            continue;           /* an old pair */
        if (u == target)
            return d;           /* d is final */
        r = u / cols;
        c = u % cols;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= rows || nc < 0 || nc >= cols)
                continue;
            v = nr * cols + nc;
            nd = step(h[r][c], h[nr][nc]);
            if (nd < d)
                nd = d;         /* the biggest step so far */
            if (nd < best[v]) {
                best[v] = nd;
                push(nd, v);
            }
        }
    }
    return best[target];
}

int main(void)
{
    int h[3][MAXC] = {{1, 3, 5}, {2, 8, 3}, {1, 4, 2}};
    printf("smallest effort: %d\n", min_effort(h, 3, 3));
    return 0;
}
```

</details>

```text id="lc1631-out" output-of="effort.c"
smallest effort: 2
```

<SeeLink src="verify/see/effort.c" output="lc1631-out" label="Step through this in See" />

### Trace on our example {#lc1631-trace}

Pops in order of effort. Directions are tried up, down, left, right.

1. Pop 1 takes (0, cell 0) at height 1. The cell below has height 2, step 1, so best[3] = 1. The cell to the right has height 3, step 2, so best[1] = 2.
2. Pop 2 takes (1, cell 3). Cell 0 is settled and gives nothing new. The cell below, cell 6 with height 1, gets max(1, 1) = 1. The middle cell, with height 8, has step 6 and gets 6.
3. Pop 3 takes (1, cell 6). Its neighbour cell 7 has height 4, step 3, so best[7] = 3.
4. Pop 4 takes (2, cell 1). The middle cell 4 now gets max(2, 5) = 5, which improves on 6. The old pair (6, cell 4) stays in the heap as a stale entry. Cell 2 at height 5 gets max(2, 2) = 2.
5. Pop 5 takes (2, cell 2). Cell 5 at height 3 gets 2.
6. Pop 6 takes (2, cell 5). The target, cell 8 at height 2, has step 1, but the route so far already has effort 2, so it gets max(2, 1) = 2. A route keeps its worst step.
7. Pop 7 takes (2, cell 8), the target. The loop returns 2.

Cells were settled in the order 0, 3, 6, 1, 2, 5, 8. The three remaining pairs in the heap were never looked at.

<details><summary>Trace of the run</summary>

```text id="lc1631-trace" output-of="effort_trace.c"
cells: v = r * 3 + c, heights [1 3 5 / 2 8 3 / 1 4 2]
start:   best [0 inf inf inf inf inf inf inf inf] heap [(0,0)]
pop 1: (d=0, u=0) cell (0,0) h=1 settled at 0
   to (1,0) h=2, cell 3: step 1, max(0, 1) = 1 vs best[3]=inf -> better, push (1,3)
   best [0 inf inf 1 inf inf inf inf inf] heap [(1,3)]
   to (0,1) h=3, cell 1: step 2, max(0, 2) = 2 vs best[1]=inf -> better, push (2,1)
   best [0 2 inf 1 inf inf inf inf inf] heap [(1,3) (2,1)]
pop 2: (d=1, u=3) cell (1,0) h=2 settled at 1
   to (0,0) h=1, cell 0: step 1, max(1, 1) = 1 vs best[0]=0 -> no change
   to (2,0) h=1, cell 6: step 1, max(1, 1) = 1 vs best[6]=inf -> better, push (1,6)
   best [0 2 inf 1 inf inf 1 inf inf] heap [(1,6) (2,1)]
   to (1,1) h=8, cell 4: step 6, max(1, 6) = 6 vs best[4]=inf -> better, push (6,4)
   best [0 2 inf 1 6 inf 1 inf inf] heap [(1,6) (2,1) (6,4)]
pop 3: (d=1, u=6) cell (2,0) h=1 settled at 1
   to (1,0) h=2, cell 3: step 1, max(1, 1) = 1 vs best[3]=1 -> no change
   to (2,1) h=4, cell 7: step 3, max(1, 3) = 3 vs best[7]=inf -> better, push (3,7)
   best [0 2 inf 1 6 inf 1 3 inf] heap [(2,1) (6,4) (3,7)]
pop 4: (d=2, u=1) cell (0,1) h=3 settled at 2
   to (1,1) h=8, cell 4: step 5, max(2, 5) = 5 vs best[4]=6 -> better, push (5,4)
   best [0 2 inf 1 5 inf 1 3 inf] heap [(3,7) (6,4) (5,4)]
   to (0,0) h=1, cell 0: step 2, max(2, 2) = 2 vs best[0]=0 -> no change
   to (0,2) h=5, cell 2: step 2, max(2, 2) = 2 vs best[2]=inf -> better, push (2,2)
   best [0 2 2 1 5 inf 1 3 inf] heap [(2,2) (3,7) (5,4) (6,4)]
pop 5: (d=2, u=2) cell (0,2) h=5 settled at 2
   to (1,2) h=3, cell 5: step 2, max(2, 2) = 2 vs best[5]=inf -> better, push (2,5)
   best [0 2 2 1 5 2 1 3 inf] heap [(2,5) (3,7) (5,4) (6,4)]
   to (0,1) h=3, cell 1: step 2, max(2, 2) = 2 vs best[1]=2 -> no change
pop 6: (d=2, u=5) cell (1,2) h=3 settled at 2
   to (0,2) h=5, cell 2: step 2, max(2, 2) = 2 vs best[2]=2 -> no change
   to (2,2) h=2, cell 8: step 1, max(2, 1) = 2 vs best[8]=inf -> better, push (2,8)
   best [0 2 2 1 5 2 1 3 2] heap [(2,8) (3,7) (5,4) (6,4)]
   to (1,1) h=8, cell 4: step 5, max(2, 5) = 5 vs best[4]=5 -> no change
pop 7: (d=2, u=8) cell (2,2) h=2 is the target: settled, answer 2
   heap still holds [(3,7) (6,4) (5,4)], never looked at
final:   best [0 2 2 1 5 2 1 3 2] heap [(3,7) (6,4) (5,4)]
smallest effort: 2
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc1631-cost}

**Time.** There are $N = rows \cdot cols$ cells. Each cell is settled once and relaxes its at most 4 neighbours, so there are at most $4N$ pushes and the same number of pops. Each costs $O(\log N)$, so the total is $O(N \log N)$. For a 100 by 100 grid, $N = 10000$, which is about 40000 pushes of roughly 14 steps each, around 560000 steps.

**Space.** best takes $O(N)$ and the heap holds at most $4N + 1$ pairs, so the total is $O(N)$.

**Edge cases.**

- One cell: the start is the target and is popped first, so the effort is 0.
- One row or one column: only one route exists, so the answer is its biggest step. The row 1 9 2 9 gives 8.
- All heights equal: effort 0.
- A longer route can be better. In the grid 1 2 3 / 9 9 4 / 7 6 5, the route along the top row and down the right column rises by 1 at every step, so its effort is 1, while going down the left column from 1 to 9 has a step of 8.
- Large heights: with heights up to a million, steps are at most 999999, and INF is never added to, so no overflow occurs.
- Non-square grids need r = u / cols and c = u % cols; using rows there is wrong when the two differ.

> [!NOTE] Interview corner
> **What to say aloud.** This is a shortest-path problem where the cost of a route is its biggest step instead of the sum of its steps. A maximum does not decrease when a route grows, so Dijkstra's argument still holds. I keep (effort, cell) pairs in a min-heap, relax with the maximum, and return when the target is popped. That takes $O(N \log N)$ time and $O(N)$ space.
>
> **Follow-ups.** Binary search on the answer: for a limit t, a breadth-first search that only takes steps of at most t tells whether the target is reachable, giving $O(N \log H)$ for heights up to H. Kruskal also works: sort the grid's edges by step and unite cells until the two corners are in one group. The smallest effort is the largest step added. To print the route, keep a parent array. With diagonal moves, only dr and dc change.
>
> **Classic mistakes.** Adding the steps instead of taking the maximum. Using the step alone and forgetting to take the maximum with the effort so far. Marking a cell visited when it is first pushed, which blocks a cheaper later arrival. Returning when the target is first pushed instead of when it is popped. Using rows where cols belongs in u / cols.

## One loop, two kinds of cost {#shared-loop}

The loop is the same in both problems: pop the smallest pair, skip it if it is stale, relax the neighbours, push the improvements. In the first problem the cost of a route is the sum of its times, and the answer is the largest of all shortest distances. In the second the cost is the biggest step, and the answer is the cost of one target cell. Any rule under which a route never gets cheaper as it grows can replace the sum.

Brute force costs $O(n \cdot m)$ in the first problem and grows exponentially in the second. With a heap the first needs $O(m \log n)$ and the second $O(N \log N)$.

<Quiz id="q5" />
