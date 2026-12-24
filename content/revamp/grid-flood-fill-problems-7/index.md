---
title: "Grid Flood Fill, Round 2, 7: Longest Increasing Path in a Grid"
slug: "grid-flood-fill-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the longest path through a grid of numbers that moves up, down, left or right and always lands on a larger value. A depth-first search that stores the answer for every cell turns an exponential search into one pass over the grid."
tags: [data-structures, algorithms, interview-problems, grid-flood-fill, c]
series: "Data Structures and Algorithms"
series_order: 293
teaches: [lc329-longest-increasing-path-in-a-matrix]
mentions: [grid-bfs-multi-source]
prerequisites: [graph-traversal, grid-flood-fill-problems-6]
merged_from: []
---

A grid is a graph: each cell is a vertex, and its neighbours are the cells above, below, left and right. Flood fill is a [depth-first search](/graph-traversal) on that graph, with one call per cell and a mark that stops a cell from being visited twice. The earlier chapters used it to fill regions, count islands, find enclosed areas and, in the [previous chapter](/grid-flood-fill-problems-6), to pick the best cell to flip.

This last flood fill chapter has one hard problem. The question is no longer which cells a search reaches. It asks how long the longest chain of calls can be when every step must go to a larger number. The search stays the same, and one idea from [dynamic programming](/dynamic-programming) is added: compute each cell's answer once, write it in a table, and look it up afterwards.

## Longest climbing path in a grid {#lc329}

Practise it on LeetCode: 329. Longest Increasing Path in a Matrix.

A grid holds integers. From a cell you may step up, down, left or right, onto a cell whose value is strictly larger than the current one. A chain of such steps is a climbing path, and its length is the number of cells on it, so a single cell is a path of length 1. The task is to report the length of the longest climbing path anywhere in the grid, and 0 for an empty grid.

Our example has 3 rows and 3 columns:

```text
2 3 4
1 8 5
7 6 5
```

The answer is 6. The path starts at the 1 in the second row and visits 1, 2, 3, 4, 5, 8, which are the cells (1,0), (0,0), (0,1), (0,2), (1,2) and (1,1). Two details are worth checking by hand. The 5 at (1,2) cannot step onto the 5 at (2,2), because equal is not larger. The 7 at (2,0) is a dead end: its neighbours hold 1 and 6, both smaller. The 1 has three larger neighbours, 2, 7 and 8, and only the 2 leads to a long path.

### Brute force {#lc329-brute}

The direct method starts at every cell and tries every climbing path from it. A recursive function `walk(r, c)` looks at the four neighbours, calls itself on each larger one, adds 1 to the best result and returns it. A cell with no larger neighbour returns 1. The answer is the largest value `walk` returns over all start cells. The code is correct, and the program below prints 6 on our grid.

The cost comes from repetition. Whenever two different paths reach the same cell, the work that follows that cell is done again, from scratch. The running time follows the number of climbing paths, and that number can be far larger than the number of cells. On our 3 by 3 grid the brute force makes 34 calls to `walk`, while only 9 cells exist. Take a 6 by 6 grid in which the cell in row r and column c holds r + c. Every step to the right or down is then a climb, and there are 252 such paths from the top-left corner to the bottom-right corner alone. Over the whole grid the brute force makes 3382 calls. For $n \times n$ staircase grids the number of corner-to-corner paths is $\binom{2n-2}{n-1}$, which grows roughly like $4^n$, so a grid of 200 by 200 is out of reach.

<details><summary>Brute force program</summary>

```c title="longest_climb_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Brute force: walk EVERY climbing path from
   (r, c), with no memory of earlier results, and
   keep the longest. The same cell is walked again
   and again, once for every path that reaches it. */
static int walk(int rows, int cols, int g[][MAXC],
                int r, int c)
{
    int d, nr, nc, len, best = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] > g[r][c]) {
            len = 1 + walk(rows, cols, g, nr, nc);
            if (len > best)
                best = len;
        }
    }
    return best;
}

int longest_climb_brute(int rows, int cols, int g[][MAXC])
{
    int r, c, len, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            len = walk(rows, cols, g, r, c);
            if (len > best)
                best = len;
        }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {2, 3, 4},
        {1, 8, 5},
        {7, 6, 5}
    };
    printf("longest climb: %d cells\n", longest_climb_brute(3, 3, g));
    return 0;
}
```

```text output-of="longest_climb_brute.c"
longest climb: 6 cells
```

</details>

<Quiz id="q1" />

### The key observation {#lc329-idea}

Every step goes to a strictly larger number, so a path can never return to a cell it has left. Coming back would need a smaller value at some point, and the rule forbids that. The moves therefore form a graph with no cycles, and two consequences follow.

