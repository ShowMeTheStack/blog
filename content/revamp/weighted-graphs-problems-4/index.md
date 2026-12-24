---
title: "Weighted Graphs, Round 2, 4: Fewest Arrow Changes to Reach the Corner"
slug: "weighted-graphs-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finding the fewest arrow changes on a route through a grid of arrows. Every move costs 0 or 1, so Dijkstra's heap can be replaced by a deque with free moves at the front and paid moves at the back."
tags: [data-structures, algorithms, interview-problems, weighted-graphs, c]
series: "Data Structures and Algorithms"
series_order: 308
teaches: [lc1368-minimum-cost-to-make-at-least-one-valid-path-in-a-grid]
mentions: [minimum-spanning-tree]
prerequisites: [minimum-spanning-trees, weighted-graphs-problems-3]
merged_from: []
---

[Dijkstra's algorithm](/shortest-paths#dijkstra-heap) keeps a frontier of vertices next to the settled set and always settles the one with the smallest label. The earlier chapters of this pattern kept the frontier in a min-heap, and the heap costs a logarithmic factor on every push and pop. This chapter looks at a case in which the heap is unnecessary: every move costs 0 or 1. The frontier then holds only two different labels at any time, and a [deque](/dsa-queues#circular-deque), which can add and remove items at both ends in constant time, keeps it in order by itself. The method is called 0-1 breadth-first search.

## How to recognise this pattern {#recognise}

A weighted-graph problem asks for the cheapest, fewest or smallest total over routes, and the graph may be hidden in a grid, a set of states or a list of words. The weights and the shape of the question decide the tool.

- Every move costs the same. Plain [breadth-first search](/graph-traversal#bfs) with a queue is enough.
- Every move costs 0 or 1, for example "follow the arrow for free, change it for 1", "walk through an open cell for free, break a wall for 1" or "keep a letter for free, change it for 1". Use 0-1 breadth-first search with a deque.
- Moves have other non-negative costs. Use Dijkstra with a heap.
- A cost can be negative. Dijkstra no longer works, and [Bellman-Ford](/shortest-paths#bellman-ford) is the tool.
- The question counts the routes instead of pricing them. It is a counting problem, and shortest-path methods do not apply.

This chapter has one hard problem, the fewest arrow changes on a route to the corner of a grid.

## Fewest arrow changes to reach the corner {#lc1368}

Practise it on LeetCode: 1368. Minimum Cost to Make at Least One Valid Path in a Grid.

A grid has $m$ rows and $n$ columns, and every cell has an arrow drawn in it: `^` for up, `v` for down, `<` for left and `>` for right. You start in the top left cell and want to reach the bottom right cell. From a cell you may step to the neighbour that its arrow points to, and that step is free. You may also step to any other neighbour (up, down, left or right, never off the grid), but that means changing the arrow of the cell you leave, and each change costs 1. The task is to find the fewest changes over all routes from the start to the corner. Rows and columns are counted from 0, so the start is cell $(0, 0)$.

Our example has 3 rows and 4 columns.

```text
> > ^ <
< v > ^
^ < > ^
```

The first two arrows of the top row lead along the row for free, from $(0,0)$ to $(0,1)$ and on to $(0,2)$. The arrow of $(0,2)$ points up, off the grid, so every move out of that cell costs 1. One best route steps down from $(0,2)$ to $(1,2)$ (change 1), follows the arrow `>` to $(1,3)$ for free, and steps down to $(2,3)$ because the arrow of $(1,3)$ points up (change 2). Another best route leaves $(0,1)$ downwards (change 1), follows `v` to $(2,1)$, steps right to $(2,2)$ because the arrow of $(2,1)$ points left (change 2), and follows `>` to the corner. The answer for this grid is 2, and the trace below shows that no route with a single change exists.

### Brute force {#lc1368-brute}

The brute force tries every route that never visits a cell twice. The recursive function `walk` stands on a cell, tries each of the four neighbours that is on the grid and not yet on the route, and adds 1 to the cost when the arrow of the current cell does not point to that neighbour. When the corner is reached, it keeps the smallest cost seen. It prints 2 for our grid, which agrees with the answer above.

The cost is the number of routes. Corner to corner on a grid of 5 rows and 5 columns there are 8512 such routes, and on 6 rows and 6 columns there are 1,262,816. For a grid of 100 by 100 the count has hundreds of digits, so the brute force is useful only as a check on tiny grids. Dijkstra with a heap would already solve the problem in $O(mn \log(mn))$ time. The goal here is to remove the logarithm.

<details><summary>Brute force program</summary>

```c title="arrow_cost_brute.c"
#include <stdio.h>

#define MAXB 64                   /* the brute force is for tiny grids */

static const int dr[] = {-1, 1, 0, 0};
static const int dc[] = {0, 0, -1, 1};
static const char ARROW[] = "^v<>";

static int best, on_path[MAXB];

/* Brute force: walk every route that never visits a cell twice, add 1 for
   every cell whose arrow we leave in another direction, keep the smallest. */
static void walk(const char g[], int m, int n,
                 int cur, int cost)
{
    int r = cur / n, c = cur % n, k, nr, nc, at;
    if (cur == m * n - 1) {
        if (cost < best)
            best = cost;
        return;
    }
    for (k = 0; k < 4; k++) {
        nr = r + dr[k];
        nc = c + dc[k];
        if (nr < 0 || nr >= m || nc < 0 || nc >= n)
            continue;
        at = nr * n + nc;
        if (on_path[at])
            continue;
        on_path[at] = 1;
        walk(g, m, n, at, cost + (g[cur] != ARROW[k]));
        on_path[at] = 0;
    }
}

int arrow_cost_brute(const char g[], int m, int n)
{
    int i;
    for (i = 0; i < m * n; i++)
        on_path[i] = 0;
    on_path[0] = 1;
    best = m * n;
    walk(g, m, n, 0, 0);
    return best;
}

int main(void)
{
    const char *g = ">>^<"
                    "<v>^"
                    "^<>^";
    printf("fewest changes: %d\n", arrow_cost_brute(g, 3, 4));
    return 0;
}
```

```text output-of="arrow_cost_brute.c"
fewest changes: 2
```

</details>

### The key observation {#lc1368-idea}

Treat every cell as a vertex and every step to a neighbour as an edge. The edge costs 0 if the arrow of the cell you leave points that way and 1 otherwise. The question is then a shortest path with edge weights 0 and 1, so Dijkstra applies. A tempting shortcut is plain breadth-first search with a queue, where a cell is marked as seen when it is first pushed. It finds the route with the fewest steps and adds up the changes on that route. That is a different question, because a long route of free steps can be cheaper than a short route that changes arrows. On our grid the shortcut reports 4 instead of 2. Marking a cell as seen at the first visit is correct only when every edge costs the same.

Dijkstra needs its heap for one job: finding the smallest label in the frontier. With weights 0 and 1 that job disappears. Suppose the smallest label in the frontier is $d$. Every other frontier entry has label $d$ or $d + 1$, because it was reached from a settled cell by one edge of weight at most 1. So the frontier can be kept as a line that holds all labels $d$ first and all labels $d + 1$ after them.

Popping a cell with label $d$ keeps that line sorted in two ways. A neighbour reached by a free step gets label $d$, so it joins the front of the line. A neighbour reached by a paid step gets label $d + 1$, so it joins the back. When the last label $d$ is gone, the front holds $d + 1$ and the same argument continues with $d + 1$. A deque does both insertions and the pop at the front in constant time.

A cell may be pushed twice. It can first be reached by a paid step and pushed at the back with label $d + 1$, and later be reached by a free step with a better label $d$ and pushed at the front. The older entry stays in the line. When it is popped, every neighbour already has a label at least as good, so it changes nothing.

<Quiz id="q1" />

### The solution in C {#lc1368-code}

The function works on a flat array: the cell $(r, c)$ is stored at index `r * n + c`, so a cell number `cur` has row `cur / n` and column `cur % n`. The array `dist` holds the best label found so far for each cell. The first block sets up the labels and the deque.

The label `m * n` is used as infinity, which is safe because no route needs more than $m + n - 2$ changes (change every arrow along one straight route), and that is smaller than the number of cells. The deque is an array twice as long as the grid. Both `head` and `tail` start in the middle, so the line has room to grow in both directions. A push at the front is `dq[--head] = at`, a push at the back is `dq[tail++] = at`, and a pop at the front is `dq[head++]`. No wrap-around is needed, because a cell is pushed at the front at most once and at the back at most once.

```c id="lc1368-core"
/* g[r * n + c] is the arrow drawn in cell (r, c): '^' up, 'v' down, '<' left,
   '>' right. Walking where the arrow points is free; stepping to any other
   neighbour means changing that arrow, which costs 1. Returns the fewest
   changes on a route from (0, 0) to (m - 1, n - 1). */
int arrow_cost(const char g[], int m, int n)
{
    static int dist[MAXC], dq[2 * MAXC];
    int head = MAXC, tail = MAXC;
    int at, cur, r, c, k, nr, nc, w;
    for (at = 0; at < m * n; at++)
        dist[at] = m * n;
    dist[0] = 0;
    dq[tail++] = 0;
```

The main loop pops the front cell and looks at its four neighbours.

```c id="lc1368-loop"
    while (head < tail) {
        cur = dq[head++];
        r = cur / n;
        c = cur % n;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= m || nc < 0 || nc >= n)
                continue;
            at = nr * n + nc;
            w = g[cur] == ARROW[k] ? 0 : 1;
            if (dist[cur] + w < dist[at]) {
                dist[at] = dist[cur] + w;
                if (w == 0)
                    dq[--head] = at;
                else
                    dq[tail++] = at;
            }
        }
    }
    return dist[m * n - 1];
}
```

The loop is Dijkstra with a different frontier. The statement `w = g[cur] == ARROW[k] ? 0 : 1` gives the weight of the edge: 0 when the arrow of the cell being left is the one that points in direction `k`, and 1 otherwise. The arrays `dr`, `dc` and `ARROW` list the four directions in the same order, so direction `k` moves by `dr[k]` rows and `dc[k]` columns and corresponds to the arrow `ARROW[k]`. The bounds test comes first, because an arrow may point off the grid and a neighbour outside the grid must be skipped before its index is computed.

The test `dist[cur] + w < dist[at]` is relaxation. Only an improvement writes a label and pushes the cell, which is why the loop ends even when the arrows form a cycle. A free edge pushes at the front and a paid edge pushes at the back, as in the key observation. The function returns the label of the corner, and the program prints it for our grid.

<Quiz id="q2" />

<details><summary>Full program</summary>

```c title="arrow_cost.c"
#include <stdio.h>

#define MAXC 10000                /* at most 100 x 100 cells */

/* direction k: dr[k], dc[k] is the step, ARROW[k] the arrow that points there */
static const int dr[] = {-1, 1, 0, 0};
static const int dc[] = {0, 0, -1, 1};
static const char ARROW[] = "^v<>";

/* g[r * n + c] is the arrow drawn in cell (r, c): '^' up, 'v' down, '<' left,
   '>' right. Walking where the arrow points is free; stepping to any other
   neighbour means changing that arrow, which costs 1. Returns the fewest
   changes on a route from (0, 0) to (m - 1, n - 1). */
int arrow_cost(const char g[], int m, int n)
{
    static int dist[MAXC], dq[2 * MAXC];
    int head = MAXC, tail = MAXC;
    int at, cur, r, c, k, nr, nc, w;
    for (at = 0; at < m * n; at++)
        dist[at] = m * n;
    dist[0] = 0;
    dq[tail++] = 0;
    while (head < tail) {
        cur = dq[head++];
        r = cur / n;
        c = cur % n;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= m || nc < 0 || nc >= n)
                continue;
            at = nr * n + nc;
            w = g[cur] == ARROW[k] ? 0 : 1;
            if (dist[cur] + w < dist[at]) {
                dist[at] = dist[cur] + w;
                if (w == 0)
                    dq[--head] = at;
                else
                    dq[tail++] = at;
            }
        }
    }
    return dist[m * n - 1];
}

int main(void)
{
    const char *g = ">>^<"
                    "<v>^"
                    "^<>^";
    printf("fewest changes: %d\n", arrow_cost(g, 3, 4));
    return 0;
}
```

</details>

```text id="lc1368-out" output-of="arrow_cost.c"
fewest changes: 2
```

<SeeLink src="verify/see/arrow_cost.c" output="lc1368-out" label="Step through this in See" />

### Trace on our example {#lc1368-trace}

The trace prints the deque after every pop. Cells are written as (row, column), and the deque is shown from front to back. The start has label 0 and is the only entry.

Pop 1 takes $(0,0)$, whose arrow `>` points right. The cell $(0,1)$ is reached by a free step and goes to the front with label 0. The cell $(1,0)$ is reached by a paid step, gets label 1 and goes to the back. The deque is now $(0,1)$, $(1,0)$.

Pop 2 takes $(0,1)$, whose arrow also points right. The cell $(0,2)$ is free and goes to the front. The cell $(1,1)$ costs 1 and goes to the back. Pop 3 takes $(0,2)$. Its arrow points up, off the grid, so both $(1,2)$ and $(0,3)$ cost 1 and go to the back. All three cells with label 0 are now settled, and the deque holds only label 1: $(1,0)$, $(1,1)$, $(1,2)$, $(0,3)$.

Pops 4 and 5 take $(1,0)$ and $(1,1)$. The first pushes $(2,0)$ with label 2 at the back. The second follows its arrow `v` down to $(2,1)$, so that cell gets label 1 and goes to the front, ahead of the cells that were waiting. Pop 6 takes $(2,1)$ and finds $(2,0)$ through the arrow `<` at label 1, which is better than the 2 it was given earlier. The cell is pushed again at the front, and its older entry stays further back. This is the double push described in the key observation.

Pop 7 takes the front entry of $(2,0)$, and pop 8 takes $(1,2)$, whose arrow `>` leads for free to $(1,3)$. That cell goes to the front and is popped next, at pop 9. Its arrow points up, so $(2,3)$ receives label 2 from it and goes to the back. Pop 10 takes $(0,3)$, and pop 11 takes the older entry of $(2,0)$. Every neighbour of that cell already has a label at least as good, so nothing changes. Pops 12 and 13 take $(2,2)$ and $(2,3)$, and the deque becomes empty.

The final table of labels has 2 in the bottom right corner, and the cells $(2,2)$ and $(2,3)$ are the only cells with that label. Every other cell is reachable with at most 1 change, and the corner is not, so the answer is 2.

<details><summary>Trace of the run</summary>

```text id="lc1368-trace" output-of="arrow_cost_trace.c"
== our grid, 3 x 4
start: (0,0) cost 0 pushed at the back
  deque now: (0,0)
pop 1: (0,0) cost 0, arrow >
  (1,0): a change, cost 1, push back
  (0,1): the arrow points there, cost 0, push front
  deque now: (0,1) (1,0)
pop 2: (0,1) cost 0, arrow >
  (1,1): a change, cost 1, push back
  (0,0): already 0, no better
  (0,2): the arrow points there, cost 0, push front
  deque now: (0,2) (1,0) (1,1)
pop 3: (0,2) cost 0, arrow ^
  (1,2): a change, cost 1, push back
  (0,1): already 0, no better
  (0,3): a change, cost 1, push back
  deque now: (1,0) (1,1) (1,2) (0,3)
pop 4: (1,0) cost 1, arrow <
  (0,0): already 0, no better
  (2,0): a change, cost 2, push back
  (1,1): already 1, no better
  deque now: (1,1) (1,2) (0,3) (2,0)
pop 5: (1,1) cost 1, arrow v
  (0,1): already 0, no better
  (2,1): the arrow points there, cost 1, push front
  (1,0): already 1, no better
  (1,2): already 1, no better
  deque now: (2,1) (1,2) (0,3) (2,0)
pop 6: (2,1) cost 1, arrow <
  (1,1): already 1, no better
  (2,0): the arrow points there, cost 1, push front
  (2,2): a change, cost 2, push back
  deque now: (2,0) (1,2) (0,3) (2,0) (2,2)
pop 7: (2,0) cost 1, arrow ^
  (1,0): already 1, no better
  (2,1): already 1, no better
  deque now: (1,2) (0,3) (2,0) (2,2)
pop 8: (1,2) cost 1, arrow >
  (0,2): already 0, no better
  (2,2): already 2, no better
  (1,1): already 1, no better
  (1,3): the arrow points there, cost 1, push front
  deque now: (1,3) (0,3) (2,0) (2,2)
pop 9: (1,3) cost 1, arrow ^
  (0,3): already 1, no better
  (2,3): a change, cost 2, push back
  (1,2): already 1, no better
  deque now: (0,3) (2,0) (2,2) (2,3)
pop 10: (0,3) cost 1, arrow <
  (1,3): already 1, no better
  (0,2): already 0, no better
  deque now: (2,0) (2,2) (2,3)
pop 11: (2,0) cost 1, arrow ^
  (1,0): already 1, no better
  (2,1): already 1, no better
  deque now: (2,2) (2,3)
pop 12: (2,2) cost 2, arrow >
  (1,2): already 1, no better
  (2,1): already 1, no better
  (2,3): already 2, no better
  deque now: (2,3)
pop 13: (2,3) cost 2, arrow ^
  (1,3): already 1, no better
  (2,2): already 2, no better
  deque now:
costs:
  0 0 0 1
  1 1 1 1
  1 1 2 2
answer 2
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc1368-cost}

Each cell is pushed at most twice. Its label can be improved once to $d + 1$ by a paid step and once to $d$ by a free step. A third improvement would need a label below $d$, and every cell with a smaller label has already been popped, so none of them can still change. A cell that is pushed twice is popped twice. That gives at most $2mn$ pushes and $2mn$ pops, and each costs $O(1)$ on the deque. Each pop looks at 4 neighbours, so the time is $O(mn)$. In our trace there are 12 cells and 13 pops, one of them the stale entry. The space is $O(mn)$ for `dist` and the deque. For the largest grid the problem allows, 100 by 100, the label array has 10,000 integers and the deque 20,000. Dijkstra with a heap takes $O(mn \log(mn))$, and $\log_2 10000$ is about 13, so the deque saves that factor.

Edge cases that matter for this problem:

- A grid with one cell. The start is the corner, the loop pops it once, finds that it has no neighbours, and returns 0.
- A single row of 5 cells whose arrows all point left. Every step goes against an arrow, so the answer is 4. If they all point right, the answer is 0.
- A route of free steps may be long. A snake of arrows that winds through every cell of a small grid has cost 0 even though the route is far longer than the straight one, which is why the number of steps is irrelevant.
- Arrows that form a cycle. The loop still stops, because a cell is pushed only when its label improves.
- Arrows that point off the grid. The bounds test must come before the index is formed.
- The worst case. A grid of 100 by 100 in which every arrow points up needs 198 changes, which is $m + n - 2$. This is the largest value any grid can need, so `int` never overflows.

> [!NOTE] Interview corner
> **Say aloud.** "A move costs 0 along the arrow and 1 otherwise, so this is a shortest path with weights 0 and 1. Dijkstra works, but with only two weights a deque keeps the frontier sorted. Free moves go to the front, paid moves go to the back, and I pop the front. Each cell is pushed at most twice, so the time is $O(mn)$ and the space is $O(mn)$."
>
> **Usual follow-ups.**
> - Why not plain breadth-first search with a seen array? It minimises the number of steps, and on our grid it returns 4 instead of 2.
> - Prove that the deque stays sorted. It holds only the labels $d$ and $d + 1$, in that order, and a pop of a $d$ puts free neighbours at the front and paid neighbours at the back.
> - Costs other than 0 and 1. Use Dijkstra with a heap, which takes $O(mn \log(mn))$.
> - Print the route. Store the parent cell whenever a label improves, and walk back from the corner.
> - How large must the deque be? Twice the number of cells is enough, since each cell enters at most once at each end.
>
> **Classic mistakes.**
> - Using a queue with seen marked on the push. It is correct only when all moves cost the same.
> - Pushing free moves at the back as well. The line is no longer sorted, and a cell can be pushed many times, which overflows the array.
> - Swapping the two weights, so that following an arrow costs 1.
> - Testing the neighbour's index before checking that it is on the grid.
> - Giving the start cell a label other than 0, which shifts every answer.

## Free moves at the front, paid moves at the back {#close}

Dijkstra's heap finds the smallest frontier label. When every edge weighs 0 or 1, the frontier holds only two labels, and a deque finds the smallest one without any comparison. The loop is the Dijkstra loop of the earlier chapters, with a push at the front for a free edge and a push at the back for a paid edge, and its running time falls from $O(mn \log(mn))$ to $O(mn)$.

As an exercise, change the program so that it also prints the route. Keep an array `parent` and set `parent[at] = cur` in the same place where `dist[at]` is written. Then walk back from the corner and print the cells in reverse order.

<Quiz id="q4" />
