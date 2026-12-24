---
title: "Shortest Steps by BFS, Round 2, 5: Rolling Ball Maze and Shortest Bridge Between Islands"
slug: "shortest-steps-by-bfs-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two breadth-first search problems on grids: a ball that rolls until it hits a wall, where only the resting cells are vertices, and two islands joined by the fewest water cells, where a flood fill supplies the sources of one BFS."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 295
teaches: [lc490-the-maze, lc934-shortest-bridge]
mentions: [bfs-unweighted-shortest-paths]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-4]
merged_from: []
---

Breadth-first search visits a graph in rings around its start: first the start, then everything one step away, then everything two steps away, and so on. A queue keeps that order, and a vertex is marked when it goes into the queue, so nothing is queued twice. When every step costs the same, the ring in which a vertex is found gives the fewest steps needed to reach it. [Graph traversal](/graph-traversal#bfs-shortest) proves this, and [grids as graphs](/graph-traversal#grids) shows how a map of cells serves as a graph without building one. The [previous chapter of this series](/shortest-steps-by-bfs-problems-4) used squares of a board and codes of a lock as vertices.

Both problems here add a twist to the grid. In the first, a ball keeps rolling until a wall stops it, so the vertices are the cells where the ball can rest, and the open cells it merely passes do not count. In the second, two islands have to be joined. A flood fill finds the cells of the first island, and they become the sources of a [multi-source BFS](/graph-traversal#multi-source) that grows rings of water outward from the whole island at once.

## Can the rolling ball stop at the target? {#lc490}

Practise it on LeetCode: 490. The Maze.

A maze is a grid of rows and columns. A 0 is an open cell and a 1 is a wall. A ball rests on the start cell. You may push it up, down, left or right. After a push it rolls cell by cell and keeps rolling until the next cell is a wall or lies outside the grid. Only there does it come to rest, and only from a resting position can it be pushed again. The question is whether the ball can come to rest exactly on the target cell. If the start and the target are the same cell, the answer is yes.

Our maze has 4 rows and 4 columns, and the ball starts at (0,0), written as (row, column).

```text
0 0 1 0
0 0 0 0
1 0 0 0
0 0 1 0
```

The walls are at (0,2), (2,0) and (3,2). Can the ball stop at (3,3)? Push it down: it rolls one cell and rests at (1,0), because (2,0) is a wall. Push it right: it rolls across row 1 and rests at (1,3) at the right edge. Push it down: it rolls two cells and rests at (3,3). That is 3 pushes, so the answer is yes. Can it stop at (2,2)? It can roll through (1,1), (1,2), (2,1) and (2,3), but a short search will show that it never comes to rest on (2,2), so the answer is no.

### Brute force {#lc490-brute}

The direct approach keeps a table of the resting cells found so far, which holds only the start at first. One sweep looks at every cell of the grid. From each cell in the table it rolls the ball in the four directions and adds the cells where it stops. The sweeps repeat until one of them adds nothing new, and the answer is the table entry of the target.

Every sweep visits all rows times columns cells and rolls up to four times from each marked one, and a roll covers at most rows plus columns cells. In the worst case each sweep finds just one new resting cell, so there can be about rows times columns sweeps. The total is on the order of (rows times columns) squared times (rows plus columns). The same cell is rolled again in every sweep after it was found, which is wasted work.

<details><summary>Brute force program</summary>

```c title="ball_stops_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* 1 if (r, c) is inside the grid and not a wall */
static int is_open(int rows, int cols, int g[][MAXC],
                   int r, int c)
{
    return r >= 0 && r < rows && c >= 0 && c < cols
        && g[r][c] == 0;
}

/* Brute force: a table reach[r][c] = 1 for every
   resting cell found so far, only the start at
   first. One sweep looks at EVERY cell of the grid;
   from each reached cell it rolls the 4 ways and
   marks the cells where the ball stops. Sweep again
   and again until a sweep marks nothing new. Up to
   rows x cols sweeps, each one rows x cols cells
   times a roll of up to rows + cols. */
int ball_stops_brute(int rows, int cols, int g[][MAXC],
                     int sr, int sc, int tr, int tc)
{
    int reach[MAXR][MAXC], r, c, d, nr, nc, changed;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            reach[r][c] = 0;
    reach[sr][sc] = 1;
    do {
        changed = 0;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++) {
                if (!reach[r][c])
                    continue;
                for (d = 0; d < 4; d++) {
                    nr = r + dr[d];
                    nc = c + dc[d];
                    while (is_open(rows, cols, g, nr, nc)) {
                        nr += dr[d];
                        nc += dc[d];
                    }
                    nr -= dr[d];
                    nc -= dc[d];
                    if (!reach[nr][nc]) {
                        reach[nr][nc] = 1;
                        changed = 1;
                    }
                }
            }
    } while (changed);
    return reach[tr][tc];
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 0, 1, 0},
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {0, 0, 1, 0}
    };
    printf("from (0,0) to (3,3): %s\n",
           ball_stops_brute(4, 4, g, 0, 0, 3, 3) ? "yes" : "no");
    printf("from (0,0) to (2,2): %s\n",
           ball_stops_brute(4, 4, g, 0, 0, 2, 2) ? "yes" : "no");
    return 0;
}
```

```text output-of="ball_stops_brute.c"
from (0,0) to (3,3): yes
from (0,0) to (2,2): no
```

</details>

### The key observation {#lc490-idea}

The question hides a graph. If every open cell were a vertex, an edge would join neighbouring cells and the ball would be a walker that stops after one step. This ball cannot stop where it likes. A vertex is a resting position, and an edge is one push: from a resting cell, roll in one of the four directions until the next cell is a wall or outside the grid, and the cell where the ball stops is the neighbour.

With that graph, the question is whether the target is reachable from the start, and BFS answers it with a queue of resting cells and a seen grid. The answer is yes if the target is ever taken out of the queue. The cells the ball only rolls through are never marked, because the ball cannot stop there, so (2,2) is never reached however many pushes are tried. BFS also gives the fewest pushes, which is the ring number, although this question only asks yes or no.

To find where a push ends, step to the next cell and keep stepping while the cell is open, then step back one cell. The cell after the step back is the resting cell. A push that is blocked at once rolls zero cells and lands on the cell it started from, which is already marked, so it adds nothing.

<Quiz id="q1" />

### The solution in C {#lc490-code}

The function has two parts. First comes the setup: a seen grid, a queue made of two arrays `qr` and `qc` for the row and column, and the start cell marked and queued. The helper `is_open`, shown in the full program, tells whether a cell lies inside the grid and is not a wall.

```c id="lc490-core"
/* g[r][c]: 0 open, 1 wall. From a resting cell the
   ball rolls up, down, left or right and keeps
   rolling until the next cell is a wall or outside
   the grid; only there it stops. Returns 1 if the
   ball can come to rest at (tr, tc) when it starts
   at rest at (sr, sc), else 0. */
int ball_stops(int rows, int cols, int g[][MAXC],
               int sr, int sc, int tr, int tc)
{
    int seen[MAXR][MAXC], qr[MAXR * MAXC];
    int qc[MAXR * MAXC], head = 0, tail = 0;
    int r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    seen[sr][sc] = 1;
    qr[tail] = sr;
    qc[tail++] = sc;
```

The second part is the loop. It takes a resting cell off the queue, returns 1 if that cell is the target, and rolls in each of the four directions. The inner `while` loop moves one cell past the last open cell, and the two lines after it step back. If the stopping cell is new, it is marked and queued at once.


```c id="lc490-core2"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (r == tr && c == tc)
            return 1;
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            while (is_open(rows, cols, g, nr, nc)) {
                nr += dr[d];
                nc += dc[d];
            }
            nr -= dr[d];
            nc -= dc[d];
            if (!seen[nr][nc]) {
                seen[nr][nc] = 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="ball_stops.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* 1 if (r, c) is inside the grid and not a wall */
static int is_open(int rows, int cols, int g[][MAXC],
                   int r, int c)
{
    return r >= 0 && r < rows && c >= 0 && c < cols
        && g[r][c] == 0;
}

/* g[r][c]: 0 open, 1 wall. From a resting cell the
   ball rolls up, down, left or right and keeps
   rolling until the next cell is a wall or outside
   the grid; only there it stops. Returns 1 if the
   ball can come to rest at (tr, tc) when it starts
   at rest at (sr, sc), else 0. */
int ball_stops(int rows, int cols, int g[][MAXC],
               int sr, int sc, int tr, int tc)
{
    int seen[MAXR][MAXC], qr[MAXR * MAXC];
    int qc[MAXR * MAXC], head = 0, tail = 0;
    int r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    seen[sr][sc] = 1;
    qr[tail] = sr;
    qc[tail++] = sc;
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (r == tr && c == tc)
            return 1;
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            while (is_open(rows, cols, g, nr, nc)) {
                nr += dr[d];
                nc += dc[d];
            }
            nr -= dr[d];
            nc -= dc[d];
            if (!seen[nr][nc]) {
                seen[nr][nc] = 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return 0;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 0, 1, 0},
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {0, 0, 1, 0}
    };
    printf("from (0,0) to (3,3): %s\n",
           ball_stops(4, 4, g, 0, 0, 3, 3) ? "yes" : "no");
    printf("from (0,0) to (2,2): %s\n",
           ball_stops(4, 4, g, 0, 0, 2, 2) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc490-out" output-of="ball_stops.c"
from (0,0) to (3,3): yes
from (0,0) to (2,2): no
```

<SeeLink src="verify/see/ball_stops.c" output="lc490-out" label="Step through this in See" />

### Trace on our example {#lc490-trace}

We now walk through the run for the target (3,3). The queue starts with the start cell (0,0).

1. Pop (0,0). Up and left are blocked at once and land on (0,0) again, which is known. Down rolls 1 cell and stops at (1,0). Right rolls 1 cell and stops at (0,1). Both are new and are queued.
2. Pop (1,0). Up goes back to (0,0). Down and left are blocked at once. Right rolls 3 cells across the open row and stops at (1,3), which is new.
3. Pop (0,1). Down rolls 3 cells, passing (1,1) and (2,1), and stops at (3,1). Left goes back to (0,0).
4. Pop (1,3). Up rolls 1 cell to the new resting cell (0,3). Down rolls 2 cells to (3,3), which is new. Left rolls 3 cells back to (1,0).
5. Pop (3,1). Left rolls 1 cell to the new cell (3,0). The other directions are known or blocked.
6. Pop (0,3). Down rolls 3 cells to (3,3), which is already queued. Nothing is new.
7. Pop (3,3). It is the target, so the answer is yes. At this point 8 resting cells have been found.

For the target (2,2) the run goes the same way for 7 pops. The pop of (3,3) finds nothing new, and the 8th pop takes (3,0) off the queue, which only leads back to (3,1). The queue is then empty with 8 resting cells in all, so the answer is no. The full trace is in the box below. The last part of its output marks the resting cells with R, the walls with #, and the cells the ball only passes with a dot.

<details><summary>Trace of the run</summary>

```text id="lc490-trace" output-of="ball_stops_trace.c"
start (0,0) at rest, target (3,3)
pop 1: (0,0)
  up   : rolls 0 cells, stops at (0,0) (blocked at once): already known
  down : rolls 1 cell, stops at (1,0): NEW resting cell, queued
  left : rolls 0 cells, stops at (0,0) (blocked at once): already known
  right: rolls 1 cell, stops at (0,1): NEW resting cell, queued
    queue [(1,0) (0,1)]
pop 2: (1,0)
  up   : rolls 1 cell, stops at (0,0): already known
  down : rolls 0 cells, stops at (1,0) (blocked at once): already known
  left : rolls 0 cells, stops at (1,0) (blocked at once): already known
  right: rolls 3 cells, stops at (1,3): NEW resting cell, queued
    queue [(0,1) (1,3)]
pop 3: (0,1)
  up   : rolls 0 cells, stops at (0,1) (blocked at once): already known
  down : rolls 3 cells, stops at (3,1): NEW resting cell, queued
  left : rolls 1 cell, stops at (0,0): already known
  right: rolls 0 cells, stops at (0,1) (blocked at once): already known
    queue [(1,3) (3,1)]
pop 4: (1,3)
  up   : rolls 1 cell, stops at (0,3): NEW resting cell, queued
  down : rolls 2 cells, stops at (3,3): NEW resting cell, queued
  left : rolls 3 cells, stops at (1,0): already known
  right: rolls 0 cells, stops at (1,3) (blocked at once): already known
    queue [(3,1) (0,3) (3,3)]
pop 5: (3,1)
  up   : rolls 3 cells, stops at (0,1): already known
  down : rolls 0 cells, stops at (3,1) (blocked at once): already known
  left : rolls 1 cell, stops at (3,0): NEW resting cell, queued
  right: rolls 0 cells, stops at (3,1) (blocked at once): already known
    queue [(0,3) (3,3) (3,0)]
pop 6: (0,3)
  up   : rolls 0 cells, stops at (0,3) (blocked at once): already known
  down : rolls 3 cells, stops at (3,3): already known
  left : rolls 0 cells, stops at (0,3) (blocked at once): already known
  right: rolls 0 cells, stops at (0,3) (blocked at once): already known
    queue [(3,3) (3,0)]
pop 7: (3,3) is the target: answer yes, 8 resting cells found so far
answer yes
--- second target (2,2)
start (0,0) at rest, target (2,2)
pop 1: (0,0)
  up   : rolls 0 cells, stops at (0,0) (blocked at once): already known
  down : rolls 1 cell, stops at (1,0): NEW resting cell, queued
  left : rolls 0 cells, stops at (0,0) (blocked at once): already known
  right: rolls 1 cell, stops at (0,1): NEW resting cell, queued
    queue [(1,0) (0,1)]
pop 2: (1,0)
  up   : rolls 1 cell, stops at (0,0): already known
  down : rolls 0 cells, stops at (1,0) (blocked at once): already known
  left : rolls 0 cells, stops at (1,0) (blocked at once): already known
  right: rolls 3 cells, stops at (1,3): NEW resting cell, queued
    queue [(0,1) (1,3)]
pop 3: (0,1)
  up   : rolls 0 cells, stops at (0,1) (blocked at once): already known
  down : rolls 3 cells, stops at (3,1): NEW resting cell, queued
  left : rolls 1 cell, stops at (0,0): already known
  right: rolls 0 cells, stops at (0,1) (blocked at once): already known
    queue [(1,3) (3,1)]
pop 4: (1,3)
  up   : rolls 1 cell, stops at (0,3): NEW resting cell, queued
  down : rolls 2 cells, stops at (3,3): NEW resting cell, queued
  left : rolls 3 cells, stops at (1,0): already known
  right: rolls 0 cells, stops at (1,3) (blocked at once): already known
    queue [(3,1) (0,3) (3,3)]
pop 5: (3,1)
  up   : rolls 3 cells, stops at (0,1): already known
  down : rolls 0 cells, stops at (3,1) (blocked at once): already known
  left : rolls 1 cell, stops at (3,0): NEW resting cell, queued
  right: rolls 0 cells, stops at (3,1) (blocked at once): already known
    queue [(0,3) (3,3) (3,0)]
pop 6: (0,3)
  up   : rolls 0 cells, stops at (0,3) (blocked at once): already known
  down : rolls 3 cells, stops at (3,3): already known
  left : rolls 0 cells, stops at (0,3) (blocked at once): already known
  right: rolls 0 cells, stops at (0,3) (blocked at once): already known
    queue [(3,3) (3,0)]
pop 7: (3,3)
  up   : rolls 3 cells, stops at (0,3): already known
  down : rolls 0 cells, stops at (3,3) (blocked at once): already known
  left : rolls 0 cells, stops at (3,3) (blocked at once): already known
  right: rolls 0 cells, stops at (3,3) (blocked at once): already known
    queue [(3,0)]
pop 8: (3,0)
  up   : rolls 0 cells, stops at (3,0) (blocked at once): already known
  down : rolls 0 cells, stops at (3,0) (blocked at once): already known
  left : rolls 0 cells, stops at (3,0) (blocked at once): already known
  right: rolls 1 cell, stops at (3,1): already known
    queue []
queue empty, 8 resting cells in all, target never rested on: answer no
resting cells (R), walls (#), open cells the ball only passes (.):
   R R # R
   R . . R
   # . . .
   R R # R
answer no
```

</details>

### Cost and edge cases {#lc490-cost}

Every resting cell is queued at most once, because it is marked when it is queued. There are at most rows times columns resting cells, and each one, when popped, rolls in 4 directions with at most rows plus columns cells in each roll. The time is therefore O(rows times columns times (rows plus columns)), against the brute force's extra factor of rows times columns for the repeated sweeps. In our maze, 8 resting cells give at most 8 times 4 = 32 rolls. The seen grid and the queue each hold at most rows times columns entries, so the space is O(rows times columns).

Edge cases that apply here:

- Start equal to target: the first pop is the target, and the answer is yes without any push.
- A ball that cannot move: if all four neighbours of the start are walls or outside, every push is blocked at once, the only resting cell is the start, and the answer is no for any other target.
- A target that is open but only passed over, such as (2,2), is the main trap and gives no.
- A target inside a wall cannot be a resting cell, so the answer is no; the statement promises open start and target cells.

> [!NOTE] Interview corner
> **Say aloud.** "A cell where the ball can stop is a vertex, and one push is an edge. I find where a push ends by rolling until the next cell is a wall or outside the grid. Then it is BFS over resting cells with a seen grid, and the answer is whether the target is dequeued." Mention the cost: each resting cell is queued once and a roll is at most rows plus columns long.
>
> **Follow-ups.** The fewest pushes is the ring number of the target, so the same code answers it if the queue also stores a distance. If the ball would fall into a hole on its way, the roll loop also stops at the hole. For the fewest cells travelled instead of the fewest pushes, the edges have different lengths and a priority queue replaces the plain queue. DFS answers yes or no as well.
>
> **Classic mistakes.** Marking cells the ball only passes, which gives a false yes for a target such as (2,2). Treating every open cell as a vertex and moving one cell at a time. Forgetting the step back after the roll loop, which puts the ball inside the wall. Marking a cell when it is dequeued, so that it can be queued many times.

<Quiz id="q2" />

## Shortest bridge between two islands {#lc934}

Practise it on LeetCode: 934. Shortest Bridge.

A map is a grid of land and water: a 1 is land and a 0 is water. Land cells that touch up, down, left or right belong to one island, and the map has exactly two islands. You may turn water cells into land. The task is to find the fewest water cells to turn so that the two islands become one.

Our map has 5 rows and 5 columns.

```text
0 1 0 0 0
0 1 1 0 0
0 0 0 0 0
0 0 0 1 0
0 0 1 1 1
```

The first island, which we call A, has 3 cells at the top left. The second island, B, has 4 cells at the bottom right. If we turn (2,2) and (3,2) into land, A's cell (1,2) joins B's cell (4,2) through a vertical bridge, so the answer is at most 2. The cells (2,2) and (2,3) also work. One cell is not enough, because no water cell touches both islands.

### Brute force {#lc934-brute}

Mark the first island by a flood fill, for example with the value 2, and leave the other island as 1. For a cell of A and a cell of B, a straight bridge between them needs the row gap plus the column gap minus 1 water cells. The brute force tries every such pair and keeps the smallest count.

With rows times columns cells there can be about that many pairs squared, so the cost is on the order of (rows times columns) squared. For the map above this is easy to check by eye, but a 100 by 100 map has 10,000 cells and up to tens of millions of pairs.

<details><summary>Brute force program</summary>

```c title="bridge_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* mark the island that holds (r, c) with 2 */
static void label_a(int rows, int cols, int g[][MAXC],
                    int r, int c)
{
    int d;
    if (r < 0 || r >= rows || c < 0 || c >= cols
        || g[r][c] != 1)
        return;
    g[r][c] = 2;
    for (d = 0; d < 4; d++)
        label_a(rows, cols, g, r + dr[d], c + dc[d]);
}

/* Brute force: mark the first island 2, the other
   stays 1. Between a cell of each island the
   straightest bridge needs |row gap| + |column gap|
   - 1 water cells, so try EVERY pair of cells, one
   from each island, and keep the smallest count.
   (rows x cols)^2 pairs. */
int bridge_brute(int rows, int cols, int g[][MAXC])
{
    int r, c, r2, c2, found = 0, gap, best = -1;
    for (r = 0; r < rows && !found; r++)
        for (c = 0; c < cols && !found; c++)
            if (g[r][c] == 1) {
                label_a(rows, cols, g, r, c);
                found = 1;
            }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] != 2)
                continue;
            for (r2 = 0; r2 < rows; r2++)
                for (c2 = 0; c2 < cols; c2++) {
                    if (g[r2][c2] != 1)
                        continue;
                    gap = (r > r2 ? r - r2 : r2 - r)
                        + (c > c2 ? c - c2 : c2 - c) - 1;
                    if (best < 0 || gap < best)
                        best = gap;
                }
        }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 1, 0, 0, 0},
        {0, 1, 1, 0, 0},
        {0, 0, 0, 0, 0},
        {0, 0, 0, 1, 0},
        {0, 0, 1, 1, 1}
    };
    printf("shortest bridge: %d cells\n", bridge_brute(5, 5, g));
    return 0;
}
```

```text output-of="bridge_brute.c"
shortest bridge: 2 cells
```

</details>

### The key observation {#lc934-idea}

The brute force asks, for each cell of A, how far B is. Running a separate BFS from each cell of A would repeat the same work many times. The chapter on [multi-source BFS](/graph-traversal#multi-source) shows the remedy: put all the sources into the queue at distance 0 and run one BFS. Here the sources are all the cells of island A.

The plan has two stages. First a flood fill (a DFS) paints the island found first with the value 2 and puts each of its cells into the queue with distance 0. Then one BFS grows rings of water around the island: the water cells next to A are at distance 1, the next ring at distance 2, and so on. The first time a popped cell has a neighbour that is land of B, we stop. The popped cell is a water cell at distance d, and the rings 1 through d each contain one cell of the shortest path, so the bridge needs exactly d water cells. BFS pops cells in order of non-decreasing distance, so no shorter bridge can be missed.

Painting the first island 2 keeps the two islands apart in the grid itself: a neighbour equal to 2 is A, equal to 0 is water, and equal to 1 can only be B.

<Quiz id="q3" />

### The solution in C {#lc934-code}

The function starts with an empty queue and a distance grid filled with -1, which means not reached yet. A double loop scans for the first land cell and calls `paint` on it. The helper `paint`, shown in the full program, is the recursive flood fill: it sets the cell to 2, sets its distance to 0, queues it, and calls itself on the four neighbours.

```c id="lc934-core"
/* g: 0 water, 1 land, exactly two islands. Returns
   the fewest water cells to turn into land so that
   the two islands become one. g is changed: the
   first island becomes 2. */
int bridge(int rows, int cols, int g[][MAXC])
{
    int r, c, d, nr, nc, found = 0;
    head = tail = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            dist[r][c] = -1;
    for (r = 0; r < rows && !found; r++)
        for (c = 0; c < cols && !found; c++)
            if (g[r][c] == 1) {
                paint(rows, cols, g, r, c);
                found = 1;
            }
```

The BFS loop takes a cell off the queue and looks at its four neighbours. A neighbour outside the grid is skipped. A neighbour with the value 1 is land of the other island, so the function returns the distance of the current cell. A water neighbour that has no distance yet gets the current distance plus 1 and is queued. Cells of A are neighbours that equal 2 and are ignored, and the final `return -1` is never reached when the map has two islands.

```c id="lc934-core2"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr < 0 || nr >= rows
                || nc < 0 || nc >= cols)
                continue;
            if (g[nr][nc] == 1)
                return dist[r][c];
            if (g[nr][nc] == 0 && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="bridge.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

static int dist[MAXR][MAXC];
static int qr[MAXR * MAXC], qc[MAXR * MAXC];
static int head, tail;

/* flood fill: paint the first island 2 and put
   every one of its cells into the queue, dist 0 */
static void paint(int rows, int cols, int g[][MAXC],
                  int r, int c)
{
    int d;
    if (r < 0 || r >= rows || c < 0 || c >= cols
        || g[r][c] != 1)
        return;
    g[r][c] = 2;
    dist[r][c] = 0;
    qr[tail] = r;
    qc[tail++] = c;
    for (d = 0; d < 4; d++)
        paint(rows, cols, g, r + dr[d], c + dc[d]);
}

/* g: 0 water, 1 land, exactly two islands. Returns
   the fewest water cells to turn into land so that
   the two islands become one. g is changed: the
   first island becomes 2. */
int bridge(int rows, int cols, int g[][MAXC])
{
    int r, c, d, nr, nc, found = 0;
    head = tail = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            dist[r][c] = -1;
    for (r = 0; r < rows && !found; r++)
        for (c = 0; c < cols && !found; c++)
            if (g[r][c] == 1) {
                paint(rows, cols, g, r, c);
                found = 1;
            }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr < 0 || nr >= rows
                || nc < 0 || nc >= cols)
                continue;
            if (g[nr][nc] == 1)
                return dist[r][c];
            if (g[nr][nc] == 0 && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return -1;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 1, 0, 0, 0},
        {0, 1, 1, 0, 0},
        {0, 0, 0, 0, 0},
        {0, 0, 0, 1, 0},
        {0, 0, 1, 1, 1}
    };
    printf("shortest bridge: %d cells\n", bridge(5, 5, g));
    return 0;
}
```

</details>

```text id="lc934-out" output-of="bridge.c"
shortest bridge: 2 cells
```

<SeeLink src="verify/see/bridge.c" output="lc934-out" label="Step through this in See" />

### Trace on our example {#lc934-trace}

The scan finds land first at (0,1) and the flood fill paints the island: (0,1), then (1,1), then (1,2). Island A has 3 cells, all in the queue with distance 0.

Pops 1 to 3 take the cells of A. Together they reach the water cells (0,0), (0,2), (2,1), (1,0), (2,2) and (1,3), each at distance 1, and these are queued. Pops 4 to 9 take those six cells. They reach the water cells (0,3), (3,1), (2,0), (3,2), (2,3) and (1,4) at distance 2. Several of these cells touch more than one popped cell, and the test on the distance keeps each from being queued twice.

Pops 10 to 12 take (0,3), (3,1) and (2,0), all at distance 2, and they reach the distance 3 cells (0,4), (4,1) and (3,0). Pop 13 takes (3,2) at distance 2. Its neighbour below is (4,2), which is land of B. The function returns 2 at that moment. The distance grid in the trace shows the rings: 1 next to the island, 2 one step further, and 3 at the edges where the search had just started to grow.

<details><summary>Trace of the run</summary>

```text id="lc934-trace" output-of="bridge_trace.c"
scan finds land at (0,1): paint this island
paint (0,1): land, now 2, dist 0, queued (depth 0)
  paint (1,1): land, now 2, dist 0, queued (depth 1)
    paint (1,2): land, now 2, dist 0, queued (depth 2)
island A has 3 cells; queue [(0,1) (1,1) (1,2)] all with dist 0
pop 1: (0,1) dist 0
  up    (-1,1): outside
  down  (1,1): island A itself
  left  (0,0): water, dist 1, queued
  right (0,2): water, dist 1, queued
pop 2: (1,1) dist 0
  up    (0,1): island A itself
  down  (2,1): water, dist 1, queued
  left  (1,0): water, dist 1, queued
  right (1,2): island A itself
pop 3: (1,2) dist 0
  up    (0,2): water already reached, dist 1
  down  (2,2): water, dist 1, queued
  left  (1,1): island A itself
  right (1,3): water, dist 1, queued
pop 4: (0,0) dist 1
  up    (-1,0): outside
  down  (1,0): water already reached, dist 1
  left  (0,-1): outside
  right (0,1): island A itself
pop 5: (0,2) dist 1
  up    (-1,2): outside
  down  (1,2): island A itself
  left  (0,1): island A itself
  right (0,3): water, dist 2, queued
pop 6: (2,1) dist 1
  up    (1,1): island A itself
  down  (3,1): water, dist 2, queued
  left  (2,0): water, dist 2, queued
  right (2,2): water already reached, dist 1
pop 7: (1,0) dist 1
  up    (0,0): water already reached, dist 1
  down  (2,0): water already reached, dist 2
  left  (1,-1): outside
  right (1,1): island A itself
pop 8: (2,2) dist 1
  up    (1,2): island A itself
  down  (3,2): water, dist 2, queued
  left  (2,1): water already reached, dist 1
  right (2,3): water, dist 2, queued
pop 9: (1,3) dist 1
  up    (0,3): water already reached, dist 2
  down  (2,3): water already reached, dist 2
  left  (1,2): island A itself
  right (1,4): water, dist 2, queued
pop 10: (0,3) dist 2
  up    (-1,3): outside
  down  (1,3): water already reached, dist 1
  left  (0,2): water already reached, dist 1
  right (0,4): water, dist 3, queued
pop 11: (3,1) dist 2
  up    (2,1): water already reached, dist 1
  down  (4,1): water, dist 3, queued
  left  (3,0): water, dist 3, queued
  right (3,2): water already reached, dist 2
pop 12: (2,0) dist 2
  up    (1,0): water already reached, dist 1
  down  (3,0): water already reached, dist 3
  left  (2,-1): outside
  right (2,1): water already reached, dist 1
pop 13: (3,2) dist 2
  up    (2,2): water already reached, dist 1
  down  (4,2): LAND of the other island! answer = dist of (3,2) = 2
13 pops; dist grid at this moment:
   1 A 1 2 3
   1 A A 1 2
   2 1 1 2 .
   3 2 2 B .
   . 3 B B B
answer 2 cells
```

</details>

### Cost and edge cases {#lc934-cost}

Each cell enters the queue at most once, and flood fill visits each land cell of A once, so the time is O(rows times columns), and the same holds for the space of the distance grid and the queue. The recursion of the flood fill can go as deep as the island is large, which is at most rows times columns calls on the stack. For a very large island an explicit stack replaces the recursion. The brute force, with its pair loop, is on the order of (rows times columns) squared.

Edge cases that apply here:

- Diagonal islands, such as land at the two opposite corners of a 2 by 2 map, count as two islands and need 1 cell, since land touching only at a corner is not connected.
- Islands that are one water cell apart give the answer 1. The answer is never 0, because two islands never touch along a side.
- An island that surrounds the other, for example a ring of land around a lake with one land cell in it, still works: the rings of water grow inside the lake.
- The function changes the grid, because the first island becomes 2. Copy the grid first if the caller needs it.

> [!NOTE] Interview corner
> **Say aloud.** "First I find one island with a flood fill and mark it. Then all its cells are the sources of a single BFS over water, one ring per distance. The first time the search touches the other island, the current distance is the number of water cells to flip." State the cost: O(rows times columns).
>
> **Follow-ups.** Return the bridge itself by storing a parent cell for every water cell. Replace the recursive flood fill with an explicit stack to avoid a deep call stack. If the question were the shortest path with a different cost per cell, the queue would become a priority queue.
>
> **Classic mistakes.** Running a BFS from every cell of A, which repeats work. Starting the distance of the island cells at 1 and so being off by one. Returning the distance of the neighbour instead of the distance of the water cell that touches the other island. Forgetting to paint the first island, so that the search walks back into it. Marking a water cell as seen only when it is popped.

<Quiz id="q4" />

## Two grids, two kinds of vertices {#summary}

Both problems turn a grid into a graph and then run an ordinary BFS. In the rolling ball maze the vertices are the cells where the ball can rest, an edge is one push that rolls until a wall, and the answer is whether the target is ever dequeued. The cells the ball only passes over never become vertices. In the shortest bridge the first island is found by a flood fill, all of its cells enter the queue at distance 0, and one BFS grows rings of water until a ring cell touches the other island. The ring number gives the count of water cells.

The habit to carry away is to ask what the vertices really are before writing the queue code, and to ask whether there is one source or many.

<Quiz id="q5" />
