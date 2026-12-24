---
title: "Shortest Steps by BFS 3: Nearest Exit from a Maze and Board Game with Jumps"
slug: "shortest-steps-by-bfs-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two breadth-first searches that go beyond a plain grid: finding the nearest exit of a maze, where the target is a whole set of cells, and finding the fewest turns in a board game with ladders and snakes, where the vertices are squares. Both run in time proportional to the size of the board."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 121
teaches: [lc1926-nearest-exit-from-entrance-in-maze, lc909-snakes-and-ladders]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-2]
merged_from: []
---

Breadth-first search takes vertices out of a queue in rings: first the start, then everything one step away, then everything two steps away, and so on. When every step costs the same, the ring in which a vertex is taken out is its fewest-steps distance. The [breadth-first search section](/graph-traversal#bfs) of the graph traversal chapter explains [why this gives shortest paths](/graph-traversal#bfs-shortest), and the same chapter shows how a [grid becomes a graph](/graph-traversal#grids) whose vertices are cells and how [many sources](/graph-traversal#multi-source) can all start in the queue. The earlier chapters of this pattern, [the first](/shortest-steps-by-bfs-problems-1) and [the second](/shortest-steps-by-bfs-problems-2), used these ideas on rotting oranges, distances to the nearest zero or gate, and paths with diagonal moves.

Two new twists appear here. In the first problem the target is a whole set of cells (any open cell on the border of a maze), so the search stops at the first target it takes out of the queue. In the second problem the vertices are the squares of a board game and an edge is one turn, so the graph never appears as a grid at all. BFS needs only an answer to two questions: what is a vertex, and who are its neighbours?

## The nearest exit of a maze {#lc1926}

Practise it on LeetCode: 1926. Nearest Exit from Entrance in Maze.

A maze is a grid of cells, each open or a wall. A step moves up, down, left or right onto an open cell. The entrance is an open cell on the border of the grid, and an exit is any other open cell on the border. The entrance itself does not count as an exit. Report the fewest steps from the entrance to an exit, or -1 when no exit can be reached.

Our maze has 5 rows and 6 columns. In the picture `#` is a wall, `.` is an open cell and `E` is the entrance. A cell is written `(row,column)`, counting from 0 at the top left, so the entrance is `(4,3)`.

```text
# # . # # #
# . . . . #
. . # . # #
# . # . . .
# # # E # #
```

The open border cells other than the entrance are `(0,2)`, `(2,0)` and `(3,5)`. From the entrance, `(3,3)` is 1 step away, `(2,3)` and `(3,4)` are 2 steps away, and `(3,5)` is 3 steps away. The exit `(0,2)` is 5 steps away and `(2,0)` is 7 steps away, so the answer is 3. In a second query we put a wall on `(3,5)`. The nearest exit is then `(0,2)`, and the answer is 5.

The entrance sits on the border, yet it is not an exit. Keep this in mind: it is the classic trap of this problem, because a program that treats every open border cell as an exit answers 0 for every maze.

### Brute force {#lc1926-brute}

The direct approach computes the distance from the entrance to every open cell and then looks at the exits. To compute the distances, sweep over the whole maze again and again. In each sweep every open cell takes the value 1 plus the smallest value among its open neighbours, and the entrance holds 0. When a sweep changes nothing, every cell holds its true distance, and a final pass keeps the smallest value among the border cells other than the entrance.

A sweep checks four neighbours of each of the $R \cdot C$ cells. A winding corridor can improve only one cell per sweep, because a new value moves one cell further each time, so up to $R \cdot C$ sweeps are needed. The cost is $O((R \cdot C)^2)$. Our maze has 30 cells, which is small. A maze of 100 rows and 100 columns has 10000 cells, so it may need 10000 sweeps of 40000 neighbour checks each, which is 400 million checks. The program is correct for every maze, and the next sections show why most of that work is wasted.

<details><summary>Brute force program</summary>

```c title="nearest_exit_brute.c"
/* nearest_exit_brute.c: brute force. Sweep the whole maze again and again: every open cell takes 1 + the smallest
   value among its 4 open neighbours, until a sweep changes nothing (then every cell holds its true distance from the
   entrance). Then look at every border cell other than the entrance and keep the smallest distance.
   A sweep costs 4 R C and a winding corridor can improve one cell per sweep: up to R C sweeps, O((R C)^2). */
#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define INF 9999

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

int nearest_exit_brute(int rows, int cols, int g[][MAXC],
                       int sr, int sc)
{
    int dist[MAXR][MAXC], r, c, d, nr, nc, changed, best = INF;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            dist[r][c] = INF;
    dist[sr][sc] = 0;
    do {
        changed = 0;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++) {
                if (g[r][c] == 1)
                    continue;
                for (d = 0; d < 4; d++) {
                    nr = r + dr[d];
                    nc = c + dc[d];
                    if (nr >= 0 && nr < rows && nc >= 0 && nc < cols
                        && g[nr][nc] == 0
                        && dist[nr][nc] + 1 < dist[r][c]) {
                        dist[r][c] = dist[nr][nc] + 1;
                        changed = 1;
                    }
                }
            }
    } while (changed);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 0 && !(r == sr && c == sc)
                && (r == 0 || r == rows - 1 || c == 0 || c == cols - 1)
                && dist[r][c] < best)
                best = dist[r][c];
    return best == INF ? -1 : best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 1, 1, 1},
        {1, 0, 0, 0, 0, 1},
        {0, 0, 1, 0, 1, 1},
        {1, 0, 1, 0, 0, 0},
        {1, 1, 1, 0, 1, 1}
    };
    printf("brute force, entrance (4,3): %d steps\n",
           nearest_exit_brute(5, 6, g, 4, 3));
    g[3][5] = 1;
    printf("brute force, (3,5) walled: %d steps\n",
           nearest_exit_brute(5, 6, g, 4, 3));
    return 0;
}
```

```text output-of="nearest_exit_brute.c"
brute force, entrance (4,3): 3 steps
brute force, (3,5) walled: 5 steps
```

</details>

### The key observation {#lc1926-idea}

Run BFS from the entrance. The queue hands out cells in order of distance: the entrance, then the cells one step away, then those two steps away. The first cell taken out of the queue that lies on the border, and is not the entrance, is therefore the nearest exit. Its distance is the answer, and the function can return at that moment without computing any other distance. If the queue becomes empty before such a cell appears, no exit can be reached and the answer is -1.

Two details complete the idea. A cell is on the border when its row is the first or the last one, or its column is the first or the last one, which is four comparisons. A cell is not the entrance when its distance is greater than 0, because the entrance is the only cell at distance 0.

### The solution in C {#lc1926-code}

The distance table `dist` holds -1 for a cell the search has not reached and the number of steps otherwise, so it also serves as the visited mark. The queue is a pair of arrays holding the row and the column of each waiting cell. The first block prepares the table and the queue; it assumes the direction tables `dr` and `dc`, which hold the four moves, from the full program below.

```c id="lc1926-core"
/* g[r][c] is 0 (open) or 1 (wall). The entrance (sr, sc)
   is an open cell on the border. An exit is any OTHER open
   cell on the border. Returns the fewest steps (up, down,
   left, right) from the entrance to an exit, or -1 if no
   exit can be reached. dist doubles as the visited mark. */
int nearest_exit(int rows, int cols, int g[][MAXC],
                 int sr, int sc)
{
    int dist[MAXR][MAXC];
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            dist[r][c] = -1;
    dist[sr][sc] = 0;
    qr[tail] = sr;
    qc[tail++] = sc;
```

The loop takes a cell from the front of the queue. The test for an exit comes first: a positive distance excludes the entrance, and the four comparisons detect the border. Then each of the four neighbours is examined. A neighbour is queued only when it lies inside the maze, is open and has not been reached, and its distance is set at the moment it is queued. Setting it then, not when the cell is taken out, keeps every cell in the queue at most once.

```c id="lc1926-loop"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (dist[r][c] > 0
            && (r == 0 || r == rows - 1
                || c == 0 || c == cols - 1))
            return dist[r][c];  /* an exit */
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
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

```c title="nearest_exit.c"
/* nearest_exit.c: fewest steps from the entrance of a maze to the nearest exit, an open cell on the border of the maze
   other than the entrance itself. BFS from the entrance, 4 directions. */
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* g[r][c] is 0 (open) or 1 (wall). The entrance (sr, sc)
   is an open cell on the border. An exit is any OTHER open
   cell on the border. Returns the fewest steps (up, down,
   left, right) from the entrance to an exit, or -1 if no
   exit can be reached. dist doubles as the visited mark. */
int nearest_exit(int rows, int cols, int g[][MAXC],
                 int sr, int sc)
{
    int dist[MAXR][MAXC];
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            dist[r][c] = -1;
    dist[sr][sc] = 0;
    qr[tail] = sr;
    qc[tail++] = sc;
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        if (dist[r][c] > 0
            && (r == 0 || r == rows - 1
                || c == 0 || c == cols - 1))
            return dist[r][c];  /* an exit */
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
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
        {1, 1, 0, 1, 1, 1},
        {1, 0, 0, 0, 0, 1},
        {0, 0, 1, 0, 1, 1},
        {1, 0, 1, 0, 0, 0},
        {1, 1, 1, 0, 1, 1}
    };
    printf("entrance (4,3): nearest exit in %d steps\n",
           nearest_exit(5, 6, g, 4, 3));
    g[3][5] = 1;
    printf("with (3,5) walled: %d steps\n",
           nearest_exit(5, 6, g, 4, 3));
    return 0;
}
```

</details>

```text id="lc1926-out" output-of="nearest_exit.c"
entrance (4,3): nearest exit in 3 steps
with (3,5) walled: 5 steps
```

<SeeLink src="verify/see/nearest_exit.c" output="lc1926-out" label="Step through this in See" />

### Trace on our example {#lc1926-trace}

Here is the first query step by step, using the trace in the box below. The start is the entrance `(4,3)` with distance 0, and the queue holds only that cell.

In step 1 the entrance is taken out. Its distance is 0, so it is not an exit, even though it lies on the border. Its only open neighbour is `(3,3)`, which receives distance 1. In step 2, `(3,3)` is taken out and gives distance 2 to `(2,3)` and `(3,4)`. In step 3, `(2,3)` gives distance 3 to `(1,3)`. In step 4, `(3,4)` is taken out and gives distance 3 to `(3,5)`. In step 5, `(1,3)` is taken out and queues `(1,2)` and `(1,4)` at distance 4. In step 6, the cell `(3,5)` is taken out. It has distance 3 and lies on the right border, so the function returns 3. The cells `(1,2)` and `(1,4)` are still waiting, and the exit `(0,2)` is never reached.

For the second query, the steps up to 3 are the same. In step 4 the cell `(3,4)` has no new neighbour, because `(3,5)` is now a wall. Step 5 takes `(1,3)` and queues `(1,2)` and `(1,4)`. In step 6, `(1,2)` is taken out at distance 4 and queues `(0,2)` and `(1,1)` at distance 5. Step 7 takes `(1,4)`, which has no new neighbour. In step 8 the cell `(0,2)` is taken out, it lies on the top border, and the function returns 5. The cell `(2,0)` at distance 7 is never looked at.

<details><summary>Trace of the run</summary>

```text id="lc1926-trace" output-of="nearest_exit_trace.c"
== our maze, entrance (4,3)
start: the entrance (4,3) has dist 0; queue now [(4,3)]
step 1: take (4,3), dist 0: the entrance itself, not an exit: (3,3) gets 1; queue now [(3,3)]
step 2: take (3,3), dist 1: (2,3) gets 2 (3,4) gets 2; queue now [(2,3) (3,4)]
step 3: take (2,3), dist 2: (1,3) gets 3; queue now [(3,4) (1,3)]
step 4: take (3,4), dist 2: (3,5) gets 3; queue now [(1,3) (3,5)]
step 5: take (1,3), dist 3: (1,2) gets 4 (1,4) gets 4; queue now [(3,5) (1,2) (1,4)]
step 6: take (3,5), dist 3: on the border, an exit: return 3
nearest exit in 3 steps
== with (3,5) walled
start: the entrance (4,3) has dist 0; queue now [(4,3)]
step 1: take (4,3), dist 0: the entrance itself, not an exit: (3,3) gets 1; queue now [(3,3)]
step 2: take (3,3), dist 1: (2,3) gets 2 (3,4) gets 2; queue now [(2,3) (3,4)]
step 3: take (2,3), dist 2: (1,3) gets 3; queue now [(3,4) (1,3)]
step 4: take (3,4), dist 2:; queue now [(1,3)]
step 5: take (1,3), dist 3: (1,2) gets 4 (1,4) gets 4; queue now [(1,2) (1,4)]
step 6: take (1,2), dist 4: (0,2) gets 5 (1,1) gets 5; queue now [(1,4) (0,2) (1,1)]
step 7: take (1,4), dist 4:; queue now [(0,2) (1,1)]
step 8: take (0,2), dist 5: on the border, an exit: return 5
nearest exit in 5 steps
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc1926-cost}

