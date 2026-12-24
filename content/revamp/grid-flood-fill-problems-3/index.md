---
title: "Grid Flood Fill 3: Counting Ships on a Board and Counting Distinct Island Shapes"
slug: "grid-flood-fill-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two grid problems that start from flood fill and add one idea each: counting ships in a single pass with no extra memory, and counting distinct island shapes with a path signature."
tags: [data-structures, algorithms, interview-problems, grid-flood-fill, c]
series: "Data Structures and Algorithms"
series_order: 118
teaches: [lc419-battleships-in-a-board, lc694-number-of-distinct-islands]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, grid-flood-fill-problems-2]
merged_from: []
---

Grid problems are graph problems in disguise: every cell is a vertex, and the cells that touch up, down, left or right are its neighbours. The chapter on [graph traversal](/graph-traversal#flood-fill) shows how a scan over the grid plus a depth-first flood counts the patches, and [Grid Flood Fill 2](/grid-flood-fill-problems-2#lc200) uses the same recipe to count islands and measure the biggest one. The scan visits cells in reading order (row by row, left to right), and an unvisited land cell starts a new patch. The flood can also hand something back to the scan: the size of the patch in the previous chapter, the path it walked in this one.

This chapter has two problems. The first is a board of ships where a promise about the ships lets us count them in one pass without any extra memory. The second is a map of islands where we count how many different shapes occur, by writing down the walk of the flood as a string.

## How many ships are on the board? {#lc419}

Practise it on LeetCode: 419. Battleships in a Board.

A board has 4 rows and 6 columns. A cell holds 1 if it is part of a ship and 0 if it is water. Every ship is a straight line of one or more cells, either horizontal or vertical, and two ships never touch along a side: between any two ships there is water. They may meet at a corner. We have to count the ships.

```text
1 0 0 1 0 0
1 0 0 1 0 1
1 0 0 0 0 0
0 0 1 1 1 0
```

There are 9 ship cells and 4 ships. Ship A is the vertical line of 3 cells in column 0, ship B is the vertical line of 2 cells in column 3, ship C is the single cell in row 1, column 5, and ship D is the horizontal line of 3 cells in row 3. A single cell is a ship of length 1, so it counts. Counting the ship cells gives 9, which is the wrong answer: the question asks for ships, and a ship of three cells counts once.

Interviewers usually add a condition after the first solution: do it in one pass over the board, with no extra memory, and without changing the board.

### Brute force {#lc419-brute}

The direct approach ignores the promise and treats the board like the maps of the previous chapter. Scan every cell; when an unvisited ship cell turns up, count one more ship and flood the whole ship with a depth-first search, marking its cells in a `seen` array so they are not counted again.

Each cell is entered once, so the time is proportional to the number of cells, $rows \times cols$. The cost is memory: the `seen` array has one entry per cell, and the recursion goes as deep as the longest ship. On a board of 1000 rows and 1000 columns that is a million entries of bookkeeping for a count that, as the next section shows, needs none.

<details><summary>Brute force program</summary>

```c title="count_ships_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Marks every cell of the ship that contains (r, c). */
static void flood(int rows, int cols, int g[][MAXC],
                  int seen[][MAXC], int r, int c)
{
    int d, nr, nc;
    seen[r][c] = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] && !seen[nr][nc])
            flood(rows, cols, g, seen, nr, nc);
    }
}

/* Brute force: count the ships as patches of touching
   cells, flooding each one with DFS (the idea of the
   last episode). Correct, but it needs a seen array
   of rows x cols cells and a recursion as deep as
   the longest ship. */
int count_ships_brute(int rows, int cols, int g[][MAXC])
{
    int seen[MAXR][MAXC], r, c, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                flood(rows, cols, g, seen, r, c);
                count++;
            }
    return count;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 0, 0, 1, 0, 0},
        {1, 0, 0, 1, 0, 1},
        {1, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 1, 0}
    };
    printf("%d ships\n", count_ships_brute(4, 6, g));
    return 0;
}
```

```text output-of="count_ships_brute.c"
4 ships
```

</details>

### The key observation {#lc419-idea}

Every ship has exactly one first cell in reading order: the top cell of a vertical ship and the left cell of a horizontal one. A cell is the first cell of its ship exactly when it is a ship cell and the cell above it is not a ship cell and the cell to its left is not a ship cell. The count of ships is therefore the count of cells that pass this test.

The argument uses both parts of the promise. Ships are straight, so every cell of a ship other than the first has a cell of the same ship directly above it (vertical ship) or directly to its left (horizontal ship), and the test rejects it. Ships never touch along a side, so the cell above or to the left of a first cell cannot belong to a different ship, and the test accepts it. Each ship is counted once, at its first cell, and nothing else is counted.

The method depends on the promise. A bent ship made of the cells (0,1), (1,0) and (1,1) would be counted twice, because both (0,1) and (1,0) pass the test, and two ships placed end to end would be read as one. If the promise is dropped, the flood fill above is the right tool.

<Quiz id="q1" />

### The solution in C {#lc419-code}

The function is a single double loop. The order of the conditions inside the `if` matters: `r == 0` is tested before `g[r - 1][c]` is read, and C evaluates `||` from left to right and stops as soon as the result is known, so row `-1` is never touched. The same holds for the column test.

```c id="lc419-core"
#define MAXR 10
#define MAXC 10

/* g[r][c] is 1 for a ship cell, 0 for water. Every
   ship is a straight line of cells, 1 x k or k x 1,
   and two ships never touch (up, down, left, right).
   Counts the ships in one pass with no extra memory:
   a ship is counted at its first cell, the one with
   no ship cell above it and none to its left. */
int count_ships(int rows, int cols, int g[][MAXC])
{
    int r, c, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c]
                && (r == 0 || !g[r - 1][c])
                && (c == 0 || !g[r][c - 1]))
                count++;
    return count;
}
```

<details><summary>Full program</summary>

```c title="count_ships.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

/* g[r][c] is 1 for a ship cell, 0 for water. Every
   ship is a straight line of cells, 1 x k or k x 1,
   and two ships never touch (up, down, left, right).
   Counts the ships in one pass with no extra memory:
   a ship is counted at its first cell, the one with
   no ship cell above it and none to its left. */
int count_ships(int rows, int cols, int g[][MAXC])
{
    int r, c, count = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c]
                && (r == 0 || !g[r - 1][c])
                && (c == 0 || !g[r][c - 1]))
                count++;
    return count;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 0, 0, 1, 0, 0},
        {1, 0, 0, 1, 0, 1},
        {1, 0, 0, 0, 0, 0},
        {0, 0, 1, 1, 1, 0}
    };
    printf("%d ships\n", count_ships(4, 6, g));
    return 0;
}
```

</details>

```text id="lc419-out" output-of="count_ships.c"
4 ships
```

<SeeLink src="verify/see/count_ships.c" output="lc419-out" label="Step through this in See" />

### Trace on our example {#lc419-trace}

The trace has one line per scanned cell, in reading order. Water cells are skipped. For a ship cell the line says what lies above it and to its left, and then whether it is the first cell of a ship.

The scan reaches (0,0) first. It is a ship cell, and both neighbours that the test needs are off the board, so it starts ship A and the count becomes 1. At (0,3) the cell above is off the board and the cell to the left is water, so ship B starts and the count becomes 2.

In the second row, (1,0) has a ship cell above it, so it is the second cell of ship A and is skipped. The same happens at (1,3) for ship B. At (1,5) both neighbours are water, so the single-cell ship C is counted and the count is 3. In row 2 only (2,0) is a ship cell, and it has ship A above it.

In the last row the scan meets (3,2) with water above and to the left, which starts ship D and makes the count 4. The cells (3,3) and (3,4) each have a ship cell to their left and are skipped. The scan ends after 24 cells with the answer 4. Of the 9 ship cells, 4 passed the test and 5 were skipped.

<details><summary>Trace of the run</summary>

```text id="lc419-trace" output-of="count_ships_trace.c"
scan (0,0): ship cell, above off the board, left off the board: first cell of a ship, count = 1
scan (0,1): water, skip
scan (0,2): water, skip
scan (0,3): ship cell, above off the board, left water: first cell of a ship, count = 2
scan (0,4): water, skip
scan (0,5): water, skip
scan (1,0): ship cell, above ship, left off the board: not the first cell, skip
scan (1,1): water, skip
scan (1,2): water, skip
scan (1,3): ship cell, above ship, left water: not the first cell, skip
scan (1,4): water, skip
scan (1,5): ship cell, above water, left water: first cell of a ship, count = 3
scan (2,0): ship cell, above ship, left off the board: not the first cell, skip
scan (2,1): water, skip
scan (2,2): water, skip
scan (2,3): water, skip
scan (2,4): water, skip
scan (2,5): water, skip
scan (3,0): water, skip
scan (3,1): water, skip
scan (3,2): ship cell, above water, left water: first cell of a ship, count = 4
scan (3,3): ship cell, above water, left ship: not the first cell, skip
scan (3,4): ship cell, above water, left ship: not the first cell, skip
scan (3,5): water, skip
answer 4
```

</details>

### Cost and edge cases {#lc419-cost}

The loop looks at each of the 24 cells once, and a cell needs at most three tests: is it a ship cell, is the cell above water, is the cell to the left water. For a board with $R$ rows and $C$ columns the work is at most $3RC$ tests, so the time is $\Theta(RC)$. The function keeps only the two loop counters and the count, so the extra space is $\Theta(1)$, and the board is only read. The flood-fill version takes the same time but also $\Theta(RC)$ memory for `seen` and a recursion as deep as the longest ship.

Edge cases that the function handles correctly:

- A board with no rows, or a board of all water, gives 0.
- A single ship cell gives 1.
- A full row of 5 ship cells is one ship, and so is a full column of 4.
- Single cells that touch only at corners, such as the five cells of a chessboard pattern on a 3 by 3 board, are 5 separate ships, because the test looks only at the cells above and to the left, and a diagonal neighbour is neither.
- A horizontal ship and a vertical ship that meet at a corner are 2 ships.
- Reading `g[r - 1][c]` in row 0 or `g[r][c - 1]` in column 0 would read outside the board, which is why the guards come first.

> [!NOTE] Interview corner
> **Say aloud.** "Flood fill counts the ships in linear time but needs a `seen` array. The ships are straight and never touch, so each ship has one top-left cell: a ship cell with no ship above it and none to its left. I count those in one pass, with constant extra space, and the board stays unchanged."
>
> **Follow-ups.**
> - What if ships can be bent or can touch? The promise is gone, so use the flood fill.
> - How would you find the length of the longest ship? From each first cell, walk down or to the right while the cells are ship cells. The walks add up to at most the number of cells.
> - May the board be changed? Then each ship can be erased by writing 0 along it, which avoids `seen`, but it destroys the input, and the first-cell rule is simpler.
> - Could the last cell be counted instead of the first? Yes: a ship cell with no ship cell below it and none to its right. The proof is the same.
>
> **Classic mistakes.** Reading the cell above in row 0 before testing the row. Counting ship cells instead of ships. Mixing the two rules (above and left for some cells, below and right for others), which counts a ship twice. Forgetting that a single cell is a ship. Using 8 directions in the flood fill, which merges ships that touch at a corner.

<Quiz id="q2" />

## How many different island shapes? {#lc694}

Practise it on LeetCode: 694. Number of Distinct Islands.

A map has 5 rows and 6 columns, with 1 for land and 0 for water. An island is a patch of land cells that touch up, down, left or right, as in the previous chapter. Two islands have the same shape when one can be slid onto the other without turning or flipping it. We have to count the different shapes.

```text
1 0 0 1 0 0
1 1 0 1 1 0
0 0 0 0 0 1
1 1 0 0 0 1
0 0 0 1 0 0
```

In reading order the map has 5 islands. Island 1 is the L-shaped group (0,0), (1,0), (1,1). Island 2 is the same L slid 3 columns to the right: (0,3), (1,3), (1,4). Island 3 is a vertical bar of 2 cells, (2,5) and (3,5). Island 4 is a horizontal bar of 2 cells, (3,0) and (3,1). Island 5 is the single cell (4,3). The two bars would match if turning were allowed, but here they are different shapes, so the map has 4 different shapes.

### Brute force {#lc694-brute}

The definition suggests a direct method. Number the islands with a flood and remember the first cell and the size of each. Then, for every island, look through the earlier islands of the same size and test whether it is an exact copy: shift every cell of the island by the difference of the two first cells and check that each one lands on a cell of the other island. An island with no earlier twin is a new shape.

This is correct by definition, since "same shape" means "slides onto". The cost is the problem. One copy test scans the whole grid, which is $rows \times cols$ steps, and it runs for every pair of islands. With $k$ islands there can be about $k^2/2$ pairs, and $k$ can be as large as half the number of cells, for instance on a chessboard pattern. On a 50 by 50 map there are 2500 cells and up to 1250 islands, about 780,000 pairs, and each pair test scans 2500 cells: nearly 2 billion steps.

<details><summary>Brute force program</summary>

```c title="distinct_shapes_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10
#define MAXCELLS (MAXR * MAXC)

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Writes the number id into every cell of the island
   that contains (r, c). */
static void number(int rows, int cols, int g[][MAXC],
                   int lab[][MAXC], int r, int c, int id)
{
    int d, nr, nc;
    lab[r][c] = id;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] && !lab[nr][nc])
            number(rows, cols, g, lab, nr, nc, id);
    }
}

/* 1 if every cell of island a, moved by (sr, sc),
   lands on a cell of island b. */
static int copy_of(int rows, int cols, int lab[][MAXC],
                   int a, int b, int sr, int sc)
{
    int r, c, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (lab[r][c] == a) {
                nr = r + sr;
                nc = c + sc;
                if (nr < 0 || nr >= rows
                    || nc < 0 || nc >= cols
                    || lab[nr][nc] != b)
                    return 0;
            }
    return 1;
}

/* Brute force: number the islands 1, 2, 3 ... with a
   flood, remember each one's first cell and size. Then
   for every island look for an EARLIER island of the
   same size that is an exact copy: move every cell by
   the difference of the two first cells and check that
   it lands on the other island. Islands without an
   earlier twin are the distinct shapes. */
int distinct_shapes_brute(int rows, int cols,
                          int g[][MAXC])
{
    int lab[MAXR][MAXC], fr[MAXCELLS + 1], fc[MAXCELLS + 1];
    int size[MAXCELLS + 1], r, c, n = 0, a, b, kinds = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            lab[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !lab[r][c]) {
                n++;
                fr[n] = r;
                fc[n] = c;
                size[n] = 0;
                number(rows, cols, g, lab, r, c, n);
            }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (lab[r][c])
                size[lab[r][c]]++;
    for (a = 1; a <= n; a++) {
        for (b = 1; b < a; b++)
            if (size[a] == size[b]
                && copy_of(rows, cols, lab, a, b,
                           fr[b] - fr[a], fc[b] - fc[a]))
                break;
        if (b == a)
            kinds++;
    }
    return kinds;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 0, 0, 1, 0, 0},
        {1, 1, 0, 1, 1, 0},
        {0, 0, 0, 0, 0, 1},
        {1, 1, 0, 0, 0, 1},
        {0, 0, 0, 1, 0, 0}
    };
    printf("%d shapes\n", distinct_shapes_brute(5, 6, g));
    return 0;
}
```

```text output-of="distinct_shapes_brute.c"
4 shapes
```

</details>

### The key observation {#lc694-idea}

The flood from the first cell of an island always tries the neighbours in the same order: up, down, left, right. The moves it makes depend only on where the cells lie relative to each other. They do not depend on where the island lies on the map. So we write the moves down: a letter U, D, L or R for every step into a new cell, and the letter B each time a call returns to the cell it came from. Two islands of the same shape produce the same string, and two different shapes produce different strings. The answer is the number of different strings.

Starting at the first cell in reading order is fair because it is the topmost cell of the island, and the leftmost among those. Sliding one island onto another moves the first cell onto the first cell.

The letter B is needed. Without it the L-shape (down, then right) and a shape whose flood goes down, comes back and then goes right would both read DR. With the B's, the string is a complete record of the flood's tree, and a tree grown from a fixed start with a fixed neighbour order fixes the offset of every cell from the start, so different shapes cannot give the same string.

A single cell makes no move at all, so its signature is the empty string. It is still a shape and is counted.

<Quiz id="q3" />

### The solution in C {#lc694-code}

The flood is a function `walk`, which sits in the full program below the listing. It appends to the signature through a pointer to its length, so that every recursive call writes to the same string. The array `move` lists the letters in the same order as the direction tables, so `move[d]` is the letter for direction `d`. The function `distinct_shapes` keeps a table `shape` with one row per distinct signature found so far.

The first part of `distinct_shapes` declares the table of stored signatures and clears the `seen` array. A signature has at most two letters per cell, so `SIGLEN` leaves room for that and for the terminating zero character.

```c id="lc694-core"
/* g[r][c] is 1 for land, 0 for water. Counts the
   different island shapes: two islands have the
   same shape when one can be slid onto the other
   without turning or flipping it. */
int distinct_shapes(int rows, int cols, int g[][MAXC])
{
    static char shape[MAXCELLS][SIGLEN];
    char sig[SIGLEN];
    int seen[MAXR][MAXC], r, c, k, len, kinds = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
```

The second part is the scan. For each new island it clears `len`, runs the walk, closes the string, and compares it with every stored signature using `strcmp`. If the loop over `k` runs to the end, no stored signature matched, and the new one is copied into the table. The comparison is a linear search, which is short and fine for interview sizes. A hash set of strings, a structure that finds a stored string in about one step, would speed up the lookup for large maps.

```c id="lc694-core2"
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                len = 0;
                walk(rows, cols, g, seen, r, c,
                     sig, &len);
                sig[len] = '\0';
                for (k = 0; k < kinds; k++)
                    if (strcmp(shape[k], sig) == 0)
                        break;
                if (k == kinds)
                    strcpy(shape[kinds++], sig);
            }
    return kinds;
}
```

<details><summary>Full program</summary>

```c title="distinct_shapes.c"
#include <stdio.h>
#include <string.h>

#define MAXR 10
#define MAXC 10
#define MAXCELLS (MAXR * MAXC)
#define SIGLEN (2 * MAXCELLS + 1)

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};
static const char move[4] = {'U', 'D', 'L', 'R'};

/* Floods the island of (r, c) and writes its path
   signature into sig: the letter of every move the
   flood takes, and a B whenever a call returns.
   Two islands have the same shape exactly when
   their signatures are equal. */
static void walk(int rows, int cols, int g[][MAXC],
                 int seen[][MAXC], int r, int c,
                 char sig[], int *len)
{
    int d, nr, nc;
    seen[r][c] = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] && !seen[nr][nc]) {
            sig[(*len)++] = move[d];
            walk(rows, cols, g, seen, nr, nc,
                 sig, len);
            sig[(*len)++] = 'B';
        }
    }
}

/* g[r][c] is 1 for land, 0 for water. Counts the
   different island shapes: two islands have the
   same shape when one can be slid onto the other
   without turning or flipping it. */
int distinct_shapes(int rows, int cols, int g[][MAXC])
{
    static char shape[MAXCELLS][SIGLEN];
    char sig[SIGLEN];
    int seen[MAXR][MAXC], r, c, k, len, kinds = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            seen[r][c] = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] && !seen[r][c]) {
                len = 0;
                walk(rows, cols, g, seen, r, c,
                     sig, &len);
                sig[len] = '\0';
                for (k = 0; k < kinds; k++)
                    if (strcmp(shape[k], sig) == 0)
                        break;
                if (k == kinds)
                    strcpy(shape[kinds++], sig);
            }
    return kinds;
}

int main(void)
{
    int g[MAXR][MAXC] = {
        {1, 0, 0, 1, 0, 0},
        {1, 1, 0, 1, 1, 0},
        {0, 0, 0, 0, 0, 1},
        {1, 1, 0, 0, 0, 1},
        {0, 0, 0, 1, 0, 0}
    };
    printf("%d shapes\n", distinct_shapes(5, 6, g));
    return 0;
}
```

</details>

```text id="lc694-out" output-of="distinct_shapes.c"
4 shapes
```

<SeeLink src="verify/see/distinct_shapes.c" output="lc694-out" label="Step through this in See" />

### Trace on our example {#lc694-trace}

The trace shows every call of `walk`: a line for `enter`, one line per neighbour that is tested, and the signature after each move and each return.

Island 1 starts at (0,0). Up is off the grid. Down is (1,0), which is new land, so the letter D is appended and the walk enters (1,0). From there up is the cell just left, down is water, left is off the grid, and right is (1,1), new land, so R is appended. At (1,1) the four neighbours are water or already seen, so the call returns and B is appended. Back in (1,0) nothing is left, so it returns as well, a second B. The signature of island 1 is DRBB. It is the first one, so it is stored as shape 0 and the count of shapes is 1.

Island 2 starts at (0,3) and does exactly the same walk, D, R, B, B, even though the cells lie 3 columns to the right. The signature DRBB equals shape 0, so the number of shapes stays 1.

Island 3 starts at (2,5). Its only new neighbour is the cell below, so the signature is DB. It differs from DRBB, so it is stored as shape 1 and the count becomes 2. Island 4 starts at (3,0) and its only new neighbour is on the right, so the signature is RB. It differs from both stored signatures and becomes shape 2, count 3.

Island 5 is the single cell (4,3). No move is made, the signature is empty, and it differs from all three stored ones, so it becomes shape 3 and the count is 4. The answer is 4.

<details><summary>Trace of the run</summary>

```text id="lc694-trace" output-of="distinct_shapes_trace.c"
scan (0,0): land, not seen: island 1 starts here
    enter (0,0) depth 0
      up    (-1,0): off the grid
      down  (1,0): land, new, go: sig = "D"
      enter (1,0) depth 1
        up    (0,0): land, already seen
        down  (2,0): water
        left  (1,-1): off the grid
        right (1,1): land, new, go: sig = "DR"
        enter (1,1) depth 2
          up    (0,1): water
          down  (2,1): water
          left  (1,0): land, already seen
          right (1,2): water
        back to (1,0): sig = "DRB"
      back to (0,0): sig = "DRBB"
      left  (0,-1): off the grid
      right (0,1): water
  island 1 signature "DRBB" (4 chars)
  new shape, stored as shape 0, kinds = 1
scan (0,3): land, not seen: island 2 starts here
    enter (0,3) depth 0
      up    (-1,3): off the grid
      down  (1,3): land, new, go: sig = "D"
      enter (1,3) depth 1
        up    (0,3): land, already seen
        down  (2,3): water
        left  (1,2): water
        right (1,4): land, new, go: sig = "DR"
        enter (1,4) depth 2
          up    (0,4): water
          down  (2,4): water
          left  (1,3): land, already seen
          right (1,5): water
        back to (1,3): sig = "DRB"
      back to (0,3): sig = "DRBB"
      left  (0,2): water
      right (0,4): water
  island 2 signature "DRBB" (4 chars)
  compare with shape 0 "DRBB": equal
  same shape as shape 0, kinds stays 1
scan (2,5): land, not seen: island 3 starts here
    enter (2,5) depth 0
      up    (1,5): water
      down  (3,5): land, new, go: sig = "D"
      enter (3,5) depth 1
        up    (2,5): land, already seen
        down  (4,5): water
        left  (3,4): water
        right (3,6): off the grid
      back to (2,5): sig = "DB"
      left  (2,4): water
      right (2,6): off the grid
  island 3 signature "DB" (2 chars)
  compare with shape 0 "DRBB": different
  new shape, stored as shape 1, kinds = 2
scan (3,0): land, not seen: island 4 starts here
    enter (3,0) depth 0
      up    (2,0): water
      down  (4,0): water
      left  (3,-1): off the grid
      right (3,1): land, new, go: sig = "R"
      enter (3,1) depth 1
        up    (2,1): water
        down  (4,1): water
        left  (3,0): land, already seen
        right (3,2): water
      back to (3,0): sig = "RB"
  island 4 signature "RB" (2 chars)
  compare with shape 0 "DRBB": different
  compare with shape 1 "DB": different
  new shape, stored as shape 2, kinds = 3
scan (4,3): land, not seen: island 5 starts here
    enter (4,3) depth 0
      up    (3,3): water
      down  (5,3): off the grid
      left  (4,2): water
      right (4,4): water
  island 5 signature "" (0 chars)
  compare with shape 0 "DRBB": different
  compare with shape 1 "DB": different
  compare with shape 2 "RB": different
  new shape, stored as shape 3, kinds = 4
answer 4
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc694-cost}

The flood enters every land cell once and checks 4 neighbours, so all the floods together take $\Theta(RC)$ time for $R$ rows and $C$ columns. A signature has at most two letters per land cell of its island (one move and one return), so all signatures together have fewer than $2RC$ letters. Each new signature is compared with the stored ones, and `strcmp` stops at the first letter that differs. With $k$ islands this is at most about $k$ times the number of stored shapes comparisons, each of at most the signature length, which is small for interview sizes. With a hash set of strings the whole algorithm is linear in expectation. The memory is the `seen` array, the recursion (as deep as the largest island) and the table of signatures, all $\Theta(RC)$. The brute force needs $\Theta(k^2 \cdot RC)$ time.

Edge cases:

- A map with no land has 0 shapes, and a map with one land cell has 1.
- A full 2 by 3 block of land is one island and one shape.
- Five single cells on a 3 by 3 chessboard pattern are 5 islands but 1 shape, because they all have the empty signature.
- A horizontal bar and a vertical bar of 2 cells are 2 shapes, since turning is not allowed.
- An L and its mirror image are 2 shapes, since flipping is not allowed. Their signatures are DRBB and DLBB.
- Islands that touch only at a corner are separate islands, because the flood moves only in the 4 directions.

> [!NOTE] Interview corner
> **Say aloud.** "It is the same scan and flood as counting islands, but the flood from each island's first cell records its moves, U D L R, and a B on every return, as a string. Islands of the same shape give the same string, so the answer is the number of different strings. The flood is linear, and with a hash set of strings the whole thing is linear."
>
> **Follow-ups.**
> - Rotations and reflections count as the same shape? That is the harder version. For each island, build its list of cells relative to its first cell, generate the 8 rotated and reflected versions, sort each, and keep the smallest as the canonical form.
> - Why not store the list of cells relative to the first cell instead of a path? That works as well: sort the offsets and compare lists. The path is shorter to write and compares with `strcmp`.
> - How would you scale it? Hash the signatures.
>
> **Classic mistakes.** Recording only the moves and leaving out the return marker, which makes different shapes collide. Using the absolute coordinates of the cells, which makes the same shape at two places look different. Trying the neighbours in a different order for different islands. Treating the empty signature of a single cell as "no island".

## Two ways to add one idea to a flood {#close}

Both problems start from the scan over a grid that the previous chapters used for flood fill. In the ships problem the promise of straight, separated ships replaces the flood by a local test on the cell above and the cell to the left, which counts each ship at its first cell in one pass with constant extra space. In the shapes problem the flood stays, and its walk, written as letters with a marker for every return, becomes a description of the island that does not depend on its position. Counting the different strings counts the different shapes.

The next chapter moves from counting patches to counting steps: breadth-first search finds the fewest steps on a grid.

<Quiz id="q5" />
