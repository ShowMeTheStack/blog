---
title: "DP Grids 2: Cheapest Grid Path and Best Path Down a Triangle"
slug: "dp-grids-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two dynamic programming problems on a table of costs: the cheapest route across a grid, and the smallest sum on a path down a triangle. Each is solved by filling one row of totals, and each is compared with the brute force it replaces."
tags: [data-structures, algorithms, interview-problems, dp-grids, c]
series: "Data Structures and Algorithms"
series_order: 168
teaches: [lc64-minimum-path-sum, lc120-triangle]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-grids-problems-1]
merged_from: []
---

The [previous grid chapter](/dp-grids-problems-1#lc62) counted routes: the number of ways to reach a cell is the number of ways to reach the cell above plus the number of ways to reach the cell on its left. The four questions of the [DP recipe](/dynamic-programming#state-design) (state, recurrence, base case, evaluation order) have the same answers here, with two changes. Each cell now carries a cost, and the plus between the two neighbours becomes a minimum. The [table patterns chapter](/dynamic-programming-patterns#lcs) showed how a cell of a two-dimensional table reads a few earlier cells; in this chapter a cell reads two of them.

The first problem is the cheapest route across a grid of costs. The second is the smallest sum on a path down a triangle of numbers, where the same idea works from the bottom row upwards.

## Cheapest route across a grid {#lc64}

Practise it on LeetCode: 64. Minimum Path Sum.

A grid has 3 rows and 4 columns, and every cell holds a cost. A robot starts in the top-left cell and must reach the bottom-right cell. Each move goes one cell to the right or one cell down, and the robot pays the cost of every cell it stands on, the first and the last included. The task is to find the smallest total it can pay. The costs are between 0 and 100, and the grid has at most 20 rows and 20 columns. Our example is

```text
1 3 1 8
1 5 1 1
4 2 1 1
```

The route right, right, down, down, right pays 1 + 3 + 1 + 1 + 1 + 1 = 8, and no route pays less. A greedy robot that always steps to the cheaper of its two neighbours goes down to 1, down to 4, and then right through 2, 1 and 1. It pays 1 + 1 + 4 + 2 + 1 + 1 = 10. The cheap first steps lead into a bottom row that is more expensive than the route through the top, so a rule that looks one step ahead cannot be trusted and every route has to be considered in some organised way.

### Brute force {#lc64-brute}

Let cost_from(r, c) be the cheapest cost of going from cell (r, c) to the bottom-right corner. At the corner it is the cost of that cell. A position outside the grid is given a huge cost so that the minimum never picks it. Everywhere else it is the cost of the cell plus the smaller of cost_from(r + 1, c) and cost_from(r, c + 1). The program below does exactly that and counts its calls.

Every call makes two more, so the recursion explores every route separately. The number of routes from corner to corner in a grid with r rows and c columns is the number of ways to choose which of the r + c - 2 moves go down, and it grows very quickly. The example makes 49 calls. On an 8 by 8 grid the count is 18875, on 12 by 12 it is 3997447, and on a 16 by 16 grid, which has only 256 cells, the function is called 891925739 times. The calls are the same ones as in the path counting problem of the previous chapter, because the recursion has the same shape. Only the plus became a minimum. Most of the work repeats: a cell in the middle is reached by a great many routes, and its cheapest cost to the corner is recomputed once for each of them.

<details><summary>Brute force program</summary>

```c title="min_path_brute.c"
#include <stdio.h>

#define MAXC 20
#define BIG 1000000000

static unsigned long calls;

/* cheapest cost from cell (r, c) to the corner */
int cost_from(int r, int c, int rows, int cols,
              int g[][MAXC])
{
    int down, right;

    calls++;
    if (r >= rows || c >= cols)
        return BIG;
    if (r == rows - 1 && c == cols - 1)
        return g[r][c];
    down = cost_from(r + 1, c, rows, cols, g);
    right = cost_from(r, c + 1, rows, cols, g);
    return g[r][c] + (down < right ? down : right);
}

int min_path_brute(int rows, int cols,
                   int g[][MAXC])
{
    return cost_from(0, 0, rows, cols, g);
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {1, 3, 1, 8},
        {1, 5, 1, 1},
        {4, 2, 1, 1}
    };
    int big[MAXC][MAXC];
    int r, c, best;

    calls = 0;
    best = min_path_brute(3, 4, g);
    printf("example 3 x 4: cheapest %d, %lu calls\n", best, calls);
    for (r = 0; r < MAXC; r++)
        for (c = 0; c < MAXC; c++)
            big[r][c] = (r * 7 + c * 3) % 10;
    calls = 0;
    best = min_path_brute(8, 8, big);
    printf("8 x 8: cheapest %d, %lu calls\n", best, calls);
    calls = 0;
    best = min_path_brute(12, 12, big);
    printf("12 x 12: cheapest %d, %lu calls\n", best, calls);
    calls = 0;
    best = min_path_brute(16, 16, big);
    printf("16 x 16: cheapest %d, %lu calls\n", best, calls);
    return 0;
}
```

```text output-of="min_path_brute.c"
example 3 x 4: cheapest 8, 49 calls
8 x 8: cheapest 21, 18875 calls
12 x 12: cheapest 33, 3997447 calls
16 x 16: cheapest 45, 891925739 calls
```

</details>

### The key observation {#lc64-idea}

Every route into a cell (r, c) arrives either from the cell above or from the cell on its left, and from nowhere else. Suppose total(r, c) is the cheapest cost of any route from the start to that cell, its own cost included. A cheapest route to (r, c) must pass through one of the two neighbours, and the part of it before that neighbour must itself be a cheapest route to the neighbour, since otherwise it could be replaced by a cheaper one. Therefore

$$\text{total}(r, c) = \min\bigl(\text{total}(r-1, c),\ \text{total}(r, c-1)\bigr) + \text{cost}(r, c).$$

The cells of the top row have only a left neighbour and the cells of the left column have only an upper neighbour, so their totals are running sums. The start has total equal to its own cost. We fill the table row by row, so when a cell is computed both of its neighbours are ready. A row reads only the row above it and the cell to its own left, so one row of numbers is enough: when we reach column c, the old row[c] is still the total of the cell above and the new row[c - 1] is already the total of the cell on the left.

The first step in the example shows the effect. Cell (1, 1) holds the cost 5, its upper neighbour has total 4 and its left neighbour has total 2, so its total is min(4, 2) + 5 = 7.

### The solution in C {#lc64-code}

The function keeps one array, row, of at most 20 totals. The next block is the whole function, and the lines below it are explained in order.

- `row[0] = g[0][0]` and the first loop fill the top row with running sums, each cell adding its own cost to the total on its left.
- The outer loop moves down one row at a time. `row[0] += g[r][0]` handles the left column: the old row[0] is the total above, and the cell has no left neighbour, so the cost is simply added.
- For the other columns, `m = row[c]` takes the total from above, and the `if` replaces it by the total from the left when that is smaller. Because the loop runs from left to right, row[c - 1] has already been overwritten with the new row, which is what we want, while row[c] has not been touched yet.
- `row[c] = m + g[r][c]` writes the new total over the old one, and the function returns the last entry of the last row.

The program runs three grids. The example gives 8, a 3 by 3 grid in which every cell costs 7 gives 35, and a grid with the single cell 9 gives 9. The 35 comes from the fact that every route across a 3 by 3 grid stands on 5 cells, and 5 times 7 is 35.

```c id="lc64-core"
#define MAXC 20

/* cheapest route top-left to bottom-right, moving
   right or down, paying the cost of every cell */
int min_path(int rows, int cols,
             int g[][MAXC])
{
    int row[MAXC], r, c, m;

    row[0] = g[0][0];
    for (c = 1; c < cols; c++)
        row[c] = row[c - 1] + g[0][c];
    for (r = 1; r < rows; r++) {
        row[0] += g[r][0];
        for (c = 1; c < cols; c++) {
            m = row[c];          /* above */
            if (row[c - 1] < m)
                m = row[c - 1];  /* left */
            row[c] = m + g[r][c];
        }
    }
    return row[cols - 1];
}
```

<details><summary>Full program</summary>

```c title="min_path.c"
#include <stdio.h>

#define MAXC 20

/* cheapest route top-left to bottom-right, moving
   right or down, paying the cost of every cell */
int min_path(int rows, int cols,
             int g[][MAXC])
{
    int row[MAXC], r, c, m;

    row[0] = g[0][0];
    for (c = 1; c < cols; c++)
        row[c] = row[c - 1] + g[0][c];
    for (r = 1; r < rows; r++) {
        row[0] += g[r][0];
        for (c = 1; c < cols; c++) {
            m = row[c];          /* above */
            if (row[c - 1] < m)
                m = row[c - 1];  /* left */
            row[c] = m + g[r][c];
        }
    }
    return row[cols - 1];
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {1, 3, 1, 8},
        {1, 5, 1, 1},
        {4, 2, 1, 1}
    };
    int h[MAXC][MAXC] = {
        {7, 7, 7},
        {7, 7, 7},
        {7, 7, 7}
    };
    int one[MAXC][MAXC] = {
        {9}
    };

    printf("example 3 x 4: %d\n", min_path(3, 4, g));
    printf("3 x 3, every cell 7: %d\n", min_path(3, 3, h));
    printf("1 x 1 [9]: %d\n", min_path(1, 1, one));
    return 0;
}
```

</details>

```text id="lc64-out" output-of="min_path.c"
example 3 x 4: 8
3 x 3, every cell 7: 35
1 x 1 [9]: 9
```

<SeeLink src="verify/see/min_path.c" output="lc64-out" label="Step through this in See" />

### Trace on our example {#lc64-trace}

We follow the example, whose costs are in the grid above. The trace prints one line per cell, and the row of totals after each row. In the top row the totals are running sums: 1, then 1 + 3 = 4, then 4 + 1 = 5, then 5 + 8 = 13. The row is [1 4 5 13].

In row 1 the first cell has only an upper neighbour, so its total is 1 + 1 = 2. For column 1 the totals above and to the left are 4 and 2, the minimum is 2, and 2 + 5 gives 7. For column 2 they are 5 and 7, the minimum is 5, and 5 + 1 gives 6. For column 3 the neighbours are 13 above and 6 on the left. The 13 is the total of the route that took the expensive 8 in the top row, and the table has already avoided it: 6 + 1 gives 7. The row is [2 7 6 7].

In row 2 the first cell has total 2 + 4 = 6. Column 1 has neighbours 7 and 6, so its total is 6 + 2 = 8. Column 2 has 6 above and 8 on the left, so it gets 6 + 1 = 7. The last cell has 7 above and 7 on the left, which means two different routes both cost 8, and its total is 7 + 1 = 8. The answer is the last entry, 8.

<details><summary>Trace of the run</summary>

```text id="lc64-trace" output-of="min_path_trace.c"
r=0 c=0: cost 1 -> row[0]=1
r=0 c=1: left=row[0]=1 + cost 3 -> row[1]=4
r=0 c=2: left=row[1]=4 + cost 1 -> row[2]=5
r=0 c=3: left=row[2]=5 + cost 8 -> row[3]=13
row 0 done: row = [1 4 5 13]
r=1 c=0: above=row[0]=1 + cost 1 -> row[0]=2
r=1 c=1: above=row[1]=4 left=row[0]=2 min=2 + cost 5 -> row[1]=7
r=1 c=2: above=row[2]=5 left=row[1]=7 min=5 + cost 1 -> row[2]=6
r=1 c=3: above=row[3]=13 left=row[2]=6 min=6 + cost 1 -> row[3]=7
row 1 done: row = [2 7 6 7]
r=2 c=0: above=row[0]=2 + cost 4 -> row[0]=6
r=2 c=1: above=row[1]=7 left=row[0]=6 min=6 + cost 2 -> row[1]=8
r=2 c=2: above=row[2]=6 left=row[1]=8 min=6 + cost 1 -> row[2]=7
r=2 c=3: above=row[3]=7 left=row[2]=7 min=7 + cost 1 -> row[3]=8
row 2 done: row = [6 8 7 8]
answer: 8
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc64-cost}

The loops visit each of the 12 cells of the example once, and each visit does one comparison and one addition. For a grid with r rows and c columns the time is proportional to $r \cdot c$. On the 16 by 16 grid of the brute force that is 256 steps, against 891925739 calls. The memory is one row, so the space is proportional to the number of columns c. If you also want to print the route, keep the whole table and walk back from the corner, each time to the neighbour with the smaller total.

Every route has exactly r + c - 1 cells, so with costs up to 100 and a 20 by 20 grid the total is at most 39 times 100, which is 3900. An int holds that with no risk of overflow.

Edge cases:

- A single cell: both loops are skipped and the answer is that cell's cost, 9 for the grid [9].
- A single row or a single column: there is only one route, and the answer is the sum of the cells, which the running sums compute.
- All costs equal: the answer is the common cost times the number of cells on a route, as the 3 by 3 grid of 7s shows.
- Zero costs and negative costs need no change, because every route has the same number of cells and the table does not depend on the sign.

> [!NOTE] Interview corner
> **What to say aloud.** Every route enters a cell from above or from the left, so the cheapest total into a cell is the cheaper of those two totals plus the cell's own cost. The first row and the first column are running sums. One row of totals is enough, which gives $O(r \cdot c)$ time and $O(c)$ space.
>
> **Usual follow-ups.**
> - Print the route: keep the full table and walk back from the corner to the neighbour with the smaller total.
> - The most expensive route: the same code with a maximum in place of the minimum.
> - Some cells blocked: give a blocked cell an infinite cost, as the previous chapter gave it zero ways.
> - Moves in all four directions: the evaluation order no longer exists, because cells depend on each other in cycles, and a shortest-path algorithm for graphs is needed instead.
>
> **Classic mistakes.**
> - Starting the top row with the plain costs instead of running sums.
> - Taking the minimum with 0 at the edges, which makes the edge cells too cheap.
> - Forgetting to add the cost of the start cell.
> - Overwriting row[c] before it has been read as the cell above.
> - Walking greedily and calling it dynamic programming.

<Quiz id="q2" />

## Best path down a triangle {#lc120}

Practise it on LeetCode: 120. Triangle.

A triangle of numbers has n rows, and row i, counting from 0, has i + 1 numbers. A path starts at the single number on top. From the number at position j of a row it may go to position j or to position j + 1 of the row below. The task is to find the smallest possible sum of the numbers on a path from the top to the bottom row. The numbers may be negative, and n is at most 20. Our example has 4 rows:

```text
      5
     7 3
    1 9 9
   4 2 8 8
```

The path 5, 7, 1, 2 has sum 15, and it is the smallest. The greedy path, which always goes to the smaller of the two numbers below, takes 5, 3, 9, 2 and sums to 19, because the small 3 leads to two large numbers.

### Brute force {#lc120-brute}

Let tri_from(i, j) be the smallest sum of a path from position j of row i down to the bottom row. On the bottom row it is the number itself. Elsewhere it is the number plus the smaller of tri_from(i + 1, j) and tri_from(i + 1, j + 1).

A triangle with n rows has 2 to the power n - 1 different paths, because each step down has two choices. The recursion makes one call for each node of that tree of choices, which is 2 to the power n minus 1 calls. The example needs 15 calls. For 10 rows there are 1023 calls, for 15 rows 32767, and for 20 rows 1048575. A triangle with 20 rows has only 210 numbers, so the same positions are reached by many paths and recomputed each time.

<details><summary>Brute force program</summary>

```c title="triangle_path_brute.c"
#include <stdio.h>

#define MAXR 20

static unsigned long calls;

/* cheapest path from t[i][j] down to the bottom row */
int tri_from(int i, int j, int n, int t[][MAXR])
{
    int a, b;

    calls++;
    if (i == n - 1)
        return t[i][j];
    a = tri_from(i + 1, j, n, t);
    b = tri_from(i + 1, j + 1, n, t);
    return t[i][j] + (a < b ? a : b);
}

int triangle_path_brute(int n, int t[][MAXR])
{
    return tri_from(0, 0, n, t);
}

int main(void)
{
    int t[MAXR][MAXR] = {
        {5},
        {7, 3},
        {1, 9, 9},
        {4, 2, 8, 8}
    };
    int big[MAXR][MAXR];
    int i, j, best;

    calls = 0;
    best = triangle_path_brute(4, t);
    printf("example, 4 rows: cheapest %d, %lu calls\n", best, calls);
    for (i = 0; i < MAXR; i++)
        for (j = 0; j < MAXR; j++)
            big[i][j] = (i * 5 + j * 3) % 10;
    calls = 0;
    best = triangle_path_brute(10, big);
    printf("10 rows: cheapest %d, %lu calls\n", best, calls);
    calls = 0;
    best = triangle_path_brute(15, big);
    printf("15 rows: cheapest %d, %lu calls\n", best, calls);
    calls = 0;
    best = triangle_path_brute(20, big);
    printf("20 rows: cheapest %d, %lu calls\n", best, calls);
    return 0;
}
```

```text output-of="triangle_path_brute.c"
example, 4 rows: cheapest 15, 15 calls
10 rows: cheapest 24, 1023 calls
15 rows: cheapest 35, 32767 calls
20 rows: cheapest 49, 1048575 calls
```

</details>

### The key observation {#lc120-idea}

The problem is easier when read from the bottom. The best sum starting from a bottom cell is the cell itself. For any other cell, the best sum starting from it is its own value plus the smaller of the best sums of the two cells directly below it. Going up one row at a time, every cell has exactly two cells below it, so there are no special cases at the edges. The array of best sums gets one entry shorter with each row, and the single entry left at the top is the answer.

Working from the top downwards also gives a correct method, but the first and the last cell of each row have only one parent, and the code needs separate cases for them. The upward direction avoids that.

In the example, the leftmost cell of the third row holds 1 and sits above 4 and 2. The best sum from that cell is 1 + min(4, 2) = 3.

### The solution in C {#lc120-code}

The array best starts as a copy of the bottom row, and each row above it is computed in place. The next block is the function.

- The first loop copies the bottom row into best.
- The outer loop starts at the second row from the bottom and goes up to row 0. The inner loop visits the i + 1 cells of row i from left to right.
- When cell j of row i is processed, best[j] and best[j + 1] still hold the best sums of the two cells below it. Cell j + 1 of the current row has not been processed yet, so best[j + 1] has not been overwritten. This is why the inner loop must go from left to right.
- `best[j] = t[i][j] + m` writes the new best sum over best[j]. The function returns best[0].

The program runs three triangles. The example gives 15, a triangle with two rows, 1 on top and 4 3 below, gives 4, and a triangle with the single number 8 gives 8.

```c id="lc120-core"
#define MAXR 20

/* cheapest path from the top of a triangle to
   its bottom row; each step goes to one of the
   2 numbers below: same column, or one right */
int triangle_path(int n, int t[][MAXR])
{
    int best[MAXR], i, j, m;

    for (j = 0; j < n; j++)      /* bottom row */
        best[j] = t[n - 1][j];
    for (i = n - 2; i >= 0; i--)
        for (j = 0; j <= i; j++) {
            m = best[j];
            if (best[j + 1] < m)
                m = best[j + 1];
            best[j] = t[i][j] + m;
        }
    return best[0];
}
```

<details><summary>Full program</summary>

```c title="triangle_path.c"
#include <stdio.h>

#define MAXR 20

/* cheapest path from the top of a triangle to
   its bottom row; each step goes to one of the
   2 numbers below: same column, or one right */
int triangle_path(int n, int t[][MAXR])
{
    int best[MAXR], i, j, m;

    for (j = 0; j < n; j++)      /* bottom row */
        best[j] = t[n - 1][j];
    for (i = n - 2; i >= 0; i--)
        for (j = 0; j <= i; j++) {
            m = best[j];
            if (best[j + 1] < m)
                m = best[j + 1];
            best[j] = t[i][j] + m;
        }
    return best[0];
}

int main(void)
{
    int t[MAXR][MAXR] = {
        {5},
        {7, 3},
        {1, 9, 9},
        {4, 2, 8, 8}
    };
    int u[MAXR][MAXR] = {
        {1},
        {4, 3}
    };
    int one[MAXR][MAXR] = {
        {8}
    };

    printf("example, 4 rows: %d\n", triangle_path(4, t));
    printf("2 rows [1; 4 3]: %d\n", triangle_path(2, u));
    printf("1 row [8]: %d\n", triangle_path(1, one));
    return 0;
}
```

</details>

```text id="lc120-out" output-of="triangle_path.c"
example, 4 rows: 15
2 rows [1; 4 3]: 4
1 row [8]: 8
```

<SeeLink src="verify/see/triangle_path.c" output="lc120-out" label="Step through this in See" />

### Trace on our example {#lc120-trace}

The array starts as the bottom row, best = [4 2 8 8].

Row 2 has three cells. Cell 0 holds 1 and has 4 and 2 below it, so its best sum is 1 + 2 = 3. Cell 1 holds 9 and has 2 and 8 below, so 9 + 2 = 11. Cell 2 holds 9 and has 8 and 8 below, so 9 + 8 = 17. The array is now [3 11 17 8]. The last entry, 8, belongs to the bottom row and is never read again.

Row 1 has two cells. Cell 0 holds 7 and has 3 and 11 below, so 7 + 3 = 10. Cell 1 holds 3 and has 11 and 17 below, so 3 + 11 = 14. This is the cell the greedy path used: its own value 3 is small, but the best sum from it is 14, while the best sum from the cell 7 is 10. The array is [10 14 17 8].

Row 0 has one cell. It holds 5 and has 10 and 14 below, so 5 + 10 = 15, and best[0] is 15. That is the answer, and it matches the path 5, 7, 1, 2.

<details><summary>Trace of the run</summary>

```text id="lc120-trace" output-of="triangle_path_trace.c"
bottom row: best = [4 2 8 8]
i=2 j=0: t=1 below=best[0]=4 best[1]=2 min=2 -> best[0]=3
i=2 j=1: t=9 below=best[1]=2 best[2]=8 min=2 -> best[1]=11
i=2 j=2: t=9 below=best[2]=8 best[3]=8 min=8 -> best[2]=17
row 2 done: best = [3 11 17 8]
i=1 j=0: t=7 below=best[0]=3 best[1]=11 min=3 -> best[0]=10
i=1 j=1: t=3 below=best[1]=11 best[2]=17 min=11 -> best[1]=14
row 1 done: best = [10 14 17 8]
i=0 j=0: t=5 below=best[0]=10 best[1]=14 min=10 -> best[0]=15
row 0 done: best = [15 14 17 8]
answer: 15
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc120-cost}