**Time.** Setting up the table costs $R \cdot C$ steps. Every cell is queued at most once, because its distance is set when it is queued and a cell with a distance is never queued again. Every queued cell is taken out once, and each is examined with four neighbour checks. The loop therefore does at most $4 \cdot R \cdot C$ checks, and the total is $\Theta(R \cdot C)$. For our maze that is at most 120 checks, and the first query needs far fewer because it stops at the first exit. The early return saves work but does not change the bound. **Space.** The table and the two queue arrays each hold $R \cdot C$ entries, so the space is $\Theta(R \cdot C)$.

Edge cases that the tests covered:

- A maze of one cell: the entrance is the only border cell, there is no other exit, and the answer is -1.
- A maze of one row: every open cell is on the border, so an open neighbour of the entrance is already an exit and the answer is 1 when there is one.
- An entrance walled in by its neighbours, or a corner entrance cut off from the rest: the queue empties and the answer is -1.
- A maze of 2 rows and 2 columns with all cells open: every cell is on the border and the answer is 1.
- An open maze with the entrance in the middle of the left side: the cell above it is on the border, so the answer is 1.

> [!NOTE] Interview corner
> **What to say aloud.** "I run BFS from the entrance with a distance table that also marks visited cells. The first cell I take out of the queue that is on the border and is not the entrance is the nearest exit, so I return its distance at once, or -1 if the queue empties. The time is linear in the number of cells."
>
> **Usual follow-ups.**
> - Test the exit when a cell is pushed instead of when it is taken out. This is also correct and returns one ring earlier with the same answer; say which one you chose.
> - Exits given as a list of cells instead of the border: the same BFS with a membership test in place of the border test.
> - Several entrances: put them all in the queue at distance 0, as in the multi-source problems of the earlier chapters.
> - Why not DFS? Depth-first search finds some exit, which may be far from the nearest one.
>
> **Classic mistakes.** Counting the entrance as an exit, which makes the answer 0 for every maze. Forgetting one of the four border comparisons, which misses exits on that side. Testing the border before the distance, so that the entrance is accepted. Marking a cell when it is taken out instead of when it is pushed, which queues cells many times. Reading `g[nr][nc]` before checking that `nr` and `nc` are inside the maze.

