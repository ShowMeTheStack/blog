---
title: "Shortest Steps by BFS 2: Distance to the Nearest Door and Shortest Clear Path with Diagonals"
slug: "shortest-steps-by-bfs-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two breadth-first searches on grids: the distance from every room to its nearest door, found with one queue that starts with all the doors, and the shortest clear path across a board when diagonal steps are allowed."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 120
teaches: [lc286-walls-and-doors, lc1091-shortest-path-in-binary-matrix]
mentions: [bfs-unweighted-shortest-paths]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-1]
merged_from: []
---

A breadth-first search keeps a queue. It takes the cell at the front, appends the neighbours it has not seen yet at the back, and marks a cell the moment it enters the queue. Cells therefore leave the queue in rings: all cells at distance 0, then all at distance 1, then distance 2, and so on. When every step costs the same, the ring number of a cell is the fewest steps needed to reach it ([why BFS finds shortest paths](/graph-traversal#bfs-shortest)). A grid is a graph whose vertices are the cells and whose edges join touching cells, so no adjacency list is needed ([grids as graphs](/graph-traversal#grids)). When many cells are sources, all of them start in the queue at distance 0 and the rings grow from all of them at once, which is one search instead of one per source ([multi-source BFS](/graph-traversal#multi-source), used in [the nearest zero](/shortest-steps-by-bfs-problems-1#lc542)).

This chapter has two problems. The first writes into every room of a floor plan the number of steps to its nearest door, which is a multi-source BFS with walls. The second finds the fewest cells on a path across a board when diagonal steps are allowed, which is a single-source BFS with eight neighbours instead of four.

## How far is the nearest door? {#lc286}

Practise it on LeetCode: 286. Walls and Doors.

A floor plan is a grid of rows and columns. Every cell is a wall that nobody can enter, a door, or an empty room. A step moves up, down, left or right into a cell that is not a wall. The task is to write into every room the number of steps to its nearest door. A room that no door can reach keeps its original value.

In the C program a wall is stored as -1, a door as 0, and an empty room as 9999, a number larger than any distance on a grid of at most 10 by 10 cells. Our example has 4 rows and 5 columns, with 2 doors, 5 walls and 13 rooms. Printed with `W` for a wall and `-` for a room without a distance, it looks like this.

```text
  -  -  W  0  -
  -  W  -  -  -
  -  -  -  W  W
  0  -  W  -  -
```

Two rooms deserve attention before any code runs. The room in row 2, column 2 is 3 steps from both doors. The two rooms at the right end of the last row are closed in by the walls above and to the left, so no door can reach them.

### Brute force {#lc286-brute}

The direct method runs an ordinary BFS from every door and lets each room keep the smallest distance that any door gave it. Each search visits up to $R \cdot C$ cells on a plan with $R$ rows and $C$ columns, and there are $G$ doors, so the cost is $O(G \cdot R \cdot C)$. When about half the cells are doors, $G$ grows with $R \cdot C$ and the cost becomes $O((R \cdot C)^2)$. A plan of 1000 by 1000 cells with 100000 doors needs about $10^{11}$ steps, which is far too slow.

<details><summary>Brute force program</summary>

```c title="nearest_gate_brute.c"
/* nearest_gate_brute.c: brute force. One separate BFS from EVERY gate, and every room keeps the smallest distance
   any gate gave it. With G gates on R x C cells that is G BFS runs of R x C steps each: O(G x R x C), up to (R C)^2. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define WALL -1
#define GATE 0
#define ROOM 9999

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

void nearest_gate_brute(int rows, int cols, int g[][MAXC])
{
    int dist[MAXR][MAXC], best[MAXR][MAXC];
    int qr[MAXR * MAXC], qc[MAXR * MAXC], head, tail;
    int r, c, sr, sc, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            best[r][c] = g[r][c];
    for (sr = 0; sr < rows; sr++)
        for (sc = 0; sc < cols; sc++) {
            if (g[sr][sc] != GATE)
                continue;
            /* an ordinary BFS from this one gate */
            for (r = 0; r < rows; r++)
                for (c = 0; c < cols; c++)
                    dist[r][c] = -1;
            dist[sr][sc] = 0;
            head = tail = 0;
            qr[tail] = sr;
            qc[tail++] = sc;
            while (head < tail) {
                r = qr[head];
                c = qc[head++];
                for (d = 0; d < 4; d++) {
                    nr = r + dr[d];
                    nc = c + dc[d];
                    if (nr >= 0 && nr < rows
                        && nc >= 0 && nc < cols
                        && g[nr][nc] != WALL
                        && dist[nr][nc] < 0) {
                        dist[nr][nc] = dist[r][c] + 1;
                        qr[tail] = nr;
                        qc[tail++] = nc;
                    }
                }
            }
            for (r = 0; r < rows; r++)
                for (c = 0; c < cols; c++)
                    if (g[r][c] == ROOM && dist[r][c] >= 0
                        && dist[r][c] < best[r][c])
                        best[r][c] = dist[r][c];
        }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            g[r][c] = best[r][c];
}

static void show(int rows, int cols, int g[][MAXC])
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++) {
            if (g[r][c] == WALL)
                printf("  W");
            else if (g[r][c] == ROOM)
                printf("  -");
            else
                printf("%3d", g[r][c]);
        }
        printf("\n");
    }
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {ROOM, ROOM, WALL, GATE, ROOM},
        {ROOM, WALL, ROOM, ROOM, ROOM},
        {ROOM, ROOM, ROOM, WALL, WALL},
        {GATE, ROOM, WALL, ROOM, ROOM}
    };
    nearest_gate_brute(4, 5, g);
    printf("brute force (steps to the nearest gate):\n");
    show(4, 5, g);
    return 0;
}
```

```text output-of="nearest_gate_brute.c"
brute force (steps to the nearest gate):
  3  4  W  0  1
  2  W  2  1  2
  1  2  3  W  W
  0  1  W  -  -
```

</details>

### The key observation {#lc286-idea}

The brute force explores the whole plan again for every door, although most rooms end up using the answer of only one of them. One queue can serve all doors at once. Put every door into the queue at distance 0 before the search starts. The queue then releases cells in order of distance, so the first time a room is reached, it is reached from the door that is nearest to it, and that distance is final.

The answer is also the visited mark. A cell is a room only until it has been reached; after the write it holds a distance below 9999 and the test `g[nr][nc] == ROOM` fails for it. Walls hold -1 and doors hold 0, so the same single test keeps the search out of both. Each cell enters the queue at most once.

### The solution in C {#lc286-code}

The function first scans the plan and appends every door to the two queue arrays `qr` and `qc`, which hold row and column numbers. Nothing else needs initialising, because a door already holds its distance 0.

```c id="lc286-core"
/* g[r][c] is WALL (-1), GATE (0) or ROOM (9999, an empty
   room). Writes into every room the number of steps (up,
   down, left, right) to its nearest gate; a room that no
   gate can reach keeps ROOM. All the gates start in the
   queue at distance 0: one BFS, not one BFS per gate. */
void nearest_gate(int rows, int cols, int g[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == GATE) {
                qr[tail] = r;
                qc[tail++] = c;
            }
```

The second half is the search loop itself. It pops a cell, tries its four neighbours with the direction tables `dr` and `dc`, and for each neighbour that lies inside the plan and is still a room it writes the distance of the popped cell plus 1 and appends the neighbour. The queue arrays have room for every cell of the plan, which is enough because each cell enters at most once.

```c id="lc286-core-b"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == ROOM) {
                g[nr][nc] = g[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}
```

<details><summary>Full program</summary>

```c title="nearest_gate.c"
/* nearest_gate.c: how many steps is every room from its nearest gate? Multi-source BFS: every gate starts in the queue. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define WALL -1
#define GATE 0
#define ROOM 9999   /* an empty room: larger than any distance on the grid */

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is WALL (-1), GATE (0) or ROOM (9999, an empty
   room). Writes into every room the number of steps (up,
   down, left, right) to its nearest gate; a room that no
   gate can reach keeps ROOM. All the gates start in the
   queue at distance 0: one BFS, not one BFS per gate. */
void nearest_gate(int rows, int cols, int g[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == GATE) {
                qr[tail] = r;
                qc[tail++] = c;
            }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == ROOM) {
                g[nr][nc] = g[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}

/* W = wall, - = room with no distance yet (or never reached) */
static void show(int rows, int cols, int g[][MAXC])
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++) {
            if (g[r][c] == WALL)
                printf("  W");
            else if (g[r][c] == ROOM)
                printf("  -");
            else
                printf("%3d", g[r][c]);
        }
        printf("\n");
    }
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {ROOM, ROOM, WALL, GATE, ROOM},
        {ROOM, WALL, ROOM, ROOM, ROOM},
        {ROOM, ROOM, ROOM, WALL, WALL},
        {GATE, ROOM, WALL, ROOM, ROOM}
    };
    printf("before (0 = gate, W = wall, - = room):\n");
    show(4, 5, g);
    nearest_gate(4, 5, g);
    printf("after (steps to the nearest gate):\n");
    show(4, 5, g);
    return 0;
}
```

</details>

```text id="lc286-out" output-of="nearest_gate.c"
before (0 = gate, W = wall, - = room):
  -  -  W  0  -
  -  W  -  -  -
  -  -  -  W  W
  0  -  W  -  -
after (steps to the nearest gate):
  3  4  W  0  1
  2  W  2  1  2
  1  2  3  W  W
  0  1  W  -  -
```

<SeeLink src="verify/see/nearest_gate.c" output="lc286-out" label="Step through this in See" />

### Trace on our example {#lc286-trace}

The trace below follows the queue. At the start it holds the two doors, `(0,3)` and `(3,0)`, written as (row, column).

The first two cells taken are the doors themselves. Taking `(0,3)` gives the rooms `(1,3)` and `(0,4)` the distance 1, and taking `(3,0)` gives `(2,0)` and `(3,1)` the distance 1. These four rooms form ring 1, and they sit in the queue in that order.

The next four cells taken are the rooms of ring 1. From `(1,3)` the rooms `(1,2)` and `(1,4)` get 2. The room `(0,4)` has no new neighbour. From `(2,0)` the rooms `(1,0)` and `(2,1)` get 2, and `(3,1)` has nothing new. Ring 2 is now in the queue.

Taking `(1,2)` gives `(2,2)` the distance 3. This is the room that is 3 steps from both doors, and here it is reached from the top door. Later the room `(2,1)`, which came from the bottom door, is taken at distance 2 and finds `(2,2)` already written, so it leaves it alone. The first arrival stays, and since arrivals happen in order of distance, the first arrival is also the smallest.

Taking `(1,0)` gives `(0,0)` the distance 3, and taking `(0,0)` gives `(0,1)` the distance 4. After `(0,1)` is taken the queue is empty. In all 13 cells were taken: the 2 doors and 11 rooms. The 2 closed-in rooms were never reached and still print as `-`. The final plan is the one in the output above.

<details><summary>Trace of the run</summary>

```text id="lc286-trace" output-of="nearest_gate_trace.c"
start: every gate is in the queue at distance 0; queue now [(0,3) (3,0)]
step 1: take (0,3) at distance 0: room (1,3) gets 1 room (0,4) gets 1; queue now [(3,0) (1,3) (0,4)]
step 2: take (3,0) at distance 0: room (2,0) gets 1 room (3,1) gets 1; queue now [(1,3) (0,4) (2,0) (3,1)]
step 3: take (1,3) at distance 1: room (1,2) gets 2 room (1,4) gets 2; queue now [(0,4) (2,0) (3,1) (1,2) (1,4)]
step 4: take (0,4) at distance 1:; queue now [(2,0) (3,1) (1,2) (1,4)]
step 5: take (2,0) at distance 1: room (1,0) gets 2 room (2,1) gets 2; queue now [(3,1) (1,2) (1,4) (1,0) (2,1)]
step 6: take (3,1) at distance 1:; queue now [(1,2) (1,4) (1,0) (2,1)]
step 7: take (1,2) at distance 2: room (2,2) gets 3; queue now [(1,4) (1,0) (2,1) (2,2)]
step 8: take (1,4) at distance 2:; queue now [(1,0) (2,1) (2,2)]
step 9: take (1,0) at distance 2: room (0,0) gets 3; queue now [(2,1) (2,2) (0,0)]
step 10: take (2,1) at distance 2:; queue now [(2,2) (0,0)]
step 11: take (2,2) at distance 3:; queue now [(0,0)]
step 12: take (0,0) at distance 3: room (0,1) gets 4; queue now [(0,1)]
step 13: take (0,1) at distance 4: nothing new; queue now []
queue empty: 13 cells were taken in all
after (steps to the nearest gate):
  3  4  W  0  1
  2  W  2  1  2
  1  2  3  W  W
  0  1  W  -  -
```

</details>

### Cost and edge cases {#lc286-cost}

Every door enters the queue once during the initial scan, and a room enters the queue once, at the moment it stops being a room. Walls never enter. At most $R \cdot C$ cells are taken, and each is examined with 4 neighbour tests, so the loop does at most $4 \cdot R \cdot C$ tests. The initial scan costs $R \cdot C$ as well, and the total time is $\Theta(R \cdot C)$. The queue arrays hold at most $R \cdot C$ cells, and the answer is written into the plan itself, so the space is $\Theta(R \cdot C)$. On our example $R \cdot C = 20$ and 13 cells are taken. The brute force costs $O(G \cdot R \cdot C)$.

Edge cases that the code handles without special tests:

- A plan with no door: the queue starts empty, the loop does nothing, and every room keeps 9999.
- A plan with only doors, or only walls: nothing is written, since no room exists.
- A door closed in by walls: its rooms stay unreached.
- A single row such as a door followed by four rooms: the rooms get 1, 2, 3, 4.
- Two adjacent doors: each room next to them gets 1 from whichever door comes out of the queue first, and the value is the same either way.

The program overwrites its input. When the original plan is needed afterwards, keep a separate distance table whose unreached value is -1 and use `dist == -1` as the visited test.

> [!NOTE] Interview corner
> **Say aloud.** "This is a multi-source BFS. Every door goes into the queue at distance 0. The first time a room is reached is its distance to the nearest door, and I write it in place. Time is linear in the number of cells, and the queue holds at most rows times columns cells."
>
> **Usual follow-ups.**
> - Why not one BFS per door, or one per room? Each is a full search, so the total is quadratic in the number of cells on a crowded plan.
> - Why is the first arrival the nearest? The queue releases cells in order of distance. Joining all doors to one imaginary start vertex turns the problem into an ordinary BFS from that single vertex.
> - Which door is nearest? Carry the door's number along in the queue as a third array.
> - Steps with different costs? The ring argument fails, and a shortest-path algorithm for weighted edges is needed.
> - Rooms that no door reaches? They keep their starting value. Say so before the interviewer asks.
>
> **Classic mistakes.** Marking a cell only when it leaves the queue, so the same room is queued many times and the queue overflows. Letting the search re-enter doors, which a missing `== ROOM` test allows. Choosing a room value that is smaller than some real distance. Reading `g[nr][nc]` before the bounds tests have passed.

<Quiz id="q1" />

<Quiz id="q2" />

## A clear path with diagonals {#lc1091}

Practise it on LeetCode: 1091. Shortest Path in Binary Matrix.

A square board has `n` rows and `n` columns. Every cell is open (0) or blocked (1). The path starts on the top left cell and has to reach the bottom right cell. A step moves to any of the 8 touching cells, which are the four straight neighbours and the four diagonal ones, as long as the target cell is open. The task is to report how many cells a shortest such path visits, with both ends counted, so a path of $k$ steps has $k + 1$ cells. If no path exists, or if the start or the goal is blocked, the answer is -1.

Our example is a board with 5 rows and 5 columns.

```text
0 0 1 0 0
1 0 1 0 1
0 0 0 0 0
0 1 1 1 0
0 0 1 0 0
```

The answer is 6, along the cells (0,0), (1,1), (2,2), (2,3), (3,4), (4,4). That path takes 5 steps, 3 of them diagonal. We also ask a second question on the same board with the cell (2,3) blocked as well. The path through (2,3) is gone, and the shortest remaining path has 7 cells, through (1,3) and (2,4).

### Brute force {#lc1091-brute}

A direct method sweeps over the whole board again and again. Every open cell sets its value to 1 plus the smallest value among its open neighbours, the start holds 1, and the sweeps stop when one sweep changes nothing. The value of the goal is then the answer. A sweep makes 8 checks per cell, which is $8n^2$ checks. A winding path can improve only one cell per sweep, so up to $n^2$ sweeps are needed, and the total is $O(n^4)$. On a board of 100 by 100 cells that is up to $10^4$ sweeps of $8 \cdot 10^4$ checks each, about $8 \cdot 10^8$ checks.

<details><summary>Brute force program</summary>

```c title="clear_path_brute.c"
/* clear_path_brute.c: brute force. Sweep the whole board again and again: every open cell takes 1 + the smallest
   value among its 8 open neighbours; stop when a sweep changes nothing. A sweep costs 8 n^2 and a winding path can
   improve one cell per sweep, so up to n^2 sweeps: O(n^4), that is O((n^2)^2) in the number of cells. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define INF 9999

static const int dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const int dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

int clear_path_brute(int n, int g[][MAXC])
{
    int dist[MAXR][MAXC], r, c, d, nr, nc, changed;
    if (g[0][0] == 1 || g[n - 1][n - 1] == 1)
        return -1;
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++)
            dist[r][c] = INF;
    dist[0][0] = 1;
    do {
        changed = 0;
        for (r = 0; r < n; r++)
            for (c = 0; c < n; c++) {
                if (g[r][c] == 1)
                    continue;
                for (d = 0; d < 8; d++) {
                    nr = r + dr[d];
                    nc = c + dc[d];
                    if (nr >= 0 && nr < n && nc >= 0 && nc < n
                        && g[nr][nc] == 0
                        && dist[nr][nc] + 1 < dist[r][c]) {
                        dist[r][c] = dist[nr][nc] + 1;
                        changed = 1;
                    }
                }
            }
    } while (changed);
    return dist[n - 1][n - 1] == INF ? -1 : dist[n - 1][n - 1];
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {0, 0, 1, 0, 0},
        {1, 0, 1, 0, 1},
        {0, 0, 0, 0, 0},
        {0, 1, 1, 1, 0},
        {0, 0, 1, 0, 0}
    };
    printf("brute force: %d\n", clear_path_brute(5, g));
    g[2][3] = 1;
    printf("brute force, (2,3) blocked too: %d\n",
           clear_path_brute(5, g));
    return 0;
}
```

```text output-of="clear_path_brute.c"
brute force: 6
brute force, (2,3) blocked too: 7
```

</details>

### The key observation {#lc1091-idea}

Every step costs the same, so BFS from the start gives the fewest steps. Two details differ from the usual grid BFS. The neighbours are 8 cells, so the direction tables `dr` and `dc` list the 8 offsets, row by row around the current cell. The answer counts cells, so the start has the value 1, and every cell reached gets the value of the cell it came from plus 1. The search can stop as soon as the goal comes out of the queue, because its value is final at that moment. If the start or the goal is blocked, the answer is -1 before any search begins.

### The solution in C {#lc1091-code}

The function begins with the test for a blocked start or goal. Then it sets every `dist` entry to -1, which means "not reached", gives the start the value 1, and appends the start to the queue.

```c id="lc1091-core"
/* g[r][c] is 0 (open) or 1 (blocked), n rows by n columns.
   Returns the number of cells on a shortest path from
   (0,0) to (n-1,n-1) through open cells, both ends counted,
   moving to any of the 8 touching cells; -1 if no path. */
int clear_path(int n, int g[][MAXC])
{
    int dist[MAXR][MAXC];
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    if (g[0][0] == 1 || g[n - 1][n - 1] == 1)
        return -1;
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++)
            dist[r][c] = -1;
    dist[0][0] = 1;
    qr[tail] = 0;
    qc[tail++] = 0;
```

The loop pops a cell and returns its value when it is the bottom right corner. Otherwise it examines the 8 neighbours. A neighbour is taken when it is inside the board, open, and not reached yet, that is, `dist` is still -1. Its value is the popped cell's value plus 1, and it is appended. When the queue becomes empty without producing the goal, the function returns -1.

```c id="lc1091-core-b"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (r == n - 1 && c == n - 1)
            return dist[r][c];
        for (d = 0; d < 8; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < n
                && nc >= 0 && nc < n
                && g[nr][nc] == 0
                && dist[nr][nc] < 0) {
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

```c title="clear_path.c"
/* clear_path.c: fewest cells on a path from the top left corner to the bottom right corner of a square board, moving to
   any of the 8 touching cells, through open cells only. BFS on the grid with 8 neighbours. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const int dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

/* g[r][c] is 0 (open) or 1 (blocked), n rows by n columns.
   Returns the number of cells on a shortest path from
   (0,0) to (n-1,n-1) through open cells, both ends counted,
   moving to any of the 8 touching cells; -1 if no path. */
int clear_path(int n, int g[][MAXC])
{
    int dist[MAXR][MAXC];
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    if (g[0][0] == 1 || g[n - 1][n - 1] == 1)
        return -1;
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++)
            dist[r][c] = -1;
    dist[0][0] = 1;
    qr[tail] = 0;
    qc[tail++] = 0;
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (r == n - 1 && c == n - 1)
            return dist[r][c];
        for (d = 0; d < 8; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < n
                && nc >= 0 && nc < n
                && g[nr][nc] == 0
                && dist[nr][nc] < 0) {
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
        {0, 0, 1, 0, 0},
        {1, 0, 1, 0, 1},
        {0, 0, 0, 0, 0},
        {0, 1, 1, 1, 0},
        {0, 0, 1, 0, 0}
    };
    printf("cells on the shortest clear path: %d\n",
           clear_path(5, g));
    g[2][3] = 1;
    printf("with (2,3) blocked too: %d\n", clear_path(5, g));
    return 0;
}
```

</details>

```text id="lc1091-out" output-of="clear_path.c"
cells on the shortest clear path: 6
with (2,3) blocked too: 7
```

<SeeLink src="verify/see/clear_path.c" output="lc1091-out" label="Step through this in See" />

### Trace on our example {#lc1091-trace}

The trace is easiest to read ring by ring. Each value is the number of cells on the path so far, so the cells with value $v$ form ring $v$.

Ring 1 is the start alone, `(0,0)` with the value 1. Taking it adds `(0,1)` and `(1,1)` with the value 2. Taking `(0,1)` finds nothing new, and taking `(1,1)` adds `(2,0)`, `(2,1)` and `(2,2)` with the value 3. Two of these three arrive by a diagonal step, and a four-direction search would have to use more steps to reach them.

Ring 3 holds `(2,0)`, `(2,1)` and `(2,2)`. Taking `(2,0)` adds `(3,0)`, and taking `(2,2)` adds `(1,3)` and `(2,3)`, all with the value 4. Ring 4 holds `(3,0)`, `(1,3)` and `(2,3)`. These add `(4,0)` and `(4,1)` from `(3,0)`, `(0,3)`, `(0,4)` and `(2,4)` from `(1,3)`, and `(3,4)` from `(2,3)`, so ring 5 has six cells with the value 5.

Taking the six cells of ring 5 in order adds nothing until `(3,4)`, the last one, which adds `(4,3)` and `(4,4)` with the value 6. Taking `(4,3)` finds nothing, and then `(4,4)` comes out of the queue. It is the bottom right corner, so the function returns 6. In all 17 cells were taken before the answer was known.

The run also records which cell each cell came from. Following those links back from the goal gives the path (0,0), (1,1), (2,2), (2,3), (3,4), (4,4). With (2,3) blocked, the same search takes 16 cells, returns 7, and the path goes through (1,3) and (2,4).

<details><summary>Trace of the run</summary>

```text id="lc1091-trace" output-of="clear_path_trace.c"
== our board
start: (0,0) has dist 1; queue now [(0,0)]
step 1: take (0,0), dist 1: (0,1) gets 2 (1,1) gets 2; queue now [(0,1) (1,1)]
step 2: take (0,1), dist 2:; queue now [(1,1)]
step 3: take (1,1), dist 2: (2,0) gets 3 (2,1) gets 3 (2,2) gets 3; queue now [(2,0) (2,1) (2,2)]
step 4: take (2,0), dist 3: (3,0) gets 4; queue now [(2,1) (2,2) (3,0)]
step 5: take (2,1), dist 3:; queue now [(2,2) (3,0)]
step 6: take (2,2), dist 3: (1,3) gets 4 (2,3) gets 4; queue now [(3,0) (1,3) (2,3)]
step 7: take (3,0), dist 4: (4,0) gets 5 (4,1) gets 5; queue now [(1,3) (2,3) (4,0) (4,1)]
step 8: take (1,3), dist 4: (0,3) gets 5 (0,4) gets 5 (2,4) gets 5; queue now [(2,3) (4,0) (4,1) (0,3) (0,4) (2,4)]
step 9: take (2,3), dist 4: (3,4) gets 5; queue now [(4,0) (4,1) (0,3) (0,4) (2,4) (3,4)]
step 10: take (4,0), dist 5:; queue now [(4,1) (0,3) (0,4) (2,4) (3,4)]
step 11: take (4,1), dist 5:; queue now [(0,3) (0,4) (2,4) (3,4)]
step 12: take (0,3), dist 5:; queue now [(0,4) (2,4) (3,4)]
step 13: take (0,4), dist 5:; queue now [(2,4) (3,4)]
step 14: take (2,4), dist 5:; queue now [(3,4)]
step 15: take (3,4), dist 5: (4,3) gets 6 (4,4) gets 6; queue now [(4,3) (4,4)]
step 16: take (4,3), dist 6:; queue now [(4,4)]
step 17: take (4,4), dist 6: the bottom right corner, return 6
the path: (0,0) (1,1) (2,2) (2,3) (3,4) (4,4)
cells on the shortest clear path: 6
== with (2,3) blocked too
start: (0,0) has dist 1; queue now [(0,0)]
step 1: take (0,0), dist 1: (0,1) gets 2 (1,1) gets 2; queue now [(0,1) (1,1)]
step 2: take (0,1), dist 2:; queue now [(1,1)]
step 3: take (1,1), dist 2: (2,0) gets 3 (2,1) gets 3 (2,2) gets 3; queue now [(2,0) (2,1) (2,2)]
step 4: take (2,0), dist 3: (3,0) gets 4; queue now [(2,1) (2,2) (3,0)]
step 5: take (2,1), dist 3:; queue now [(2,2) (3,0)]
step 6: take (2,2), dist 3: (1,3) gets 4; queue now [(3,0) (1,3)]
step 7: take (3,0), dist 4: (4,0) gets 5 (4,1) gets 5; queue now [(1,3) (4,0) (4,1)]
step 8: take (1,3), dist 4: (0,3) gets 5 (0,4) gets 5 (2,4) gets 5; queue now [(4,0) (4,1) (0,3) (0,4) (2,4)]
step 9: take (4,0), dist 5:; queue now [(4,1) (0,3) (0,4) (2,4)]
step 10: take (4,1), dist 5:; queue now [(0,3) (0,4) (2,4)]
step 11: take (0,3), dist 5:; queue now [(0,4) (2,4)]
step 12: take (0,4), dist 5:; queue now [(2,4)]
step 13: take (2,4), dist 5: (3,4) gets 6; queue now [(3,4)]
step 14: take (3,4), dist 6: (4,3) gets 7 (4,4) gets 7; queue now [(4,3) (4,4)]
step 15: take (4,3), dist 7:; queue now [(4,4)]
step 16: take (4,4), dist 7: the bottom right corner, return 7
the path: (0,0) (1,1) (2,2) (1,3) (2,4) (3,4) (4,4)
with (2,3) blocked too: 7
```

</details>

### Cost and edge cases {#lc1091-cost}

Setting up `dist` costs $n^2$. Each open cell enters the queue at most once, because `dist` marks it the moment it enters, and it is taken at most once. Each taken cell makes 8 neighbour checks, so the search makes at most $8n^2$ checks. The time is $\Theta(n^2)$, and `dist` plus the queue use $\Theta(n^2)$ space. On our 5 by 5 board that is at most 200 checks, and the search needed 17 cells. The early return skips the cells farther than the goal and does not change the bound. The brute force costs $O(n^4)$.

Edge cases:

- A board with one open cell: the start is the goal, and the answer is 1.
- A board with one blocked cell: the first test returns -1.
- A blocked start or goal: -1 without a search.
- A 3 by 3 board that is all open: the diagonal gives 3 cells.
- Only a diagonal link, as in the 2 by 2 board with open cells at the top left and bottom right: the answer is 2.
- A start closed in by blocked cells: the queue empties and the function returns -1.
- A narrow straight corridor: diagonals do not help, and the answer is the corridor's length in cells.

Starting `dist[0][0]` at 0 would count steps instead of cells and make every answer one too small.

> [!NOTE] Interview corner
> **Say aloud.** "BFS from the top left over the 8 touching cells. The value counts cells, so the start is 1. I return when the bottom right cell is taken from the queue, and I return -1 if the queue empties or an end is blocked. Time and space are both $\Theta(n^2)$."
>
> **Usual follow-ups.**
> - Only four directions? Shorten the tables to 4 entries. On our board the answer then becomes 9 cells.
> - Why not DFS? DFS finds a path and has no reason to find a shortest one.
> - Print the path itself? Store for each cell the cell it came from when it is reached, and walk back from the goal.
> - A very large open board? A guided search such as A* or a search from both ends visits fewer cells and gives the same answer.
> - Steps of different cost? A weighted shortest-path algorithm is needed.
>
> **Classic mistakes.** Writing the 8 offsets wrongly or leaving out the diagonals. Returning steps when the problem asks for cells. Skipping the test for a blocked start or goal, which makes a one-cell blocked board return 1. Marking a cell when it is popped instead of when it is pushed. Reading `g[nr][nc]` before the bounds tests.

<Quiz id="q3" />

<Quiz id="q4" />

## What the two searches have in common {#same-bfs}

Both programs are the BFS from the opener. The doors problem fills the queue with every source and lets the first arrival fix each distance. The board problem starts from one source, widens the neighbour table to 8 entries, and counts cells. In both, the mark is made when a cell enters the queue, and the ring number is the answer.

To practise, change `clear_path` to the four straight directions and check that the example now gives 9 cells. Then change `nearest_gate` so that a door is placed in the room that currently prints 4, and rerun it to see which distances shrink.

<Quiz id="q5" />
