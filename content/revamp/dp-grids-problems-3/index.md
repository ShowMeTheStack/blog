---
title: "DP Grids 3: Largest Square of Ones"
slug: "dp-grids-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the largest square made only of ones in a grid of zeros and ones. Each cell stores the side of the biggest square ending there, computed from three neighbours in one pass."
tags: [data-structures, algorithms, interview-problems, dp-grids, c]
series: "Data Structures and Algorithms"
series_order: 169
teaches: [lc221-maximal-square]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-grids-problems-2]
merged_from: []
---

The two earlier grid chapters filled a table in which every cell read the cell above it and the cell to its left, as in [the cheapest route across a grid](/dp-grids-problems-2#lc64). The tables of [longest common subsequence and edit distance](/dynamic-programming-patterns#lcs) read a third neighbour as well, the cell diagonally above and to the left. This chapter uses all three neighbours on a grid of zeros and ones, and the question is how large a square of ones the grid contains. There is one problem, the largest square of ones.

## The largest square of ones {#lc221}

Practise it on LeetCode: 221. Maximal Square.

A grid with some number of rows and columns holds only zeros and ones. Find the largest square block of cells, k rows by k columns with k at least one, that contains only ones, and return its area k times k. If the grid has no cell with a one, the answer is 0.

Our example has 4 rows and 5 columns.

```text
1 1 0 1 1
1 1 1 1 1
0 1 1 1 1
1 1 1 1 0
```

The answer is 9. The square of side 3 that covers rows 1 to 3 and columns 1 to 3 (counting from 0) contains only ones. No square of side 4 exists, because the zeros in the cells (0, 2), (2, 0) and (3, 4) cut through every candidate. Several squares of side 2 exist as well, but 9 comes from the largest square, so the program has to find the side 3.

### Brute force {#lc221-brute}

The direct method tries every cell as the top-left corner of a square and every side k that still fits inside the grid. For each pair it checks all k times k cells and stops at the first zero. The largest side that passes gives the answer.

Take a grid with n rows and n columns. There are $n^2$ corners, up to n sides for each corner, and a check of up to $n^2$ cells, so the work is at most about $n^5$ cell checks. That worst case happens on a grid of all 1s, where no check stops early. The program below counts the checks. On our example it makes 92 of them. On a 10 by 10 grid of ones it makes 5368, and on a 20 by 20 grid of ones it makes 136136, although that grid has only 400 cells. A 300 by 300 grid, a common limit in interviews, would need on the order of $10^{11}$ checks.

The waste is that a check for side k+1 at a corner starts again from scratch, although the cells of the side k square at the same corner were just examined.

<details><summary>Brute force program</summary>

```c title="max_square_brute.c"
#include <stdio.h>

#define MAXC 20

static unsigned long checks;

/* 1 if the k by k square with top-left (r, c) is all 1s */
int all_ones(int r, int c, int k, int g[][MAXC])
{
    int i, j;

    for (i = r; i < r + k; i++)
        for (j = c; j < c + k; j++) {
            checks++;
            if (g[i][j] == 0)
                return 0;
        }
    return 1;
}

/* try every top-left corner and every side */
int max_square_brute(int rows, int cols,
                     int g[][MAXC])
{
    int r, c, k, best = 0;

    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            for (k = 1; r + k <= rows; k++) {
                if (c + k > cols)
                    break;
                if (all_ones(r, c, k, g) && k > best)
                    best = k;
            }
    return best * best;
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {1, 1, 0, 1, 1},
        {1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1},
        {1, 1, 1, 1, 0}
    };
    int ones[MAXC][MAXC];
    int r, c, area;

    checks = 0;
    area = max_square_brute(4, 5, g);
    printf("example 4 x 5: area %d, %lu cell checks\n", area, checks);
    for (r = 0; r < MAXC; r++)
        for (c = 0; c < MAXC; c++)
            ones[r][c] = 1;
    checks = 0;
    area = max_square_brute(10, 10, ones);
    printf("10 x 10 all 1s: area %d, %lu cell checks\n", area, checks);
    checks = 0;
    area = max_square_brute(20, 20, ones);
    printf("20 x 20 all 1s: area %d, %lu cell checks\n", area, checks);
    return 0;
}
```

```text output-of="max_square_brute.c"
example 4 x 5: area 9, 92 cell checks
10 x 10 all 1s: area 100, 5368 cell checks
20 x 20 all 1s: area 400, 136136 cell checks
```

</details>

<Quiz id="q1" />

### The key observation {#lc221-idea}

Let side(r, c) be the side of the largest all-ones square whose bottom-right corner is the cell (r, c). The answer is the largest side(r, c) over all cells, squared. Computing side(r, c) from smaller cases is the DP.

If the cell holds 0, no square can end there, so side(r, c) = 0. In the top row and the left column a 1 can only be a square of side 1, because there is no room above or to the left.

Now take a 1 elsewhere. A square of side k ending at (r, c) consists of the corner cell itself and three overlapping squares of side k - 1. These end at the cell above, the cell to the left and the cell diagonally above and to the left. Together they cover every cell of the big square except the corner, and the corner is 1. So a square of side k ends at (r, c) exactly when all three neighbours end a square of side k - 1 or more. The largest such k is one more than the smallest of the three neighbours:

$$\text{side}(r, c) = 1 + \min\bigl(\text{side}(r-1, c),\ \text{side}(r, c-1),\ \text{side}(r-1, c-1)\bigr).$$

The minimum is the right choice because the smallest neighbour limits the square. The diagonal neighbour is needed as well. In our example, the cell (1, 3) has side 1 above it and side 1 to its left, but a 0 diagonally at (0, 2). A square of side 2 ending at (1, 3) would include that 0, and the formula gives side 1.

Every cell depends on cells in earlier rows or earlier columns of its own row, so filling the table row by row, left to right, always finds the three neighbours ready.

<Quiz id="q2" />

### The solution in C {#lc221-code}

The table side has the same shape as the grid. The loops visit the cells in reading order, and each cell takes one of three branches: a 0 gets 0, a 1 on the top row or left column gets 1, and any other 1 gets one more than the smallest of its three neighbours. The variable best remembers the largest side seen so far.

```c id="lc221-core"
/* area of the largest square made only of 1s;
   side[r][c] = side of the largest such square
   whose bottom-right corner is cell (r, c) */
int max_square(int rows, int cols, int g[][MAXC])
{
    int side[MAXC][MAXC], r, c, m, best = 0;

    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 0)
                side[r][c] = 0;
            else if (r == 0 || c == 0)
                side[r][c] = 1;
            else {
                m = side[r - 1][c];
                if (side[r][c - 1] < m)
                    m = side[r][c - 1];
                if (side[r - 1][c - 1] < m)
                    m = side[r - 1][c - 1];
                side[r][c] = m + 1;
            }
            if (side[r][c] > best)
                best = side[r][c];
        }
    return best * best;
}
```

<details><summary>Full program</summary>

```c title="max_square.c"
#include <stdio.h>

#define MAXC 20

/* area of the largest square made only of 1s;
   side[r][c] = side of the largest such square
   whose bottom-right corner is cell (r, c) */
int max_square(int rows, int cols, int g[][MAXC])
{
    int side[MAXC][MAXC], r, c, m, best = 0;

    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 0)
                side[r][c] = 0;
            else if (r == 0 || c == 0)
                side[r][c] = 1;
            else {
                m = side[r - 1][c];
                if (side[r][c - 1] < m)
                    m = side[r][c - 1];
                if (side[r - 1][c - 1] < m)
                    m = side[r - 1][c - 1];
                side[r][c] = m + 1;
            }
            if (side[r][c] > best)
                best = side[r][c];
        }
    return best * best;
}

int main(void)
{
    int g[MAXC][MAXC] = {
        {1, 1, 0, 1, 1},
        {1, 1, 1, 1, 1},
        {0, 1, 1, 1, 1},
        {1, 1, 1, 1, 0}
    };
    int ring[MAXC][MAXC] = {
        {1, 1, 1},
        {1, 0, 1},
        {1, 1, 1}
    };
    int zero[MAXC][MAXC] = {
        {0, 0},
        {0, 0}
    };

    printf("example 4 x 5: %d\n", max_square(4, 5, g));
    printf("3 x 3 ring of 1s: %d\n", max_square(3, 3, ring));
    printf("2 x 2 all 0: %d\n", max_square(2, 2, zero));
    return 0;
}
```

</details>

```text id="lc221-out" output-of="max_square.c"
example 4 x 5: 9
3 x 3 ring of 1s: 1
2 x 2 all 0: 0
```

<SeeLink src="verify/see/max_square.c" output="lc221-out" label="Step through this in See" />

The program runs three grids. Our example gives 9. A ring of eight 1s around a single 0 gives 1, because the 0 in the middle breaks every square larger than one cell. A grid of only zeros gives 0.

### Trace on our example {#lc221-trace}

The trace prints one line for every cell, in the order the loops visit them. The top row copies the grid: side is 1 where the grid holds 1 and 0 where it holds 0, so row 0 becomes 1 1 0 1 1.

In row 1, the cell (1, 0) is on the left edge and gets 1. At (1, 1) the neighbours above, left and diagonal are all 1, so the minimum is 1 and the side becomes 2. This is the first square larger than one cell, and best becomes 2. At (1, 2) the cell above is 0, the minimum is 0 and the side is 1. At (1, 3) the diagonal is 0, so the side is 1 even though up and left are both 1. At (1, 4) all three neighbours are 1 and the side is 2. Row 1 ends as 1 2 1 1 2.

In row 2, the cell (2, 0) holds 0. Its right neighbour (2, 1) has a 0 to its left, so it gets 1. Then (2, 2), (2, 3) and (2, 4) each get 2, because their smallest neighbour is 1 each time. Row 2 ends as 0 1 2 2 2.

Row 3 contains the answer. The cells (3, 0) and (3, 1) get 1 and (3, 2) gets 2. At (3, 3) the neighbours above, left and diagonal are 2, 2 and 2, so the side is 3 and best becomes 3. The last cell (3, 4) holds 0. The final side table is

```text
1 1 0 1 1
1 2 1 1 2
0 1 2 2 2
1 1 2 3 0
```

and the program returns 3 times 3, which is 9.

<details><summary>Trace of the run</summary>

```text id="lc221-trace" output-of="max_square_trace.c"
r=0 c=0: g=1, edge -> side=1
  best=1
r=0 c=1: g=1, edge -> side=1
r=0 c=2: g=0 -> side=0
r=0 c=3: g=1, edge -> side=1
r=0 c=4: g=1, edge -> side=1
row 0 done: side = [1 1 0 1 1]
r=1 c=0: g=1, edge -> side=1
r=1 c=1: g=1 up=1 left=1 diag=1 min=1 -> side=2
  best=2
r=1 c=2: g=1 up=0 left=2 diag=1 min=0 -> side=1
r=1 c=3: g=1 up=1 left=1 diag=0 min=0 -> side=1
r=1 c=4: g=1 up=1 left=1 diag=1 min=1 -> side=2
row 1 done: side = [1 2 1 1 2]
r=2 c=0: g=0 -> side=0
r=2 c=1: g=1 up=2 left=0 diag=1 min=0 -> side=1
r=2 c=2: g=1 up=1 left=1 diag=2 min=1 -> side=2
r=2 c=3: g=1 up=1 left=2 diag=1 min=1 -> side=2
r=2 c=4: g=1 up=2 left=2 diag=1 min=1 -> side=2
row 2 done: side = [0 1 2 2 2]
r=3 c=0: g=1, edge -> side=1
r=3 c=1: g=1 up=1 left=1 diag=0 min=0 -> side=1
r=3 c=2: g=1 up=2 left=1 diag=1 min=1 -> side=2
r=3 c=3: g=1 up=2 left=2 diag=2 min=2 -> side=3
  best=3
r=3 c=4: g=0 -> side=0
row 3 done: side = [1 1 2 3 0]
answer: 9
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc221-cost}

Every cell is visited once and costs a few comparisons and one addition, so the time is $O(rows \cdot cols)$. The example takes 20 steps, a 20 by 20 grid takes 400, and a 300 by 300 grid takes 90000, compared with 136136 checks for the brute force on the 20 by 20 grid of ones. The table needs the same amount of memory as the grid, $O(rows \cdot cols)$.

The space can be reduced. Row r of the table needs only row r - 1 and the cells already computed in row r, so one row of length cols is enough. Overwriting the row in place destroys the old value of the diagonal neighbour, so a variable holds it before it is overwritten, the same trick as in [the one-row edit distance](/dynamic-programming-patterns#edit-distance). The space becomes $O(cols)$.

The area is at most 90000 for a 300 by 300 grid, so an int is large enough.

Edge cases:

- A grid with no one gives 0, and best starts at 0 for that reason.
- A single row or a single column gives 1 if it holds any 1, because no larger square fits.
- A grid of all 1s with 3 rows and 5 columns gives 9, which is the smaller dimension squared.
- A ring of ones around a 0 gives 1, so a large number of ones does not imply a large square.
- If the grid arrives as characters, compare with the character '1', and not with the number 1.

> [!NOTE] Interview corner
> **Say aloud.** "Let side(r, c) be the largest all-ones square ending at (r, c). It is 0 for a 0 cell, and otherwise 1 plus the minimum of the squares ending above, to the left and diagonally. The smallest neighbour limits the square. The answer is the largest side, squared. This is $O(rows \cdot cols)$ time, and one row plus a diagonal variable brings the space down to $O(cols)$."
>
> **Follow-ups.**
> - Count all squares of ones. Each cell ends side(r, c) squares, one of each size up to its side, so the answer is the sum of the table.
> - Return the position of the largest square. Record the cell where best was last raised; it is the bottom-right corner.
> - Find the largest rectangle of ones. This needs a different idea, and the same table does not work.
>
> **Classic mistakes.**
> - Using the maximum of the three neighbours instead of the minimum.
> - Leaving out the diagonal, which accepts a square with a 0 in one corner.
> - Returning the side instead of the area.
> - Reading side[r - 1] on the top row or side[c - 1] on the left column.
> - In the one-row version, overwriting the old side[c - 1] before it is saved in the diagonal variable.

<Quiz id="q4" />

## What to remember {#lc221-summary}

The largest square of ones is solved by a table in which each cell holds the side of the largest all-ones square ending at that cell. A 0 gives 0, a 1 on the top row or left column gives 1, and any other 1 gives one more than the smallest of the cells above, to the left and diagonally above-left. The answer is the largest entry, squared. The brute force needs about $n^5$ checks on an n by n grid and the table needs $n^2$ steps, with a one-row version that keeps only $n$ values.

<Quiz id="q5" />