<Quiz id="q2" />

## A board game with jumps {#lc909}

Practise it on LeetCode: 909. Snakes and Ladders.

A board has $n \cdot n$ squares, numbered from 1 in a snake: the bottom row from left to right, the row above it from right to left, and so on up to the top row. Some squares carry a jump. Landing on one moves you at once to another square, up for a ladder and down for a snake. The first and the last square carry no jump. You start on square 1. In each turn you choose a number from 1 to 6, move forward that many squares, and then, if you landed on a jump, take it. A jump is taken once, so a jump that leads to another jump square does not continue. Report the fewest turns needed to stand on the last square, or -1 when that is impossible.

Our board has $n = 4$, so 16 squares. The numbers sit like this, with the top row first:

```text
16 15 14 13
 9 10 11 12
 8  7  6  5
 1  2  3  4
```

Square 2 is a ladder to 9, and squares 13 and 15 are snakes to 5 and 6. The answer is 3: move 1 to square 2 and climb to 9, move 1 to square 10, then move 6 to square 16. Moving 6 every time does worse. It leads from 1 to 7 and then to 13, which is a snake down to 5. In the second query every square from 10 to 15 is a snake back to square 1. The last square can be reached only from squares 10 to 15, and each of them throws you back, so the answer is -1.

The jumps arrive as a table `board[r][c]` with row 0 at the top. An entry is -1 for a plain square, and otherwise it is the square the jump leads to.

