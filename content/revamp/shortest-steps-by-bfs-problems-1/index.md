---
title: "Shortest Steps by BFS 1: Spreading Rot Minute by Minute and Distance to the Nearest Zero"
slug: "shortest-steps-by-bfs-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems solved by one breadth-first search that starts from many cells at once: the minutes until all fruit in a crate has spoiled, and the distance from every cell of a grid to its nearest zero."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 119
teaches: [lc994-rotting-oranges, lc542-01-matrix]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal]
merged_from: []
---

Breadth-first search visits a graph in rings. The start vertex is ring 0, its neighbours are ring 1, their new neighbours are ring 2, and so on. When every move costs the same, the ring number of a vertex is the fewest moves needed to reach it, which is why [BFS finds shortest paths](/graph-traversal#bfs-shortest) in an unweighted graph. A grid is such a graph: each cell is a vertex and each step up, down, left or right is an edge. The chapter on graph traversal also showed [multi-source BFS](/graph-traversal#multi-source), where the queue starts with several cells at distance 0 so that the rings grow from all of them at the same time. Both problems below use that idea: the minutes until fruit in a crate has spoiled, and for every cell of a grid the distance to the nearest zero.

## How to recognise this pattern {#recognise}

Four signals point to the fewest-steps pattern.

1. The question asks for the fewest steps, moves or minutes. Words such as shortest, nearest and earliest are typical. A question that only asks whether a path exists does not need distances.
2. Every step costs the same, one move or one minute. Then the rings of BFS give the answer directly.
3. Something spreads from one place or from many places at once, such as fire, rot, water or a signal. All the starting places go into the queue before the loop begins.
4. The question wants the distance to the nearest thing of some kind for every cell. One BFS that starts from all those things answers every cell together.

Some questions look similar and need another tool. Steps with different costs call for Dijkstra's algorithm, counting separate regions or shapes is a job for flood fill, and counting all paths belongs to backtracking or dynamic programming. When the steps cost the same and there are many starting cells, put all of them into the queue at distance 0 and run the loop once.

## When has every fruit spoiled? {#lc994}

Practise it on LeetCode: 994. Rotting Oranges.

A crate is a grid of cells. A cell holds 0 for an empty place, 1 for a fresh fruit or 2 for a spoiled fruit. Every minute, each fresh fruit that touches a spoiled fruit (above, below, left or right of it) becomes spoiled. The task is to report the number of minutes after which no fresh fruit is left, or -1 if some fresh fruit never spoils. A crate with no fresh fruit needs 0 minutes.

Our example has 3 rows and 5 columns:

```text
2 0 0 0 1
1 1 0 1 2
1 1 0 0 1
```

The spoiled fruits are at row 0, column 0 and at row 1, column 4. They are far apart and they work at the same time. The right side of the crate is finished after 1 minute, while the left side needs 3 minutes. The answer is 3, because the crate is done only when the last fruit has spoiled. The column of empty cells in the middle separates the two halves, so each half is fed by its own spoiled fruit. We also use a second crate, the same one with the fruit at row 1, column 0 removed. The fruits at the bottom left are then cut off from the spoiled fruit in the corner, so the answer for it is -1.

### Brute force {#lc994-brute}

The direct method plays the minutes one at a time. In each minute it looks at every cell of the crate, and a fresh fruit with a spoiled neighbour becomes spoiled. The new state is written into a copy of the grid, so that the spread cannot run ahead inside a single minute. The method stops after a minute in which nothing changed, and any fresh fruit that remains means the answer is -1.

Each minute costs a sweep of all cells, even if only one fruit spoils in it. The number of minutes can reach about half the number of cells, for instance when the fruit forms one long winding path with a spoiled fruit at one end. With $r$ rows and $c$ columns the total is $\Theta((rc)^2)$. For a crate of 100 by 100 cells that is up to about 5000 minutes of 40000 neighbour checks each, which is 200 million checks.

<details><summary>Brute force program</summary>

```c title="spoil_time_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Brute force: play the minutes one by one. Each minute
   look at every fresh fruit in the whole grid and spoil
   it if a neighbour was spoiled at the start of the
   minute. Stop when a minute changes nothing.
   Up to rows x cols minutes, each a sweep of the grid. */
int spoil_time_brute(int rows, int cols, int g[][MAXC])
{
    int cur[MAXR][MAXC], nxt[MAXR][MAXC];
    int r, c, d, nr, nc, changed, minutes = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            cur[r][c] = g[r][c];
    for (;;) {
        changed = 0;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++) {
                nxt[r][c] = cur[r][c];
                for (d = 0; d < 4; d++) {
                    nr = r + dr[d];
                    nc = c + dc[d];
                    if (cur[r][c] == 1
                        && nr >= 0 && nr < rows
                        && nc >= 0 && nc < cols
                        && cur[nr][nc] == 2) {
                        nxt[r][c] = 2;
                        changed = 1;
                    }
                }
            }
        if (!changed)
            break;
        minutes++;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++)
                cur[r][c] = nxt[r][c];
    }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (cur[r][c] == 1)
                return -1;
    return minutes;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {2, 0, 0, 0, 1},
        {1, 1, 0, 1, 2},
        {1, 1, 0, 0, 1}
    };
    printf("first grid: %d minutes\n", spoil_time_brute(3, 5, g));
    g[1][0] = 0;
    printf("second grid: %d minutes\n", spoil_time_brute(3, 5, g));
    return 0;
}
```

```text output-of="spoil_time_brute.c"
first grid: 3 minutes
second grid: -1 minutes
```

</details>

### The key observation {#lc994-idea}

Fruits spoil in rings. The minute in which a fruit spoils equals its distance from the nearest spoiled fruit, because the rot moves one cell per minute. BFS computes distances. So the plan is to put all spoiled fruits into the queue at distance 0 and run one BFS. When the queue is empty, the largest distance written is the number of minutes.

One way to see why a single BFS is enough is to imagine an extra invisible fruit joined to every spoiled fruit. A BFS from that vertex reaches all the spoiled fruits at distance 1, their neighbours at distance 2, and so on. Subtracting 1 gives the same numbers as starting with all the spoiled fruits at distance 0.

The queue keeps its cells in order of distance: if the front cell has distance $d$, every cell in the queue has distance $d$ or $d+1$. A fresh fruit is therefore first reached from its nearest spoiled fruit, and that is the moment its distance is written. The distance of the last fruit reached is the largest one.

To detect the answer -1 we count the fresh fruits at the start and subtract 1 whenever BFS reaches one. If the count is above 0 when the queue is empty, some fruit was never reached.

### The solution in C {#lc994-code}

The function keeps a distance grid `dist` that starts at -1 everywhere, two arrays `qr` and `qc` that hold the row and column of each queued cell, and the indices `head` and `tail` of the queue. The first part fills the queue with the spoiled fruits and counts the fresh ones.

```c id="lc994-core"
/* g[r][c]: 0 empty, 1 fresh, 2 spoiled. Every minute
   each spoiled fruit spoils the fresh fruits next to
   it (up, down, left, right). Returns the minutes
   until nothing is fresh, or -1 if some fruit
   never spoils. */
int spoil_time(int rows, int cols, int g[][MAXC])
{
    int dist[MAXR][MAXC], qr[MAXR * MAXC];
    int qc[MAXR * MAXC], head = 0, tail = 0;
    int r, c, d, nr, nc, fresh = 0, last = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = -1;
            if (g[r][c] == 2) {
                dist[r][c] = 0;
                qr[tail] = r;
                qc[tail++] = c;
            } else if (g[r][c] == 1)
                fresh++;
        }
```

The loop takes cells from the front of the queue and spreads the rot.

```c id="lc994-core-loop"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == 1
                && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                last = dist[nr][nc];
                fresh--;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return fresh > 0 ? -1 : last;
}
```


A neighbour is queued only if it lies inside the crate, holds a fresh fruit and has no distance yet. Its distance is the distance of the cell that reached it plus 1, and the same value is stored in `last`. Distances never decrease along the queue, so the final value of `last` is the largest one. A cell is marked by writing its distance at the moment it is pushed, which keeps any cell from entering the queue twice. The function returns -1 if `fresh` is still positive and `last` otherwise. A crate without fresh fruit never changes `last`, so it returns 0, the right answer.

<details><summary>Full program</summary>

```c title="spoil_time.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c]: 0 empty, 1 fresh, 2 spoiled. Every minute
   each spoiled fruit spoils the fresh fruits next to
   it (up, down, left, right). Returns the minutes
   until nothing is fresh, or -1 if some fruit
   never spoils. */
int spoil_time(int rows, int cols, int g[][MAXC])
{
    int dist[MAXR][MAXC], qr[MAXR * MAXC];
    int qc[MAXR * MAXC], head = 0, tail = 0;
    int r, c, d, nr, nc, fresh = 0, last = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = -1;
            if (g[r][c] == 2) {
                dist[r][c] = 0;
                qr[tail] = r;
                qc[tail++] = c;
            } else if (g[r][c] == 1)
                fresh++;
        }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == 1
                && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                last = dist[nr][nc];
                fresh--;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    return fresh > 0 ? -1 : last;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {2, 0, 0, 0, 1},
        {1, 1, 0, 1, 2},
        {1, 1, 0, 0, 1}
    };
    printf("first grid: %d minutes\n", spoil_time(3, 5, g));
    g[1][0] = 0;
    printf("second grid: %d minutes\n", spoil_time(3, 5, g));
    return 0;
}
```

</details>

```text id="lc994-out" output-of="spoil_time.c"
first grid: 3 minutes
second grid: -1 minutes
```

<SeeLink src="verify/see/spoil_time.c" output="lc994-out" label="Step through this in See" />

### Trace on our example {#lc994-trace}

The start of the trace shows 7 fresh fruits and the queue holding the two spoiled fruits, (0,0) and (1,4), both at distance 0. Cells are written as (row,column).

1. Popping (0,0) spoils its neighbour below, (1,0), with distance 1. The neighbour on the right is empty. Fresh fruits left: 6.
2. Popping (1,4) spoils (0,4), (2,4) and (1,3), all with distance 1. Fresh fruits left: 3.
3. Popping (1,0) finds the spoiled fruit above it, which already has distance 0, and spoils (2,0) and (1,1) with distance 2. Fresh fruits left: 1.
4. Popping (0,4), (2,4) and (1,3) finds only empty cells and the spoiled fruit at (1,4), so nothing new is queued.
5. Popping (2,0) spoils (2,1) with distance 3, and `last` becomes 3. Fresh fruits left: 0. Its other neighbour (1,0) is fresh but already has a distance, so it is skipped.
6. The last two pops, (1,1) and (2,1), only meet cells that are empty or already reached. The queue is empty and the answer is 3.

The distance grid at the end of the trace is the minute in which each fruit spoils, and a dot marks a cell that was empty or never reached. The two halves of the crate grow independently, which is why the right side finishes in minute 1 while the left side runs on until minute 3.

For the second crate the queue starts with 6 fresh fruits. The fruit at (0,0) has no fresh neighbour any more, and the spoiled fruit at (1,4) reaches its three neighbours. After that the queue empties with 3 fresh fruits still unreached, so the function returns -1.

<details><summary>Trace of the run</summary>

```text id="lc994-trace" output-of="spoil_time_trace.c"
start: fresh = 7, queue [(0,0) (1,4)]
pop (0,0), dist 0
  down  (1,0): fresh, dist 1, last = 1, fresh left 6, queue [(1,4) (1,0)]
  right (0,1): empty
pop (1,4), dist 0
  up    (0,4): fresh, dist 1, last = 1, fresh left 5, queue [(1,0) (0,4)]
  down  (2,4): fresh, dist 1, last = 1, fresh left 4, queue [(1,0) (0,4) (2,4)]
  left  (1,3): fresh, dist 1, last = 1, fresh left 3, queue [(1,0) (0,4) (2,4) (1,3)]
pop (1,0), dist 1
  up    (0,0): spoiled from the start
  down  (2,0): fresh, dist 2, last = 2, fresh left 2, queue [(0,4) (2,4) (1,3) (2,0)]
  right (1,1): fresh, dist 2, last = 2, fresh left 1, queue [(0,4) (2,4) (1,3) (2,0) (1,1)]
pop (0,4), dist 1
  down  (1,4): spoiled from the start
  left  (0,3): empty
pop (2,4), dist 1
  up    (1,4): spoiled from the start
  left  (2,3): empty
pop (1,3), dist 1
  up    (0,3): empty
  down  (2,3): empty
  left  (1,2): empty
  right (1,4): spoiled from the start
pop (2,0), dist 2
  up    (1,0): fresh but already reached
  right (2,1): fresh, dist 3, last = 3, fresh left 0, queue [(1,1) (2,1)]
pop (1,1), dist 2
  up    (0,1): empty
  down  (2,1): fresh but already reached
  left  (1,0): fresh but already reached
  right (1,2): empty
pop (2,1), dist 3
  up    (1,1): fresh but already reached
  left  (2,0): fresh but already reached
  right (2,2): empty
queue empty: fresh left 0, answer 3
dist grid (. = never reached):
 0 . . . 1
 1 2 . 1 0
 2 3 . . 1
--- second grid, cell (1,0) emptied
start: fresh = 6, queue [(0,0) (1,4)]
pop (0,0), dist 0
  down  (1,0): empty
  right (0,1): empty
pop (1,4), dist 0
  up    (0,4): fresh, dist 1, last = 1, fresh left 5, queue [(0,4)]
  down  (2,4): fresh, dist 1, last = 1, fresh left 4, queue [(0,4) (2,4)]
  left  (1,3): fresh, dist 1, last = 1, fresh left 3, queue [(0,4) (2,4) (1,3)]
pop (0,4), dist 1
  down  (1,4): spoiled from the start
  left  (0,3): empty
pop (2,4), dist 1
  up    (1,4): spoiled from the start
  left  (2,3): empty
pop (1,3), dist 1
  up    (0,3): empty
  down  (2,3): empty
  left  (1,2): empty
  right (1,4): spoiled from the start
queue empty: fresh left 3, answer -1
dist grid (. = never reached):
 0 . . . 1
 . . . 1 0
 . . . . 1
```

</details>

### Cost and edge cases {#lc994-cost}

**Time.** The first loop looks at each of the $rc$ cells once. In the BFS every cell is queued at most once, because it is marked when it is pushed, and popped at most once. Each pop makes 4 neighbour checks. The total is about $rc + 4rc$ steps, which is $\Theta(rc)$. For a crate of 100 by 100 cells that is about 50000 steps, against 200 million for the brute force.

**Space.** The distance grid and the two queue arrays each hold at most $rc$ entries, so the extra space is $\Theta(rc)$.

**Edge cases.**

- A crate with no fresh fruit gives 0, whether it is empty or full of spoiled fruit.
- A crate with fresh fruit and no spoiled fruit gives -1, because nothing can start the spread.
- A single fresh fruit gives -1 and a single spoiled fruit gives 0.
- A fruit behind an empty cell with no other way round gives -1.
- A line `2 1 1 1 1 1` needs 5 minutes, one per fruit. A line `2 1 1 1 2` needs 2 minutes, not 4, because both ends work at the same time.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force plays every minute over the whole grid. But a fruit spoils at the distance of its nearest spoiled fruit, and BFS computes distances. So I put all spoiled fruits into the queue first at distance 0, run one BFS, keep the largest distance, and compare the number of fresh fruits reached with the number I counted at the start."
>
> **Usual follow-ups.** What if there is no fresh fruit? The answer is 0. How would you print the crate after $k$ minutes? Stop the BFS when a distance exceeds $k$, or read it from the distance grid. What if some fruit needs 2 minutes to spoil? The steps then have different costs and Dijkstra's algorithm is needed. What if rot also spreads diagonally? Use 8 directions. Why not DFS? DFS does not visit cells in order of distance, so a fruit could receive a longer time first. Why not one BFS per spoiled fruit? That costs more and the minimum per cell would still have to be taken.
>
> **Classic mistakes.** Starting from one spoiled fruit only. Returning the last distance without checking the fresh count. Answering `last + 1` by counting the final empty round. Marking a cell when it is popped, which lets it be queued several times. Updating the grid in place within a minute, so the spread runs ahead. Answering -1 when there is no fresh fruit.

<Quiz id="q1" />

<Quiz id="q2" />

## How far is the nearest zero? {#lc542}

Practise it on LeetCode: 542. 01 Matrix.

A grid has $r$ rows and $c$ columns, and every cell holds 0 or 1. The grid contains at least one 0. For every cell we want the fewest steps (up, down, left or right) from that cell to a cell holding a 0. A cell that holds a 0 has the answer 0. The output is a grid of the same size.

Our example has 4 rows and 5 columns and three zeros:

```text
1 1 1 0 1
1 1 1 1 1
0 1 1 1 1
1 1 0 1 1
```

The cell at row 0, column 2 is 1 step from the zero beside it. The cell at row 1, column 1 is 2 steps from the zero at row 2, column 0 (down, then left) and 3 steps from the zero at row 0, column 3, so its answer is 2. The cell at row 2, column 4 is the farthest one, 3 steps from a zero. When two zeros are equally near, the tie does not matter, because only the smallest distance counts.

### Brute force {#lc542-brute}

A grid without walls has a simple distance: the fewest steps between two cells is the difference of the rows plus the difference of the columns, taken as positive numbers. The brute force therefore looks, for each cell, at every zero in the grid and keeps the smallest such sum. With $rc$ cells, each scanning up to $rc$ cells, the cost is $\Theta((rc)^2)$. A grid of 100 by 100 cells has 10000 cells and the method makes about 100 million steps.

This method is correct only because nothing blocks the way. If some cells were walls, the sum of differences could be shorter than any real path, and only a search along the actual cells would give the right answer.

<details><summary>Brute force program</summary>

```c title="nearest_zero_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

/* Brute force: there are no walls, so the fewest steps
   between two cells is |row difference| + |column
   difference|. For every cell look at EVERY 0 cell
   and keep the smallest such sum; -1 if there is no 0.
   rows x cols cells, each scanning rows x cols cells. */
void nearest_zero_brute(int rows, int cols, int g[][MAXC],
                        int dist[][MAXC])
{
    int r, c, i, j, d;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = -1;
            for (i = 0; i < rows; i++)
                for (j = 0; j < cols; j++)
                    if (g[i][j] == 0) {
                        d = (r > i ? r - i : i - r)
                            + (c > j ? c - j : j - c);
                        if (dist[r][c] < 0 || d < dist[r][c])
                            dist[r][c] = d;
                    }
        }
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 1, 0, 1},
        {1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1},
        {1, 1, 0, 1, 1}
    };
    int dist[MAXR][MAXC], r, c;
    nearest_zero_brute(4, 5, g, dist);
    for (r = 0; r < 4; r++) {
        for (c = 0; c < 5; c++)
            printf(c ? " %d" : "%d", dist[r][c]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="nearest_zero_brute.c"
2 2 1 0 1
1 2 2 1 2
0 1 1 2 3
1 1 0 1 2
```

</details>

### The key observation {#lc542-idea}

The answer of a cell is its distance to the nearest zero, and BFS produces distances. A BFS that starts with all the zeros in the queue at distance 0 reaches every cell first through its nearest zero. So one BFS from every zero fills the whole answer grid: a cell receives the distance of the cell that reached it plus 1 at the moment it is pushed.

This is the fruit problem again with three differences. The sources are the zeros. Every cell is a target, so there is no fresh-fruit test and every cell with distance -1 is new. And the answer is the whole distance grid, where the fruit problem needed only the largest distance. The invariant from the first problem still holds: the queue holds distances $d$ and $d+1$ in that order, so a cell is first touched from a cell at the smallest possible distance, and the value written is final. The distance grid doubles as the visited mark, because -1 means the cell has not been reached yet.

A tempting alternative is to run a BFS from each cell until it meets a zero. That is again a quadratic amount of work, and the single BFS from all the zeros avoids it.

### The solution in C {#lc542-code}

The function writes the answer straight into `dist`. It sets every cell to -1, and each zero gets distance 0 and goes into the queue.

```c id="lc542-core"
/* g[r][c] is 0 or 1. Writes into dist[r][c] the fewest
   steps (up, down, left, right) from (r, c) to a cell
   that holds a 0; a 0 cell gets 0. One BFS that starts
   from every 0 at once. If the grid has no 0 at all,
   every cell keeps -1. */
void nearest_zero(int rows, int cols, int g[][MAXC],
                  int dist[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = -1;
            if (g[r][c] == 0) {
                dist[r][c] = 0;
                qr[tail] = r;
                qc[tail++] = c;
            }
        }
```

The loop is the same as in the fruit problem, without the fresh test.

```c id="lc542-core-loop"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}
```


A neighbour inside the grid with distance -1 has not been reached. It gets the distance of the cell being processed plus 1 and joins the queue. A neighbour that already has a distance is skipped, since its value came from a cell that was at least as near. If the grid has no zero at all, nothing enters the queue and every cell keeps -1. The problem promises a zero, so this case does not arise in the original statement, but the function stays safe.

<details><summary>Full program</summary>

```c title="nearest_zero.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is 0 or 1. Writes into dist[r][c] the fewest
   steps (up, down, left, right) from (r, c) to a cell
   that holds a 0; a 0 cell gets 0. One BFS that starts
   from every 0 at once. If the grid has no 0 at all,
   every cell keeps -1. */
void nearest_zero(int rows, int cols, int g[][MAXC],
                  int dist[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = -1;
            if (g[r][c] == 0) {
                dist[r][c] = 0;
                qr[tail] = r;
                qc[tail++] = c;
            }
        }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && dist[nr][nc] < 0) {
                dist[nr][nc] = dist[r][c] + 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 1, 0, 1},
        {1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1},
        {1, 1, 0, 1, 1}
    };
    int dist[MAXR][MAXC], r, c;
    nearest_zero(4, 5, g, dist);
    for (r = 0; r < 4; r++) {
        for (c = 0; c < 5; c++)
            printf(c ? " %d" : "%d", dist[r][c]);
        printf("\n");
    }
    return 0;
}
```

</details>

```text id="lc542-out" output-of="nearest_zero.c"
2 2 1 0 1
1 2 2 1 2
0 1 1 2 3
1 1 0 1 2
```

<SeeLink src="verify/see/nearest_zero.c" output="lc542-out" label="Step through this in See" />

### Trace on our example {#lc542-trace}

The trace starts with 3 zeros in the queue: (0,3), (2,0) and (3,2). Every pop is numbered. The cells fall into rings by distance.

1. Pops 1 to 3 are the three zeros. Each one has three neighbours inside the grid, all new, so 9 cells receive distance 1.
2. Pops 4 to 12 take those 9 cells. They produce 7 cells with distance 2: (2,3), (1,2), (1,4), (0,1), (0,0), (1,1) and (3,4). Many of the other neighbours are reported as already having a distance, which is how the visited mark keeps each cell from being queued twice.
3. Pops 13 to 19 take the cells with distance 2. Only one of them, (2,3), finds a new neighbour, (2,4), which gets distance 3.
4. Pop 20 takes (2,4). It has no new neighbour, the queue is empty, and the distance grid is complete.

Cells (1,2) and (2,3) can be reached at distance 2 from two different zeros. The trace gives each of them the first value written, and that value is the smaller of the two possibilities by the invariant of the queue. The final grid equals the one printed by the program and by the brute force.

<details><summary>Trace of the run</summary>

```text id="lc542-trace" output-of="nearest_zero_trace.c"
start: 3 zeros, queue [(0,3) (2,0) (3,2)]
pop 1: (0,3), dist 0
  down  (1,3): new, dist 1, queue [(2,0) (3,2) (1,3)]
  left  (0,2): new, dist 1, queue [(2,0) (3,2) (1,3) (0,2)]
  right (0,4): new, dist 1, queue [(2,0) (3,2) (1,3) (0,2) (0,4)]
pop 2: (2,0), dist 0
  up    (1,0): new, dist 1, queue [(3,2) (1,3) (0,2) (0,4) (1,0)]
  down  (3,0): new, dist 1, queue [(3,2) (1,3) (0,2) (0,4) (1,0) (3,0)]
  right (2,1): new, dist 1, queue [(3,2) (1,3) (0,2) (0,4) (1,0) (3,0) (2,1)]
pop 3: (3,2), dist 0
  up    (2,2): new, dist 1, queue [(1,3) (0,2) (0,4) (1,0) (3,0) (2,1) (2,2)]
  left  (3,1): new, dist 1, queue [(1,3) (0,2) (0,4) (1,0) (3,0) (2,1) (2,2) (3,1)]
  right (3,3): new, dist 1, queue [(1,3) (0,2) (0,4) (1,0) (3,0) (2,1) (2,2) (3,1) (3,3)]
pop 4: (1,3), dist 1
  up    (0,3): already has dist 0
  down  (2,3): new, dist 2, queue [(0,2) (0,4) (1,0) (3,0) (2,1) (2,2) (3,1) (3,3) (2,3)]
  left  (1,2): new, dist 2, queue [(0,2) (0,4) (1,0) (3,0) (2,1) (2,2) (3,1) (3,3) (2,3) (1,2)]
  right (1,4): new, dist 2, queue [(0,2) (0,4) (1,0) (3,0) (2,1) (2,2) (3,1) (3,3) (2,3) (1,2) (1,4)]
pop 5: (0,2), dist 1
  down  (1,2): already has dist 2
  left  (0,1): new, dist 2, queue [(0,4) (1,0) (3,0) (2,1) (2,2) (3,1) (3,3) (2,3) (1,2) (1,4) (0,1)]
  right (0,3): already has dist 0
pop 6: (0,4), dist 1
  down  (1,4): already has dist 2
  left  (0,3): already has dist 0
pop 7: (1,0), dist 1
  up    (0,0): new, dist 2, queue [(3,0) (2,1) (2,2) (3,1) (3,3) (2,3) (1,2) (1,4) (0,1) (0,0)]
  down  (2,0): already has dist 0
  right (1,1): new, dist 2, queue [(3,0) (2,1) (2,2) (3,1) (3,3) (2,3) (1,2) (1,4) (0,1) (0,0) (1,1)]
pop 8: (3,0), dist 1
  up    (2,0): already has dist 0
  right (3,1): already has dist 1
pop 9: (2,1), dist 1
  up    (1,1): already has dist 2
  down  (3,1): already has dist 1
  left  (2,0): already has dist 0
  right (2,2): already has dist 1
pop 10: (2,2), dist 1
  up    (1,2): already has dist 2
  down  (3,2): already has dist 0
  left  (2,1): already has dist 1
  right (2,3): already has dist 2
pop 11: (3,1), dist 1
  up    (2,1): already has dist 1
  left  (3,0): already has dist 1
  right (3,2): already has dist 0
pop 12: (3,3), dist 1
  up    (2,3): already has dist 2
  left  (3,2): already has dist 0
  right (3,4): new, dist 2, queue [(2,3) (1,2) (1,4) (0,1) (0,0) (1,1) (3,4)]
pop 13: (2,3), dist 2
  up    (1,3): already has dist 1
  down  (3,3): already has dist 1
  left  (2,2): already has dist 1
  right (2,4): new, dist 3, queue [(1,2) (1,4) (0,1) (0,0) (1,1) (3,4) (2,4)]
pop 14: (1,2), dist 2
  up    (0,2): already has dist 1
  down  (2,2): already has dist 1
  left  (1,1): already has dist 2
  right (1,3): already has dist 1
pop 15: (1,4), dist 2
  up    (0,4): already has dist 1
  down  (2,4): already has dist 3
  left  (1,3): already has dist 1
pop 16: (0,1), dist 2
  down  (1,1): already has dist 2
  left  (0,0): already has dist 2
  right (0,2): already has dist 1
pop 17: (0,0), dist 2
  down  (1,0): already has dist 1
  right (0,1): already has dist 2
pop 18: (1,1), dist 2
  up    (0,1): already has dist 2
  down  (2,1): already has dist 1
  left  (1,0): already has dist 1
  right (1,2): already has dist 2
pop 19: (3,4), dist 2
  up    (2,4): already has dist 3
  left  (3,3): already has dist 1
pop 20: (2,4), dist 3
  up    (1,4): already has dist 2
  down  (3,4): already has dist 2
  left  (2,3): already has dist 2
queue empty after 20 pops
dist grid:
2 2 1 0 1
1 2 2 1 2
0 1 1 2 3
1 1 0 1 2
```

</details>

### Cost and edge cases {#lc542-cost}

**Time.** The first loop visits the $rc$ cells once. Each cell is pushed at most once and popped once, and a pop makes 4 checks, so the time is $\Theta(rc)$. The 20 cells of our grid cause exactly 20 pops. For a grid of 100 by 100 cells the work is about 50000 steps, compared with 100 million for the brute force.

**Space.** The distance grid is the answer itself, and the two queue arrays hold at most $rc$ entries each, so the extra space is $\Theta(rc)$.

**Edge cases.**

- A grid that is a single 0 gives 0, and a single 1 with no zero anywhere keeps -1.
- A row `0 1 1 1 1` gives `0 1 2 3 4`, one more at each step.
- A grid of only zeros gives only zeros.
- A grid of only ones has no source, so the whole answer stays -1.
- A ring of ones around a single zero gives 1 on the four sides of the zero and 2 at the corners.

> [!NOTE] Interview corner
> **What to say aloud.** "The answer of a cell is its BFS distance to the nearest zero, so I push every zero first at distance 0 and run one BFS. Each cell is pushed once and receives its final distance when it is pushed. The time is proportional to the number of cells, and the distance grid is the answer."
>
> **Usual follow-ups.** Can it be done without a queue? Yes, with two sweeps of dynamic programming: the first goes from the top left to the bottom right and sets each cell to the smaller of the cell above plus 1 and the cell to the left plus 1, and the second goes back from the bottom right using the cells below and to the right. Can it be done in place? Write a large number, such as the sum of the grid sizes, into each 1 cell and lower it during the search. What if there is no zero? The statement promises one, and our function leaves -1 everywhere. What if some cells are walls? BFS stays the same and skips the walls, while the brute force with row and column differences becomes wrong. What if the question asks only for the largest distance? Keep the last distance written, as in the fruit problem. What about diagonal moves? Use 8 directions.
>
> **Classic mistakes.** Running a BFS from every cell holding a 1. Starting the queue from the ones instead of the zeros. Using 0 for "not reached yet" in the distance grid, which confuses it with the zero cells; -1 avoids that. Marking a cell when it is popped, which lets it be queued many times and may write a larger distance first. Using DFS, which finds some distance and not the smallest. Reading `dist[nr][nc]` before checking that the neighbour is inside the grid.

<Quiz id="q3" />

<Quiz id="q4" />

## Many sources, one queue {#many-sources}

Both problems ask for a distance in a grid where every step costs the same, and both start the queue with every source. The fruit problem keeps the largest distance and checks that no fresh fruit was left over. The nearest-zero problem keeps the whole distance grid. The correctness comes from the order of the queue, which holds distances $d$ and $d+1$ only, and from marking a cell when it is pushed, which keeps the work proportional to the number of cells. A brute force that rescans the grid for every minute or every cell costs the square of that number.

The next chapter continues with the same pattern: the distance from each room to its nearest door, and a shortest clear path in a grid where diagonal moves are allowed.

<Quiz id="q5" />
