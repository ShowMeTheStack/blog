---
title: "Grid Flood Fill 1: Filling a Region and Perimeter of an Island"
slug: "grid-flood-fill-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems on a grid of cells: repaint a connected region with a new colour, and measure the fence around the land of a map."
tags: [data-structures, algorithms, interview-problems, grid-flood-fill, c]
series: "Data Structures and Algorithms"
series_order: 116
teaches: [lc733-flood-fill, lc463-island-perimeter]
mentions: [flood-fill]
prerequisites: [graph-traversal]
merged_from: []
---

A grid of cells is a graph. Each cell is a vertex, and its neighbours are the cells above, below, left and right of it; diagonal cells do not count. The chapter on [graph traversal](/graph-traversal) showed how [grids are traversed](/graph-traversal#grids) and how [flood fill](/graph-traversal#flood-fill) spreads from one cell with a depth-first search. Here that idea is used on two small problems, one that needs the search and one that looks like it needs the search and does not.

## How to recognise this pattern {#recognise}

Grid flood fill problems share a few signals.

- The input is a grid of cells, each holding a colour, a 0 or 1, or a letter.
- The question is about a region, about what can be reached from a cell, about how much boundary a shape has, or about which cells are connected.
- Every cell is a vertex and its 4 neighbours are its edges. The recursion or the queue then does what it does in any graph, and the grid itself takes the place of the adjacency list.
- Before a neighbour is read, its row and column are checked against the grid. Reading a cell outside the grid is the most common crash in this pattern.

Two warnings help to choose the tool. A question that asks for a best total along a path through the grid needs more than reachability, so flood fill alone does not answer it. A grid question with no connectedness in it, such as the fence problem below, needs only two loops and no search at all.

The first problem repaints a region and the second measures the fence around the land.

## Repaint a region {#lc733}

Practise it on LeetCode: 733. Flood Fill.

A picture is a grid of cells with a colour number in each cell. Given a start cell and a new colour, every cell that can be reached from the start by steps up, down, left and right through cells of the start's colour is repainted with the new colour. Cells of the same colour that cannot be reached stay as they are. The function returns how many cells it repainted.

Our picture has 4 rows and 5 columns, and rows and columns are counted from 0. The start is row 1, column 2, whose colour is 0, and the new colour is 7. The picture holds 9 cells of colour 0 in all, but only 8 of them are connected to the start. The 0 at row 1, column 4 sits between the 3s and the edge of the grid, so it keeps its colour. The output of the solution below shows the picture before and after.

### Brute force {#lc733-brute}

Mark the start cell. Then sweep over the whole grid and mark every unmarked cell that has the start colour and a marked neighbour. Repeat the sweep until one sweep marks nothing new, and paint all marked cells.

One sweep looks at every cell and at up to 4 neighbours of each, so it costs $\Theta(RC)$ for $R$ rows and $C$ columns. A sweep that is not the last one marks at least one new cell, so there can be as many sweeps as there are cells in the region, and a snake-shaped region can make the sweeps advance by one cell each. The total is $O((RC)^2)$. On a picture of 1000 by 1000 cells the snake case means up to 1000000 sweeps over 1000000 cells. The program below paints the same 8 cells on our example.

<details><summary>Brute force program</summary>

```c title="flood_fill_brute.c"
/* flood_fill_brute.c: brute force. Mark the start, then sweep the whole grid again and again, marking every cell that has the
   start colour and a marked neighbour, until a sweep marks nothing new. Then paint the marked cells. */
#include <stdio.h>

#define ROWS 4
#define COLS 5

int near_marked(const int *mark, int rows, int cols, int r, int c)
{
    if (r > 0 && mark[(r - 1) * cols + c])
        return 1;
    if (r < rows - 1 && mark[(r + 1) * cols + c])
        return 1;
    if (c > 0 && mark[r * cols + c - 1])
        return 1;
    if (c < cols - 1 && mark[r * cols + c + 1])
        return 1;
    return 0;
}

int flood_brute(int *g, int rows, int cols,
                int r0, int c0, int color)
{
    int mark[400] = { 0 };
    int from = g[r0 * cols + c0];
    int changed = 1, r, c, count = 0;
    if (from == color)
        return 0;
    mark[r0 * cols + c0] = 1;
    while (changed) {                    /* sweep again and again */
        changed = 0;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++)
                if (!mark[r * cols + c] &&
                    g[r * cols + c] == from &&
                    near_marked(mark, rows, cols, r, c)) {
                    mark[r * cols + c] = 1;
                    changed = 1;
                }
    }
    for (r = 0; r < rows * cols; r++)
        if (mark[r]) {
            g[r] = color;
            count++;
        }
    return count;
}

int main(void)
{
    int g[ROWS * COLS] = { 1, 1, 0, 0, 2,
                           1, 0, 0, 3, 0,
                           1, 1, 0, 3, 3,
                           2, 1, 0, 0, 0 };
    int n = flood_brute(g, ROWS, COLS, 1, 2, 7), i;
    printf("brute: %d cells painted:", n);
    for (i = 0; i < ROWS * COLS; i++)
        printf(" %d", g[i]);
    printf("\n");
    return 0;
}
```

```text output-of="flood_fill_brute.c"
brute: 8 cells painted: 1 1 7 7 2 1 7 7 3 0 1 1 7 3 3 2 1 7 7 7
```

</details>

### The key observation {#lc733-idea}

The region is a connected component. Treat each cell as a vertex and join side-by-side cells. The region to repaint is the component of the start cell inside the subgraph of cells that have the start colour, and a depth-first search finds a component by visiting each vertex once.

A depth-first search needs a visited mark, and the paint is that mark. A painted cell holds the new colour, so the test "does this cell still have the start colour?" fails for it and the search never enters it again. No second array is needed.

This works only when the new colour differs from the start colour. If they are equal, a painted cell still passes the test, and the recursion goes back and forth between neighbours without end. The solution therefore returns 0 at once when the two colours are equal. The second thing to say aloud is the order of the tests inside the recursive call: the bounds test comes first, because the colour test reads the cell.

### The solution in C {#lc733-code}

The solution has two functions. The function `fill` takes the grid, its size, a cell `(r, c)`, the colour `from` that is being replaced and the colour `to` that replaces it. Its body has four steps.

1. If the row or the column is outside the grid, return 0.
2. If the cell does not have colour `from`, return 0. This covers a wall of another colour and a cell that was painted a moment ago.
3. Paint the cell with `to` and start the count at 1.
4. Add the results of the four calls on the cells above, below, left and right, and return the sum.

The function `flood` reads the start colour into `from`, returns 0 when it equals the new colour, and otherwise calls `fill`. Both functions are in the listing below, and the full program in the box after it adds the main function that prints the grid before and after the call.

```c id="lc733-core"
/* paints every cell that can be reached from (r, c) through cells of colour `from`; returns how many cells it painted */
int fill(int *g, int rows, int cols,
         int r, int c, int from, int to)
{
    int count;
    if (r < 0 || r >= rows || c < 0 || c >= cols)
        return 0;                       /* off the grid */
    if (g[r * cols + c] != from)
        return 0;                       /* another colour, or already painted */
    g[r * cols + c] = to;
    count = 1;
    count += fill(g, rows, cols, r - 1, c, from, to);
    count += fill(g, rows, cols, r + 1, c, from, to);
    count += fill(g, rows, cols, r, c - 1, from, to);
    count += fill(g, rows, cols, r, c + 1, from, to);
    return count;
}

int flood(int *g, int rows, int cols,
          int r, int c, int color)
{
    int from = g[r * cols + c];
    if (from == color)                  /* nothing to do; without this test the recursion never ends */
        return 0;
    return fill(g, rows, cols, r, c, from, color);
}
```

<details><summary>Full program</summary>

```c title="flood_fill.c"
/* flood_fill.c: repaint the region of equal colours around a start cell (4 directions) with a new colour. */
#include <stdio.h>

#define ROWS 4
#define COLS 5

/* paints every cell that can be reached from (r, c) through cells of colour `from`; returns how many cells it painted */
int fill(int *g, int rows, int cols,
         int r, int c, int from, int to)
{
    int count;
    if (r < 0 || r >= rows || c < 0 || c >= cols)
        return 0;                       /* off the grid */
    if (g[r * cols + c] != from)
        return 0;                       /* another colour, or already painted */
    g[r * cols + c] = to;
    count = 1;
    count += fill(g, rows, cols, r - 1, c, from, to);
    count += fill(g, rows, cols, r + 1, c, from, to);
    count += fill(g, rows, cols, r, c - 1, from, to);
    count += fill(g, rows, cols, r, c + 1, from, to);
    return count;
}

int flood(int *g, int rows, int cols,
          int r, int c, int color)
{
    int from = g[r * cols + c];
    if (from == color)                  /* nothing to do; without this test the recursion never ends */
        return 0;
    return fill(g, rows, cols, r, c, from, color);
}

void show(const int *g, int rows, int cols)
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            printf("%d ", g[r * cols + c]);
        printf("\n");
    }
}

int main(void)
{
    int g[ROWS * COLS] = { 1, 1, 0, 0, 2,
                           1, 0, 0, 3, 0,
                           1, 1, 0, 3, 3,
                           2, 1, 0, 0, 0 };
    int n;
    printf("before\n");
    show(g, ROWS, COLS);
    n = flood(g, ROWS, COLS, 1, 2, 7);
    printf("after flood(1, 2, 7): %d cells painted\n", n);
    show(g, ROWS, COLS);
    return 0;
}
```

</details>

```text id="lc733-out" output-of="flood_fill.c"
before
1 1 0 0 2 
1 0 0 3 0 
1 1 0 3 3 
2 1 0 0 0 
after flood(1, 2, 7): 8 cells painted
1 1 7 7 2 
1 7 7 3 0 
1 1 7 3 3 
2 1 7 7 7 
```

<SeeLink src="verify/see/flood_fill.c" output="lc733-out" label="Step through this in See" />

### Trace on our example {#lc733-trace}

Here is the recursion on our example, in the order of the calls. The call number is the line number of the trace.

- Call 1 is the start, row 1, column 2, colour 0. It is painted, and it makes its four calls: up, down, left, right.
- Call 2 goes up to row 0, column 2, which is painted. Its own up-call, call 3, leaves the grid and returns 0. Call 4 goes down to the start cell, which already holds 7, so it returns 0. Call 5 goes left to colour 1 and returns 0.
- Call 6 goes right to row 0, column 3 and paints it. Its four calls, 7 to 10, meet the edge, a 3, the painted cell and a 2, and all return 0.
- Call 11 is the second call of the start, the cell below it. It paints row 2, column 2 and goes on down: call 13 paints row 3, column 2, call 17 paints row 3, column 3, and call 21 paints row 3, column 4. Call 21 is at depth 4. Its four calls, 22 to 25, are at depth 5, the deepest point of the run, and they meet a 3, the edge, a painted cell and the edge.
- Call 28 is the third call of the start, the cell on its left, and paints row 1, column 1. Call 33 is the last one, the cell on the right, which holds a 3.

The 33 calls divide into 8 that paint a cell, 6 that leave the grid and 19 that find another colour or a painted cell. The count has a simple reason: every painted cell makes exactly 4 calls, so the 8 painted cells make 32 calls, and the call on the start makes the 33rd.

<details><summary>Trace of the run</summary>

```text id="lc733-trace" output-of="flood_fill_trace.c"
call  1 depth 0: r  1, c  2, g[7] is 0, from 0: paint 7
call  2 depth 1: r  0, c  2, g[2] is 0, from 0: paint 7
call  3 depth 2: r -1, c  2, off the grid, return 0
call  4 depth 2: r  1, c  2, g[7] is 7, from 0: different, return 0
call  5 depth 2: r  0, c  1, g[1] is 1, from 0: different, return 0
call  6 depth 2: r  0, c  3, g[3] is 0, from 0: paint 7
call  7 depth 3: r -1, c  3, off the grid, return 0
call  8 depth 3: r  1, c  3, g[8] is 3, from 0: different, return 0
call  9 depth 3: r  0, c  2, g[2] is 7, from 0: different, return 0
call 10 depth 3: r  0, c  4, g[4] is 2, from 0: different, return 0
call 11 depth 1: r  2, c  2, g[12] is 0, from 0: paint 7
call 12 depth 2: r  1, c  2, g[7] is 7, from 0: different, return 0
call 13 depth 2: r  3, c  2, g[17] is 0, from 0: paint 7
call 14 depth 3: r  2, c  2, g[12] is 7, from 0: different, return 0
call 15 depth 3: r  4, c  2, off the grid, return 0
call 16 depth 3: r  3, c  1, g[16] is 1, from 0: different, return 0
call 17 depth 3: r  3, c  3, g[18] is 0, from 0: paint 7
call 18 depth 4: r  2, c  3, g[13] is 3, from 0: different, return 0
call 19 depth 4: r  4, c  3, off the grid, return 0
call 20 depth 4: r  3, c  2, g[17] is 7, from 0: different, return 0
call 21 depth 4: r  3, c  4, g[19] is 0, from 0: paint 7
call 22 depth 5: r  2, c  4, g[14] is 3, from 0: different, return 0
call 23 depth 5: r  4, c  4, off the grid, return 0
call 24 depth 5: r  3, c  3, g[18] is 7, from 0: different, return 0
call 25 depth 5: r  3, c  5, off the grid, return 0
call 26 depth 2: r  2, c  1, g[11] is 1, from 0: different, return 0
call 27 depth 2: r  2, c  3, g[13] is 3, from 0: different, return 0
call 28 depth 1: r  1, c  1, g[6] is 0, from 0: paint 7
call 29 depth 2: r  0, c  1, g[1] is 1, from 0: different, return 0
call 30 depth 2: r  2, c  1, g[11] is 1, from 0: different, return 0
call 31 depth 2: r  1, c  0, g[5] is 1, from 0: different, return 0
call 32 depth 2: r  1, c  2, g[7] is 7, from 0: different, return 0
call 33 depth 1: r  1, c  3, g[8] is 3, from 0: different, return 0
painted 8 cells in 33 calls
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc733-cost}

Time. Each cell is painted at most once, and a painted cell makes 4 calls, so the total number of calls is at most $4RC + 1$. Each call does a constant amount of work, so the time is $\Theta(RC)$, against $O((RC)^2)$ for the sweeping brute force.

Space. The only memory besides the grid is the call stack. The depth is the length of the longest chain of calls, which can reach the number of cells in the region. A picture whose cells are all the same colour can make the recursion $RC$ calls deep, so a 1000 by 1000 picture may overflow the call stack of a typical program. The remedy is to keep the cells to visit in an explicit stack or a queue, which gives the same $\Theta(RC)$ time with the memory on the heap.

Edge cases, each checked against the brute force:

- A grid of one cell is repainted, and the function returns 1.
- A new colour equal to the start colour returns 0 and changes nothing.
- A grid of 9 cells of one colour is repainted completely, and 9 is returned.
- A start on a wall: in the row 1 1 0 1 1, starting at column 3 with colour 1 and new colour 8 repaints 2 cells, because the 0 in the middle cuts the row.
- Diagonal cells are not connected: in the grid 0 7 7 / 0 0 7 / 7 0 0, starting at row 0, column 1 with colour 7 repaints 3 cells, and the 7 in the bottom left corner stays.


> [!NOTE] Interview corner
> **What to say aloud.** The grid is a graph with 4 neighbours per cell. I start a depth-first search from the start cell, and the new colour is the visited mark. Each cell is painted once, so the time is linear in the number of cells. I check the bounds before I read a cell, and I return at once when the new colour equals the old one.
>
> **Follow-ups.** Use a queue or an explicit stack when the grid is large. Include the 4 diagonal neighbours for 8-connectivity by adding four more calls. Count the regions by running the fill from every cell that still has a given colour.
>
> **Classic mistakes.** Leaving out the test on equal colours gives infinite recursion. Reading `g[r][c]` before the bounds test reads outside the array. Counting diagonal cells as neighbours repaints too much. Forgetting that the start cell itself must be painted gives a count that is too small by one.

<Quiz id="q2" />

<Quiz id="q3" />

## Fence around the land {#lc463}

Practise it on LeetCode: 463. Island Perimeter.

A map is a grid in which 1 is land and 0 is water. Every land cell is a unit square. A fence is built along each side of a land cell that touches water or the outside of the grid. The task is the total length of fence, counting a side as 1.

Our map has 4 rows and 5 columns, and the land forms a ring around a small lake at row 2, column 2:

```text
1 1 0 0 0
0 1 1 1 0
0 1 0 1 0
0 1 1 1 0
```

The map has 10 land cells. The sides along the lake count, because the lake is water. The answer is 20.

### Brute force {#lc463-brute}

Write down the 4 sides of every land cell, each as a number that names one line of the grid. A side that appears twice lies between two land cells, so it needs no fence. Compare every side with every other side and count the sides that appear once.

For $L$ land cells there are $4L$ sides, and comparing each with all others costs $\Theta(L^2)$. Our map gives 40 sides and 40 times 40 = 1600 comparisons. The program prints 20, the same answer the formula below gives.

<details><summary>Brute force program</summary>

```c title="fence_brute.c"
/* fence_brute.c: brute force. List the 4 unit sides of every land cell, each as a number that names one line of the grid.
   A side that appears twice lies between two land cells and needs no fence: compare every side with every other side. */
#include <stdio.h>

#define ROWS 4
#define COLS 5

int hline(int r, int c, int cols)        /* the horizontal line above cell (r, c) */
{
    return 2 * (r * (cols + 1) + c);
}

int vline(int r, int c, int cols)        /* the vertical line left of cell (r, c) */
{
    return 2 * (r * (cols + 1) + c) + 1;
}

int fence_brute(const int *g, int rows, int cols)
{
    int side[1600], n = 0, r, c, i, j, twice, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r * cols + c] == 1) {
                side[n++] = hline(r, c, cols);        /* top */
                side[n++] = hline(r + 1, c, cols);    /* bottom */
                side[n++] = vline(r, c, cols);        /* left */
                side[n++] = vline(r, c + 1, cols);    /* right */
            }
    for (i = 0; i < n; i++) {
        twice = 0;
        for (j = 0; j < n; j++)
            if (j != i && side[j] == side[i])
                twice = 1;
        if (!twice)
            count++;
    }
    return count;
}

