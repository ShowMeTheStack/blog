---
title: "Grid Flood Fill, Round 2, 5: Revealing Cells on a Mine Board"
slug: "grid-flood-fill-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "What one click on a mine board reveals: a single number, or a whole empty region. The solution is a flood fill with eight neighbours that keeps spreading only from cells with no mine around them, in linear time."
tags: [data-structures, algorithms, interview-problems, grid-flood-fill, c]
series: "Data Structures and Algorithms"
series_order: 291
teaches: [lc529-minesweeper]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, grid-flood-fill-problems-4]
merged_from: []
---

A flood fill starts at one cell of a grid, marks every cell it can reach, and stops at the edge of the region it is exploring. The [grids as graphs](/graph-traversal#flood-fill) section of the graph traversal chapter showed that a grid is a graph whose vertices are cells, so the fill is a [depth-first search](/graph-traversal#dfs) (or a [breadth-first search](/graph-traversal#bfs)) in which the test "inside the grid, the right kind of cell, and not seen yet" decides which neighbours to visit. The [first chapter on this pattern](/grid-flood-fill-problems-1) repainted a region of equal colours, where the same-colour test marked the edge of the region. The [previous chapter](/grid-flood-fill-problems-4) started floods from the border of the grid.

Today's problem keeps this structure and changes two rules. A cell has 8 neighbours instead of 4, because the diagonal cells count. And a cell that is reached does not always pass the fill on: it spreads only when no mine touches it. One problem follows, a click on a mine board.

## One click on a mine board {#lc529}

Practise it on LeetCode: 529. Minesweeper.

A board has `rows` times `cols` hidden cells. Each hidden cell is either empty (`E`) or a mine (`M`), and the player cannot tell them apart. The player clicks one cell $(r, c)$.

- If the cell is a mine, it becomes `X` and the game is over.
- If the cell is empty and at least one of its 8 neighbours (sides and corners) is a mine, the cell shows the number of those mines as a digit from `1` to `8`, and nothing else happens.
- If the cell is empty and none of its 8 neighbours is a mine, the cell becomes a blank `B`, and all its neighbours are revealed by the same rules, which may reveal their neighbours in turn.

The task is to print the board after the click. Our example has 4 rows and 5 columns, with mines at $(1,2)$ and $(3,4)$, and the click lands on $(0,0)$.

```text
E E E E E
E E M E E
E E E E E
E E E E M
```

The cell $(0,0)$ is in a corner and has 3 neighbours, none of which is a mine, so it becomes blank and its three neighbours open. The cell $(0,1)$ touches the mine at $(1,2)$ along a diagonal, so it shows 1 and stops. The cell $(2,3)$ touches both mines, $(1,2)$ and $(3,4)$, so it shows 2. The program run below shows the whole result. The upper right part of the board stays hidden, because the digits 1, 1, 1, 2 and 1 form a wall that the blanks cannot cross.

Which cells open does not depend on the distance from the click. It depends on what can be reached through blank cells, which is the description of a region in a flood fill.

### Brute force {#lc529-brute}

The brute force follows the rules literally. It opens the clicked cell, giving a digit or a blank. Then it sweeps the whole board again and again. In each sweep, every hidden `E` cell that has a revealed `B` among its 8 neighbours is opened. It stops when a sweep changes nothing.

On our board the first sweep opens the first column and the cells next to it, in reading order. The second sweep opens $(2,2)$ and $(2,3)$, which only become reachable once $(3,1)$ and $(3,2)$ are blank. The third sweep finds nothing and ends the loop. The result is the same board as the solution below.

One sweep looks at every cell and up to 8 neighbours of each hidden one, so it costs $\Theta(rows \cdot cols)$. A winding corridor of blank cells can force one new cell per sweep, so about $rows \cdot cols$ sweeps may be needed and the total is $\Theta((rows \cdot cols)^2)$ in the worst case. A 100 by 100 board has 10 000 cells, and the worst case is on the order of 100 million cell visits. The idea below visits each cell a constant number of times.

<details><summary>Brute force program</summary>

```c title="mine_click_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const int dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

/* Is (nr, nc) inside the board and equal to ch? */
static int is(int rows, int cols, char g[][MAXC],
              int nr, int nc, char ch)
{
    return nr >= 0 && nr < rows
        && nc >= 0 && nc < cols && g[nr][nc] == ch;
}

/* Counts the mines in the 8 cells around (r, c). */
static int mines_around(int rows, int cols,
                        char g[][MAXC], int r, int c)
{
    int d, n = 0;
    for (d = 0; d < 8; d++)
        if (is(rows, cols, g, r + dr[d],
               c + dc[d], 'M'))
            n++;
    return n;
}

/* Reveals ONE cell: a digit, or 'B' if no mine. */
static void open_cell(int rows, int cols,
                      char g[][MAXC], int r, int c)
{
    int n = mines_around(rows, cols, g, r, c);
    g[r][c] = n > 0 ? (char)('0' + n) : 'B';
}

/* Brute force: open the clicked cell, then sweep the
   whole board again and again: every hidden 'E' with
   a revealed blank 'B' among its 8 neighbours is
   opened. Stop when a sweep changes nothing. Up to
   rows x cols sweeps of rows x cols cells. */
void click_brute(int rows, int cols, char g[][MAXC],
                 int r, int c)
{
    int changed, d, i, j;
    if (g[r][c] == 'M') {
        g[r][c] = 'X';
        return;
    }
    open_cell(rows, cols, g, r, c);
    do {
        changed = 0;
        for (i = 0; i < rows; i++)
            for (j = 0; j < cols; j++) {
                if (g[i][j] != 'E')
                    continue;
                for (d = 0; d < 8; d++)
                    if (is(rows, cols, g, i + dr[d],
                           j + dc[d], 'B'))
                        break;
                if (d < 8) {
                    open_cell(rows, cols, g, i, j);
                    changed = 1;
                }
            }
    } while (changed);
}

int main(void)
{
    char g[MAXR][MAXC] = {
        {'E', 'E', 'E', 'E', 'E'},
        {'E', 'E', 'M', 'E', 'E'},
        {'E', 'E', 'E', 'E', 'E'},
        {'E', 'E', 'E', 'E', 'M'}
    };
    int r, c;
    click_brute(4, 5, g, 0, 0);
    printf("brute after click(0, 0):");
    for (r = 0; r < 4; r++)
        for (c = 0; c < 5; c++)
            printf(" %c", g[r][c]);
    printf("\n");
    return 0;
}
```

```text output-of="mine_click_brute.c"
brute after click(0, 0): B 1 E E E B 1 M E E B 1 1 2 E B B B 1 M
```

</details>

### The key observation {#lc529-idea}

The click is a flood fill whose region is the set of blank cells. A cell with a mine next to it is revealed, but it forms the boundary of the region: the fill shows its digit and does not continue from it. Only a cell with 0 mines around it becomes blank and spreads, to all 8 neighbours. The order of work is therefore: count the mines around the cell first, decide second, and recurse only when the count is 0.

Three details make the fill correct and fast.

1. The region is the cells with 0 mines around them, and the digit cells are its boundary. A digit cell is opened because a blank touches it, never because it spreads.
2. The 8 directions are two tables of 8 entries, `dr` for the row change and `dc` for the column change. They list the neighbours in reading order, from the top-left corner to the bottom-right corner.
3. The letter in the cell is the visited mark. `reveal` returns at once unless the cell is still `E`, so no cell is processed twice. The mines stay `M` until one is clicked, and a mine is never counted as anything else.

<Quiz id="q1" />


### The solution in C {#lc529-code}

The solution has three small functions. The first one counts mines. It walks the 8 directions, skips positions outside the board, and counts the cells that hold `M`.

```c id="lc529-core"
/* Counts the mines 'M' in the 8 cells at (r, c). */
static int mines_around(int rows, int cols,
                        char g[][MAXC], int r, int c)
{
    int d, nr, nc, n = 0;
    for (d = 0; d < 8; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] == 'M')
            n++;
    }
    return n;
}
```

The second function, `reveal`, is the flood fill. Its first line is the visited test: anything other than `E` is already open (or is a mine) and the call returns. Then it counts. A positive count turns the cell into the digit character `'0' + n` and returns, which is where the spread stops. A zero count turns the cell into `B` and calls `reveal` on every neighbour inside the board. The bounds test sits in the loop, so `reveal` may assume its own cell is inside.

```c id="lc529-core2"
/* Reveals the hidden cell (r, c): a digit when mines
   touch it, otherwise 'B' and its 8 neighbours. */
static void reveal(int rows, int cols,
                   char g[][MAXC], int r, int c)
{
    int d, nr, nc, n;
    if (g[r][c] != 'E')
        return;
    n = mines_around(rows, cols, g, r, c);
    if (n > 0) {
        g[r][c] = (char)('0' + n);
        return;
    }
    g[r][c] = 'B';
    for (d = 0; d < 8; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols)
            reveal(rows, cols, g, nr, nc);
    }
}
```

The third function is the entry point. A click on a mine ends the game, and any other click calls `reveal`. Only the clicked mine changes to `X`, so the counts in `mines_around` always see the other mines as `M`. The complete program with `main` is in the box below.

```c id="lc529-core3"
/* One click at (r, c) on a board of 'E' (hidden,
   empty) and 'M' (hidden mine). A mine becomes 'X':
   game over. A hidden empty cell is revealed. */
void click(int rows, int cols, char g[][MAXC],
           int r, int c)
{
    if (g[r][c] == 'M')
        g[r][c] = 'X';
    else
        reveal(rows, cols, g, r, c);
}
```

<details><summary>Full program</summary>

```c title="mine_click.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const int dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

/* Counts the mines 'M' in the 8 cells at (r, c). */
static int mines_around(int rows, int cols,
                        char g[][MAXC], int r, int c)
{
    int d, nr, nc, n = 0;
    for (d = 0; d < 8; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] == 'M')
            n++;
    }
    return n;
}

/* Reveals the hidden cell (r, c): a digit when mines
   touch it, otherwise 'B' and its 8 neighbours. */
static void reveal(int rows, int cols,
                   char g[][MAXC], int r, int c)
{
    int d, nr, nc, n;
    if (g[r][c] != 'E')
        return;
    n = mines_around(rows, cols, g, r, c);
    if (n > 0) {
        g[r][c] = (char)('0' + n);
        return;
    }
    g[r][c] = 'B';
    for (d = 0; d < 8; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols)
            reveal(rows, cols, g, nr, nc);
    }
}

/* One click at (r, c) on a board of 'E' (hidden,
   empty) and 'M' (hidden mine). A mine becomes 'X':
   game over. A hidden empty cell is revealed. */
void click(int rows, int cols, char g[][MAXC],
           int r, int c)
{
    if (g[r][c] == 'M')
        g[r][c] = 'X';
    else
        reveal(rows, cols, g, r, c);
}

static void show(int rows, int cols, char g[][MAXC])
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            printf("%c ", g[r][c]);
        printf("\n");
    }
}

int main(void)
{
    char g[MAXR][MAXC] = {
        {'E', 'E', 'E', 'E', 'E'},
        {'E', 'E', 'M', 'E', 'E'},
        {'E', 'E', 'E', 'E', 'E'},
        {'E', 'E', 'E', 'E', 'M'}
    };
    printf("before the click\n");
    show(4, 5, g);
    click(4, 5, g, 0, 0);
    printf("after click(0, 0)\n");
    show(4, 5, g);
    return 0;
}
```

</details>

```text id="lc529-out" output-of="mine_click.c"
before the click
E E E E E 
E E M E E 
E E E E E 
E E E E M 
after click(0, 0)
B 1 E E E 
B 1 M E E 
B 1 1 2 E 
B B B 1 M 
```

<SeeLink src="verify/see/mine_click.c" output="lc529-out" label="Step through this in See" />

### Trace on our example {#lc529-trace}

The trace prints one line for every call of `reveal`. The depth is the number of calls waiting below it, so the first call has depth 0. Calls on cells that are already open return at once; they appear in the trace, and they are the reason the visited test matters.

1. Call 1 is the click at $(0,0)$. It has 0 mines around it, so it becomes `B` and tries its neighbours in table order. Only $(0,1)$, $(1,0)$ and $(1,1)$ lie on the board.
2. Call 2 is $(0,1)$. One mine touches it, so it becomes the digit 1 and returns. The spread does not continue from it.
3. Call 3 is $(1,0)$, a blank at depth 1. Its first neighbours, $(0,0)$ and $(0,1)$, are already open and return at once (calls 4 and 5). Then $(1,1)$ becomes a 1 (call 6), and $(2,0)$ is the next blank (call 7).
4. The same pattern repeats down the first column. $(2,0)$ is blank and opens $(2,1)$ as a 1 (call 10). Then $(3,0)$ is blank (call 11) and its neighbour $(3,1)$ is blank (call 14).
5. From $(3,1)$ the fill opens $(2,2)$ as a 1 (call 17) and reaches the blank $(3,2)$ (call 19). This is the deepest chain of blanks: $(0,0)$, $(1,0)$, $(2,0)$, $(3,0)$, $(3,1)$, $(3,2)$.
6. The neighbours of $(3,2)$ are at depth 6. $(2,3)$ shows a 2 because both mines touch it (call 22), and $(3,3)$ shows a 1 (call 24). Both are boundary cells, so the fill ends there.
7. Calls 25, 26 and 27 find open cells while the recursion unwinds. The whole click took 27 calls and revealed 12 of the 20 cells: 6 blanks and 6 digits.

The mine at $(1,2)$ stays hidden, and so do the 6 empty cells on the right. They are cut off from the click by the wall of digits.

<Quiz id="q2" />


<details><summary>Trace of the run</summary>

```text id="lc529-trace" output-of="mine_click_trace.c"
board (mines at (1,2) and (3,4)), click (0,0):
  E E E E E
  E E M E E
  E E E E E
  E E E E M
call  1 depth 0: (0,0) is E, 0 mines around: B, now its 8 neighbours
call  2 depth 1: (0,1) is E, 1 mine around: digit 1, return
call  3 depth 1: (1,0) is E, 0 mines around: B, now its 8 neighbours
call  4 depth 2: (0,0) is B, already open: return
call  5 depth 2: (0,1) is 1, already open: return
call  6 depth 2: (1,1) is E, 1 mine around: digit 1, return
call  7 depth 2: (2,0) is E, 0 mines around: B, now its 8 neighbours
call  8 depth 3: (1,0) is B, already open: return
call  9 depth 3: (1,1) is 1, already open: return
call 10 depth 3: (2,1) is E, 1 mine around: digit 1, return
call 11 depth 3: (3,0) is E, 0 mines around: B, now its 8 neighbours
call 12 depth 4: (2,0) is B, already open: return
call 13 depth 4: (2,1) is 1, already open: return
call 14 depth 4: (3,1) is E, 0 mines around: B, now its 8 neighbours
call 15 depth 5: (2,0) is B, already open: return
call 16 depth 5: (2,1) is 1, already open: return
call 17 depth 5: (2,2) is E, 1 mine around: digit 1, return
call 18 depth 5: (3,0) is B, already open: return
call 19 depth 5: (3,2) is E, 0 mines around: B, now its 8 neighbours
call 20 depth 6: (2,1) is 1, already open: return
call 21 depth 6: (2,2) is 1, already open: return
call 22 depth 6: (2,3) is E, 2 mines around: digit 2, return
call 23 depth 6: (3,1) is B, already open: return
call 24 depth 6: (3,3) is E, 1 mine around: digit 1, return
call 25 depth 3: (3,1) is B, already open: return
call 26 depth 2: (2,1) is 1, already open: return
call 27 depth 1: (1,1) is 1, already open: return
27 calls
board after the click:
  B 1 E E E
  B 1 M E E
  B 1 1 2 E
  B B B 1 M
```

</details>

### Cost and edge cases {#lc529-cost}

**Time.** A cell changes from `E` to a letter at most once, and only a cell that has just changed does real work: one count over 8 neighbours and, for a blank, 8 calls. Each of those calls returns at once when its target is not `E`. Every cell therefore causes at most 8 counted neighbours plus 8 calls, a constant, and the total is $\Theta(rows \cdot cols)$. Our board needed 27 calls for 20 cells, which is below the bound of $8 \cdot 20$ calls.

**Space.** The board is changed in place. The extra memory is the recursion stack. Its depth equals the length of the longest chain of blanks that the fill follows, and a snake-shaped corridor of blanks makes that chain as long as the board has cells. On our board the deepest call has depth 6. For very large boards, replace the recursion by a queue of cells, as in the [breadth-first search](/graph-traversal#bfs) section: push a cell when it is set to `B`, and pop cells until the queue is empty. The work is the same and the stack depth no longer depends on the board.

**Edge cases.** The tests checked these boards, written row by row with `/` between rows.

| Board and click | Result | What it shows |
|---|---|---|
| `E`, click $(0,0)$ | `B` | one cell, no mine: blank |
| `M`, click $(0,0)$ | `X` | the click lands on a mine |
| `EE / EM`, click $(0,0)$ | `1E / EM` | a digit cell opens alone |
| `EEE / EEE / EEE`, click $(1,1)$ | `BBB / BBB / BBB` | no mine anywhere: everything opens |
| `MMM / MEM / MMM`, click $(1,1)$ | `MMM / M8M / MMM` | all 8 neighbours are mines: the digit 8 |
| `EEMEEE`, click $(0,0)$ | `B1MEEE` | a digit stops the spread at the mine |
| `EEMEEE`, click $(0,5)$ | `EEM1BB` | the same row from the other end |

On our own board, a click at $(1,4)$ opens the right side instead (`EEE1B / EEM1B / EEE21 / EEEEM`), and a click at $(1,2)$ turns the mine into `X` and changes nothing else.

<Quiz id="q3" />


> [!NOTE] Interview corner
> **What to say aloud.** "A click on a mine ends the game. Otherwise it is a flood fill over the cells that have no mine around them. I count the 8 neighbours first. A positive count means a digit, and the spread stops there. A zero count means a blank, and I recurse on all 8 neighbours. The letter in the cell is the visited mark, so each cell is handled once and the time is linear in the number of cells."
>
> **Follow-ups.** Why 8 directions here when other grid problems use 4? The rules of the game count the diagonals, both for the mine number and for the spread, so the direction tables have 8 entries. Iterative version? Use a queue and push a cell when it becomes `B`; the work is the same and there is no deep recursion. Many clicks in a row? Call the function again; opened cells are never touched twice, so the work over a whole game stays linear. A first click that must be safe? Move the mine before revealing, which is a different problem. Flags? Treat a flagged cell like a wall.
>
> **Classic mistakes.** Recursing from a digit cell as well, which opens cells the player did not earn. Counting only 4 neighbours. Forgetting the "still hidden" test, so two blank cells call each other for ever. Turning every mine into `X` at the end of the game when only the clicked mine changes. Writing the answer to the board before counting and then counting a cell that has changed. Forgetting the bounds test in the corner and on the edges.

> [!STRUX] Practice in Strux
> - [Depth-first search](strux:topic/dfs) shows the call stack growing and shrinking. Enter the graph `0-1 1-2 2-3 2-4 3-4 4-5` with start 0, which is our six blank cells as vertices, and watch the stack reach 6, as it does in the trace above.
> - [Breadth-first search](strux:topic/bfs) uses a queue instead of the call stack. Run it on the same graph to see the order in which the same blank cells are reached when the work does not nest.

## Count first, then spread {#summary}

A click on a mine board is a flood fill with two changes from the usual one: 8 neighbours, and a spread that continues only from cells with no mine around them. The cells with a positive count are revealed and form the boundary of the region. The recursion marks cells by changing their letter, so each cell is handled once, and the time is $\Theta(rows \cdot cols)$ against the brute force's $\Theta((rows \cdot cols)^2)$. The same plan solves other fill problems: decide which cells are in the region, which are only its boundary, and let the cell's own state be the visited mark.

<Quiz id="q4" />
