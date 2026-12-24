---
title: "Grid Flood Fill, Round 2, 4: Capturing Enclosed Regions and Water Reaching Both Oceans"
slug: "grid-flood-fill-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two grid problems solved by starting the search at the border instead of at every cell: capturing the open regions that no border cell can reach, and finding the cells whose rain can run to both seas."
tags: [data-structures, algorithms, interview-problems, grid-flood-fill, c]
series: "Data Structures and Algorithms"
series_order: 290
teaches: [lc130-surrounded-regions, lc417-pacific-atlantic-water-flow]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, grid-flood-fill-problems-3]
merged_from: []
---

A grid is a graph: each cell is a vertex, and its neighbours are the cells above, below, left and right of it. The chapter on [graph traversal](/graph-traversal#grids) shows how to walk such a graph, and its section on [flood fill](/graph-traversal#flood-fill) spreads a search from one cell over everything the cell is connected to. The first three chapters of this pattern ([the first](/grid-flood-fill-problems-1), [the second](/grid-flood-fill-problems-2) and [the third](/grid-flood-fill-problems-3)) always started a search inside the grid, at a cell that the scan had just found. This chapter starts the second round of the pattern, and its searches start at the border of the grid.

The tool for that is the [multi-source BFS](/graph-traversal#multi-source) of the graph traversal chapter: put several starting cells into the queue before the search begins, and the search spreads from all of them at once. Both problems below use one such search, seeded with every cell of the border that qualifies.

## How to recognise this pattern {#recognise}

Grid flood fill problems share a few signals, and the second round adds one more.

- The input is a grid of cells, each holding a letter, a colour, a 0 or 1, or a height.
- The question is about regions, about what can be reached from where, or about which cells are connected.
- The answer depends on the border of the grid. The words are "enclosed", "touches the edge" or "flows into the sea".
- When the border decides the answer, testing every cell with a search of its own is slow. One search that starts from all the border cells together marks everything the border reaches, and the answer is the marked cells or the cells left unmarked.
- The story may run in one direction while the search runs in the other. Water flows downhill, so the search that finds which cells can reach a sea walks uphill from the sea.

A question that asks for the fewest steps between two cells is a breadth-first search for distances, and a question about paths with costs needs more than reachability. A grid question with no connectedness in it can be answered with two loops.

The first problem turns every walled-in open region into wall, and the second finds the cells whose rain reaches both seas.

## Capture the enclosed regions {#lc130}

Practise it on LeetCode: 130. Surrounded Regions.

A board has 4 rows and 6 columns. Each cell is either a wall, written X, or open, written O. Open cells that touch along a side form a region. A region that contains a cell of the top row, the bottom row, the left column or the right column is safe. Every other open region is walled in, and it is captured: all its cells turn into X. The task is to change the board and to say how many cells were captured.

```text
X X X X X X
X O O X O X
X X O X O O
X O X X X X
```

The open cells form 3 regions. The region made of (1,1), (1,2) and (2,2) has walls on every side and touches no border cell, so it is captured, and these are 3 cells. The region made of (1,4), (2,4) and (2,5) contains (2,5), which lies in the right column, so the whole region is safe, including (1,4) and (2,4) in the middle of the board. The single cell (3,1) is in the bottom row and is safe. The answer is 3 cells, and the board after the change has X in the places of the 3 captured cells.

### Brute force {#lc130-brute}

The direct method takes the question literally. For every open cell, start a fresh walk over its region, with its own array of visited marks, and ask whether any cell of the walk lies on the border. The cells whose walk never touches the border are collected first and turned into X at the end, so that every walk sees the original board.

The cost comes from repeating work. There are $R \times C$ cells, a walk can visit up to $R \times C$ cells, and the marks are cleared before each walk. The time is $\Theta((R \times C)^2)$. On a board of 100 rows and 100 columns there are 10,000 cells, and 10,000 walks of up to 10,000 cells each make up to 100 million cell visits. A region of 50 cells is walked 50 times, once from each of its cells, and every walk gives the same answer.

<details><summary>Brute force program</summary>

```c title="capture_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Walks the open region of (r, c) with its own seen
   array; returns 1 if it touched the border. */
static int reaches_border(int rows, int cols,
                          char g[][MAXC],
                          int seen[][MAXC],
                          int r, int c)
{
    int d, nr, nc, hit = 0;
    seen[r][c] = 1;
    if (r == 0 || r == rows - 1
        || c == 0 || c == cols - 1)
        hit = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && !seen[nr][nc] && g[nr][nc] == 'O'
            && reaches_border(rows, cols, g,
                              seen, nr, nc))
            hit = 1;
    }
    return hit;
}

/* Brute force: for EVERY open cell start a fresh
   walk over its region and ask whether it reaches
   the border. rows x cols walks of up to rows x cols
   cells each. The flips are applied at the end. */
int capture_brute(int rows, int cols, char g[][MAXC])
{
    int seen[MAXR][MAXC], flip[MAXR][MAXC];
    int r, c, i, j, taken = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            flip[r][c] = 0;
            if (g[r][c] != 'O')
                continue;
            for (i = 0; i < rows; i++)
                for (j = 0; j < cols; j++)
                    seen[i][j] = 0;
            if (!reaches_border(rows, cols, g,
                                seen, r, c))
                flip[r][c] = 1;
        }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (flip[r][c]) {
                g[r][c] = 'X';
                taken++;
            }
    return taken;
}

int main(void)
{
    char g[MAXR][MAXC] = {
        {'X', 'X', 'X', 'X', 'X', 'X'},
        {'X', 'O', 'O', 'X', 'O', 'X'},
        {'X', 'X', 'O', 'X', 'O', 'O'},
        {'X', 'O', 'X', 'X', 'X', 'X'}
    };
    int taken, r, c;
    taken = capture_brute(4, 6, g);
    printf("brute: %d cells captured:", taken);
    for (r = 0; r < 4; r++)
        for (c = 0; c < 6; c++)
            printf(" %c", g[r][c]);
    printf("\n");
    return 0;
}
```

```text output-of="capture_brute.c"
brute: 3 cells captured: X X X X X X X X X X O X X X X X O O X O X X X X
```

</details>

### The key observation {#lc130-idea}

A region is safe exactly when it contains a border cell. The brute force asks every open cell whether it can reach the border. Turning the question around gives a much cheaper one: which cells can the border reach?

An interviewer wants to hear three points.

1. Seed the search with every open border cell at the same time. This is a multi-source BFS, and one search marks every cell of every safe region, because each safe region contains at least one seed.
2. Mark the safe cells in the board itself, with a third letter S. The mark and the answer live in the same array, so there is no separate visited array: a cell is unvisited exactly when it is still an O.
3. When the search ends, every O left on the board is open and unreachable from the border, so it is walled in. A final pass over the board turns each remaining O into X and each S back into O.

The mark must be written when a cell is put into the queue and not when it is taken out. Otherwise a cell with two safe neighbours enters the queue twice, and in the worst case the queue overflows its arrays.

<Quiz id="q1" />

### The solution in C {#lc130-code}

The function works in three steps: a scan that seeds the queue, the BFS, and the final rewrite. The queue is two plain arrays, `qr` for rows and `qc` for columns, with an index `head` where cells leave and an index `tail` where they enter. The first block holds the setup and the seed scan. Every open cell of the border becomes S and is pushed.

```c id="lc130-core"
int capture(int rows, int cols, char g[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, taken = 0;
    int r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 'O'
                && (r == 0 || r == rows - 1
                    || c == 0 || c == cols - 1)) {
                g[r][c] = 'S';
                qr[tail] = r;
                qc[tail++] = c;
            }
```

The condition in the seed scan tests whether the cell is in the first or the last row or in the first or the last column. Cells in the corners satisfy two parts of it, and that does no harm. The second block is the search itself and the final pass.

```c id="lc130-core2"
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == 'O') {
                g[nr][nc] = 'S';
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 'O') {
                g[r][c] = 'X';
                taken++;
            } else if (g[r][c] == 'S')
                g[r][c] = 'O';
        }
    return taken;
}
```

<details><summary>Full program</summary>

```c title="capture.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* A board of 'X' (wall) and 'O' (open). An open
   region that touches the border is safe; any other
   open region is captured: its cells become 'X'. One
   BFS seeded by ALL open border cells marks the safe
   cells 'S'; then one pass turns the 'O' left over
   into 'X' and the 'S' back into 'O'. Returns how
   many cells were captured. */
int capture(int rows, int cols, char g[][MAXC])
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, taken = 0;
    int r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 'O'
                && (r == 0 || r == rows - 1
                    || c == 0 || c == cols - 1)) {
                g[r][c] = 'S';
                qr[tail] = r;
                qc[tail++] = c;
            }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && g[nr][nc] == 'O') {
                g[nr][nc] = 'S';
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] == 'O') {
                g[r][c] = 'X';
                taken++;
            } else if (g[r][c] == 'S')
                g[r][c] = 'O';
        }
    return taken;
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
        {'X', 'X', 'X', 'X', 'X', 'X'},
        {'X', 'O', 'O', 'X', 'O', 'X'},
        {'X', 'X', 'O', 'X', 'O', 'O'},
        {'X', 'O', 'X', 'X', 'X', 'X'}
    };
    int taken;
    printf("before\n");
    show(4, 6, g);
    taken = capture(4, 6, g);
    printf("after: %d cells captured\n", taken);
    show(4, 6, g);
    return 0;
}
```

</details>

```text id="lc130-out" output-of="capture.c"
before
X X X X X X 
X O O X O X 
X X O X O O 
X O X X X X 
after: 3 cells captured
X X X X X X 
X X X X O X 
X X X X O O 
X O X X X X 
```

The program prints the board before and after the call, and the count of captured cells. The loop `for (d = 0; d < 4; d++)` tries the 4 side neighbours in the order up, down, left, right, with `dr` and `dc` holding the row and column steps. The test `g[nr][nc] == 'O'` carries three jobs: it accepts only open cells, it skips walls, and it skips cells that are already S, which is why no separate visited array is needed.

<SeeLink src="verify/see/capture.c" output="lc130-out" label="Step through this in See" />

### Trace on our example {#lc130-trace}

The trace prints the queue after every change. The seed scan finds two open border cells, (2,5) in the right column and (3,1) in the bottom row. Both become S, and the queue is [(2,5) (3,1)].

The search then pops cells from the front, with the 4 directions in the order up, down, left, right.

1. Pop (2,5). The cell above, (1,5), and the cell below, (3,5), are walls. The cell to its left, (2,4), is open, so it becomes S and is pushed.
2. Pop (3,1). Its neighbours (2,1), (3,0) and (3,2) are all walls. Nothing is added.
3. Pop (2,4). The cell above, (1,4), is open, so it becomes S and is pushed. The cell to the right, (2,5), is already S and is skipped.
4. Pop (1,4). All 4 neighbours are walls or already marked. The queue is empty and the search ends.

At this moment the board holds 4 cells marked S: (1,4), (2,4), (2,5) and (3,1). The final pass visits the cells in reading order. The 3 cells that are still O, (1,1), (1,2) and (2,2), become X, and the count `taken` reaches 3. The 4 cells marked S become O again, which restores them. The final board agrees with the brute force.

<details><summary>Trace of the run</summary>

```text id="lc130-trace" output-of="capture_trace.c"
board:
  X X X X X X
  X O O X O X
  X X O X O O
  X O X X X X
pass 1, the border: every open border cell becomes S and is pushed
  (2,5) is O on the border: S, queue [(2,5)]
  (3,1) is O on the border: S, queue [(2,5) (3,1)]
pass 2, the BFS from the border
pop (2,5)
  up    (1,5) is X: skip
  down  (3,5) is X: skip
  left  (2,4) is O: safe, S, queue [(3,1) (2,4)]
pop (3,1)
  up    (2,1) is X: skip
  left  (3,0) is X: skip
  right (3,2) is X: skip
pop (2,4)
  up    (1,4) is O: safe, S, queue [(1,4)]
  down  (3,4) is X: skip
  left  (2,3) is X: skip
  right (2,5) is S: skip
pop (1,4)
  up    (0,4) is X: skip
  down  (2,4) is S: skip
  left  (1,3) is X: skip
  right (1,5) is X: skip
board after the BFS (S = safe):
  X X X X X X
  X O O X S X
  X X O X S S
  X S X X X X
pass 3: O left over -> X (captured), S -> O
  (1,1) O -> X, captured 1
  (1,2) O -> X, captured 2
  (1,4) S -> O
  (2,2) O -> X, captured 3
  (2,4) S -> O
  (2,5) S -> O
  (3,1) S -> O
final board, 3 cells captured:
  X X X X X X
  X X X X O X
  X X X X O O
  X O X X X X
```

</details>

### Cost and edge cases {#lc130-cost}

The seed scan looks at each cell once, which is $R \times C$ steps. In the BFS every cell is pushed at most once, because it is marked S when it is pushed and only O cells are pushed. Every pushed cell is popped once and checks its 4 neighbours, so the BFS takes at most $4 \times R \times C$ neighbour checks. The final pass is another $R \times C$ steps. The total time is $\Theta(R \times C)$, compared with $\Theta((R \times C)^2)$ for the brute force. The queue holds up to $R \times C$ cells, so the extra space is $\Theta(R \times C)$, and the marks cost nothing because they live in the board.

Edge cases that the function handles correctly:

- A board with no rows has nothing to do, and the answer is 0.
- A board with 1 row or 1 column has every cell on the border, so nothing is ever captured. The same holds for a 2 by 2 board of open cells.
- A board with no open cell at all returns 0 and stays unchanged.
- A single open cell in the middle of a 3 by 3 board is captured, and the answer is 1.
- A region of 2 open cells in the middle of a 3 by 4 board is captured. If one of its cells is moved into the left column, the region touches the border and nothing is captured.
- Open cells on the border stay open even when they are alone. A single open cell in a corner is safe.

> [!NOTE] Interview corner
> **Say aloud.** "An open region survives exactly when it touches the border. Instead of asking every cell whether it reaches the border, I start from the border. One BFS seeded with all the open border cells marks the safe cells in the board itself, and one last pass turns the unmarked open cells into walls. It is linear in the number of cells."
>
> **Follow-ups.**
> - Why not depth-first search? It works as well, because only reachability matters. A recursive version can go as deep as the number of cells on a snake-shaped region, while the queue version uses no recursion.
> - Can it be done without the third letter? Yes, with a separate visited array of $R \times C$ entries. The letter S saves that memory.
> - How would you count the captured regions as well as the cells? Run one more flood over the cells that are still O after the BFS, and count the floods.
> - What if diagonal neighbours also connect cells? Use 8 direction offsets. The seeds stay the same.
>
> **Classic mistakes.** Turning cells into X while the search is still running, which destroys regions that have not been explored yet. Seeding only the corners, or only the top row and the left column. Testing for the border inside the BFS instead of at the seeds, so that cells next to the border are never marked. Marking a cell when it is popped, which puts it in the queue twice. Forgetting the pass that turns S back into O. Writing `rows` where `rows - 1` is meant.

<Quiz id="q2" />

## Rain that reaches both seas {#lc417}

Practise it on LeetCode: 417. Pacific Atlantic Water Flow.

A map of 4 rows and 5 columns gives the height of every cell. Rain on a cell runs to a side neighbour of equal or lower height, and it can keep running in the same way. One sea touches the top row and the left column. The other sea touches the bottom row and the right column. A cell on an edge reaches the sea that borders that edge at once. The task is to list, in reading order, the cells whose rain can reach both seas.

```text
3 3 4 5 2
3 1 2 6 4
4 5 3 2 1
2 6 2 4 3
```

The cell (0,4), with height 2, lies in the top row and in the right column, so it touches both seas at once. The cell (2,1), with height 5, reaches the first sea through the step 5 to 4 into the left column. It reaches the second sea through the steps 5, 3, 2, 1 along row 2 to the right column. The cell (1,1), with height 1, is a pit: all its neighbours are higher, so the rain stays there and reaches no sea. The answer is 8 cells: (0,3), (0,4), (1,3), (1,4), (2,0), (2,1), (3,0) and (3,1).

### Brute force {#lc417-brute}

Follow the water from every cell. For each cell, start a search that moves to side neighbours of equal or lower height, with a visited array of its own, and note whether the search touches the first sea (the top row or left column) and the second sea (the bottom row or right column). The cell is an answer when both were touched.

This repeats work in the same way as before. There are $R \times C$ searches, and each can visit up to $R \times C$ cells, so the time is $\Theta((R \times C)^2)$. The walk from (2,1) alone covers 12 cells of this small map, and most of those cells are walked again from other starting points.

<details><summary>Brute force program</summary>

```c title="flow_both_brute.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Walks downhill from (r, c), to equal or lower side
   neighbours, and notes which sea it touches. */
static void walk(int rows, int cols, int h[][MAXC],
                 int seen[][MAXC], int r, int c,
                 int *sea0, int *sea1)
{
    int d, nr, nc;
    seen[r][c] = 1;
    if (r == 0 || c == 0)
        *sea0 = 1;
    if (r == rows - 1 || c == cols - 1)
        *sea1 = 1;
    for (d = 0; d < 4; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && !seen[nr][nc] && h[nr][nc] <= h[r][c])
            walk(rows, cols, h, seen, nr, nc,
                 sea0, sea1);
    }
}

/* Brute force: from EVERY cell, follow the water
   downhill with a search of its own and see whether
   both seas are reached. rows x cols searches of
   up to rows x cols cells each. */
int flow_both_brute(int rows, int cols, int h[][MAXC],
                    int out[][2])
{
    int seen[MAXR][MAXC], r, c, i, j, s0, s1, k = 0;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            for (i = 0; i < rows; i++)
                for (j = 0; j < cols; j++)
                    seen[i][j] = 0;
            s0 = s1 = 0;
            walk(rows, cols, h, seen, r, c, &s0, &s1);
            if (s0 && s1) {
                out[k][0] = r;
                out[k][1] = c;
                k++;
            }
        }
    return k;
}

int main(void)
{
    int h[MAXR][MAXC] = {
        {3, 3, 4, 5, 2},
        {3, 1, 2, 6, 4},
        {4, 5, 3, 2, 1},
        {2, 6, 2, 4, 3}
    };
    int out[MAXR * MAXC][2], k, i;
    k = flow_both_brute(4, 5, h, out);
    for (i = 0; i < k; i++)
        printf("(%d,%d) ", out[i][0], out[i][1]);
    printf("\n%d cells\n", k);
    return 0;
}
```

```text output-of="flow_both_brute.c"
(0,3) (0,4) (1,3) (1,4) (2,0) (2,1) (3,0) (3,1) 
8 cells
```

</details>

### The key observation {#lc417-idea}

Turn the question around once more. Instead of asking where the rain from each cell can go, ask which cells can send rain into one particular sea. Rain only moves to equal or lower cells, so going backwards from the sea means moving to neighbours of equal or higher height.

The reasoning to say aloud has four parts.

1. Every edge cell of the first sea is a source. A multi-source BFS that climbs to equal or higher neighbours marks every cell whose rain can reach that sea.
2. The same search from the edge cells of the second sea marks every cell whose rain can reach the other sea.
3. The answer is the set of cells marked by both searches. That set is the intersection of two reachability sets, and each set costs one BFS.
4. Equal heights count in both directions, because water flows across flat ground. The comparison uses the cell that is being expanded, `h[nr][nc] >= h[r][c]`, and not the height of the starting edge cell.

<Quiz id="q3" />

### The solution in C {#lc417-code}

The solution has two functions. The helper `spread` runs one multi-source search. Its parameter `which` selects the sea: 0 for the top row and left column, 1 for the bottom row and right column. It clears a grid `reach`, marks every edge cell of the chosen sea as reached and pushes it, and then runs the usual queue loop. A neighbour is accepted when it is inside the grid, not yet marked, and at least as high as the cell being expanded. It is marked when it is pushed. The helper is in the Full program box below.

The function shown here calls `spread` twice, once for each sea, into the grids `a` and `b`. A final scan in reading order copies the cells where both grids hold 1 into `out`, and `k` counts them.

```c id="lc417-core"
/* h[r][c] is the height of a cell. Water runs from
   a cell to a side neighbour of equal or lower
   height. Stores in out[k] = {r, c} the cells from
   which water can reach BOTH seas, in reading
   order. Returns how many. */
int flow_both(int rows, int cols, int h[][MAXC],
              int out[][2])
{
    int a[MAXR][MAXC], b[MAXR][MAXC], r, c, k = 0;
    spread(rows, cols, h, a, 0);
    spread(rows, cols, h, b, 1);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (a[r][c] && b[r][c]) {
                out[k][0] = r;
                out[k][1] = c;
                k++;
            }
    return k;
}
```

<details><summary>Full program</summary>

```c title="flow_both.c"
#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* Fills reach[][] with 1 for every cell from which
   water can run to the sea at the grid's edge:
   which 0 is the sea along the top row and left
   column, which 1 the sea along the bottom row and
   right column. Starts from all the edge cells at
   once and walks UPHILL (to equal or higher cells). */
static void spread(int rows, int cols, int h[][MAXC],
                   int reach[][MAXC], int which)
{
    int qr[MAXR * MAXC], qc[MAXR * MAXC];
    int head = 0, tail = 0, r, c, d, nr, nc;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            reach[r][c] = 0;
            if (which == 0 ? (r == 0 || c == 0)
                : (r == rows - 1 || c == cols - 1)) {
                reach[r][c] = 1;
                qr[tail] = r;
                qc[tail++] = c;
            }
        }
    while (head < tail) {
        r = qr[head];
        c = qc[head++];
        for (d = 0; d < 4; d++) {
            nr = r + dr[d];
            nc = c + dc[d];
            if (nr >= 0 && nr < rows
                && nc >= 0 && nc < cols
                && !reach[nr][nc]
                && h[nr][nc] >= h[r][c]) {
                reach[nr][nc] = 1;
                qr[tail] = nr;
                qc[tail++] = nc;
            }
        }
    }
}

/* h[r][c] is the height of a cell. Water runs from
   a cell to a side neighbour of equal or lower
   height. Stores in out[k] = {r, c} the cells from
   which water can reach BOTH seas, in reading
   order. Returns how many. */
int flow_both(int rows, int cols, int h[][MAXC],
              int out[][2])
{
    int a[MAXR][MAXC], b[MAXR][MAXC], r, c, k = 0;
    spread(rows, cols, h, a, 0);
    spread(rows, cols, h, b, 1);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (a[r][c] && b[r][c]) {
                out[k][0] = r;
                out[k][1] = c;
                k++;
            }
    return k;
}

int main(void)
{
    int h[MAXR][MAXC] = {
        {3, 3, 4, 5, 2},
        {3, 1, 2, 6, 4},
        {4, 5, 3, 2, 1},
        {2, 6, 2, 4, 3}
    };
    int out[MAXR * MAXC][2], k, i;
    k = flow_both(4, 5, h, out);
    for (i = 0; i < k; i++)
        printf("(%d,%d) ", out[i][0], out[i][1]);
    printf("\n%d cells\n", k);
    return 0;
}
```

</details>

```text id="lc417-out" output-of="flow_both.c"
(0,3) (0,4) (1,3) (1,4) (2,0) (2,1) (3,0) (3,1) 
8 cells
```

The brute force prints the same 2 lines for this map.

<SeeLink src="verify/see/flow_both.c" output="lc417-out" label="Step through this in See" />

### Trace on our example {#lc417-trace}

The trace runs the two searches one after the other. The first sea starts with all its 8 edge cells in the queue: the 5 cells of the top row and the cells (1,0), (2,0) and (3,0) of the left column. These cells are marked from the start. The queue then pops 12 cells in total, and 4 of those pops add a new cell.

- Popping (0,3), with height 5, finds (1,3) below it with height 6. Since 6 is not lower than 5, rain from (1,3) can run to (0,3), so (1,3) is marked.
- Popping (0,4), with height 2, marks (1,4), which has height 4.
- Popping (2,0), with height 4, marks (2,1), which has height 5.
- Popping (3,0), with height 2, marks (3,1), which has height 6.

Every other neighbour is either already marked or lower than the cell being expanded. The pit (1,1) is lower than all its neighbours, so no search enters it. The first sea reaches 12 cells in total.

The second sea starts with its 8 edge cells: the cells of the bottom row and the cells (0,4), (1,4) and (2,4) of the right column. This search pops 14 cells and 6 of them add a new cell. It marks (0,3), (1,3) and (2,3) from the right side, then (2,0) from (3,0) and (2,2) from (3,2), and finally (2,1) from (2,0). The second sea reaches 14 cells.

Putting the two grids side by side, the cells with 1 in both are (0,3), (0,4), (1,3), (1,4), (2,0), (2,1), (3,0) and (3,1). These are the 8 cells that the program prints. Every other cell, including the pit (1,1), is marked by at most one of the searches.

<details><summary>Trace of the run</summary>

```text id="lc417-trace" output-of="flow_both_trace.c"
sea 0, start with every edge cell: queue [(0,0) (0,1) (0,2) (0,3) (0,4) (1,0) (2,0) (3,0)]
pop (0,0), h = 3
  down  (1,0) h = 3: already reaches this sea
  right (0,1) h = 3: already reaches this sea
pop (0,1), h = 3
  down  (1,1) h = 1: lower than 3, water would not come from there
  left  (0,0) h = 3: already reaches this sea
  right (0,2) h = 4: already reaches this sea
pop (0,2), h = 4
  down  (1,2) h = 2: lower than 4, water would not come from there
  left  (0,1) h = 3: already reaches this sea
  right (0,3) h = 5: already reaches this sea
pop (0,3), h = 5
  down  (1,3) h = 6: not lower, mark, queue [(0,4) (1,0) (2,0) (3,0) (1,3)]
  left  (0,2) h = 4: already reaches this sea
  right (0,4) h = 2: already reaches this sea
pop (0,4), h = 2
  down  (1,4) h = 4: not lower, mark, queue [(1,0) (2,0) (3,0) (1,3) (1,4)]
  left  (0,3) h = 5: already reaches this sea
pop (1,0), h = 3
  up    (0,0) h = 3: already reaches this sea
  down  (2,0) h = 4: already reaches this sea
  right (1,1) h = 1: lower than 3, water would not come from there
pop (2,0), h = 4
  up    (1,0) h = 3: already reaches this sea
  down  (3,0) h = 2: already reaches this sea
  right (2,1) h = 5: not lower, mark, queue [(3,0) (1,3) (1,4) (2,1)]
pop (3,0), h = 2
  up    (2,0) h = 4: already reaches this sea
  right (3,1) h = 6: not lower, mark, queue [(1,3) (1,4) (2,1) (3,1)]
pop (1,3), h = 6
  up    (0,3) h = 5: already reaches this sea
  down  (2,3) h = 2: lower than 6, water would not come from there
  left  (1,2) h = 2: lower than 6, water would not come from there
  right (1,4) h = 4: already reaches this sea
pop (1,4), h = 4
  up    (0,4) h = 2: already reaches this sea
  down  (2,4) h = 1: lower than 4, water would not come from there
  left  (1,3) h = 6: already reaches this sea
pop (2,1), h = 5
  up    (1,1) h = 1: lower than 5, water would not come from there
  down  (3,1) h = 6: already reaches this sea
  left  (2,0) h = 4: already reaches this sea
  right (2,2) h = 3: lower than 5, water would not come from there
pop (3,1), h = 6
  up    (2,1) h = 5: already reaches this sea
  left  (3,0) h = 2: already reaches this sea
  right (3,2) h = 2: lower than 6, water would not come from there
sea 0 reach grid:
 1 1 1 1 1
 1 0 0 1 1
 1 1 0 0 0
 1 1 0 0 0
sea 1, start with every edge cell: queue [(0,4) (1,4) (2,4) (3,0) (3,1) (3,2) (3,3) (3,4)]
pop (0,4), h = 2
  down  (1,4) h = 4: already reaches this sea
  left  (0,3) h = 5: not lower, mark, queue [(1,4) (2,4) (3,0) (3,1) (3,2) (3,3) (3,4) (0,3)]
pop (1,4), h = 4
  up    (0,4) h = 2: already reaches this sea
  down  (2,4) h = 1: already reaches this sea
  left  (1,3) h = 6: not lower, mark, queue [(2,4) (3,0) (3,1) (3,2) (3,3) (3,4) (0,3) (1,3)]
pop (2,4), h = 1
  up    (1,4) h = 4: already reaches this sea
  down  (3,4) h = 3: already reaches this sea
  left  (2,3) h = 2: not lower, mark, queue [(3,0) (3,1) (3,2) (3,3) (3,4) (0,3) (1,3) (2,3)]
pop (3,0), h = 2
  up    (2,0) h = 4: not lower, mark, queue [(3,1) (3,2) (3,3) (3,4) (0,3) (1,3) (2,3) (2,0)]
  right (3,1) h = 6: already reaches this sea
pop (3,1), h = 6
  up    (2,1) h = 5: lower than 6, water would not come from there
  left  (3,0) h = 2: already reaches this sea
  right (3,2) h = 2: already reaches this sea
pop (3,2), h = 2
  up    (2,2) h = 3: not lower, mark, queue [(3,3) (3,4) (0,3) (1,3) (2,3) (2,0) (2,2)]
  left  (3,1) h = 6: already reaches this sea
  right (3,3) h = 4: already reaches this sea
pop (3,3), h = 4
  up    (2,3) h = 2: already reaches this sea
  left  (3,2) h = 2: already reaches this sea
  right (3,4) h = 3: already reaches this sea
pop (3,4), h = 3
  up    (2,4) h = 1: already reaches this sea
  left  (3,3) h = 4: already reaches this sea
pop (0,3), h = 5
  down  (1,3) h = 6: already reaches this sea
  left  (0,2) h = 4: lower than 5, water would not come from there
  right (0,4) h = 2: already reaches this sea
pop (1,3), h = 6
  up    (0,3) h = 5: already reaches this sea
  down  (2,3) h = 2: already reaches this sea
  left  (1,2) h = 2: lower than 6, water would not come from there
  right (1,4) h = 4: already reaches this sea
pop (2,3), h = 2
  up    (1,3) h = 6: already reaches this sea
  down  (3,3) h = 4: already reaches this sea
  left  (2,2) h = 3: already reaches this sea
  right (2,4) h = 1: already reaches this sea
pop (2,0), h = 4
  up    (1,0) h = 3: lower than 4, water would not come from there
  down  (3,0) h = 2: already reaches this sea
  right (2,1) h = 5: not lower, mark, queue [(2,2) (2,1)]
pop (2,2), h = 3
  up    (1,2) h = 2: lower than 3, water would not come from there
  down  (3,2) h = 2: already reaches this sea
  left  (2,1) h = 5: already reaches this sea
  right (2,3) h = 2: already reaches this sea
pop (2,1), h = 5
  up    (1,1) h = 1: lower than 5, water would not come from there
  down  (3,1) h = 6: already reaches this sea
  left  (2,0) h = 4: already reaches this sea
  right (2,2) h = 3: already reaches this sea
sea 1 reach grid:
 0 0 0 1 1
 0 0 0 1 1
 1 1 1 1 1
 1 1 1 1 1
both seas (1 where both grids above have 1):
 0 0 0 1 1
 0 0 0 1 1
 1 1 0 0 0
 1 1 0 0 0
```

</details>

### Cost and edge cases {#lc417-cost}

One `spread` pushes every edge cell once and then every other cell at most once, because a cell is marked when it is pushed. Each pushed cell checks 4 neighbours, so one spread takes $\Theta(R \times C)$ time. Two spreads and the final scan add up to $\Theta(R \times C)$ as well. The memory is the two grids `a` and `b` and the queue, which is $\Theta(R \times C)$. The brute force needs $\Theta((R \times C)^2)$ time.

Edge cases from the tests:

- A map with 1 cell: that cell touches both seas, and the answer is 1 cell.
- A flat map, such as 2 rows of 3 equal heights: every cell qualifies, so the answer is 6 cells, because equal heights let the rain run.
- A ring of height 5 around a pit of height 1 on a 3 by 3 map: the 8 cells of the ring qualify and the pit does not, so the answer is 8 cells.
- A slope that rises from the top-left corner to the bottom-right corner, with heights 1 2 3, 2 3 4 and 3 4 5: only the 5 cells on the high side qualify.
- A map with no rows: the answer is 0 cells.
- A map of one row: every cell is on the top edge and on the bottom edge, so every cell qualifies.

> [!NOTE] Interview corner
> **Say aloud.** "Following the water from every cell costs the number of cells squared, so I reverse the flow. From all the edge cells of one sea I climb to neighbours of equal or higher height. That marks every cell whose rain reaches that sea. I do this once for each sea, and the answer is the cells that both searches reach. The time is linear."
>
> **Follow-ups.**
> - Why not depth-first search? It works too, because only reachability is needed and no distance.
> - What if the rain must flow strictly downhill? Replace the comparison `>=` by `>`.
> - What if there is a third sea, for example a lake in the middle? Run one more spread from the lake cells, and keep the cells that were marked by all three searches. Counting the marks per cell does the same.
> - Why not use one search from both seas together? A cell reached by it could be reached from only one sea, and the answer needs both.
>
> **Classic mistakes.** Walking downhill from the sea, which is the direction of the story and not of the search. Writing `>` where `>=` is needed, which stops the rain on flat ground. Comparing a neighbour with the height of the starting edge cell instead of the cell being expanded. Giving the two seas the wrong edges, for example both the top row and the bottom row to one sea. Marking a cell when it is popped.

<Quiz id="q4" />

## Two searches that start at the border {#close}

Both problems asked a question that depends on the border of a grid, and both were solved by one multi-source search instead of a search per cell. In the first problem the seeds were the open cells of the border, the search marked the safe cells in the board itself, and what stayed unmarked was captured. In the second problem the seeds were the edge cells of a sea, the search ran against the flow of the water, and the answer was the intersection of two marked sets.

When a grid question mentions the border, the edge or a sea, look for the seeds first. Then decide in which direction the search must walk, so that one pass over the grid replaces a search from every cell. The next chapter changes the story: a click on a cell of a mine board reveals the cell, and the cells around it can be revealed as well.

<Quiz id="q5" />