First, the longest climb that starts at a cell depends only on that cell. It equals 1 plus the longest climb from the best larger neighbour, or just 1 when no neighbour is larger. The answer for a cell does not depend on how the search arrived there, so it never changes and can be stored. Second, no visited array is needed. In an ordinary flood fill the mark prevents endless loops, and here no loop can occur.

The plan is to keep `memo[r][c]`, the number of cells on the longest climb starting at (r, c), with 0 meaning not computed yet. A cell's climb is at least 1, so 0 is free to serve as the marker. The first visit computes the value and stores it. Every later visit is a lookup that costs constant time. The answer to the whole problem is the largest `memo` value over all start cells, because the longest path starts somewhere.

The same fact explains why the method is correct. Take the cells in decreasing order of value. A cell with no larger neighbour has climb 1. For any other cell, the climb is decided by neighbours with larger values, and those were decided earlier. The recursion visits the cells in an order that respects this, so every stored value is right when it is used.

<Quiz id="q2" />

### The solution in C {#lc329-code}

The function `climb` is the recursive part. It returns at once if the answer is already stored. Otherwise it tries the four directions, using the arrays `dr` and `dc` for the row and column changes. The test `g[nr][nc] > g[r][c]` is preceded by the boundary checks, so the neighbour is only read when it exists. The best length starts at 1, which is the cell on its own, and improves to `1 + climb(...)` for each larger neighbour. The result is written to `memo[r][c]` before returning.

```c id="lc329-core"
/* memo[r][c]: cells on the longest climbing path
   that starts at (r, c); 0 means not computed yet.
   A climbing path moves up, down, left or right
   and every step lands on a larger value. */
static int climb(int rows, int cols, int g[][MAXC],
                 int memo[][MAXC], int r, int c)
{
    int d, nr, nc, len, best = 1;
    if (memo[r][c] > 0)
        return memo[r][c];
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] > g[r][c]) {
            len = 1 + climb(rows, cols, g, memo,
                            nr, nc);
            if (len > best)
                best = len;
        }
    }
    memo[r][c] = best;
    return best;
}
```

The driver clears the table, starts a climb from every cell and keeps the largest result. The order of the start cells does not matter, and the table is not cleared between starts, because stored answers stay valid.

```c id="lc329-core2"
/* The number of cells on the longest climbing path
   anywhere in the grid; 0 for an empty grid. */
int longest_climb(int rows, int cols, int g[][MAXC])
{
    int memo[MAXR][MAXC], r, c, len, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            memo[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            len = climb(rows, cols, g, memo, r, c);
            if (len > best)
                best = len;
        }
    return best;
}
```

The complete program with its `main` is in the box below, and its output on our grid is the 6 found by hand.

<details><summary>Full program</summary>

```c title="longest_climb.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* memo[r][c]: cells on the longest climbing path
   that starts at (r, c); 0 means not computed yet.
   A climbing path moves up, down, left or right
   and every step lands on a larger value. */
static int climb(int rows, int cols, int g[][MAXC],
                 int memo[][MAXC], int r, int c)
{
    int d, nr, nc, len, best = 1;
    if (memo[r][c] > 0)
        return memo[r][c];
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] > g[r][c]) {
            len = 1 + climb(rows, cols, g, memo,
                            nr, nc);
            if (len > best)
                best = len;
        }
    }
    memo[r][c] = best;
    return best;
}

/* The number of cells on the longest climbing path
   anywhere in the grid; 0 for an empty grid. */
int longest_climb(int rows, int cols, int g[][MAXC])
{
    int memo[MAXR][MAXC], r, c, len, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            memo[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            len = climb(rows, cols, g, memo, r, c);
            if (len > best)
                best = len;
        }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {2, 3, 4},
        {1, 8, 5},
        {7, 6, 5}
    };
    printf("longest climb: %d cells\n", longest_climb(3, 3, g));
    return 0;
}
```

</details>

```text id="lc329-out" output-of="longest_climb.c"
longest climb: 6 cells
```

<SeeLink src="verify/see/longest_climb.c" output="lc329-out" label="Step through this in See" />

### Trace on our example {#lc329-trace}

The trace prints one line per decision. The scan of (0,0) is the first start, and it fills five cells of the table. The call `climb(0,0)` sees that the value 1 below it is not larger, and steps right onto the 3. From the 3 it tries the 8 below first. The 8 has no larger neighbour, so `memo[1][1]` becomes 1, and the 3 records a candidate of 2. Then it tries the 4 on its right. The 4 steps down to the 5 at (1,2), and the 5 looks left at the 8. That call finds the stored answer and returns 1 immediately, so `memo[1][2]` becomes 2, `memo[0][2]` becomes 3, `memo[0][1]` becomes 4 and `memo[0][0]` becomes 5. The first scan thus ends with a best of 5.

