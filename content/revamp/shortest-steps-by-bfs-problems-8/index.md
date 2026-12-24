---
title: "Shortest Steps by BFS, Round 2, 8: Shortest Path with Wall Breaking"
slug: "shortest-steps-by-bfs-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the shortest route across a grid when you may walk through at most k walls. The idea is a breadth-first search whose vertices are a cell together with the number of walls broken so far."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 298
teaches: [lc1293-shortest-path-in-a-grid-with-obstacles-elimination]
mentions: [bfs-unweighted-shortest-paths, grid-bfs-multi-source]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-7]
merged_from: []
---

A breadth-first search takes the vertex at the front of a queue, pushes its unseen neighbours at the back and records each one when it is pushed. Vertices then leave the queue in rings of 0, 1, 2, ... steps, so the ring number of a vertex is its fewest steps when every step costs 1. The [graph traversal chapter](/graph-traversal#bfs-shortest) proves this, and [grids as graphs](/graph-traversal#grids) shows how a grid cell becomes a vertex with up to four neighbours. The earlier chapters of this pattern used cells, knight squares, lock codes, words and bus stops as vertices.

This chapter has one problem, and its new idea is a larger vertex: a cell together with a counter. The vertex is "where I stand and how many walls I have broken so far".

## Shortest path through a grid when you may break k walls {#lc1293}

Practise it on LeetCode: 1293. Shortest Path in a Grid with Obstacles Elimination.

A grid has `rows` rows and `cols` columns. Each cell is 0 (open) or 1 (a wall), and `(r,c)` names the cell in row r and column c, counting from 0. The top left corner and the bottom right corner are open. One step moves up, down, left or right. You may walk through at most k wall cells, and every wall cell you enter counts once. Find the fewest steps from the top left corner to the bottom right corner, or report -1 if no route uses at most k walls.

Our example has 3 rows and 5 columns:

```text
0 1 0 0 0
0 1 0 1 0
0 0 0 1 0
```

With k = 1 the answer is 6. Break the wall at `(0,1)`, walk along the top row to the right edge and go down column 4. That route is the straight-line minimum, because any route from corner to corner needs at least (3 - 1) + (5 - 1) = 6 steps. A second 6-step route breaks the wall at `(2,3)` and uses the bottom row. With k = 0 no wall may be entered, and the only way winds around: down column 0, along the bottom row to column 2, up column 2 to the top row, along the top row to column 4 and down to the corner, which is 10 steps. If the cell `(2,1)` is also a wall and k = 0, column 0 is a dead end and the answer is -1.

### Brute force {#lc1293-brute}

The brute force tries every walk that never visits a cell twice. It carries the number of walls entered so far, abandons a walk as soon as that number exceeds k, and when a walk reaches the far corner it offers its length. The shortest offered length is the answer. The program is in the box below and prints 6, 10 and -1 on the three queries.

The number of such walks grows exponentially with the number of cells, because at almost every cell the walk can turn in two or three directions. A grid of a few dozen cells already has far too many walks to try, so this version only serves to check the real solution on small grids.

<details><summary>Brute force program</summary>

```c title="wall_break_path_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

static int best;                     /* fewest steps found, -1 = none */
static int onpath[MAXR][MAXC];       /* cells of the walk being tried */

/* Brute force: walk EVERY path from (r, c) that never visits
   a cell twice, counting the walls it goes through; a walk
   that reaches the far corner with at most k walls offers
   its number of steps. */
static void walk(int rows, int cols, int g[][MAXC],
                 int k, int r, int c, int walls,
                 int steps)
{
    int d, nr, nc;
    if (walls > k)
        return;
    if (r == rows - 1 && c == cols - 1) {
        if (best < 0 || steps < best)
            best = steps;
        return;
    }
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr < 0 || nr >= rows || nc < 0
            || nc >= cols || onpath[nr][nc])
            continue;
        onpath[nr][nc] = 1;
        walk(rows, cols, g, k, nr, nc,
             walls + g[nr][nc], steps + 1);
        onpath[nr][nc] = 0;
    }
}

int wall_break_path_brute(int rows, int cols,
                          int g[][MAXC], int k)
{
    int r, c;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            onpath[r][c] = 0;
    onpath[0][0] = 1;
    best = -1;
    walk(rows, cols, g, k, 0, 0, 0, 0);
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 1, 0, 0, 0},
        {0, 1, 0, 1, 0},
        {0, 0, 0, 1, 0}
    };
    printf("brute force, k = 1: %d steps\n",
           wall_break_path_brute(3, 5, g, 1));
    printf("brute force, k = 0: %d steps\n",
           wall_break_path_brute(3, 5, g, 0));
    g[2][1] = 1;
    printf("brute force, (2,1) walled, k = 0: %d steps\n",
           wall_break_path_brute(3, 5, g, 0));
    return 0;
}
```

```text output-of="wall_break_path_brute.c"
brute force, k = 1: 6 steps
brute force, k = 0: 10 steps
brute force, (2,1) walled, k = 0: -1 steps
```

</details>

### The key observation {#lc1293-idea}

Plain BFS gives each cell one distance, and that is not enough here. Suppose the search reaches the cell `(1,0)` after 1 step with no wall broken. Later the same cell can be reached after 3 steps with one wall broken. The second arrival is slower and has used up the allowance, so it looks useless. A visit with fewer walls broken has more freedom left, while a visit with more walls broken may be faster. Which of the two is better depends on the cells further on, so the search keeps both.

The reasoning to say aloud is this. The fewest steps depend on how many walls have been broken, so the cell alone is not the vertex. The vertex is the state (row, column, walls broken so far). From a state, a step to an open neighbour keeps the count, a step into a wall adds 1, and a step that would make the count exceed k is not an edge. Every edge still costs 1 step, so BFS over states gives the fewest steps to each state. The first time any state of the far corner is taken from the queue, its distance is the answer, whatever its wall count, because the problem does not care how many walls were used and the queue hands out states in order of distance.

A picture helps. Draw the grid k + 1 times, once for each wall count from 0 to k. A step into an open cell stays inside one copy. A step into a wall cell moves from copy b to copy b + 1. BFS runs on this stack of copies like on any other graph.

<Quiz id="q1" />

### The solution in C {#lc1293-code}

The table `dist[r][c][b]` holds the fewest steps to stand on cell (r, c) having broken exactly b walls, and -1 means the state has not been reached. It plays the role of the visited mark: a state is marked when it is pushed. The queue is three parallel arrays `qr`, `qc` and `qb`, one entry for each coordinate of a state. Every state is queued at most once, so their length is the number of states, `MAXQ`. The first block sets up the tables and the start state.

```c id="lc1293-core"
/* g[r][c] is 0 (open) or 1 (a wall); both corners are
   open. Fewest steps (up, down, left, right) from the top
   left corner to the bottom right corner when you may walk
   through at most k walls. A state is (row, column, walls
   broken so far); dist[r][c][b] is its BFS distance, -1 if
   not reached. Returns the fewest steps, or -1. */
int wall_break_path(int rows, int cols,
                    int g[][MAXC], int k)
{
    static int dist[MAXR][MAXC][MAXK + 1];
    static int qr[MAXQ], qc[MAXQ], qb[MAXQ];
    int head = 0, tail = 0, r, c, b, d, nr, nc, nb;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            for (b = 0; b <= k; b++)
                dist[r][c][b] = -1;
    dist[0][0][0] = 0;
    qr[tail] = 0;
    qc[tail] = 0;
    qb[tail++] = 0;
```

The second block is the search loop. It takes a state from the front, stops when that state is the far corner, and otherwise tries the four neighbours. A neighbour (nr, nc) costs `g[nr][nc]` walls, so the new count is `nb = b + g[nr][nc]`. The step is skipped when it leaves the grid, when `nb` exceeds k or when the state (nr, nc, nb) already has a distance.

```c id="lc1293-core-loop"
    while (head < tail) {
        r = qr[head];
        c = qc[head];
        b = qb[head++];
        if (r == rows - 1 && c == cols - 1)
            return dist[r][c][b];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr < 0 || nr >= rows
                || nc < 0 || nc >= cols)
                continue;
            nb = b + g[nr][nc];
            if (nb > k || dist[nr][nc][nb] >= 0)
                continue;
            dist[nr][nc][nb] = dist[r][c][b] + 1;
            qr[tail] = nr;
            qc[tail] = nc;
            qb[tail++] = nb;
        }
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="wall_break_path.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define MAXK 10
#define MAXQ (MAXR * MAXC * (MAXK + 1))

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is 0 (open) or 1 (a wall); both corners are
   open. Fewest steps (up, down, left, right) from the top
   left corner to the bottom right corner when you may walk
   through at most k walls. A state is (row, column, walls
   broken so far); dist[r][c][b] is its BFS distance, -1 if
   not reached. Returns the fewest steps, or -1. */
int wall_break_path(int rows, int cols,
                    int g[][MAXC], int k)
{
    static int dist[MAXR][MAXC][MAXK + 1];
    static int qr[MAXQ], qc[MAXQ], qb[MAXQ];
    int head = 0, tail = 0, r, c, b, d, nr, nc, nb;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            for (b = 0; b <= k; b++)
                dist[r][c][b] = -1;
    dist[0][0][0] = 0;
    qr[tail] = 0;
    qc[tail] = 0;
    qb[tail++] = 0;
    while (head < tail) {
        r = qr[head];
        c = qc[head];
        b = qb[head++];
        if (r == rows - 1 && c == cols - 1)
            return dist[r][c][b];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr < 0 || nr >= rows
                || nc < 0 || nc >= cols)
                continue;
            nb = b + g[nr][nc];
            if (nb > k || dist[nr][nc][nb] >= 0)
                continue;
            dist[nr][nc][nb] = dist[r][c][b] + 1;
            qr[tail] = nr;
            qc[tail] = nc;
            qb[tail++] = nb;
        }
    }
    return -1;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 1, 0, 0, 0},
        {0, 1, 0, 1, 0},
        {0, 0, 0, 1, 0}
    };
    printf("k = 1: %d steps\n", wall_break_path(3, 5, g, 1));
    printf("k = 0: %d steps\n", wall_break_path(3, 5, g, 0));
    g[2][1] = 1;
    printf("(2,1) walled, k = 0: %d steps\n",
           wall_break_path(3, 5, g, 0));
    return 0;
}
```

</details>

```text id="lc1293-out" output-of="wall_break_path.c"
k = 1: 6 steps
k = 0: 10 steps
(2,1) walled, k = 0: -1 steps
```

<SeeLink src="verify/see/wall_break_path.c" output="lc1293-out" label="Step through this in See" />

### Trace on our example {#lc1293-trace}

A state is written (row,column|walls broken). The trace of the run with k = 1 starts with the state `(0,0|0)` at distance 0.

- **Pop 1**, state `(0,0|0)`. Going down reaches the open cell `(1,0)`, so the new state `(1,0|0)` gets distance 1. Going right enters the wall at `(0,1)`, so the new state is `(0,1|1)`, also at distance 1. Both are queued, in that order.
- **Pop 2 and pop 3.** The state `(1,0|0)` pushes `(2,0|0)` and, through the wall at `(1,1)`, the state `(1,1|1)`, both at distance 2. The state `(0,1|1)` has already used its one wall, so going down into the wall at `(1,1)` would make a count of 2 and the trace reports it as an edge that does not exist. It pushes `(0,0|1)` and `(0,2|1)` at distance 2.
- **Same cell, different states.** The cell `(1,0)` is reached again later as `(1,0|1)` at distance 3. It is a different state from `(1,0|0)`, so it is not rejected. Here this second visit leads nowhere useful, while the state `(0,2|1)`, which sits on the winning route, is the one that matters. The table keeps both, and BFS does not have to decide in advance.
- **The ring structure.** The distances of the popped states never decrease: 0, 1, 1, 2, 2, 2, ... up to the last pops at 6. The queue always holds states of at most two consecutive distances.
- **Pop 22.** The state `(2,4|1)` comes out at distance 6. It is the far corner, so the function returns 6. The search stopped there with the state `(0,2|0)` and a few others still unexplored.

The run with k = 0 never pushes a state with a wall count above 0, so it is the plain BFS of the earlier chapters. It follows the winding route and takes the far corner out of the queue at pop 11 with distance 10. In the run where the cell `(2,1)` is a wall, the queue becomes empty after 3 pops, and the function returns -1.

The full text of the three runs is in the box below.

<details><summary>Trace of the run</summary>

```text id="lc1293-trace" output-of="wall_break_path_trace.c"
(a state is written (row,column|walls broken))
== k = 1
start: state (0,0|0) has dist 0, queue [(0,0|0)]
pop 1: (0,0|0), dist 0
  down  (1,0): new state (1,0|0), dist 1, queue [(1,0|0)]
  right (0,1) wall: new state (0,1|1), dist 1, queue [(1,0|0) (0,1|1)]
pop 2: (1,0|0), dist 1
  up    (0,0): state (0,0|0) already has dist 0
  down  (2,0): new state (2,0|0), dist 2, queue [(0,1|1) (2,0|0)]
  right (1,1) wall: new state (1,1|1), dist 2, queue [(0,1|1) (2,0|0) (1,1|1)]
pop 3: (0,1|1), dist 1
  down  (1,1) wall: would be wall 2, more than k = 1
  left  (0,0): new state (0,0|1), dist 2, queue [(2,0|0) (1,1|1) (0,0|1)]
  right (0,2): new state (0,2|1), dist 2, queue [(2,0|0) (1,1|1) (0,0|1) (0,2|1)]
pop 4: (2,0|0), dist 2
  up    (1,0): state (1,0|0) already has dist 1
  right (2,1): new state (2,1|0), dist 3, queue [(1,1|1) (0,0|1) (0,2|1) (2,1|0)]
pop 5: (1,1|1), dist 2
  up    (0,1) wall: would be wall 2, more than k = 1
  down  (2,1): new state (2,1|1), dist 3, queue [(0,0|1) (0,2|1) (2,1|0) (2,1|1)]
  left  (1,0): new state (1,0|1), dist 3, queue [(0,0|1) (0,2|1) (2,1|0) (2,1|1) (1,0|1)]
  right (1,2): new state (1,2|1), dist 3, queue [(0,0|1) (0,2|1) (2,1|0) (2,1|1) (1,0|1) (1,2|1)]
pop 6: (0,0|1), dist 2
  down  (1,0): state (1,0|1) already has dist 3
  right (0,1) wall: would be wall 2, more than k = 1
pop 7: (0,2|1), dist 2
  down  (1,2): state (1,2|1) already has dist 3
  left  (0,1) wall: would be wall 2, more than k = 1
  right (0,3): new state (0,3|1), dist 3, queue [(2,1|0) (2,1|1) (1,0|1) (1,2|1) (0,3|1)]
pop 8: (2,1|0), dist 3
  up    (1,1) wall: state (1,1|1) already has dist 2
  left  (2,0): state (2,0|0) already has dist 2
  right (2,2): new state (2,2|0), dist 4, queue [(2,1|1) (1,0|1) (1,2|1) (0,3|1) (2,2|0)]
pop 9: (2,1|1), dist 3
  up    (1,1) wall: would be wall 2, more than k = 1
  left  (2,0): new state (2,0|1), dist 4, queue [(1,0|1) (1,2|1) (0,3|1) (2,2|0) (2,0|1)]
  right (2,2): new state (2,2|1), dist 4, queue [(1,0|1) (1,2|1) (0,3|1) (2,2|0) (2,0|1) (2,2|1)]
pop 10: (1,0|1), dist 3
  up    (0,0): state (0,0|1) already has dist 2
  down  (2,0): state (2,0|1) already has dist 4
  right (1,1) wall: would be wall 2, more than k = 1
pop 11: (1,2|1), dist 3
  up    (0,2): state (0,2|1) already has dist 2
  down  (2,2): state (2,2|1) already has dist 4
  left  (1,1) wall: would be wall 2, more than k = 1
  right (1,3) wall: would be wall 2, more than k = 1
pop 12: (0,3|1), dist 3
  down  (1,3) wall: would be wall 2, more than k = 1
  left  (0,2): state (0,2|1) already has dist 2
  right (0,4): new state (0,4|1), dist 4, queue [(2,2|0) (2,0|1) (2,2|1) (0,4|1)]
pop 13: (2,2|0), dist 4
  up    (1,2): new state (1,2|0), dist 5, queue [(2,0|1) (2,2|1) (0,4|1) (1,2|0)]
  left  (2,1): state (2,1|0) already has dist 3
  right (2,3) wall: new state (2,3|1), dist 5, queue [(2,0|1) (2,2|1) (0,4|1) (1,2|0) (2,3|1)]
pop 14: (2,0|1), dist 4
  up    (1,0): state (1,0|1) already has dist 3
  right (2,1): state (2,1|1) already has dist 3
pop 15: (2,2|1), dist 4
  up    (1,2): state (1,2|1) already has dist 3
  left  (2,1): state (2,1|1) already has dist 3
  right (2,3) wall: would be wall 2, more than k = 1
pop 16: (0,4|1), dist 4
  down  (1,4): new state (1,4|1), dist 5, queue [(1,2|0) (2,3|1) (1,4|1)]
  left  (0,3): state (0,3|1) already has dist 3
pop 17: (1,2|0), dist 5
  up    (0,2): new state (0,2|0), dist 6, queue [(2,3|1) (1,4|1) (0,2|0)]
  down  (2,2): state (2,2|0) already has dist 4
  left  (1,1) wall: state (1,1|1) already has dist 2
  right (1,3) wall: new state (1,3|1), dist 6, queue [(2,3|1) (1,4|1) (0,2|0) (1,3|1)]
pop 18: (2,3|1), dist 5
  up    (1,3) wall: would be wall 2, more than k = 1
  left  (2,2): state (2,2|1) already has dist 4
  right (2,4): new state (2,4|1), dist 6, queue [(1,4|1) (0,2|0) (1,3|1) (2,4|1)]
pop 19: (1,4|1), dist 5
  up    (0,4): state (0,4|1) already has dist 4
  down  (2,4): state (2,4|1) already has dist 6
  left  (1,3) wall: would be wall 2, more than k = 1
pop 20: (0,2|0), dist 6
  down  (1,2): state (1,2|0) already has dist 5
  left  (0,1) wall: state (0,1|1) already has dist 1
  right (0,3): new state (0,3|0), dist 7, queue [(1,3|1) (2,4|1) (0,3|0)]
pop 21: (1,3|1), dist 6
  up    (0,3): state (0,3|1) already has dist 3
  down  (2,3) wall: would be wall 2, more than k = 1
  left  (1,2): state (1,2|1) already has dist 3
  right (1,4): state (1,4|1) already has dist 5
pop 22: (2,4|1), dist 6: the far corner, return 6
k = 1: 6 steps
== k = 0
start: state (0,0|0) has dist 0, queue [(0,0|0)]
pop 1: (0,0|0), dist 0
  down  (1,0): new state (1,0|0), dist 1, queue [(1,0|0)]
  right (0,1) wall: would be wall 1, more than k = 0
pop 2: (1,0|0), dist 1
  up    (0,0): state (0,0|0) already has dist 0
  down  (2,0): new state (2,0|0), dist 2, queue [(2,0|0)]
  right (1,1) wall: would be wall 1, more than k = 0
pop 3: (2,0|0), dist 2
  up    (1,0): state (1,0|0) already has dist 1
  right (2,1): new state (2,1|0), dist 3, queue [(2,1|0)]
pop 4: (2,1|0), dist 3
  up    (1,1) wall: would be wall 1, more than k = 0
  left  (2,0): state (2,0|0) already has dist 2
  right (2,2): new state (2,2|0), dist 4, queue [(2,2|0)]
pop 5: (2,2|0), dist 4
  up    (1,2): new state (1,2|0), dist 5, queue [(1,2|0)]
  left  (2,1): state (2,1|0) already has dist 3
  right (2,3) wall: would be wall 1, more than k = 0
pop 6: (1,2|0), dist 5
  up    (0,2): new state (0,2|0), dist 6, queue [(0,2|0)]
  down  (2,2): state (2,2|0) already has dist 4
  left  (1,1) wall: would be wall 1, more than k = 0
  right (1,3) wall: would be wall 1, more than k = 0
pop 7: (0,2|0), dist 6
  down  (1,2): state (1,2|0) already has dist 5
  left  (0,1) wall: would be wall 1, more than k = 0
  right (0,3): new state (0,3|0), dist 7, queue [(0,3|0)]
pop 8: (0,3|0), dist 7
  down  (1,3) wall: would be wall 1, more than k = 0
  left  (0,2): state (0,2|0) already has dist 6
  right (0,4): new state (0,4|0), dist 8, queue [(0,4|0)]
pop 9: (0,4|0), dist 8
  down  (1,4): new state (1,4|0), dist 9, queue [(1,4|0)]
  left  (0,3): state (0,3|0) already has dist 7
pop 10: (1,4|0), dist 9
  up    (0,4): state (0,4|0) already has dist 8
  down  (2,4): new state (2,4|0), dist 10, queue [(2,4|0)]
  left  (1,3) wall: would be wall 1, more than k = 0
pop 11: (2,4|0), dist 10: the far corner, return 10
k = 0: 10 steps
== (2,1) walled, k = 0
start: state (0,0|0) has dist 0, queue [(0,0|0)]
pop 1: (0,0|0), dist 0
  down  (1,0): new state (1,0|0), dist 1, queue [(1,0|0)]
  right (0,1) wall: would be wall 1, more than k = 0
pop 2: (1,0|0), dist 1
  up    (0,0): state (0,0|0) already has dist 0
  down  (2,0): new state (2,0|0), dist 2, queue [(2,0|0)]
  right (1,1) wall: would be wall 1, more than k = 0
pop 3: (2,0|0), dist 2
  up    (1,0): state (1,0|0) already has dist 1
  right (2,1) wall: would be wall 1, more than k = 0
queue empty after 3 pops: return -1
(2,1) walled, k = 0: -1 steps
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc1293-cost}

**Time.** A state is a triple (r, c, b) with r below `rows`, c below `cols` and b from 0 to k, so there are rows x cols x (k + 1) states. Each state is queued once, because its distance is written when it is pushed. Each state is taken from the queue once and examines 4 neighbours with constant work, so the running time is $O(\text{rows} \cdot \text{cols} \cdot k)$. On our example the number of states is 3 x 5 x 2 = 30, and the search for k = 1 took 22 of them out of the queue before it reached the corner. Initialising `dist` costs the same as the number of states. For a 10 by 10 grid with k = 10 there are at most 1100 states, which is the value of `MAXQ` in the program.

**Space.** The `dist` table and the three queue arrays each hold one entry per state, so the space is also $O(\text{rows} \cdot \text{cols} \cdot k)$.

**Edge cases.**

- k = 0: the wall count never changes and the search is a plain BFS on the open cells. The answer is -1 when the open cells do not connect the corners.
- k at least as large as the number of walls on a shortest wall-free route, in particular a very large k: the answer is the straight-line minimum rows + cols - 2 whenever the grid is not a single cell. The tables need k + 1 layers, so a huge k should be replaced by min(k, rows + cols - 3). A straight-line route enters rows + cols - 2 cells after the start, and the last of them is open, so it breaks at most rows + cols - 3 walls.
- A grid with one cell: the start is also the target, so the first pop returns distance 0.
- The corners are open by the statement, so the start state has count 0.
- Unreachable corner: the queue empties and the function returns -1 after the loop, as in the third query.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force tries every self-avoiding path, which is exponential. A cell alone does not determine what I can do next, since that depends on how many walls I have left. So the vertex is the state (row, column, walls broken so far), every edge costs 1 step, and BFS over these states gives the fewest steps. I mark a state with its distance when I push it. The first time the far corner comes out of the queue, with any wall count, is the answer. There are rows times columns times (k + 1) states and each is handled once, so the time and the space are both proportional to that product."
>
> **Usual follow-ups.** Can the state space be smaller? Yes. Keep for each cell only the smallest wall count with which it has been reached, and skip a state whose cell was already reached with fewer or equal walls. Such an arrival cannot do better than the earlier one, because that one has at least as many walls left and was reached no later. The 3-D table is the general form that works for every "BFS with an extra counter" problem. What if breaking a wall costs extra time? The edges then have different weights and Dijkstra's algorithm replaces BFS. What if the counter has an upper limit that is huge? Cap it at the length of the longest useful route, as in the edge cases. What if diagonal moves are allowed? Use 8 directions. Can you print the route? Store the parent of each state and walk back from the state that reached the corner.
>
> **Classic mistakes.** Using a 2-D visited array, so that the first arrival at a cell blocks every later arrival with a different wall count and the answer can be wrong. Checking `nb > k` after reading `dist[nr][nc][nb]`, which can index outside the table. Adding the wall count of the current cell instead of the neighbour's. Marking a state when it is popped instead of when it is pushed, which queues it many times. Returning the distance of the corner only when the wall count is exactly k instead of any count up to k. Forgetting the case k = 0 or the one-cell grid.


<Quiz id="q3" />

## What to take away {#summary}

When the cost of continuing from a cell depends on something that changes along the way, such as the number of walls already broken, the cell is not the right vertex. Adding the counter to the vertex gives a graph of rows x cols x (k + 1) states in which every step still costs 1, and an ordinary BFS finds the fewest steps in it. The distance is stored per state and written when the state is pushed, each state is queued once, and the first time the far corner leaves the queue gives the answer. The same method handles other problems with a small extra counter, such as keys collected, fuel left or turns used.

<Quiz id="q4" />