### Brute force {#lc909-brute}

The direct approach first numbers the board by walking it in snake order, which gives a table from square number to row and column. From it, a table `dest[s]` records where a turn that lands on square $s$ really ends: on $s$ itself, or on the end of its jump. Then it relaxes. The table `turns` holds 0 for square 1 and "unknown" for every other square. In each round, every square with a known value offers that value plus 1 to the destinations of the six squares ahead of it. It stops when a round changes nothing.

With $N = n \cdot n$ squares, a round costs $6N$ steps, and up to $N$ rounds may be needed, so the cost is $O(N^2)$. For a board with 100 squares that is at most 100 rounds of 600 steps. The program works for any board.

<details><summary>Brute force program</summary>

```c title="board_game_brute.c"
/* board_game_brute.c: brute force. First NUMBER the board by walking it the way the squares snake (fill the bottom
   row left to right, the next row right to left, ...) into a table num[r][c], and from it a table dest[s] = where a
   turn that lands on s really ends. Then relax: keep a table turns[s]; again and again, for every square with a known
   number of turns, every step 1..6 offers turns[s] + 1 to its destination; stop when a round changes nothing.
   A round costs 6 n^2 and up to n^2 rounds can be needed: O(n^4), that is O(N^2) for N = n^2 squares. */
#include <stdio.h>

#define MAXN 10
#define MAXC 10     /* columns of the board array, the same as MAXN */
#define INF 9999

int board_game_brute(int n, int board[][MAXC])
{
    int num[MAXN][MAXC], dest[MAXN * MAXN + 1], turns[MAXN * MAXN + 1];
    int r, c, s, k, t, last = n * n, changed, left_to_right = 1;
    s = 1;
    for (r = n - 1; r >= 0; r--) {             /* snake numbering */
        for (c = 0; c < n; c++) {
            if (left_to_right)
                num[r][c] = s++;
            else
                num[r][n - 1 - c] = s++;
        }
        left_to_right = !left_to_right;
    }
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++)
            dest[num[r][c]] = board[r][c] == -1 ? num[r][c] : board[r][c];
    for (s = 1; s <= last; s++)
        turns[s] = INF;
    turns[1] = 0;
    do {
        changed = 0;
        for (s = 1; s <= last; s++) {
            if (turns[s] == INF)
                continue;
            for (k = 1; k <= 6 && s + k <= last; k++) {
                t = dest[s + k];
                if (turns[s] + 1 < turns[t]) {
                    turns[t] = turns[s] + 1;
                    changed = 1;
                }
            }
        }
    } while (changed);
    return turns[last] == INF ? -1 : turns[last];
}

int main(void)
{
    int c;
    int board[MAXN][MAXC] = {
        {-1,  6, -1,  5},
        {-1, -1, -1, -1},
        {-1, -1, -1, -1},
        {-1,  9, -1, -1}
    };
    printf("brute force: %d\n", board_game_brute(4, board));
    for (c = 1; c < 4; c++)
        board[0][c] = board[1][c] = 1;
    printf("brute force, snakes on 10 to 15: %d\n",
           board_game_brute(4, board));
    return 0;
}
```

