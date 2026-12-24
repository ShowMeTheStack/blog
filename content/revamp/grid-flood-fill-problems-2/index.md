---
title: "Grid Flood Fill 2: Counting Islands and Biggest Island"
slug: "grid-flood-fill-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counts the separate patches of land on a grid map and finds the size of the biggest patch. Both use one scan of the grid and a depth-first flood that marks each patch once, in time proportional to the number of cells."
tags: [data-structures, algorithms, interview-problems, grid-flood-fill, c]
series: "Data Structures and Algorithms"
series_order: 117
teaches: [lc200-number-of-islands, lc695-max-area-of-island]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, grid-flood-fill-problems-1]
merged_from: []
---

[Grids as graphs](/graph-traversal#grids) showed that a map is a graph in disguise: every cell is a vertex, and two cells are joined when they touch on the left, right, above or below. [Flood fill](/graph-traversal#flood-fill) is a depth-first search on that graph, and [connected components](/graph-traversal#components) are counted by starting a new search from every vertex that no earlier search has reached. The [previous chapter](/grid-flood-fill-problems-1) used one flood from a given start cell. Here the start cell is not given, so the program has to find the starts itself.

Both problems use the same small tools. The four moves are kept in two tables, `dr` for the row change and `dc` for the column change, so the neighbour loop is a single loop over four directions. Every neighbour passes the same test, which can be said aloud as "inside the grid, land, still unseen". A separate array `seen` records the cells already reached, so the caller's grid stays unchanged.

The two problems are counting the separate patches of land on a map and measuring the biggest patch. They share one example, so the numbers can be compared.

## How many separate patches? {#lc200}

Practise it on LeetCode: 200. Number of Islands.

A map is a grid of cells, each holding 1 for land or 0 for water. Two land cells belong to the same patch when one can walk from the first to the second through land cells, stepping only up, down, left or right. Touching at a corner does not join cells. The task is to count the patches.

Our map has 4 rows and 5 columns. A cell is written as `(row,column)`, counting from 0:

```text
1 1 0 0 1
0 0 0 1 1
0 0 1 0 1
1 0 1 1 0
```

It holds 10 land cells in 4 patches. The first patch has the 2 cells in the top left corner. The second has 4 cells on the right: the top cell of the last column, the two cells below it, and the land cell to the left of the middle one. The third has 3 cells in the lower middle, and the fourth is the single land cell in the bottom left corner. The cell `(1,3)` and the cell `(2,2)` touch only at a corner, so they sit in different patches. The same holds for the cells `(2,4)` and `(3,3)`.

### Brute force {#lc200-brute}

A direct idea is to give every land cell a number of its own, its position in reading order, and then repeat a sweep over the whole grid in which every land cell takes the smallest number found among itself and its land neighbours. When a sweep changes nothing, all cells of one patch carry the same number, and the cells that still carry their own number are the first cells of their patches. Counting them gives the answer.

The method is correct because numbers only ever decrease and never cross water. It is slow because the smallest number moves only one cell per sweep around a bend, so a winding patch needs close to one sweep per cell. A grid with $n$ cells then costs about $n$ sweeps of $4n$ neighbour checks, which is $\Theta(n^2)$. A map of 100 by 100 cells has $n = 10^4$, and that is about $4 \times 10^8$ checks for a task that a single look at each cell can do.

<details><summary>Brute force program</summary>

```c title="count_patches_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Brute force: every land cell starts with its own
   number; again and again every land cell takes the
   smallest number among its land neighbours, until
   nothing changes. Patches = cells keeping own number.
   About (rows x cols) sweeps of rows x cols cells. */
int count_patches_brute(int rows, int cols,
                        int g[][MAXC])
{
    int lab[MAXR][MAXC], r, c, d, nr, nc, changed, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            lab[r][c] = g[r][c] ? r * cols + c : -1;
    do {
        changed = 0;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++)
                for (d = 0; d < 4; d++) {
                    nr = r + dr[d];
                    nc = c + dc[d];
                    if (lab[r][c] >= 0
                        && nr >= 0 && nr < rows
                        && nc >= 0 && nc < cols
                        && lab[nr][nc] >= 0
                        && lab[nr][nc] < lab[r][c]) {
                        lab[r][c] = lab[nr][nc];
                        changed = 1;
                    }
                }
    } while (changed);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (lab[r][c] == r * cols + c)
                count++;
    return count;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 0, 1},
        {0, 0, 0, 1, 1},
        {0, 0, 1, 0, 1},
        {1, 0, 1, 1, 0}
    };
    printf("%d patches\n", count_patches_brute(4, 5, g));
    return 0;
}
```

```text output-of="count_patches_brute.c"
4 patches
```

</details>

### The key observation {#lc200-idea}

Read the grid from top to bottom and from left to right. Every patch has a first cell in this reading order. When the scan arrives at a land cell that has not been seen, it must be the first cell of a patch no earlier cell belonged to, because any earlier cell of the same patch would already have flooded it. So the scan adds 1 to the count and floods the whole patch with depth-first search, marking every cell. The scan then skips those cells whenever it meets them again.

Two facts make this correct. First, the flood reaches every land cell of the patch, because from each cell it tries all four neighbours that are land and unseen, and a path through land is a chain of such steps. Second, the count after the scan has passed a cell equals the number of patches that have a cell before that position, and all their cells are marked. Each patch therefore adds exactly 1.

### The solution in C {#lc200-code}

The function `fill` does the flooding. It marks the cell it was called on, loops over the four directions with the guard "inside, land, not seen", and calls itself on each neighbour that passes. It returns the number of cells it painted, which this problem ignores. The caller `count_patches` first clears `seen`, then scans every cell. The test `g[r][c] && !seen[r][c]` picks out land that no flood has reached, and each such cell starts a flood and adds 1 to `count`. The listing shows `count_patches`, and the full program, with `fill` above it, is in the box below.

```c id="lc200-core"
/* g[r][c] is 1 for land, 0 for water. Counts
   the patches of land: land cells that touch
   left, right, up or down are one patch. */
int count_patches(int rows, int cols,
                  int g[][MAXC])
{
    int seen[MAXR][MAXC], r, c, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                fill(rows, cols, g, seen, r, c);
                count++;
            }
    return count;
}
```

<details><summary>Full program</summary>

```c title="count_patches.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Marks every land cell of the patch that
   contains (r, c). Returns the patch size. */
static int fill(int rows, int cols,
                int g[][MAXC],
                int seen[][MAXC], int r, int c)
{
    int size = 1, d, nr, nc;
    seen[r][c] = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] && !seen[nr][nc])
            size += fill(rows, cols, g,
                         seen, nr, nc);
    }
    return size;
}

/* g[r][c] is 1 for land, 0 for water. Counts
   the patches of land: land cells that touch
   left, right, up or down are one patch. */
int count_patches(int rows, int cols,
                  int g[][MAXC])
{
    int seen[MAXR][MAXC], r, c, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                fill(rows, cols, g, seen, r, c);
                count++;
            }
    return count;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 0, 1},
        {0, 0, 0, 1, 1},
        {0, 0, 1, 0, 1},
        {1, 0, 1, 1, 0}
    };
    printf("%d patches\n", count_patches(4, 5, g));
    return 0;
}
```

</details>

```text id="lc200-out" output-of="count_patches.c"
4 patches
```

<SeeLink src="verify/see/count_patches.c" output="lc200-out" label="Step through this in See" />

### Trace on our example {#lc200-trace}

The trace below follows the run on our map. It has one `scan` line for each of the 20 cells in reading order, and the floods are shown between them.

The scan reaches `(0,0)` first. It is land and unseen, so the count becomes 1 and a flood starts. The flood marks that cell, finds water below it and the grid edge above and to the left, and moves right into the cell `(0,1)`. From there every direction is water, the edge or the cell it came from, so the call returns 1, and the first call returns 2. Patch 1 has 2 cells. The scan then meets the second cell of this patch, sees `seen = 1` and skips it, and passes over two water cells.

At `(0,4)` the scan finds new land, so the count becomes 2. The flood goes down to `(1,4)`, then down again to `(2,4)`, which has water below and on its left and the edge on its right, and returns 1. Back at `(1,4)` it goes left to `(1,3)`, which returns 1 as well. The cell `(1,4)` therefore returns 1 + 1 + 1 = 3, and the cell `(0,4)` returns 1 + 3 = 4. Patch 2 has 4 cells. The scan skips every remaining cell of it.

The next new land is at `(2,2)`, which gives count 3. The flood moves down to `(3,2)`, then right to `(3,3)`, and patch 3 has 3 cells. The last new land is at `(3,0)`. All its neighbours are water or the edge, so patch 4 has 1 cell and the answer is 4. Every land cell was entered exactly once, so the flood entered 10 cells in total, and the scan visited all 20.

<details><summary>Trace of the run</summary>

```text id="lc200-trace" output-of="count_patches_trace.c"
scan (0,0): g = 1, seen = 0: new patch, count = 1
    enter (0,0) depth 0, seen[0][0] = 1
      up    (-1,0): off the grid
      down  (1,0): water
      left  (0,-1): off the grid
      right (0,1): land, new, go
      enter (0,1) depth 1, seen[0][1] = 1
        up    (-1,1): off the grid
        down  (1,1): water
        left  (0,0): land, already seen
        right (0,2): water
      leave (0,1) size 1
    leave (0,0) size 2
  patch 1 has 2 cells
scan (0,1): g = 1, seen = 1: land already in a patch, skip
scan (0,2): g = 0, seen = 0: water, skip
scan (0,3): g = 0, seen = 0: water, skip
scan (0,4): g = 1, seen = 0: new patch, count = 2
    enter (0,4) depth 0, seen[0][4] = 1
      up    (-1,4): off the grid
      down  (1,4): land, new, go
      enter (1,4) depth 1, seen[1][4] = 1
        up    (0,4): land, already seen
        down  (2,4): land, new, go
        enter (2,4) depth 2, seen[2][4] = 1
          up    (1,4): land, already seen
          down  (3,4): water
          left  (2,3): water
          right (2,5): off the grid
        leave (2,4) size 1
        left  (1,3): land, new, go
        enter (1,3) depth 2, seen[1][3] = 1
          up    (0,3): water
          down  (2,3): water
          left  (1,2): water
          right (1,4): land, already seen
        leave (1,3) size 1
        right (1,5): off the grid
      leave (1,4) size 3
      left  (0,3): water
      right (0,5): off the grid
    leave (0,4) size 4
  patch 2 has 4 cells
scan (1,0): g = 0, seen = 0: water, skip
scan (1,1): g = 0, seen = 0: water, skip
scan (1,2): g = 0, seen = 0: water, skip
scan (1,3): g = 1, seen = 1: land already in a patch, skip
scan (1,4): g = 1, seen = 1: land already in a patch, skip
scan (2,0): g = 0, seen = 0: water, skip
scan (2,1): g = 0, seen = 0: water, skip
scan (2,2): g = 1, seen = 0: new patch, count = 3
    enter (2,2) depth 0, seen[2][2] = 1
      up    (1,2): water
      down  (3,2): land, new, go
      enter (3,2) depth 1, seen[3][2] = 1
        up    (2,2): land, already seen
        down  (4,2): off the grid
        left  (3,1): water
        right (3,3): land, new, go
        enter (3,3) depth 2, seen[3][3] = 1
          up    (2,3): water
          down  (4,3): off the grid
          left  (3,2): land, already seen
          right (3,4): water
        leave (3,3) size 1
      leave (3,2) size 2
      left  (2,1): water
      right (2,3): water
    leave (2,2) size 3
  patch 3 has 3 cells
scan (2,3): g = 0, seen = 0: water, skip
scan (2,4): g = 1, seen = 1: land already in a patch, skip
scan (3,0): g = 1, seen = 0: new patch, count = 4
    enter (3,0) depth 0, seen[3][0] = 1
      up    (2,0): water
      down  (4,0): off the grid
      left  (3,-1): off the grid
      right (3,1): water
    leave (3,0) size 1
  patch 4 has 1 cells
scan (3,1): g = 0, seen = 0: water, skip
scan (3,2): g = 1, seen = 1: land already in a patch, skip
scan (3,3): g = 1, seen = 1: land already in a patch, skip
scan (3,4): g = 0, seen = 0: water, skip
answer 4
```

</details>

### Cost and edge cases {#lc200-cost}

Each cell is entered by `fill` at most once, because the `seen` mark is set on entry and the guard refuses marked cells. Each entry looks at 4 neighbours. The scan touches every cell once. For a grid of $R$ rows and $C$ columns the work is therefore $\Theta(RC)$, linear in the number of cells, against $\Theta((RC)^2)$ for the brute force. On our map the 10 entered land cells make 40 neighbour checks, and the trace prints exactly that many `up`, `down`, `left` and `right` lines.

The space is $\Theta(RC)$ for the `seen` array plus the recursion. The recursion goes as deep as the longest chain of new cells, which is the size of the patch in the worst case. A snake-shaped patch that fills a large grid makes the stack as deep as the number of cells. For big maps an explicit stack or a queue avoids this, as in [depth-first search with an explicit stack](/graph-traversal#dfs-iterative).

Edge cases follow from the same loop. An empty grid and a grid of only water both give 0, because no cell starts a flood. A grid that is one cell of land gives 1. A grid that is all land, such as 3 rows of 3 cells, is a single patch and gives 1. A ring of land around one water cell is also a single patch, so 8 land cells around a hole give 1. A chessboard pattern of 3 by 3 cells has 5 land cells and none touch each other on a side, so it gives 5.

> [!NOTE] Interview corner
>
> **Say aloud.** "I scan the grid in reading order. An unseen land cell is the first cell of a new patch, so I add 1 and flood the patch with DFS, marking every cell, and the scan skips marked cells later. Each cell is entered once, so the time is linear in the number of cells."
>
> **Follow-ups.** What if corners also join cells? Use 8 directions instead of 4, and our example drops from 4 patches to 3. How do you avoid the extra array? Write 0 into the grid as cells are visited, which saves memory and destroys the input, so say so. What if the recursion is too deep? Replace it with an explicit stack or a BFS queue. What about counting patches of water? Test for 0 instead of 1.
>
> **Classic mistakes.** Counting a cell on exit instead of marking it on entry, so that a neighbour re-enters it. Forgetting the bounds check before reading `g[nr][nc]`. Treating diagonal cells as neighbours when the problem says four directions. Starting the count at 1. Not clearing `seen` before the scan.

<Quiz id="q1" />

<Quiz id="q2" />

## How big is the biggest patch? {#lc695}

Practise it on LeetCode: 695. Max Area of Island.

Take the same map and ask for the number of cells in the biggest patch, or 0 when there is no land at all. The four patches have 2, 4, 3 and 1 cells, so the answer for our map is 4, the patch on the right. The scan meets the patch of 2 cells first and the biggest one second, so the program has to compare sizes as it goes.

### Brute force {#lc695-brute}

The brute force of the previous problem carries over. Run the same sweeps until every land cell carries the number of its patch, then count how many cells carry each number and keep the largest count. The counting costs one more pass over $n$ cells, so the total stays at $\Theta(n^2)$ for $n$ cells in the worst case, dominated by the sweeps.

<details><summary>Brute force program</summary>

```c title="largest_patch_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Brute force: every land cell starts with its own
   number; again and again every land cell takes the
   smallest number among its land neighbours, until
   nothing changes. Size of a patch = cells sharing a number.
   About (rows x cols) sweeps of rows x cols cells. */
int largest_patch_brute(int rows, int cols,
                        int g[][MAXC])
{
    int lab[MAXR][MAXC], r, c, d, nr, nc, changed, k, best = 0;
    int size[MAXR * MAXC];
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            lab[r][c] = g[r][c] ? r * cols + c : -1;
    do {
        changed = 0;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++)
                for (d = 0; d < 4; d++) {
                    nr = r + dr[d];
                    nc = c + dc[d];
                    if (lab[r][c] >= 0
                        && nr >= 0 && nr < rows
                        && nc >= 0 && nc < cols
                        && lab[nr][nc] >= 0
                        && lab[nr][nc] < lab[r][c]) {
                        lab[r][c] = lab[nr][nc];
                        changed = 1;
                    }
                }
    } while (changed);
    for (k = 0; k < rows * cols; k++)
        size[k] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (lab[r][c] >= 0 && ++size[lab[r][c]] > best)
                best = size[lab[r][c]];
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 0, 1},
        {0, 0, 0, 1, 1},
        {0, 0, 1, 0, 1},
        {1, 0, 1, 1, 0}
    };
    printf("biggest patch %d\n", largest_patch_brute(4, 5, g));
    return 0;
}
```

```text output-of="largest_patch_brute.c"
biggest patch 4
```

</details>

### The key observation {#lc695-idea}

The scan and the flood stay as they are. The only change is that the flood now reports how many cells it painted. A call to `fill` counts 1 for its own cell and adds the sizes returned by the calls it makes on its new neighbours. The scan keeps the maximum of the sizes it gets back.

This count is exact because a cell is marked on entry and entered once, so it contributes to exactly one returned value, and the value returned to the scan is the number of cells of that patch. The scan starts `best` at 0, so that a map without land returns 0.

### The solution in C {#lc695-code}

In the listing, `fill` is the function of the previous problem, and the difference is in the caller. Instead of adding 1 after each flood, `largest_patch` stores the returned size in `size` and updates `best` when `size` is larger. The full program with `fill` is in the box below.

```c id="lc695-core"
/* g[r][c] is 1 for land, 0 for water. Returns
   the size of the biggest patch of land
   (0 if there is no land). */
int largest_patch(int rows, int cols,
                  int g[][MAXC])
{
    int seen[MAXR][MAXC], r, c, size, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                size = fill(rows, cols, g,
                            seen, r, c);
                if (size > best)
                    best = size;
            }
    return best;
}
```

<details><summary>Full program</summary>

```c title="largest_patch.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Marks every land cell of the patch that
   contains (r, c). Returns the patch size. */
static int fill(int rows, int cols,
                int g[][MAXC],
                int seen[][MAXC], int r, int c)
{
    int size = 1, d, nr, nc;
    seen[r][c] = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] && !seen[nr][nc])
            size += fill(rows, cols, g,
                         seen, nr, nc);
    }
    return size;
}

/* g[r][c] is 1 for land, 0 for water. Returns
   the size of the biggest patch of land
   (0 if there is no land). */
int largest_patch(int rows, int cols,
                  int g[][MAXC])
{
    int seen[MAXR][MAXC], r, c, size, best = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                size = fill(rows, cols, g,
                            seen, r, c);
                if (size > best)
                    best = size;
            }
    return best;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 1, 0, 0, 1},
        {0, 0, 0, 1, 1},
        {0, 0, 1, 0, 1},
        {1, 0, 1, 1, 0}
    };
    printf("biggest patch %d\n",
           largest_patch(4, 5, g));
    return 0;
}
```

</details>

```text id="lc695-out" output-of="largest_patch.c"
biggest patch 4
```

<SeeLink src="verify/see/largest_patch.c" output="lc695-out" label="Step through this in See" />

### Trace on our example {#lc695-trace}

The trace is the same walk as before with two additions: each `leave` line shows the size that the call hands back, and each finished flood prints the patch size and the best so far.

Patch 1 has 2 cells, so `best` becomes 2. Patch 2 is the interesting one. The call for `(2,4)` returns 1, and so does the call for `(1,3)`. The call for `(1,4)` returns 1 + 1 + 1 = 3, and the call for `(0,4)` returns 1 + 3 = 4, so `best` becomes 4. Patch 3 has 3 cells and `best` stays at 4. Patch 4 has 1 cell, and `best` stays at 4. The program prints 4.

<details><summary>Trace of the run</summary>

```text id="lc695-trace" output-of="largest_patch_trace.c"
scan (0,0): g = 1, seen = 0: new patch number 1
    enter (0,0) depth 0, seen[0][0] = 1
      up    (-1,0): off the grid
      down  (1,0): water
      left  (0,-1): off the grid
      right (0,1): land, new, go
      enter (0,1) depth 1, seen[0][1] = 1
        up    (-1,1): off the grid
        down  (1,1): water
        left  (0,0): land, already seen
        right (0,2): water
      leave (0,1) size 1
    leave (0,0) size 2
  patch 1 has 2 cells, best = 2
scan (0,1): g = 1, seen = 1: land already in a patch, skip
scan (0,2): g = 0, seen = 0: water, skip
scan (0,3): g = 0, seen = 0: water, skip
scan (0,4): g = 1, seen = 0: new patch number 2
    enter (0,4) depth 0, seen[0][4] = 1
      up    (-1,4): off the grid
      down  (1,4): land, new, go
      enter (1,4) depth 1, seen[1][4] = 1
        up    (0,4): land, already seen
        down  (2,4): land, new, go
        enter (2,4) depth 2, seen[2][4] = 1
          up    (1,4): land, already seen
          down  (3,4): water
          left  (2,3): water
          right (2,5): off the grid
        leave (2,4) size 1
        left  (1,3): land, new, go
        enter (1,3) depth 2, seen[1][3] = 1
          up    (0,3): water
          down  (2,3): water
          left  (1,2): water
          right (1,4): land, already seen
        leave (1,3) size 1
        right (1,5): off the grid
      leave (1,4) size 3
      left  (0,3): water
      right (0,5): off the grid
    leave (0,4) size 4
  patch 2 has 4 cells, best = 4
scan (1,0): g = 0, seen = 0: water, skip
scan (1,1): g = 0, seen = 0: water, skip
scan (1,2): g = 0, seen = 0: water, skip
scan (1,3): g = 1, seen = 1: land already in a patch, skip
scan (1,4): g = 1, seen = 1: land already in a patch, skip
scan (2,0): g = 0, seen = 0: water, skip
scan (2,1): g = 0, seen = 0: water, skip
scan (2,2): g = 1, seen = 0: new patch number 3
    enter (2,2) depth 0, seen[2][2] = 1
      up    (1,2): water
      down  (3,2): land, new, go
      enter (3,2) depth 1, seen[3][2] = 1
        up    (2,2): land, already seen
        down  (4,2): off the grid
        left  (3,1): water
        right (3,3): land, new, go
        enter (3,3) depth 2, seen[3][3] = 1
          up    (2,3): water
          down  (4,3): off the grid
          left  (3,2): land, already seen
          right (3,4): water
        leave (3,3) size 1
      leave (3,2) size 2
      left  (2,1): water
      right (2,3): water
    leave (2,2) size 3
  patch 3 has 3 cells, best = 4
scan (2,3): g = 0, seen = 0: water, skip
scan (2,4): g = 1, seen = 1: land already in a patch, skip
scan (3,0): g = 1, seen = 0: new patch number 4
    enter (3,0) depth 0, seen[3][0] = 1
      up    (2,0): water
      down  (4,0): off the grid
      left  (3,-1): off the grid
      right (3,1): water
    leave (3,0) size 1
  patch 4 has 1 cells, best = 4
scan (3,1): g = 0, seen = 0: water, skip
scan (3,2): g = 1, seen = 1: land already in a patch, skip
scan (3,3): g = 1, seen = 1: land already in a patch, skip
scan (3,4): g = 0, seen = 0: water, skip
biggest patch 4
```

</details>

### Cost and edge cases {#lc695-cost}

The cost is the same as for counting. Each cell is entered once and checks 4 neighbours, so the time is $\Theta(RC)$ for $R$ rows and $C$ columns, and the space is $\Theta(RC)$ for `seen` and the recursion.

For the edge cases, an empty grid and a grid of only water give 0, because `best` starts at 0 and no flood runs. A single land cell gives 1. A 3 by 3 grid of land gives 9. The ring of 8 land cells around a hole gives 8, because the hole is water and does not count. A chessboard of single cells gives 1, and a long winding patch gives its full length, which is 17 for a snake that fills a 5 by 5 grid except for 8 water cells.

> [!NOTE] Interview corner
>
> **Say aloud.** "It is the same scan, but the flood returns the size of the patch: 1 for the cell itself plus what its new neighbours return. I keep the maximum over the patches. Each patch is flooded once, so it is still linear."
>
> **Follow-ups.** Return the cells and not only the size? Record each cell in an array during `fill`, or remember the start cell of the best patch and flood it again. The biggest patch of water? Flood cells with value 0. The smallest non-empty patch? Keep the minimum of the positive sizes. The BFS version? Use a queue and count cells as they leave it.
>
> **Classic mistakes.** Starting `best` at 1, which breaks the all-water grid whose answer is 0. Starting each cell's size at 0 and forgetting to count the cell itself. Setting the seen mark after the recursive calls, so that a cell can be entered twice and counted twice. Comparing the size with the patch number by mistake. Forgetting that a patch of 1 cell is a patch.

<Quiz id="q3" />

## What the two problems share {#shared}

Both problems are the component count of [graph traversal](/graph-traversal#components), played on a grid. The scan visits the cells in reading order, an unseen land cell starts a new patch, and a depth-first flood marks the patch so that it is never started again. Counting the starts gives the number of patches. Letting the flood return the number of cells it painted gives the size of each patch, and the largest of those sizes is the second answer. Both run in $\Theta(RC)$ time on an $R$ by $C$ grid, because every cell is entered at most once, while the repeated-sweep brute force needs $\Theta((RC)^2)$.

The habits that carry over to other grid problems are the two direction tables, the guard "inside, land, still unseen", marking a cell on entry, and starting a size at 1 for the cell itself.

<Quiz id="q4" />