A triangle with n rows has 1 + 2 + ... + n = n(n + 1)/2 cells, and each cell does one comparison and one addition, so the time is proportional to $n^2$. The example has 10 cells, and a triangle with 20 rows has 210, against 1048575 calls for the brute force. The array best has n entries, so the extra space is proportional to n, and the input triangle is left untouched. The answer is at most 20 numbers of size 100 in absolute value, so its size is at most 2000 and fits in an int.

Edge cases:

- One row: the loops over the upper rows do not run, and the answer is the single number, 8 in the last example.
- Two rows: one comparison, as in the triangle with 1 on top and 4 3 below, whose answer is 1 + 3 = 4.
- Negative numbers: nothing changes. The triangle 3; -4 6; 9 -1 -8 has the best path 3, -4, -1 with sum -2.
- All numbers equal: every path has the same sum, n times the common value.

> [!NOTE] Interview corner
> **What to say aloud.** I work bottom-up. The best sum from a cell is its value plus the smaller of the two best sums below it, and each bottom cell is its own best. One array that shrinks row by row holds everything, and best[0] is the answer. That is $O(n^2)$ time and $O(n)$ space. Going up has no edge cases, while a top-down version must treat the first and the last position of each row separately.
>
> **Usual follow-ups.**
> - A top-down version: the same recurrence from the one or two parents of a cell, with special cases at both edges.
> - No extra array: overwrite the rows of the triangle, if the input may be destroyed.
> - Print the path: walk down from the top, each time to the child with the smaller best sum, which needs the full table.
> - The largest sum: replace the minimum by a maximum.
>
> **Classic mistakes.**
> - Going greedy, which gives 19 on our example instead of 15.
> - Reading the cell above-left or above in a top-down loop, which falls off the row at the edges.
> - Running j from right to left, so that best[j + 1] has already been overwritten with a value from the current row.
> - Returning the smallest entry of the bottom row instead of the top cell.

<Quiz id="q4" />

## One table, two shapes {#shapes}

Both problems use the same idea: the cheapest way to finish at a cell depends only on the cheapest ways to finish at its two neighbours, so each cell is computed once from them. In the grid the neighbours are the cell above and the cell on the left, and the loops run from the top-left corner. In the triangle they are the two cells below, and the loops run from the bottom row up, which removes the edge cases. In both cases one row of numbers is enough, the time is the number of cells, and a greedy rule that picks the cheaper next step gives a wrong answer on the small example (10 against 8, and 19 against 15).

The next chapter is the last of the grid trio and uses a grid of zeros and ones. Each cell reads three neighbours instead of two, and the cell holds the side of the largest square of ones that ends there.

<Quiz id="q5" />