```text output-of="board_game_brute.c"
brute force: 3
brute force, snakes on 10 to 15: -1
```

</details>

### The key observation {#lc909-idea}

Treat the board as a graph. Every square is a vertex, and from square $s$ there is an edge to the place where each of the six possible moves really ends, after its jump has been taken. Every edge costs one turn, so BFS from square 1 gives the fewest turns. The table `turns` doubles as the visited mark. The vertex we mark is the square where the turn ends, which is the end of the jump when there is one. You never stand on a jump square after a turn, and two different jump squares can lead to the same place, so marking the landing square keeps every state in the queue once. The search stops when the last square is taken out of the queue.

The only fiddly part is turning a square number into a row and a column. Rows count from the bottom, and every second row runs from right to left. The helper `square_to_cell` in the full program does this. For square 13 on our board, `from_bottom` is 3, the row is $4 - 1 - 3 = 0$, the plain column $(13 - 1) \bmod 4$ is 0, and because 3 is odd the column is mirrored to $4 - 1 - 0 = 3$. The entry `board[0][3]` is 5, which is the snake from 13 to 5.

<Quiz id="q3" />

### The solution in C {#lc909-code}

The table `turns` holds -1 for a square not yet reached. The first block sets it up and puts square 1 in the queue. The function `square_to_cell` is defined in the full program.

