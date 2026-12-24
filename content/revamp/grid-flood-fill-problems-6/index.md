---
title: "Grid Flood Fill, Round 2, 6: Best Island After One Flip"
slug: "grid-flood-fill-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Given a grid of land and water, find the largest island that can exist after turning at most one water cell into land. The chapter labels every island once and then tries every water cell with four neighbour lookups, so the whole job takes time proportional to the size of the grid."
tags: [data-structures, algorithms, interview-problems, grid-flood-fill, c]
series: "Data Structures and Algorithms"
series_order: 292
teaches: [lc827-making-a-large-island]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, grid-flood-fill-problems-5]
merged_from: []
---

A grid is a graph whose vertices are cells and whose edges join cells that share a side. An island is a group of land cells connected through such edges, and [flood fill](/graph-traversal#flood-fill) finds one: start at a land cell, visit every land neighbour that has not been seen, and recurse. The chapter on [counting islands and the biggest island](/grid-flood-fill-problems-2) used that fill to count islands and to measure their sizes, with the size returned as 1 plus the sizes reported by the four neighbours.

This chapter has one hard problem that builds on that code. We may change one water cell into land, and we want the largest island we can get. The fill from the earlier chapter is reused, with one change: it also writes a label into every cell it visits, and those labels make the second part of the solution cheap.

## The biggest island after one flip {#lc827}

Practise it on LeetCode: 827. Making A Large Island.

A grid has `rows` rows and `cols` columns. Each cell holds 1 for land or 0 for water, and land cells that touch along a side belong to the same island. Diagonal contact does not join cells. We may turn at most one water cell into land, which includes the choice of turning none. The task is to return the size of the largest island that can exist afterwards.

Our example has 4 rows and 5 columns:

```text
1 1 0 1 0
1 0 0 1 0
0 0 1 0 0
1 1 1 0 1
```

Reading the grid shows four islands. Island A is the group of 3 cells at the top left, island B is the pair of 2 cells in column 3 at the top, island C is the group of 4 cells that runs from the middle of the grid to the bottom left, and island D is the single cell at the bottom right. Without a flip the best is island C with 4 cells.

A flip merges every island that touches the flipped cell. Turning the cell in row 2, column 0 into land touches A above it and C below it, so the new island has 3 + 4 + 1 = 8 cells, where the last 1 is the flipped cell itself. Turning the cell in row 1, column 2 into land touches C below it and B on its right, which gives 4 + 2 + 1 = 7. The cell in row 1, column 1 needs care: A lies above it and A also lies on its left, but that is one island seen from two sides, so the result is 3 + 1 = 4 and not 3 + 3 + 1 = 7. The answer for the whole grid is 8.

<Quiz id="q1" />

### Brute force {#lc827-brute}

The direct method follows the statement. First measure the largest island with no flip. Then, for every water cell in turn, flip it on a copy of the grid, run the flood fill from every unseen land cell to find the largest island of the copy, and flip the cell back. The functions `count` and `largest` in the program below are the fill and the biggest-island loop from the earlier chapter, and `big_island_brute` wraps them in the loop over water cells.

The cost is easy to count. A grid with $R$ rows and $C$ columns has at most $RC$ water cells, and each flip is followed by a full measurement of the grid, which visits all $RC$ cells. The total is $\Theta((RC)^2)$. For a grid of 100 rows and 100 columns that is $10^4$ flips times $10^4$ cells, about $10^8$ cell visits, and most of that work repeats what the previous flip already computed.

<details><summary>Brute force program</summary>

```c title="big_island_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Counts the island of (r, c) in h, marking its
   cells in seen; the usual flood fill. */
static int count(int rows, int cols, int h[][MAXC],
                 int seen[][MAXC], int r, int c)
{
    int d, nr, nc, n = 1;
    seen[r][c] = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && h[nr][nc] == 1 && !seen[nr][nc])
            n += count(rows, cols, h, seen, nr, nc);
    }
    return n;
}

/* The largest island of h, by a flood fill from
   every land cell not seen yet: rows x cols work. */
static int largest(int rows, int cols, int h[][MAXC])
{
    int seen[MAXR][MAXC], r, c, n, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (h[r][c] == 1 && !seen[r][c]) {
                n = count(rows, cols, h, seen, r, c);
                if (n > best)
                    best = n;
            }
    return best;
}

/* Brute force: try no flip, then flip EVERY water
   cell in turn on a copy and measure the largest
   island each time: rows x cols flips, each a full
   rows x cols flood fill. g is left unchanged. */
int big_island_brute(int rows, int cols,
                     int g[][MAXC])
{
    int h[MAXR][MAXC], r, c, i, j, n, best;
    for (i = 0; i < rows; i++)
        for (j = 0; j < cols; j++)
            h[i][j] = g[i][j];
    best = largest(rows, cols, h);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 0) {
                h[r][c] = 1;
                n = largest(rows, cols, h);
                if (n > best)
                    best = n;
                h[r][c] = 0;
            }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 1, 0},
        {1, 0, 0, 1, 0},
        {0, 0, 1, 0, 0},
        {1, 1, 1, 0, 1}
    };
    int best = big_island_brute(4, 5, g);
    printf("brute: largest island after one flip: ");
    printf("%d\n", best);
    return 0;
}
```

```text output-of="big_island_brute.c"
brute: largest island after one flip: 8
```

</details>

<Quiz id="q2" />

### The key observation {#lc827-idea}

Between two flips almost nothing changes. The islands of the original grid are the same every time, and only one cell is new. The brute force finds the same islands again and again, so the better plan is to find each island once and keep its size.

Pass 1 floods every island once. While it fills an island it writes a number into each cell, an id, and it remembers the size of the island in an array indexed by the id. Pass 2 visits every water cell. If that cell became land, the new island would consist of the cell itself plus every island that touches it, so its size is 1 plus the sizes of the neighbouring islands. A neighbour is read from the grid in constant time, and its size is read from the array.

Four details make this correct.

1. The ids start at 2. In the grid 0 means water and 1 means land that has not been painted yet, so painted islands need numbers from 2 upwards. The grid therefore stores the labels and no separate array of seen marks is needed.
2. The array `size` is indexed by the id, so `size[id]` is the number of cells of that island.
3. The ids around a water cell must be distinct. One island can touch a water cell from two, three or even four sides, and it must be added only once. A ring of land around a single water cell shows the danger: all four neighbours carry the same id, and adding them separately would count the ring four times. The code keeps a tiny list of the ids it has already added for the current cell.
4. The variable `best` starts as the largest island of pass 1. If the grid has no water, pass 2 does nothing, and the answer is the largest island as it stands. If the grid has no land, every flip gives a single cell, because the sum starts at 1.

<Quiz id="q3" />

### The solution in C {#lc827-code}

The solution uses two functions. The helper `paint` is the flood fill from the earlier chapter. It sets the current cell to the id, visits each of the four neighbours that is inside the grid and still holds 1, and returns the number of cells it painted. Because painted cells hold a number of 2 or more, the test for 1 doubles as the test for unseen land, which is why no extra array of seen marks exists. The source of `paint` is in the Full program box below.

The function `big_island` starts with pass 1. It scans the grid and calls `paint` whenever it meets a cell that still holds 1, giving each island the next id, and it records the size and updates `best`.

```c id="lc827-core"
/* g has 0 for water and 1 for land. At most one
   water cell may be turned into land. Returns the
   size of the largest island that can be made.
   Pass 1 gives every island an id (2, 3, ...) and
   its size; pass 2 tries every water cell: 1 + the
   sizes of the DISTINCT islands around it. g holds
   the ids afterwards. */
int big_island(int rows, int cols, int g[][MAXC])
{
    int size[MAXR * MAXC + 2], seen[4];
    int r, c, d, j, k, nr, nc, id, sum;
    int next = 2, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 1) {
                size[next] = paint(rows, cols, g,
                                   r, c, next);
                if (size[next] > best)
                    best = size[next];
                next++;
            }
```

Pass 2 scans the grid again and skips every cell that is not water. For a water cell it sets `sum` to 1 for the flipped cell, empties the list of ids already used, and looks at the four neighbours. A neighbour outside the grid is skipped, and so is a neighbour that is water, whose id is 0.

```c id="lc827-core-2"
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] != 0)
                continue;
            sum = 1;
            k = 0;
            for (d = 0; d < 4; d++) {
                nr = r + dr[d];
                nc = c + dc[d];
                if (nr < 0 || nr >= rows
                    || nc < 0 || nc >= cols)
                    continue;
                id = g[nr][nc];
                if (id == 0)
                    continue;
```

For a neighbour that belongs to an island, the `while` loop searches the list `seen` for its id. If the id is found, this island was already added through another side of the same cell and the neighbour is skipped. Otherwise the id goes into the list, the size of the island is added to `sum`, and after the four neighbours `best` is updated. The list never holds more than 4 ids, so the search is a constant amount of work.

```c id="lc827-core-3"
                j = 0;
                while (j < k && seen[j] != id)
                    j++;
                if (j < k)
                    continue;
                seen[k++] = id;
                sum += size[id];
            }
            if (sum > best)
                best = sum;
        }
    return best;
}
```

<details><summary>Full program</summary>

```c title="big_island.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Paints the island of (r, c) with the number id
   (land is 1 before, id after); returns its size. */
static int paint(int rows, int cols, int g[][MAXC],
                 int r, int c, int id)
{
    int d, nr, nc, n = 1;
    g[r][c] = id;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] == 1)
            n += paint(rows, cols, g, nr, nc, id);
    }
    return n;
}

/* g has 0 for water and 1 for land. At most one
   water cell may be turned into land. Returns the
   size of the largest island that can be made.
   Pass 1 gives every island an id (2, 3, ...) and
   its size; pass 2 tries every water cell: 1 + the
   sizes of the DISTINCT islands around it. g holds
   the ids afterwards. */
int big_island(int rows, int cols, int g[][MAXC])
{
    int size[MAXR * MAXC + 2], seen[4];
    int r, c, d, j, k, nr, nc, id, sum;
    int next = 2, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 1) {
                size[next] = paint(rows, cols, g,
                                   r, c, next);
                if (size[next] > best)
                    best = size[next];
                next++;
            }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] != 0)
                continue;
            sum = 1;
            k = 0;
            for (d = 0; d < 4; d++) {
                nr = r + dr[d];
                nc = c + dc[d];
                if (nr < 0 || nr >= rows
                    || nc < 0 || nc >= cols)
                    continue;
                id = g[nr][nc];
                if (id == 0)
                    continue;
                j = 0;
                while (j < k && seen[j] != id)
                    j++;
                if (j < k)
                    continue;
                seen[k++] = id;
                sum += size[id];
            }
            if (sum > best)
                best = sum;
        }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 1, 0},
        {1, 0, 0, 1, 0},
        {0, 0, 1, 0, 0},
        {1, 1, 1, 0, 1}
    };
    printf("largest island after one flip: %d\n",
           big_island(4, 5, g));
    return 0;
}
```

</details>

```text id="lc827-out" output-of="big_island.c"
largest island after one flip: 8
```

<SeeLink src="verify/see/big_island.c" output="lc827-out" label="Step through this in See" />

<Quiz id="q4" />

### Trace on our example {#lc827-trace}

The run below shows both passes on our example. The numbers in the grid of ids are the labels written by pass 1.

Pass 1 meets the first land cell at row 0, column 0 and paints island A with id 2. The fill goes down to row 1, column 0 and then right to row 0, column 1, so the size is 3 and `best` becomes 3. The next unpainted land cell is at row 0, column 3. It starts island B with id 3 and size 2, and `best` stays at 3. The scan then reaches row 2, column 2, which starts island C with id 4. That island has 4 cells and `best` becomes 4. The last land cell, at row 3, column 4, is island D with id 5 and size 1.

Pass 2 then tries the ten water cells in reading order, and only a few of them matter.

- The cell in row 0, column 2 has A on its left and B on its right, so the sum is 1 + 3 + 2 = 6, a new best.
- The cell in row 1, column 1 sees id 2 above and id 2 again on the left. The second one is skipped, so the sum is 1 + 3 = 4. Without the skip it would be 7.
- The cell in row 1, column 2 sees C below and B on the right, giving 1 + 4 + 2 = 7, a new best.
- The cell in row 2, column 0 sees A above and C below, giving 1 + 3 + 4 = 8, a new best. This is the answer.
- The cell in row 2, column 1 sees id 4 below and id 4 again on its right. The sum is 1 + 4 = 5. Without the skip it would be 9, which would beat the true answer.

The other five water cells give sums of 3, 3, 7, 2 and 6, and none of them exceeds 8, so the final answer is 8, the same value the brute force printed.

<details><summary>Trace of the run</summary>

```text id="lc827-trace" output-of="big_island_trace.c"
grid (1 land, 0 water):
  1 1 0 1 0
  1 0 0 1 0
  0 0 1 0 0
  1 1 1 0 1
pass 1: paint every island with an id, remember its size
island 2 from (0,0): (0,0) (1,0) (0,1) -> size[2] = 3, best 3
island 3 from (0,3): (0,3) (1,3) -> size[3] = 2, best 3
island 4 from (2,2): (2,2) (3,2) (3,1) (3,0) -> size[4] = 4, best 4
island 5 from (3,4): (3,4) -> size[5] = 1, best 4
grid of ids after pass 1:
  2 2 0 3 0
  2 0 0 3 0
  0 0 4 0 0
  4 4 4 0 5
pass 2: for every water cell, 1 + sizes of the distinct islands around it
water (0,2): down water, left id 2 (+3), right id 3 (+2), sum 6, new best 6
water (0,4): down water, left id 3 (+2), sum 3, best stays 6
water (1,1): up id 2 (+3), down water, left id 2 again (skip), right water, sum 4, best stays 6
water (1,2): up water, down id 4 (+4), left water, right id 3 (+2), sum 7, new best 7
water (1,4): up water, down water, left id 3 (+2), sum 3, best stays 7
water (2,0): up id 2 (+3), down id 4 (+4), right water, sum 8, new best 8
water (2,1): up water, down id 4 (+4), left water, right id 4 again (skip), sum 5, best stays 8
water (2,3): up id 3 (+2), down water, left id 4 (+4), right water, sum 7, best stays 8
water (2,4): up water, down id 5 (+1), left water, sum 2, best stays 8
water (3,3): up water, left id 4 (+4), right id 5 (+1), sum 6, best stays 8
answer: 8
```

</details>

<Quiz id="q5" />

### Cost and edge cases {#lc827-cost}

**Time.** Pass 1 paints every land cell exactly once, and each painted cell looks at its four neighbours, so it costs $\Theta(RC)$. Pass 2 visits every water cell once. Each one makes four neighbour lookups, and each lookup searches a list of at most 4 ids, so the work per cell is bounded by a constant and the pass costs $\Theta(RC)$. The total is $\Theta(RC)$, compared with $\Theta((RC)^2)$ for the brute force.

**Space.** The array `size` has one slot per possible island plus 2 unused slots, which is $\Theta(RC)$ memory in the worst case, and there can be at most about $RC/2$ islands. The list `seen` has 4 entries. The recursion of `paint` can go as deep as the number of cells of one island, up to $RC$ calls on a snake-shaped island. A queue-based fill removes that depth. The function writes the ids into the grid it receives, so the caller must pass a copy if the original 0 and 1 values are still needed.

**Edge cases.** The following grids are written with `/` between rows.

- `0` is a single water cell. The sum starts at 1, so the answer is 1.
- `1` is a single land cell with nothing to flip, and `best` from pass 1 gives 1.
- `1 1 1 / 1 1 1` is all land. There is no water cell, so the answer stays at the whole grid, 6 cells.
- `0 0 0 / 0 0 0` is all water. Any flip makes one cell, so the answer is 1.
- `1 0 1` has two islands joined by the middle cell, so the answer is 3.
- `1 1 1 / 1 0 1 / 1 1 1` is a ring. The water cell sees the same island on all four sides, and the distinct test gives 9 instead of 33.
- `1 0 / 0 1` has two land cells that touch only at a corner. Flipping either water cell touches both of them, so the answer is 3.
- `1 0 1 / 0 0 0 / 1 0 1` has four land cells in the corners. No water cell touches more than two of them, but the centre touches none, and the best flip gives 3.
- `0 1 0 / 1 0 1 / 0 1 0` has four single-cell islands around a centre cell. Flipping the centre joins all four, giving 5.
- A grid with 0 rows has no cells, and the function returns 0.

> [!NOTE] Interview corner
> **What to say aloud.** "Flipping every water cell and measuring again costs the grid size squared. The islands never change, so I label each island once with an id from 2 upwards and store its size. For each water cell I look at its four neighbours, add the sizes of the distinct islands among them and add 1 for the flipped cell. That is two linear passes. I start the answer at the largest island, which covers the grid with no water."
>
> **Usual follow-ups.**
> - Why distinct? One island can touch the cell from several sides, and a ring would be counted four times.
> - Why do the ids start at 2? The values 0 and 1 already mean water and unpainted land, so the grid can hold the labels without a second array.
> - Can the grid be restored? Yes, with one more pass that sets every id back to 1, or by painting into a separate label grid.
> - Can the first pass use union-find? Yes. Each land cell is united with its land neighbours and the size is kept at the root, with the same total cost.
> - What if diagonal cells count as neighbours? Use eight directions and a list of 8 ids.
> - What about two flips? That is a much harder problem and does not follow from this method.
>
> **Classic mistakes.** Adding the same island twice. Forgetting the 1 for the flipped cell. Returning 0 or 1 for a grid with no water. Starting the ids at 1, so that unpainted land and island 1 cannot be told apart. Running a new flood fill for every water cell, which is the quadratic brute force. Making the array of sizes too small.

## Label once, look four times {#closing}

The brute force repeats the same island measurements after every flip. Because the islands do not change, one flood fill per island is enough, with the labels written into the grid and the sizes kept in an array. A water cell then asks only its four neighbours for their ids, adds the sizes of the distinct ones, and adds 1. The two passes cost $\Theta(RC)$ together.

As an exercise, change `big_island` so that it prints, for every water cell, the size of the island that cell would make, and compare the grid of sums with the trace above.