int main(void)
{
    int g[ROWS * COLS] = { 1, 1, 0, 0, 0,
                           0, 1, 1, 1, 0,
                           0, 1, 0, 1, 0,
                           0, 1, 1, 1, 0 };
    printf("brute fence = %d\n", fence_brute(g, ROWS, COLS));
    return 0;
}
```

```text output-of="fence_brute.c"
brute fence = 20
```

</details>

### The key observation {#lc463-idea}

A land cell has 4 sides. If no neighbour were land, each cell would need all of them, which is 4 per cell. When two land cells share a side, that side is counted once by each of the two cells, and it needs no fence at all. So each pair of side-by-side land cells removes 2 from the count of 4 per cell.

$$\text{fence} = 4 \cdot \text{land} - 2 \cdot \text{shared}$$

Here `shared` is the number of pairs of side-by-side land cells. Each pair can be found exactly once by looking only at the cell above and the cell on the left of each land cell, because the other two neighbours of a pair are met when the scan reaches the second cell. The outside of the grid never needs a test: at row 0 there is no cell above, so no pair is found, and the border side stays in the count.

Nothing here follows a path from cell to cell. The problem asks about every land cell at once, so two nested loops are enough. On our map the formula gives $4 \cdot 10 - 2 \cdot 10 = 20$.

### The solution in C {#lc463-code}

The function `fence` scans the grid in row-major order. For each land cell it adds 1 to `land`. Then it adds 1 to `shared` if the cell above is land, and 1 more if the cell on the left is land. Both tests are guarded by `r > 0` and `c > 0`, so the grid is never read outside its bounds. The result is `4 * land - 2 * shared`.

The listing shows the function with the grid sizes it uses. The complete program, with the map and its output, is under it.

```c id="lc463-core"
#define ROWS 4
#define COLS 5