```c id="lc909-core"
/* board[r][c] is -1 for a plain square, or the square a
   jump takes you to when you land there (the first and the
   last square carry no jump). From square 1, each turn you
   move 1 to 6 squares forward (your choice), then take the
   jump of the square you land on, if it has one, once.
   Returns the fewest turns to stand on square n*n, or -1. */
int board_game(int n, int board[][MAXC])
{
    int turns[MAXN * MAXN + 1];
    int queue[MAXN * MAXN + 1];
    int head = 0, tail = 0, last = n * n;
    int s, t, k, r, c;
    for (s = 1; s <= last; s++)
        turns[s] = -1;
    turns[1] = 0;
    queue[tail++] = 1;
```

The loop takes a square out of the queue and returns when it is the last square. Otherwise it tries each move from one to six squares, but never past the last square. The landing square `t` is converted to a cell, and when that cell carries a jump, `t` is replaced by the end of the jump. Only then is `turns[t]` tested, and the square is queued if it is new.

```c id="lc909-loop"
    while (head < tail) {
        s = queue[head++];
        if (s == last)
            return turns[s];
        for (k = 1; k <= 6 && s + k <= last; k++) {
            t = s + k;
            square_to_cell(n, t, &r, &c);
            if (board[r][c] != -1)
                t = board[r][c];    /* the jump */
            if (turns[t] == -1) {
                turns[t] = turns[s] + 1;
                queue[tail++] = t;
            }
        }
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="board_game.c"
/* board_game.c: fewest turns to the last square of a board game with jumps (ladders up, snakes down), when you may
   choose any step from 1 to 6 each turn. BFS over the squares: every square is a vertex, every turn is an edge. */
#include <stdio.h>

#define MAXN 10
#define MAXC 10     /* columns of the board array, the same as MAXN */

/* square s (1 .. n*n) lies in row *r (0 = the TOP row) and
   column *c. The squares snake up from the bottom left:
   the bottom row left to right, the row above it right to
   left, and so on. */
static void square_to_cell(int n, int s,
                           int *r, int *c)
{
    int from_bottom = (s - 1) / n;
    *r = n - 1 - from_bottom;
    *c = (s - 1) % n;
    if (from_bottom % 2 == 1)
        *c = n - 1 - *c;
}

/* board[r][c] is -1 for a plain square, or the square a
   jump takes you to when you land there (the first and the
   last square carry no jump). From square 1, each turn you
   move 1 to 6 squares forward (your choice), then take the
   jump of the square you land on, if it has one, once.
   Returns the fewest turns to stand on square n*n, or -1. */
int board_game(int n, int board[][MAXC])
{
    int turns[MAXN * MAXN + 1];
    int queue[MAXN * MAXN + 1];
    int head = 0, tail = 0, last = n * n;
    int s, t, k, r, c;
    for (s = 1; s <= last; s++)
        turns[s] = -1;
    turns[1] = 0;
    queue[tail++] = 1;
    while (head < tail) {
        s = queue[head++];
        if (s == last)
            return turns[s];
        for (k = 1; k <= 6 && s + k <= last; k++) {
            t = s + k;
            square_to_cell(n, t, &r, &c);
            if (board[r][c] != -1)
                t = board[r][c];    /* the jump */
            if (turns[t] == -1) {
                turns[t] = turns[s] + 1;
                queue[tail++] = t;
            }
        }
    }
    return -1;
}

int main(void)
{
    /* 4 x 4: squares 1..4 in the bottom row, 16 top left.
       Jumps: 2 -> 9 (ladder), 13 -> 5 and 15 -> 6 (snakes). */
    int c;
    int board[MAXN][MAXC] = {
        {-1,  6, -1,  5},
        {-1, -1, -1, -1},
        {-1, -1, -1, -1},
        {-1,  9, -1, -1}
    };
    printf("fewest turns to square 16: %d\n", board_game(4, board));
    /* now every square from 10 to 15 is a snake back to 1 */
    for (c = 1; c < 4; c++)
        board[0][c] = board[1][c] = 1;
    printf("with snakes on 10 to 15: %d\n", board_game(4, board));
    return 0;
}
```