The scans of (0,1) and (0,2) do no work. Each finds its value in the table, 4 and 3, and the best stays 5.

The scan of (1,0) holds the 1. Its upper neighbour is the 2 at (0,0), already stored as 5, so the candidate is 1 + 5 = 6 without walking the path again. This is where the table pays off. The 7 below it is a dead end with `memo[2][0]` equal to 1, and the 8 on its right is stored as 1, so both give a candidate of 2. The best becomes 6.

The remaining scans only fill the cells (2,1) and (2,2), with values 2 and 3, and look up the others. None of them beats 6. The final table is

```text
5 4 3
6 1 2
1 2 3
```

and the largest entry is 6. The run makes 20 calls to `climb`. Of these, 11 find a stored answer and 9 compute one, exactly one computation per cell. The brute force needed 34 calls on the same grid, and on the 6 by 6 staircase the table-based version computes 36 cells against 3382 calls.

<details><summary>Trace of the run</summary>

```text id="lc329-trace" output-of="longest_climb_trace.c"
--- scan (0,0), best so far 0
climb(0,0) value 2: compute
  up    (-1,0): outside
  down  (1,0) value 1 <= 2: no
  left  (0,-1): outside
  right (0,1) value 3 > 2: climb
  climb(0,1) value 3: compute
    up    (-1,1): outside
    down  (1,1) value 8 > 3: climb
    climb(1,1) value 8: compute
      up    (0,1) value 3 <= 8: no
      down  (2,1) value 6 <= 8: no
      left  (1,0) value 1 <= 8: no
      right (1,2) value 5 <= 8: no
    memo[1][1] = 1
    back at (0,1): 1 + 1 = 2, best becomes 2
    left  (0,0) value 2 <= 3: no
    right (0,2) value 4 > 3: climb
    climb(0,2) value 4: compute
      up    (-1,2): outside
      down  (1,2) value 5 > 4: climb
      climb(1,2) value 5: compute
        up    (0,2) value 4 <= 5: no
        down  (2,2) value 5 <= 5: no
        left  (1,1) value 8 > 5: climb
        climb(1,1) value 8: memo hit, 1
        back at (1,2): 1 + 1 = 2, best becomes 2
        right (1,3): outside
      memo[1][2] = 2
      back at (0,2): 1 + 2 = 3, best becomes 3
      left  (0,1) value 3 <= 4: no
      right (0,3): outside
    memo[0][2] = 3
    back at (0,1): 1 + 3 = 4, best becomes 4
  memo[0][1] = 4
  back at (0,0): 1 + 4 = 5, best becomes 5
memo[0][0] = 5
scan (0,0) gives 5, best now 5
--- scan (0,1), best so far 5
climb(0,1) value 3: memo hit, 4
scan (0,1) gives 4, best now 5
--- scan (0,2), best so far 5
climb(0,2) value 4: memo hit, 3
scan (0,2) gives 3, best now 5
--- scan (1,0), best so far 5
climb(1,0) value 1: compute
  up    (0,0) value 2 > 1: climb
  climb(0,0) value 2: memo hit, 5
  back at (1,0): 1 + 5 = 6, best becomes 6
  down  (2,0) value 7 > 1: climb
  climb(2,0) value 7: compute
    up    (1,0) value 1 <= 7: no
    down  (3,0): outside
    left  (2,-1): outside
    right (2,1) value 6 <= 7: no
  memo[2][0] = 1
  back at (1,0): 1 + 1 = 2, best stays 6
  left  (1,-1): outside
  right (1,1) value 8 > 1: climb
  climb(1,1) value 8: memo hit, 1
  back at (1,0): 1 + 1 = 2, best stays 6
memo[1][0] = 6
scan (1,0) gives 6, best now 6
--- scan (1,1), best so far 6
climb(1,1) value 8: memo hit, 1
scan (1,1) gives 1, best now 6
--- scan (1,2), best so far 6
climb(1,2) value 5: memo hit, 2
scan (1,2) gives 2, best now 6
--- scan (2,0), best so far 6
climb(2,0) value 7: memo hit, 1
scan (2,0) gives 1, best now 6
--- scan (2,1), best so far 6
climb(2,1) value 6: compute
  up    (1,1) value 8 > 6: climb
  climb(1,1) value 8: memo hit, 1
  back at (2,1): 1 + 1 = 2, best becomes 2
  down  (3,1): outside
  left  (2,0) value 7 > 6: climb
  climb(2,0) value 7: memo hit, 1
  back at (2,1): 1 + 1 = 2, best stays 2
  right (2,2) value 5 <= 6: no
memo[2][1] = 2
scan (2,1) gives 2, best now 6
--- scan (2,2), best so far 6
climb(2,2) value 5: compute
  up    (1,2) value 5 <= 5: no
  down  (3,2): outside
  left  (2,1) value 6 > 5: climb
  climb(2,1) value 6: memo hit, 2
  back at (2,2): 1 + 2 = 3, best becomes 3
  right (2,3): outside
memo[2][2] = 3
scan (2,2) gives 3, best now 6
memo grid:
 5 4 3
 6 1 2
 1 2 3
answer 6 cells
climb calls 20, of them 11 memo hits, 9 computed (one per cell)
brute force walk calls on the same grid: 34
6 x 6 staircase grid (g[r][c] = r + c): memo computes 36 cells, brute force walk calls 3382
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc329-cost}

**Time.** A cell is computed at most once, because the computation ends by writing its table entry and every later call returns at the first line. A computation looks at four neighbours, and each look is either a lookup or a call that is itself counted as a computation. The total number of calls is therefore at most 4 times the number of cells plus the calls from the driver, and the running time is $\Theta(rc)$ for a grid with r rows and c columns. On the staircase grid the work drops from 3382 calls to 36 cell computations.

**Space.** The table has one entry per cell. The recursion adds a stack as deep as the longest climbing path, because each call is waiting for a larger neighbour. That depth is at most $rc$, reached when one path passes through every cell. A single row holding 1 2 3 4 5 6 7 8 9 shows it: the scan from the left makes 9 calls, each waiting for the next one, so the recursion is 9 calls deep. A 200 by 200 grid could use up to 40000 frames, which is acceptable in C, but a very large grid might overflow the stack.

**Edge cases.** The checks below come from running the function against the brute force.

- An empty grid has no start cell, so the loops do nothing and the answer is 0.
- A single cell is a path of length 1.
- A grid in which all values are equal, such as a 2 by 2 grid of 4s, has no allowed step, and the answer is 1.
- A single row 9 8 7 6 5 climbs from right to left and gives 5.
- Negative values work, since only comparisons are made. The grid with rows -3 -2 and -1 0 gives 3.
- Very large values such as 1000000000 and -1000000000 cause no overflow, because the code never does arithmetic on the values.
- A 2 by 2 checkerboard with rows 1 2 and 2 1 gives 2: each 2 is next to both 1s, and no 2 can step onto the other 2.

> [!NOTE] Interview corner
> **What to say aloud.** "A step must go to a strictly larger value, so a path can never revisit a cell and the cells form a graph without cycles. The longest climb from a cell is 1 plus the maximum over its larger neighbours. I memoize that per cell, run it from every cell and take the maximum. Each cell is computed once, so time and space are proportional to the number of cells. No visited array is needed."
>
> **Usual follow-ups.**
> - Why is there no visited array? A revisit would need a smaller value somewhere on the way back, and the rule forbids it.
> - What if equal values could be stepped onto? Equal neighbours then form cycles and the recursion never ends. Merge each group of equal connected cells into one vertex first, then run the same method.
> - Can it be iterative? Yes. Repeatedly remove the cells that have no larger neighbour, layer by layer, in the style of a topological sort with a queue. The number of layers is the answer, and no recursion stack is used.
> - How do you print the path? Store for each cell which neighbour gave its best, then follow those links from the best start cell.
> - Diagonal moves? Use eight directions in `dr` and `dc`. The rest of the code stays the same.
>
> **Classic mistakes.** Writing `>=` instead of `>` makes the recursion loop forever on equal neighbours. Treating a stored 0 as a valid length mixes up "not computed" with an answer. Taking the maximum only from cell (0,0) misses paths that begin elsewhere. Counting steps instead of cells gives 5 where the answer is 6. Clearing the table between start cells throws away the saving and brings back the exponential time.

<Quiz id="q4" />

## What to carry away {#carry}

A search that always moves to a strictly larger value cannot loop, so its answers can be stored and reused. For the longest climbing path, `climb` computes the length for a cell from its larger neighbours, stores it in `memo`, and the driver takes the maximum over all cells. Each cell is computed once, which gives $\Theta(rc)$ time and space, compared with an exponential number of calls for the plain recursion.

The same recipe fits any question of the form "best chain" on a graph without cycles: define the answer for one vertex in terms of its successors, memoize it, and combine the answers over all start vertices. The next chapters move from depth-first search to breadth-first search, where the question becomes the fewest steps to reach a square.