int fence(const int *g, int rows, int cols)
{
    int r, c, i, land = 0, shared = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            i = r * cols + c;
            if (g[i] == 1) {
                land++;
                if (r > 0 && g[i - cols] == 1)
                    shared++;           /* land above */
                if (c > 0 && g[i - 1] == 1)
                    shared++;           /* land on the left */
            }
        }
    return 4 * land - 2 * shared;
}
```

<details><summary>Full program</summary>

```c title="fence.c"
/* fence.c: length of fence needed around all the land (a side of a land cell that touches water or the outside of the grid). */
#include <stdio.h>

#define ROWS 4
#define COLS 5

int fence(const int *g, int rows, int cols)
{
    int r, c, i, land = 0, shared = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            i = r * cols + c;
            if (g[i] == 1) {
                land++;
                if (r > 0 && g[i - cols] == 1)
                    shared++;           /* land above */
                if (c > 0 && g[i - 1] == 1)
                    shared++;           /* land on the left */
            }
        }
    return 4 * land - 2 * shared;
}

int main(void)
{
    int g[ROWS * COLS] = { 1, 1, 0, 0, 0,
                           0, 1, 1, 1, 0,
                           0, 1, 0, 1, 0,
                           0, 1, 1, 1, 0 };
    printf("fence = %d\n", fence(g, ROWS, COLS));
    return 0;
}
```

</details>

```text id="lc463-out" output-of="fence.c"
fence = 20
```

<SeeLink src="verify/see/fence.c" output="lc463-out" label="Step through this in See" />

### Trace on our example {#lc463-trace}

The trace lists the land cells in scan order, with the running totals.

- Cell (0, 0) has no land above and none on the left, so `shared` stays 0.
- Cell (0, 1) has land on its left, so `shared` becomes 1.
- Cell (1, 1) has land above it, so `shared` becomes 2.
- Cells (1, 2) and (1, 3) each have land on the left, which brings `shared` to 3 and then 4.
- Cells (2, 1), (2, 3), (3, 1) and (3, 2) each add one, so `shared` reaches 8 at cell (3, 2).
- The last cell (3, 3) has land above it and land on its left, so it adds 2 and `shared` ends at 10.

With 10 land cells and 10 shared pairs the answer is $4 \cdot 10 - 2 \cdot 10 = 20$. The water cell at row 2, column 2 is never visited as land, and its four sides were left in the count, which is why the lake is fenced.

<details><summary>Trace of the run</summary>

```text id="lc463-trace" output-of="fence_trace.c"
cell (0, 0): land  1, up 0, left 0, shared  0
cell (0, 1): land  2, up 0, left 1, shared  1
cell (1, 1): land  3, up 1, left 0, shared  2
cell (1, 2): land  4, up 0, left 1, shared  3
cell (1, 3): land  5, up 0, left 1, shared  4
cell (2, 1): land  6, up 1, left 0, shared  5
cell (2, 3): land  7, up 1, left 0, shared  6
cell (3, 1): land  8, up 1, left 0, shared  7
cell (3, 2): land  9, up 0, left 1, shared  8
cell (3, 3): land 10, up 1, left 1, shared 10
4 * 10 - 2 * 10 = 20
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc463-cost}