</details>

```text id="lc909-out" output-of="board_game.c"
fewest turns to square 16: 3
with snakes on 10 to 15: -1
```

<SeeLink src="verify/see/board_game.c" output="lc909-out" label="Step through this in See" />

### Trace on our example {#lc909-trace}

In the first query, the start is square 1 with 0 turns.

Step 1 takes square 1. The six moves reach squares 2 to 7. Square 2 is a ladder, so its move ends on 9, and the new squares are 9, 3, 4, 5, 6 and 7. That gives six squares at 1 turn.

Step 2 takes square 9. Its moves reach 10, 11, 12, 13, 14 and 15. The squares 10, 11, 12 and 14 are new at 2 turns. Square 13 is a snake to 5 and square 15 is a snake to 6, and both are already reached, so nothing is queued for them. Step 3 takes square 3, and its only new square is 8. Steps 4 to 7 take squares 4, 5, 6 and 7, and every move of theirs ends on a square that is already reached.

Step 8 takes square 10, which has 2 turns. Its sixth move reaches square 16 at 3 turns. Steps 9 to 12 take squares 11, 12, 14 and 8, and nothing new appears. In step 13 square 16 is taken out and the function returns 3. Following the squares back gives the game 1, 9, 10, 16.

In the second query every square from 10 to 15 jumps back to square 1, which is already reached. Square 9 offers nothing, squares 3 to 7 add only square 8, and square 8 adds nothing. The queue empties after step 8 and the function returns -1. Only eight squares were ever queued.

<details><summary>Trace of the run</summary>

