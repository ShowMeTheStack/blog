---
title: "DP Grids 1: Counting Grid Paths and Grid Paths with Obstacles"
slug: "dp-grids-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counting the routes across a grid that allows only right and down moves, first on an open grid and then when some cells are blocked, using one row of numbers."
tags: [data-structures, algorithms, interview-problems, dp-grids, c]
series: "Data Structures and Algorithms"
series_order: 167
teaches: [lc62-unique-paths, lc63-unique-paths-ii]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns]
merged_from: []
---

The [dynamic programming patterns chapter](/dynamic-programming-patterns) asked four questions of every table: what a cell means, how it is computed from smaller cells, which cells are known at the start, and in which order the rest are filled. The [longest common subsequence](/dynamic-programming-patterns#lcs) and [edit distance](/dynamic-programming-patterns#edit-distance) tables had prefixes of strings as their rows and columns. In a grid problem the table is the grid itself, so cell (r, c) of the table answers a question about cell (r, c) of the input.

A cell is computed from the cell above it and the cell on its left. If the table is filled row by row, from left to right, both of them are ready when they are needed. Only the previous row is ever read, so one row of numbers is enough, the same saving as in [the one-row edit distance](/dynamic-programming-patterns#space): an entry that has not yet been overwritten still holds the value from the row above, and the entry to its left already holds the new value of the current row.

This chapter has two problems. The first counts the routes across an open grid, and the second counts them when some cells are blocked.

## How to recognise this pattern {#recognise}

A problem is probably a grid DP when several of these signs appear together.

- The question asks for a count of routes, or for the best total along a route, and a route is built from one small move at a time.
- The moves go only right or down, so a cell can be entered only from the cell above it or from the cell on its left.
- Each cell carries a count or a cost, and the answer for a cell depends on one or two neighbours.
- A plain recursion asks about the same cell again and again. A cell is reached by going down and then right, and also by going right and then down, so the recursion solves it twice.
- The grid holds a square or a rectangle that is built from smaller ones. Problems of that kind come later in this group.

The pattern does not fit when moves may also go up or to the left, because cells can then be visited more than once and the grid behaves like a general graph. It does not fit either when every route has to be listed rather than counted, because the list itself is exponentially long.

## Paths across a grid {#lc62}

Practise it on LeetCode: 62. Unique Paths.

A robot stands on the top-left cell of a grid with `rows` rows and `cols` columns. It has to reach the bottom-right cell, and every move takes it one cell to the right or one cell down. The task is to count the different routes.

Take 3 rows and 4 columns. Every route has 3 moves to the right and 2 moves down, 5 moves in all. Two of the routes are RRRDD (right three times, then down twice) and DDRRR (down twice, then right three times). The grid has 10 routes altogether, and the aim is to find that number without listing them.

### Brute force {#lc62-brute}

The direct approach is a recursive function `paths_from(r, c)` for the number of routes from cell (r, c) to the goal. At the goal the answer is 1. A cell outside the grid gives 0. Every other cell adds the answers of the cell below it and the cell on its right.

This is correct, and it is slow because every call makes two more calls and never remembers an answer. Cell (1, 1) is reached by two different sequences of moves, so the whole computation below it is done twice, and cells further from the start are repeated more often still. The program in the box below counts the calls on square grids, and its output is printed after it.

| Grid | Routes | Calls |
|---|---|---|
| 4 by 4 | 20 | 99 |
| 8 by 8 | 3432 | 18875 |
| 12 by 12 | 705432 | 3997447 |
| 16 by 16 | 155117520 | 891925739 |

The grid with 16 rows and 16 columns has only 256 cells, yet the recursion makes almost 900 million calls. The number of calls grows about as fast as the number of routes, and the number of routes grows exponentially with the size of the grid.

<details><summary>Brute force program</summary>

```c title="grid_paths_brute.c"
#include <stdio.h>

static unsigned long calls;

/* paths from cell (r, c) to the bottom-right corner */
int paths_from(int r, int c, int rows, int cols)
{
    calls++;
    if (r == rows - 1 && c == cols - 1)
        return 1;
    if (r >= rows || c >= cols)
        return 0;
    return paths_from(r + 1, c, rows, cols)
         + paths_from(r, c + 1, rows, cols);
}

int grid_paths_brute(int rows, int cols)
{
    return paths_from(0, 0, rows, cols);
}

int main(void)
{
    int k, ways;
    int sz[] = {4, 8, 12, 16};

    for (k = 0; k < 4; k++) {
        calls = 0;
        ways = grid_paths_brute(sz[k], sz[k]);
        printf("%d x %d: %d paths, %lu calls\n", sz[k], sz[k], ways, calls);
    }
    return 0;
}
```

```text output-of="grid_paths_brute.c"
4 x 4: 20 paths, 99 calls
8 x 8: 3432 paths, 18875 calls
12 x 12: 705432 paths, 3997447 calls
16 x 16: 155117520 paths, 891925739 calls
```

</details>

### The key observation {#lc62-idea}

The number of routes into a cell depends only on the cell above it and the cell on its left, because the robot can arrive from nowhere else. So the routes into (r, c) are the routes into the cell above plus the routes into the cell on the left. In the top row and the left column there is only one neighbour, and exactly one route reaches each of those cells: a straight line of moves in one direction.

What an interviewer wants to hear is the table definition: let `ways[r][c]` be the number of routes from the start to cell (r, c). The first row and the first column are 1, and every other cell is `ways[r-1][c] + ways[r][c-1]`. The goal cell holds the answer. This fills 12 cells for the example grid instead of repeating work, and the recurrence reads only the row above and the current row, so the table can shrink to one row.

### The solution in C {#lc62-code}

The function keeps one array `row` of `cols` entries. After the loop for row r, entry `row[c]` holds the number of routes into cell (r, c). The first loop sets the top row to 1. In the double loop that follows, `row[c]` still holds the value for the cell above when it is read, and `row[c - 1]` has just been updated, so it holds the value for the cell on the left. The statement `row[c] += row[c - 1]` is therefore the recurrence itself.

Column 0 is skipped by starting the inner loop at 1. Its entries stay 1, which is correct because the left column has only the cell above as a neighbour and exactly one route reaches each of its cells. The answer is the last entry of the row after the last row has been processed.

```c title="grid_paths.c"
#include <stdio.h>

#define MAXC 20

/* paths top-left to bottom-right, right or down */
int grid_paths(int rows, int cols)
{
    int row[MAXC], r, c;

    /* top row: 1 way into each cell */
    for (c = 0; c < cols; c++)
        row[c] = 1;
    /* row[c] is above, row[c - 1] is left */
    for (r = 1; r < rows; r++)
        for (c = 1; c < cols; c++)
            row[c] += row[c - 1];
    return row[cols - 1];
}

int main(void)
{
    printf("grid_paths(3, 4) = %d\n", grid_paths(3, 4));
    printf("grid_paths(1, 5) = %d\n", grid_paths(1, 5));
    printf("grid_paths(7, 3) = %d\n", grid_paths(7, 3));
    printf("grid_paths(10, 10) = %d\n", grid_paths(10, 10));
    return 0;
}
```

```text id="lc62-out" output-of="grid_paths.c"
grid_paths(3, 4) = 10
grid_paths(1, 5) = 1
grid_paths(7, 3) = 28
grid_paths(10, 10) = 48620
```

<SeeLink src="verify/see/grid_paths.c" output="lc62-out" label="Step through this in See" />

### Trace on our example {#lc62-trace}

The trace shows the run for 3 rows and 4 columns. The array starts as `[1 1 1 1]`, the top row. Row 1 is processed from left to right. At c = 1 the entry above is 1 and the entry on the left is 1, so the cell becomes 2. At c = 2 the entry above is 1 and the left neighbour is now 2, so the cell becomes 3, and at c = 3 it becomes 1 + 3 = 4. After row 1 the array is `[1 2 3 4]`.

Row 2 starts from these values. The cell at c = 1 is 2 + 1 = 3, the cell at c = 2 is 3 + 3 = 6, and the last cell is 4 + 6 = 10. The answer 10 agrees with the count of 5 moves with 2 of them down, which is 10 ways to choose the two positions. The six lines of the trace are the six cells that are not in the top row or the left column.

<details><summary>Trace of the run</summary>

```text id="lc62-trace" output-of="grid_paths_trace.c"
top row: row = [1 1 1 1]
r=1 c=1: above=row[1]=1 left=row[0]=1 -> row[1]=2
r=1 c=2: above=row[2]=1 left=row[1]=2 -> row[2]=3
r=1 c=3: above=row[3]=1 left=row[2]=3 -> row[3]=4
r=2 c=1: above=row[1]=2 left=row[0]=1 -> row[1]=3
r=2 c=2: above=row[2]=3 left=row[1]=3 -> row[2]=6
r=2 c=3: above=row[3]=4 left=row[2]=6 -> row[3]=10
answer: 10
```

</details>

### Cost and edge cases {#lc62-cost}

The double loop performs one addition for each of the (rows - 1) times (cols - 1) inner cells, so the time is $O(\text{rows} \cdot \text{cols})$. For the 16 by 16 grid that is 225 additions, against almost 900 million calls for the recursion. The array has `cols` entries, so the space is $O(\text{cols})$. If the grid is much wider than it is tall, the caller can swap the two sizes, because the number of routes is the same.

The edge cases of this problem are small grids and large answers.

- With one row the double loop does not run at all, and the answer is 1. The program prints 1 for a grid with 1 row and 5 columns, and the same holds for one column.
- With one row and one column the robot is already at the goal, and the answer is 1.
- The answers are binomial coefficients. A grid with 10 rows and 10 columns has 48620 routes, and a grid with 7 rows and 3 columns has 28. An `int` holds up to 2147483647, which is enough for the largest grid the program accepts, 16 by 16, with 155117520 routes. A 17 by 17 grid has 601080390 routes, which still fits, but an 18 by 18 grid has 2333606220 routes, which overflows. Larger grids need `long long`, or an answer modulo a prime if the problem asks for one.

> [!NOTE] Interview corner
> **What to say aloud.** "The robot enters a cell only from above or from the left, so the routes into a cell are the sum of the routes into those two neighbours. The top row and the left column have one route each. I fill the table row by row, and since a row needs only the row above, I keep one array. That is $O(\text{rows} \cdot \text{cols})$ time and $O(\text{cols})$ space."
>
> **Follow-ups.** The answer is also the binomial coefficient $\binom{(r-1)+(c-1)}{r-1}$, computed in $O(\min(r, c))$ time by multiplying and dividing step by step, which is worth mentioning but is harder to get right than the table. If the problem asks for the answer modulo $10^9 + 7$, add the modulus after every addition. If some cells are blocked, the next problem handles it. If one actual route has to be printed, keep the full table and walk back from the goal into any neighbour that has a nonzero count.
>
> **Classic mistakes.** Starting the inner loop at 0 and reading `row[-1]`. Filling the table with 0 and forgetting the 1 in the top row, so that every answer is 0. Swapping the roles of rows and columns when sizing the array. Using `int` for grids that are large enough to overflow.

<Quiz id="q1" />
<Quiz id="q2" />

## Paths across a grid with blocked cells {#lc63}

Practise it on LeetCode: 63. Unique Paths II.

The grid and the moves are the same as before, but some cells are blocked. A cell is described by a number, 1 for a blocked cell and 0 for a free one, and the robot may never enter a blocked cell. The task is to count the routes. If the start cell or the goal cell is blocked, the answer is 0.

Our example has 3 rows and 4 columns, with the cells (0, 2) and (2, 1) blocked. In the picture below, `#` marks a blocked cell.

```text
. . # .
. . . .
. # . .
```

The open grid had 10 routes. With these two blocks only 4 remain, for instance RDRRD (right, down, right, right, down). The route RRRDD is lost because its second move enters (0, 2).

### Brute force {#lc63-brute}

The recursion is the same as before with two more rules: a call that lands on a blocked cell returns 0, and a call outside the grid returns 0. The blocks cut some branches, but the growth stays the same. On the example grid the recursion makes 25 calls. On a grid with 16 rows and 16 columns and only the cell (1, 1) blocked it still returns 74884320 routes after 431922063 calls. The program in the box prints these numbers. The call count is about half of the open-grid count, so the single block saves a constant fraction and leaves the exponential growth in place.

<details><summary>Brute force program</summary>

```c title="grid_blocked_brute.c"
#include <stdio.h>

#define MAXC 20

static unsigned long calls;

/* routes from cell (r, c) to the bottom-right corner,
   never entering a blocked cell */
int blocked_from(int r, int c, int rows, int cols,
                 int g[][MAXC])
{
    calls++;
    if (r >= rows || c >= cols)
        return 0;
    if (g[r][c] == 1)
        return 0;
    if (r == rows - 1 && c == cols - 1)
        return 1;
    return blocked_from(r + 1, c, rows, cols, g)
         + blocked_from(r, c + 1, rows, cols, g);
}

int grid_blocked_brute(int rows, int cols,
                       int g[][MAXC])
{
    return blocked_from(0, 0, rows, cols, g);
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {0, 0, 1, 0},
        {0, 0, 0, 0},
        {0, 1, 0, 0}
    };
    int big[MAXC][MAXC];
    int r, c, ways;

    calls = 0;
    ways = grid_blocked_brute(3, 4, g);
    printf("example 3 x 4: %d routes, %lu calls\n", ways, calls);
    for (r = 0; r < MAXC; r++)
        for (c = 0; c < MAXC; c++)
            big[r][c] = 0;
    big[1][1] = 1;
    calls = 0;
    ways = grid_blocked_brute(8, 8, big);
    printf("8 x 8, (1, 1) blocked: %d routes, %lu calls\n", ways, calls);
    calls = 0;
    ways = grid_blocked_brute(12, 12, big);
    printf("12 x 12, (1, 1) blocked: %d routes, %lu calls\n", ways, calls);
    calls = 0;
    ways = grid_blocked_brute(16, 16, big);
    printf("16 x 16, (1, 1) blocked: %d routes, %lu calls\n", ways, calls);
    return 0;
}
```

```text output-of="grid_blocked_brute.c"
example 3 x 4: 4 routes, 25 calls
8 x 8, (1, 1) blocked: 1584 routes, 8847 calls
12 x 12, (1, 1) blocked: 335920 routes, 1914747 calls
16 x 16, (1, 1) blocked: 74884320 routes, 431922063 calls
```

</details>

### The key observation {#lc63-idea}

A blocked cell has 0 routes into it. Every free cell is as before: the routes from above plus the routes from the left. What changes is the first row and the first column, which are no longer all 1. A block in the top row removes every route into the cells after it in that row, because each of those cells has only its left neighbour. A block in the left column does the same to the cells below it.

So the table is not pre-filled with 1s. The array starts as all 0 with `row[0] = 1`, which stands for the start cell, if it is free. The same loop then runs over every row, including the first. A blocked cell becomes 0. A free cell adds its left neighbour to the value it already holds, which is the cell above. Column 0 adds nothing, so a blocked cell in column 0 sets `row[0]` to 0, and it stays 0 for the rest of the column.

### The solution in C {#lc63-code}

The function differs from the first one in two places. The array starts at 0 with a single 1, and the double loop begins at row 0 and column 0 instead of at row 1 and column 1. The test `g[r][c] == 1` comes first, so a blocked cell is cleared whatever the neighbours say. A free cell in column 0 keeps its value, and a free cell elsewhere adds `row[c - 1]`.

The complete program below the function has the main function with the four runs whose output is printed after it. The second run is the grid without blocks, and it gives the answer of the first problem. The third run blocks the cell (1, 0) in the left column, and the fourth blocks the start.

```c id="lc63-core"
#define MAXC 20

/* routes top-left to bottom-right, right or down,
   never entering a blocked cell (g[r][c] == 1) */
int grid_blocked(int rows, int cols,
                 int g[][MAXC])
{
    int row[MAXC], r, c;

    for (c = 0; c < cols; c++)
        row[c] = 0;
    row[0] = 1;    /* the start cell, if free */
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 1)
                row[c] = 0;
            else if (c > 0)
                row[c] += row[c - 1];
        }
    return row[cols - 1];
}
```

<details><summary>Full program</summary>

```c title="grid_blocked.c"
#include <stdio.h>

#define MAXC 20

/* routes top-left to bottom-right, right or down,
   never entering a blocked cell (g[r][c] == 1) */
int grid_blocked(int rows, int cols,
                 int g[][MAXC])
{
    int row[MAXC], r, c;

    for (c = 0; c < cols; c++)
        row[c] = 0;
    row[0] = 1;    /* the start cell, if free */
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 1)
                row[c] = 0;
            else if (c > 0)
                row[c] += row[c - 1];
        }
    return row[cols - 1];
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {0, 0, 1, 0},
        {0, 0, 0, 0},
        {0, 1, 0, 0}
    };
    int h[MAXC][MAXC] = {
        {0, 0, 0, 0},
        {0, 0, 0, 0},
        {0, 0, 0, 0}
    };
    int k[MAXC][MAXC] = {
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {0, 0, 0, 0}
    };

    printf("example 3 x 4, 2 blocks: %d\n", grid_blocked(3, 4, g));
    printf("3 x 4, no blocks: %d\n", grid_blocked(3, 4, h));
    printf("3 x 4, cell (1, 0) blocked: %d\n", grid_blocked(3, 4, k));
    h[0][0] = 1;
    printf("3 x 4, start blocked: %d\n", grid_blocked(3, 4, h));
    return 0;
}
```

</details>

```text id="lc63-out" output-of="grid_blocked.c"
example 3 x 4, 2 blocks: 4
3 x 4, no blocks: 10
3 x 4, cell (1, 0) blocked: 6
3 x 4, start blocked: 0
```

<SeeLink src="verify/see/grid_blocked.c" output="lc63-out" label="Step through this in See" />

### Trace on our example {#lc63-trace}

The array starts as `[1 0 0 0]`. In row 0 the cell at c = 1 has 0 above and 1 on its left, so it becomes 1. The cell at c = 2 is blocked and becomes 0. The cell at c = 3 is free, but its left neighbour is 0 and the value above is 0, so it stays 0: the block cut the whole top edge. After row 0 the array is `[1 1 0 0]`.

In row 1 nothing is blocked. The cell at c = 1 is 1 + 1 = 2, the cell at c = 2 is 0 + 2 = 2, because the cell above it is the blocked one, and the cell at c = 3 is 0 + 2 = 2. After row 1 the array is `[1 2 2 2]`.

In row 2 the cell at c = 1 is blocked and becomes 0. The cell at c = 2 has 2 above and 0 on its left, so it is 2. The goal cell has 2 above and 2 on its left, so the answer is 4. Reading the final table row by row gives 1 1 0 0, then 1 2 2 2, then 1 0 2 4.

<details><summary>Trace of the run</summary>

```text id="lc63-trace" output-of="grid_blocked_trace.c"
start: row = [1 0 0 0]
r=0 c=0: free, left column -> row[0]=1
r=0 c=1: above=row[1]=0 left=row[0]=1 -> row[1]=1
r=0 c=2: blocked -> row[2]=0
r=0 c=3: above=row[3]=0 left=row[2]=0 -> row[3]=0
row 0 done: row = [1 1 0 0]
r=1 c=0: free, left column -> row[0]=1
r=1 c=1: above=row[1]=1 left=row[0]=1 -> row[1]=2
r=1 c=2: above=row[2]=0 left=row[1]=2 -> row[2]=2
r=1 c=3: above=row[3]=0 left=row[2]=2 -> row[3]=2
row 1 done: row = [1 2 2 2]
r=2 c=0: free, left column -> row[0]=1
r=2 c=1: blocked -> row[1]=0
r=2 c=2: above=row[2]=2 left=row[1]=0 -> row[2]=2
r=2 c=3: above=row[3]=2 left=row[2]=2 -> row[3]=4
row 2 done: row = [1 0 2 4]
answer: 4
```

</details>

### Cost and edge cases {#lc63-cost}

The loop now visits all `rows` times `cols` cells and does one test and at most one addition in each, so the time is $O(\text{rows} \cdot \text{cols})$, 12 steps for the example and 256 for a 16 by 16 grid, against 431922063 calls for the recursion. The extra space is $O(\text{cols})$ for the array. The grid itself is the input and is not counted. If the interviewer allows the input to be changed, the table can be written into the grid and no extra space is needed.

Edge cases that matter here:

- No blocks at all gives the open-grid answer, 10 for 3 rows and 4 columns.
- A blocked start gives 0 without a special case, because the loop sets `row[0]` to 0 in its first step. A blocked goal gives 0 for the same reason on its last step.
- A single blocked cell in the left column, the cell (1, 0) in the third run, leaves 6 routes. `row[0]` becomes 0 at that cell and stays 0 below it.
- A grid with one row and one block anywhere has no route, since the only path passes through every cell.
- A start that is walled in, with both (0, 1) and (1, 0) blocked, gives 0.
- The answer never exceeds the open-grid count, so an `int` is large enough for grids up to 16 by 16.

> [!NOTE] Interview corner
> **What to say aloud.** "A blocked cell has no routes into it, and every free cell is the sum of the cell above and the cell on the left. I start the array as zeros with a 1 for the start, and I run the same loop over the top row, so a block in the top row or the left column removes everything after it by itself. It is $O(\text{rows} \cdot \text{cols})$ time and $O(\text{cols})$ space."
>
> **Follow-ups.** What if the start or the goal is blocked? Both give 0 with no extra code. What if the counts are huge? Add the modulus after every addition. What if one route has to be printed? Keep the full table and walk back from the goal. What if every cell has a cost and the cheapest route is wanted? The recurrence keeps its shape with a minimum in place of the sum, and that is the next problem group.
>
> **Classic mistakes.** Filling the top row and the left column with 1 before the loop, as in the open grid, so that a block in them does not zero the cells after it. Treating 1 as free and 0 as blocked, when the statement says the opposite. Forgetting that the start cell itself can be blocked. Reading `row[c - 1]` at c = 0.

<Quiz id="q3" />
<Quiz id="q4" />

## What the two tables have in common {#common}

Both problems fill a table in which a cell is the sum of the cell above and the cell on its left, and both keep one row. The open grid starts with a row of 1s and skips column 0. The blocked grid starts with zeros and a single 1, and lets a block reset a cell to 0. The cost drops from an exponential number of calls to one step per cell. The same two neighbours reappear when each cell holds a cost and the sum is replaced by a minimum.

<Quiz id="q5" />