The scan visits $RC$ cells and does at most 4 comparisons for each, so the time is $\Theta(RC)$. The variables `land`, `shared` and the indices are all the memory used, so the space is $\Theta(1)$. The brute force costs $\Theta(L^2)$. The result is at most $4RC$, which fits in an `int` for any grid that fits in memory.

Edge cases:

- A map with no land gives 0.
- One land cell gives 4.
- A row of 5 land cells gives $4 \cdot 5 - 2 \cdot 4 = 12$.
- A block of 3 by 3 land cells has 12 shared pairs and gives $4 \cdot 9 - 2 \cdot 12 = 12$.
- A ring of 8 land cells around one lake cell has 8 shared pairs and gives $4 \cdot 8 - 2 \cdot 8 = 16$.
- A chessboard pattern with 5 land cells that only touch at corners has no shared pairs and gives $4 \cdot 5 = 20$.


> [!NOTE] Interview corner
> **What to say aloud.** Each land cell has 4 sides. Two neighbouring land cells share a side that needs no fence, and the shared side was counted once by each of them, so I subtract 2 for every pair. To find every pair once I look only at the cell above and the cell on the left. One pass gives time linear in the number of cells and constant extra space.
>
> **Follow-ups.** Count the fence differently by adding 1 for every neighbour of a land cell that is water or outside the grid. To fence only the outer boundary and ignore lakes, flood the water from outside the grid as in the first problem and count the sides that touch it. To find several islands, run a search for each island.
>
> **Classic mistakes.** Subtracting 1 instead of 2 per shared pair. Testing all four neighbours and subtracting 2 each time, which counts every pair twice. Reading the cell above in row 0 or the cell on the left in column 0. Treating diagonal land as sharing a side.

<Quiz id="q5" />

## Two ways to use the grid {#close}

Both problems read a grid, and they differ in whether connectedness matters. The repaint problem asks which cells are connected to a start, so it needs a search: bounds test, colour test, paint, four calls, and the paint doubles as the visited mark. The fence problem asks only about neighbouring pairs, so two loops with an up test and a left test are enough. A useful habit before writing any grid code is to ask whether the answer depends on chains of cells or on single neighbouring pairs, since that decides between a search and a plain scan. Problems that ask how many separate regions a grid holds use the same fill from the first problem as their main step.