```text id="lc909-trace" output-of="board_game_trace.c"
== our board
start: square 1, 0 turns; queue now [1]
step 1: take square 1 (0 turns): 2->9(new) 3(new) 4(new) 5(new) 6(new) 7(new); queue now [9 3 4 5 6 7]
step 2: take square 9 (1 turns): 10(new) 11(new) 12(new) 13->5(seen) 14(new) 15->6(seen); queue now [3 4 5 6 7 10 11 12 14]
step 3: take square 3 (1 turns): 4(seen) 5(seen) 6(seen) 7(seen) 8(new) 9(seen); queue now [4 5 6 7 10 11 12 14 8]
step 4: take square 4 (1 turns): 5(seen) 6(seen) 7(seen) 8(seen) 9(seen) 10(seen); queue now [5 6 7 10 11 12 14 8]
step 5: take square 5 (1 turns): 6(seen) 7(seen) 8(seen) 9(seen) 10(seen) 11(seen); queue now [6 7 10 11 12 14 8]
step 6: take square 6 (1 turns): 7(seen) 8(seen) 9(seen) 10(seen) 11(seen) 12(seen); queue now [7 10 11 12 14 8]
step 7: take square 7 (1 turns): 8(seen) 9(seen) 10(seen) 11(seen) 12(seen) 13->5(seen); queue now [10 11 12 14 8]
step 8: take square 10 (2 turns): 11(seen) 12(seen) 13->5(seen) 14(seen) 15->6(seen) 16(new); queue now [11 12 14 8 16]
step 9: take square 11 (2 turns): 12(seen) 13->5(seen) 14(seen) 15->6(seen) 16(seen); queue now [12 14 8 16]
step 10: take square 12 (2 turns): 13->5(seen) 14(seen) 15->6(seen) 16(seen); queue now [14 8 16]
step 11: take square 14 (2 turns): 15->6(seen) 16(seen); queue now [8 16]
step 12: take square 8 (2 turns): 9(seen) 10(seen) 11(seen) 12(seen) 13->5(seen) 14(seen); queue now [16]
step 13: take square 16 (3 turns): the last square, return 3
the squares stood on: 1 9 10 16
fewest turns to square 16: 3
== with snakes on 10 to 15
start: square 1, 0 turns; queue now [1]
step 1: take square 1 (0 turns): 2->9(new) 3(new) 4(new) 5(new) 6(new) 7(new); queue now [9 3 4 5 6 7]
step 2: take square 9 (1 turns): 10->1(seen) 11->1(seen) 12->1(seen) 13->1(seen) 14->1(seen) 15->1(seen); queue now [3 4 5 6 7]
step 3: take square 3 (1 turns): 4(seen) 5(seen) 6(seen) 7(seen) 8(new) 9(seen); queue now [4 5 6 7 8]
step 4: take square 4 (1 turns): 5(seen) 6(seen) 7(seen) 8(seen) 9(seen) 10->1(seen); queue now [5 6 7 8]
step 5: take square 5 (1 turns): 6(seen) 7(seen) 8(seen) 9(seen) 10->1(seen) 11->1(seen); queue now [6 7 8]
step 6: take square 6 (1 turns): 7(seen) 8(seen) 9(seen) 10->1(seen) 11->1(seen) 12->1(seen); queue now [7 8]
step 7: take square 7 (1 turns): 8(seen) 9(seen) 10->1(seen) 11->1(seen) 12->1(seen) 13->1(seen); queue now [8]
step 8: take square 8 (2 turns): 9(seen) 10->1(seen) 11->1(seen) 12->1(seen) 13->1(seen) 14->1(seen); queue now []
queue empty, return -1
fewest turns to square 16: -1
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc909-cost}

**Time.** There are $N = n \cdot n$ squares. Each is queued at most once, because `turns` is set when it is queued, and each is taken out once and tries six moves, each with a constant-time conversion. That is at most $6N$ steps, so the time is $\Theta(N)$, which is $\Theta(n^2)$ in the side length. For our board, $6 \cdot 16 = 96$ steps at most. **Space.** The tables `turns` and `queue` hold $N$ entries each, so the space is $\Theta(N)$.

Edge cases that the tests covered:

- A 2 by 2 board without jumps: square 1 reaches square 4 in one move of 3, so the answer is 1.
- A ladder onto the last square, for example from square 2 to square 9 on a 3 by 3 board: the answer is 1.
- A 3 by 3 board without jumps: 1 to 7 and then to 9, so the answer is 2.
- Every square before the last is a snake back to 1: the queue empties and the answer is -1.
- Chains of jumps, such as 8 to 3 and 3 to 7 on a 3 by 3 board: a turn takes one jump only, so a move that lands on square 8 ends on square 3 and the jump from 3 is not followed.
- Never move past the last square. The guard `s + k <= last` keeps the index inside the table.

> [!NOTE] Interview corner
> **What to say aloud.** "The squares are the vertices and a turn is an edge to the square where the move ends after its jump. Every edge costs one turn, so I run BFS from square 1 with a turn count per square as the visited mark, and I stop when the last square is taken out. It is linear in the number of squares. I test the conversion from a square number to a row and a column first: rows count from the bottom and every second row is reversed."
>
> **Usual follow-ups.**
> - Why mark the square after the jump? You never stand on the jump square, and marking the landing square keeps each state once.
> - Print the best game: keep a parent table and walk it back from the last square; our trace does this and prints 1, 9, 10, 16.
> - Store the board as a one-dimensional list: no conversion is needed and the rest stays the same.
> - Why not dynamic programming over the squares in order? Snakes lead backwards, so there is no order in which to fill the table, and BFS handles this naturally.
>
> **Classic mistakes.** Forgetting to mirror the odd rows, or counting rows from the top. Ignoring the jump. Marking the jump square instead of the landing square. Taking a second jump in the same turn. Counting squares passed instead of turns. Moving past the last square.

<Quiz id="q5" />

## What to take from these two searches {#takeaways}

A breadth-first search stops at the first target it takes out of the queue, whatever the set of targets is. In the maze the targets were the open border cells other than the entrance, and the distance of the first one taken out was the answer. The board game showed that no grid is needed: a vertex is whatever state you need to remember, here a square, and a neighbour is whatever one move can reach, here the square after the jump. With both of these decided, the same queue and the same visited table solve the problem in time linear in the number of vertices.

Later chapters of this pattern use the same idea on states that are harder to name, such as the positions of a knight or the settings of a combination lock. Try the board game with one change as a last exercise: print the squares of the best game by keeping a parent table, then check that following it back from the last square gives a game with exactly as many turns as the program reports.
