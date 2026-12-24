---
title: "Matrix and Simulation, Round 2, 4: Zeroing Rows and Columns and Life Rules Applied In Place"
slug: "matrix-and-simulation-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two grid problems solved in place: zeroing the row and the column of every zero by keeping flags in the first row and column, and computing one generation of the game of life by storing the old and the new state in one cell."
tags: [data-structures, algorithms, interview-problems, matrix-and-simulation, c]
series: "Data Structures and Algorithms"
series_order: 179
teaches: [lc73-set-matrix-zeroes, lc289-game-of-life]
mentions: [matrix-and-simulation]
prerequisites: [matrix-and-simulation, matrix-and-simulation-problems-3]
merged_from: []
---

A matrix in C is one strip of memory, and the cell in row $i$ and column $j$ of a grid with `cols` columns sits at `m[i * cols + j]`. The chapter on [matrix and simulation](/matrix-and-simulation#row-major) develops this layout, and the same chapter shows how to [walk a boundary](/matrix-and-simulation#spiral), how to [rotate by transposing and reversing](/matrix-and-simulation#rotate), and how to [keep two states in one cell](/matrix-and-simulation#state-encoding). The [first three practice chapters](/matrix-and-simulation-problems-3) used these tools to count, to walk and to fill grids. The two problems here change a grid in place, so the answer has to be built inside the memory that already holds the input.

## How to recognise this pattern {#recognise}

A problem belongs to this pattern when most of the following signals appear together.

- The input is a grid with `rows` rows and `cols` columns, stored flat in C.
- The answer is the same grid after a change, and the statement asks for it in place or with constant extra memory.
- A rule is applied to every cell, and the rule often depends on the neighbours of the cell or on the other cells of its row and column.
- All cells change at the same moment, so the rule reads old values even after some cells have already been updated.
- A step may repeat for a given number of rounds or until nothing changes.

A good first move is to draw a small grid, write the index formula next to it, and ask which piece of information a cell still needs after the update has overwritten something. That piece of information has to be stored somewhere before it is destroyed. Problems that look similar but need other tools are shortest paths on a grid, counting connected regions and the best sum along a path; none of them is an in-place rewrite of a grid.

The first problem sets whole rows and columns to zero, and the second computes one generation of the game of life.

## Zero out the row and the column of every 0 {#lc73}

Practise it on LeetCode: 73. Set Matrix Zeroes.

A grid of integers has `rows` rows and `cols` columns. Wherever the grid holds a 0, the whole row and the whole column of that cell must become 0. The change has to happen in place, and the extra memory should stay constant.

Take the grid with 3 rows and 4 columns

```text
3 8 0 6
2 5 7 4
9 0 1 3
```

The zero in row 0 and column 2 turns row 0 and column 2 into zeros. The zero in row 2 and column 1 turns row 2 and column 1 into zeros. The result has the rows 0 0 0 0, then 2 0 0 4, then 0 0 0 0. Only the cells that share neither a row nor a column with a zero keep their value, which here are 2 and 4.

The first idea is to zero the row and the column as soon as a 0 is seen. That fails, because the zeros just written look exactly like zeros of the input, and they trigger further rows and columns. On our example the whole grid becomes zero. The decision "this row and this column must be cleared" has to be taken from the original zeros only.

### Brute force {#lc73-brute}

The safe version keeps a copy of the grid. It scans the copy, and for every 0 it finds there it writes zeros into the real grid along the row and along the column. Because the scan reads the copy, the zeros written into the real grid cannot spread.

A zero costs `cols` writes for its row and `rows` writes for its column, which is $4 + 3 = 7$ writes in our grid. The grid has two zeros, so the example needs 14 writes. The worst case is a grid made only of zeros, where every cell clears a row and a column. A grid with 200 rows and 200 columns has 40,000 cells, each causing 400 writes, so the cost is 16,000,000 writes. In general the time is $\Theta(\text{rows} \cdot \text{cols} \cdot (\text{rows} + \text{cols}))$, and the copy adds `rows * cols` cells of extra memory. The program is in the box.

<details><summary>Brute force program</summary>

```c title="zero_cross_brute.c"
#include <stdio.h>

/* Brute force: keep a copy of the grid, and for every 0 in
   the COPY zero its row and its column in the real grid.
   Time Theta(rows x cols x (rows + cols)) in the worst case,
   and rows x cols extra memory for the copy. */
#define BR 64
#define BC 64

void zero_cross_brute(int m[], int rows, int cols)
{
    static int copy[BR * BC];
    int i, j, k;
    for (i = 0; i < rows * cols; i++)
        copy[i] = m[i];
    for (i = 0; i < rows; i++)
        for (j = 0; j < cols; j++)
            if (copy[i * cols + j] == 0) {
                for (k = 0; k < cols; k++)
                    m[i * cols + k] = 0;
                for (k = 0; k < rows; k++)
                    m[k * cols + j] = 0;
            }
}

int main(void)
{
    int a[3][4] = {{3, 8, 0, 6}, {2, 5, 7, 4}, {9, 0, 1, 3}};
    int i, j;
    zero_cross_brute(&a[0][0], 3, 4);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++)
            printf(j ? " %d" : "%d", a[i][j]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="zero_cross_brute.c"
0 0 0 0
2 0 0 4
0 0 0 0
```

</details>

### The key observation {#lc73-idea}

A cheaper plan records the dirty rows and columns in two arrays of flags, one entry per row and one per column. One pass marks them, and a second pass clears every cell whose row or column is flagged. This takes $\Theta(\text{rows} \cdot \text{cols})$ time and $\text{rows} + \text{cols}$ extra memory, which is a good answer when constant memory is not demanded. An interviewer will then ask whether the flags can live inside the grid.

They can, because the first row and the first column are memory that the function already owns. If an inner cell $(i, j)$ holds a 0, write 0 into `m[i][0]`, which says "row $i$ is dirty", and into `m[0][j]`, which says "column $j$ is dirty". After the marking pass, every inner cell with a 0 in its row flag or its column flag becomes 0.

The first row and the first column need separate treatment, because the flags overwrite their original contents. They also have their own question: did the first row or the first column contain a 0 in the input? Two variables, `row0` and `col0`, answer it. They are read before any flag is written and they are applied last. Two orders matter. The variables are read first, because marking would overwrite the evidence. The inner cells are filled before the first row and column are cleared, because the flags are still stored there.

### The solution in C {#lc73-code}

The function has five steps: read the two variables, mark, fill the inner cells, clear the first row if needed, and clear the first column if needed. The guard on the first lines returns at once for an empty grid, which has no first row to read. Because the function is longer than a screen, it is shown in two parts. The first part reads the two variables and marks the flags.

```c id="lc73-core"
void zero_cross(int m[], int rows, int cols)
{
    int i, j, row0 = 0, col0 = 0;
    if (rows <= 0 || cols <= 0)
        return;
    for (j = 0; j < cols; j++)
        if (m[j] == 0)
            row0 = 1;
    for (i = 0; i < rows; i++)
        if (m[i * cols] == 0)
            col0 = 1;
    for (i = 1; i < rows; i++)
        for (j = 1; j < cols; j++)
            if (m[i * cols + j] == 0) {
                m[i * cols] = 0;
                m[j] = 0;
            }
```

The second part fills the inner cells from the flags and then applies `row0` and `col0`. Its first loop has to run before the two clearing steps, because those steps overwrite the flags.

```c id="lc73-core-2"
    for (i = 1; i < rows; i++)
        for (j = 1; j < cols; j++)
            if (m[i * cols] == 0 || m[j] == 0)
                m[i * cols + j] = 0;
    if (row0)
        for (j = 0; j < cols; j++)
            m[j] = 0;
    if (col0)
        for (i = 0; i < rows; i++)
            m[i * cols] = 0;
}
```

<details><summary>Full program</summary>

```c title="zero_cross.c"
#include <stdio.h>

/* m is rows x cols, stored row by row (m[i * cols + j]).
   Every cell that is 0 turns its whole row and its whole
   column into 0. The first row and the first column hold
   the flags, so no extra array is needed. */
void zero_cross(int m[], int rows, int cols)
{
    int i, j, row0 = 0, col0 = 0;
    if (rows <= 0 || cols <= 0)
        return;
    for (j = 0; j < cols; j++)
        if (m[j] == 0)
            row0 = 1;
    for (i = 0; i < rows; i++)
        if (m[i * cols] == 0)
            col0 = 1;
    for (i = 1; i < rows; i++)
        for (j = 1; j < cols; j++)
            if (m[i * cols + j] == 0) {
                m[i * cols] = 0;
                m[j] = 0;
            }
    for (i = 1; i < rows; i++)
        for (j = 1; j < cols; j++)
            if (m[i * cols] == 0 || m[j] == 0)
                m[i * cols + j] = 0;
    if (row0)
        for (j = 0; j < cols; j++)
            m[j] = 0;
    if (col0)
        for (i = 0; i < rows; i++)
            m[i * cols] = 0;
}

int main(void)
{
    int a[3][4] = {{3, 8, 0, 6}, {2, 5, 7, 4}, {9, 0, 1, 3}};
    int i, j;
    zero_cross(&a[0][0], 3, 4);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++)
            printf(j ? " %d" : "%d", a[i][j]);
        printf("\n");
    }
    return 0;
}
```

</details>

```text id="lc73-out" output-of="zero_cross.c"
0 0 0 0
2 0 0 4
0 0 0 0
```

<SeeLink src="verify/see/zero_cross.c" output="lc73-out" label="Step through this in See" />

### Trace on our example {#lc73-trace}

The trace uses the grid from the start of the section. The first loop of the function looks at the first row and finds the 0 at column 2, so `row0` becomes 1. The first column holds 3, 2 and 9, so `col0` stays 0.

The marking pass visits the six inner cells. The values 5, 7, 4, 1 and 3 are not zero and nothing happens. The cell in row 2 and column 1 is 0, so the function writes 0 into `m[2][0]` and `m[0][1]`. These two cells are the flags for row 2 and column 1, and the grid now reads 3 0 0 6, then 2 5 7 4, then 0 0 1 3.

The fill pass asks, for every inner cell, whether its row flag or its column flag is 0. The cell with 5 has a zero column flag, because `m[0][1]` is 0, and becomes 0. The cell with 7 has the flag `m[0][2]`, which is the original zero of the first row, so it becomes 0 as well. The cell with 4 has the row flag 2 and the column flag 6, so it keeps its value. In row 2 the row flag is 0, so 1 and 3 become 0. The grid is now 3 0 0 6, then 2 0 0 4, then 0 0 0 0.

Finally `row0` is 1, so the first row is set to zeros. The variable `col0` is 0, so the first column is left alone. Its entry 0 in row 2 stays, which is correct because row 2 had to be cleared anyway, and its entry 2 in row 1 stays. The final grid equals the expected result.

<details><summary>Trace of the run</summary>

```text id="lc73-trace" output-of="zero_cross_trace.c"
start
  3 8 0 6
  2 5 7 4
  9 0 1 3
first row: m[0][2] is 0, row0 = 1
flags: row0 = 1, col0 = 0
mark (1,1) is 5: nothing
mark (1,2) is 7: nothing
mark (1,3) is 4: nothing
mark (2,1) is 0: m[2][0] = 0, m[0][1] = 0
mark (2,2) is 1: nothing
mark (2,3) is 3: nothing
after marking
  3 0 0 6
  2 5 7 4
  0 0 1 3
fill (1,1): m[1][0] = 2, m[0][1] = 0: 5 becomes 0
fill (1,2): m[1][0] = 2, m[0][2] = 0: 7 becomes 0
fill (1,3): m[1][0] = 2, m[0][3] = 6: 4 stays
fill (2,1): m[2][0] = 0, m[0][1] = 0: 0 becomes 0
fill (2,2): m[2][0] = 0, m[0][2] = 0: 1 becomes 0
fill (2,3): m[2][0] = 0, m[0][3] = 6: 3 becomes 0
after filling
  3 0 0 6
  2 0 0 4
  0 0 0 0
row0 = 1: first row zeroed
col0 = 0: first column kept
final
  0 0 0 0
  2 0 0 4
  0 0 0 0
trace matches the real function: yes
```

</details>

### Cost and edge cases {#lc73-cost}

The function visits each cell a fixed number of times. The two reading loops cost $\text{cols} + \text{rows}$ steps, the marking pass and the fill pass each visit $(\text{rows} - 1)(\text{cols} - 1)$ inner cells, and the two clearing loops cost at most $\text{cols} + \text{rows}$ steps. The total is about $2 \cdot \text{rows} \cdot \text{cols}$ steps plus a term proportional to $\text{rows} + \text{cols}$, so the time is $\Theta(\text{rows} \cdot \text{cols})$. Every cell has to be read at least once, so no method can be faster in order of growth. For a grid with 200 rows and 200 columns this is about $2 \cdot 40{,}000 = 80{,}000$ steps plus 800 for the loops over the first row and column, against 16,000,000 writes for the brute force. The extra memory is the two variables `row0` and `col0`, which is $\Theta(1)$.

Edge cases:

- An empty grid has no first row, and the guard returns before any cell is read.
- A grid with one cell keeps its value: a single 0 stays 0 and a single 5 stays 5.
- A grid with one row, such as 0 1 2 3, becomes all zeros, and so does a grid with one column.
- A zero in the corner of the grid, for instance in a 3 by 3 grid whose top left cell is 0, clears the first row and the first column. This is the case that needs `row0` and `col0`.
- A grid without a zero stays as it is, and a grid made only of zeros stays zero.
- Negative numbers are ordinary values: only the value 0 triggers the clearing.

> [!NOTE] Interview corner
> **What to say aloud.** "If I clear while I scan, my own zeros spread, so I must work from the original zeros. The first row and the first column serve as flag storage: a 0 in `m[i][0]` means row $i$ is cleared and a 0 in `m[0][j]` means column $j$ is cleared. Two variables remember whether the first row and the first column held a zero in the input. I mark, fill the inner cells, and clear the first row and column last. The time is $O(\text{rows} \cdot \text{cols})$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** Two flag arrays of length `rows` and `cols` are acceptable when constant extra space is not required, and it is wise to say so first. A variant stores the flag for the first row in `m[0][0]` and uses one variable for the first column. An interviewer may ask how many cells end as zero, which is one extra counter. The same method works for a grid stored column by column when the index formula changes accordingly.
>
> **Classic mistakes.** Clearing while scanning. Reading `row0` and `col0` after the marking pass, which sees flags instead of input. Clearing the first row before the inner fill, which destroys the column flags. Mixing the two flags: `m[i][0]` is the row flag and `m[0][j]` is the column flag. Using `rows` instead of `cols` in the index formula. Starting the inner loops at 0, which lets the flags mark themselves.

<Quiz id="q1" />
<Quiz id="q2" />

## The next generation of a grid of live and dead cells {#lc289}

Practise it on LeetCode: 289. Game of Life.

A grid has `rows` rows and `cols` columns, and every cell is alive (1) or dead (0). A cell has up to eight neighbours, the cells that touch it including the diagonal ones, and cells outside the grid count as dead. In one step, all cells change at the same moment by these rules.

- An alive cell with 2 or 3 alive neighbours stays alive, and otherwise it dies.
- A dead cell with exactly 3 alive neighbours becomes alive.

The task is to replace the grid by the next generation, in place.

Our example is a grid with 5 rows and 5 columns that holds a small shape of five alive cells, often called a glider.

```text
0 1 0 0 0
0 0 1 0 0
1 1 1 0 0
0 0 0 0 0
0 0 0 0 0
```

After one step the rows are 0 0 0 0 0, then 1 0 1 0 0, then 0 1 1 0 0, then 0 1 0 0 0, then 0 0 0 0 0. Two cells have died and two have been born, and the shape has moved one cell down and to the right after four steps of this kind.

Writing each new state into the grid at once gives a wrong answer. The cell in row 0 and column 1 has one alive neighbour and dies, so the program writes 0 there. The cell in row 1 and column 0 then looks at its neighbours, of which three were alive in the old grid but only two are alive now, so the program does not give birth to it. Every cell has to be judged by the old grid.

### Brute force {#lc289-brute}

The direct method computes the next generation into a second grid and copies it back. Each cell looks at its 8 neighbours, so the time is $\Theta(\text{rows} \cdot \text{cols})$, which cannot be improved in order of growth. The cost is memory: the second grid holds `rows * cols` cells, which is 1,000,000 extra integers for a board with 1000 rows and 1000 columns, and one more pass copies the result back. The method is correct, and the question asks for a version that avoids the second grid. The program is in the box.

<details><summary>Brute force program</summary>

```c title="grid_life_brute.c"
#include <stdio.h>

/* Brute force: build the next generation in a second grid,
   then copy it back. Extra memory rows x cols. */
#define LR 64
#define LC 64

void grid_life_brute(int g[], int rows, int cols)
{
    static int next[LR * LC];
    int i, j, r, c, n, k;
    for (i = 0; i < rows; i++)
        for (j = 0; j < cols; j++) {
            k = i * cols + j;
            n = 0;
            for (r = i - 1; r <= i + 1; r++)
                for (c = j - 1; c <= j + 1; c++)
                    if (r >= 0 && r < rows && c >= 0
                        && c < cols && (r != i || c != j))
                        n += g[r * cols + c];
            if (g[k] == 1)
                next[k] = (n == 2 || n == 3);
            else
                next[k] = (n == 3);
        }
    for (i = 0; i < rows * cols; i++)
        g[i] = next[i];
}

int main(void)
{
    int g[5][5] = {{0, 1, 0, 0, 0}, {0, 0, 1, 0, 0},
                   {1, 1, 1, 0, 0}, {0, 0, 0, 0, 0},
                   {0, 0, 0, 0, 0}};
    int i, j, t;
    for (t = 0; t < 2; t++) {
        grid_life_brute(&g[0][0], 5, 5);
        printf("generation %d\n", t + 1);
        for (i = 0; i < 5; i++) {
            for (j = 0; j < 5; j++)
                printf(j ? " %d" : "%d", g[i][j]);
            printf("\n");
        }
    }
    return 0;
}
```

```text output-of="grid_life_brute.c"
generation 1
0 0 0 0 0
1 0 1 0 0
0 1 1 0 0
0 1 0 0 0
0 0 0 0 0
generation 2
0 0 0 0 0
0 0 1 0 0
1 0 1 0 0
0 1 1 0 0
0 0 0 0 0
```

</details>

### The key observation {#lc289-idea}

The rules need the old state of the neighbours, so a cell that has already been updated must still tell its old state to the cells processed after it. Both states can share one integer. Store $\text{old} + 2 \cdot \text{new}$ in each cell. The old state is the remainder of the value divided by 2, and the new state is the quotient. The four possible values read as follows.

| Value | Old state | New state | Meaning |
|---|---|---|---|
| 0 | dead | dead | stays dead |
| 1 | alive | dead | dies |
| 2 | dead | alive | is born |
| 3 | alive | alive | stays alive |

The first pass counts neighbours with `g % 2`, which reads old states only, and adds 2 to a cell when its new state is alive. The second pass divides every cell by 2, which keeps the new state. The test for the new state fits on one line: a cell is alive in the next generation when it has exactly 3 alive neighbours, whatever its old state, or when it is alive now and has 2 alive neighbours.

### The solution in C {#lc289-code}

The solution has a helper that counts the alive neighbours and a main function with the two passes. The helper counts the whole 3 by 3 block around the cell, skipping cells outside the grid, and subtracts the cell itself. This avoids a special case for the centre. The part of the program that carries the idea is the main function, shown here.

```c id="lc289-core"
/* g is rows x cols, stored row by row, 1 = alive, 0 = dead.
   One generation, in place. While we work, a cell holds
   old + 2 * new: old = g % 2, new = g / 2. */
void grid_life(int g[], int rows, int cols)
{
    int i, j, n, old;
    for (i = 0; i < rows; i++)
        for (j = 0; j < cols; j++) {
            n = alive_near(g, rows, cols, i, j);
            old = g[i * cols + j] % 2;
            if (n == 3 || (old == 1 && n == 2))
                g[i * cols + j] += 2;
        }
    for (i = 0; i < rows * cols; i++)
        g[i] = g[i] / 2;
}
```

<details><summary>Full program</summary>

```c title="grid_life.c"
#include <stdio.h>

/* Number of alive neighbours of (i, j): count the 3 x 3
   block around it (cells outside the grid are dead), then
   take away the cell itself. Reads only the OLD state:
   g % 2. */
static int alive_near(const int g[], int rows, int cols,
                      int i, int j)
{
    int r, c, n = 0;
    for (r = i - 1; r <= i + 1; r++)
        for (c = j - 1; c <= j + 1; c++)
            if (r >= 0 && r < rows
                && c >= 0 && c < cols)
                n += g[r * cols + c] % 2;
    return n - g[i * cols + j] % 2;
}

/* g is rows x cols, stored row by row, 1 = alive, 0 = dead.
   One generation, in place. While we work, a cell holds
   old + 2 * new: old = g % 2, new = g / 2. */
void grid_life(int g[], int rows, int cols)
{
    int i, j, n, old;
    for (i = 0; i < rows; i++)
        for (j = 0; j < cols; j++) {
            n = alive_near(g, rows, cols, i, j);
            old = g[i * cols + j] % 2;
            if (n == 3 || (old == 1 && n == 2))
                g[i * cols + j] += 2;
        }
    for (i = 0; i < rows * cols; i++)
        g[i] = g[i] / 2;
}

int main(void)
{
    int g[5][5] = {{0, 1, 0, 0, 0}, {0, 0, 1, 0, 0},
                   {1, 1, 1, 0, 0}, {0, 0, 0, 0, 0},
                   {0, 0, 0, 0, 0}};
    int i, j, t;
    for (t = 0; t < 2; t++) {
        grid_life(&g[0][0], 5, 5);
        printf("generation %d\n", t + 1);
        for (i = 0; i < 5; i++) {
            for (j = 0; j < 5; j++)
                printf(j ? " %d" : "%d", g[i][j]);
            printf("\n");
        }
    }
    return 0;
}
```

</details>

```text id="lc289-out" output-of="grid_life.c"
generation 1
0 0 0 0 0
1 0 1 0 0
0 1 1 0 0
0 1 0 0 0
0 0 0 0 0
generation 2
0 0 0 0 0
0 0 1 0 0
1 0 1 0 0
0 1 1 0 0
0 0 0 0 0
```

<SeeLink src="verify/see/grid_life.c" output="lc289-out" label="Step through this in See" />

### Trace on our example {#lc289-trace}

The first pass visits the cells in row order, and each line of the trace shows the old state, the number of alive neighbours and the stored value. Most cells are dead and have fewer than 3 alive neighbours, so they stay 0. The cells with something to say are the following.

- The cell in row 0 and column 1 is alive with one alive neighbour, so it dies and the stored value is 1.
- The cell in row 1 and column 0 is dead with 3 alive neighbours, so it is born and the stored value is 2.
- The cell in row 1 and column 1 is dead with 5 alive neighbours. Three is the only count that gives birth, so it stays 0.
- The cell in row 1 and column 2 is alive with 3 alive neighbours, so it stays alive and holds 3.
- The cell in row 2 and column 0 is alive with one alive neighbour, so it dies and holds 1.
- The cell in row 2 and column 1 is alive with 3 alive neighbours and holds 3, and the cell in row 2 and column 2 is alive with 2 alive neighbours and also holds 3.
- The cell in row 3 and column 1 is dead with 3 alive neighbours, so it is born and holds 2.

The encoded grid after the first pass is 0 1 0 0 0, then 2 0 3 0 0, then 1 3 3 0 0, then 0 2 0 0 0, then 0 0 0 0 0. The second pass divides each value by 2, which turns 0 and 1 into 0 and turns 2 and 3 into 1. The result is the next generation shown at the start of the section. Cells such as the one in row 1 and column 0 hold the value 2 while the rest of the first pass runs, and `g % 2` still reads that cell as dead, so later neighbours see the old grid.

<details><summary>Trace of the run</summary>

```text id="lc289-trace" output-of="grid_life_trace.c"
start
  0 1 0 0 0
  0 0 1 0 0
  1 1 1 0 0
  0 0 0 0 0
  0 0 0 0 0
pass 1: cell, old, alive neighbours, stored value (old + 2 * new)
(0,0) old 0 near 1 -> 0
(0,1) old 1 near 1 -> 1
(0,2) old 0 near 2 -> 0
(0,3) old 0 near 1 -> 0
(0,4) old 0 near 0 -> 0
(1,0) old 0 near 3 -> 2
(1,1) old 0 near 5 -> 0
(1,2) old 1 near 3 -> 3
(1,3) old 0 near 2 -> 0
(1,4) old 0 near 0 -> 0
(2,0) old 1 near 1 -> 1
(2,1) old 1 near 3 -> 3
(2,2) old 1 near 2 -> 3
(2,3) old 0 near 2 -> 0
(2,4) old 0 near 0 -> 0
(3,0) old 0 near 2 -> 0
(3,1) old 0 near 3 -> 2
(3,2) old 0 near 2 -> 0
(3,3) old 0 near 1 -> 0
(3,4) old 0 near 0 -> 0
(4,0) old 0 near 0 -> 0
(4,1) old 0 near 0 -> 0
(4,2) old 0 near 0 -> 0
(4,3) old 0 near 0 -> 0
(4,4) old 0 near 0 -> 0
encoded
  0 1 0 0 0
  2 0 3 0 0
  1 3 3 0 0
  0 2 0 0 0
  0 0 0 0 0
pass 2 (divide by 2)
  0 0 0 0 0
  1 0 1 0 0
  0 1 1 0 0
  0 1 0 0 0
  0 0 0 0 0
trace matches the real function: yes
```

</details>

### Cost and edge cases {#lc289-cost}

The first pass visits `rows * cols` cells, and each of them reads a block of 9 cells, which is its 8 neighbours and itself. The second pass visits each cell once. The total is about $9 \cdot \text{rows} \cdot \text{cols} + \text{rows} \cdot \text{cols} = 10 \cdot \text{rows} \cdot \text{cols}$ steps, so the time is $\Theta(\text{rows} \cdot \text{cols})$. For a 5 by 5 grid this is about 250 steps, and for a board with 1000 rows and 1000 columns about 10,000,000 steps, with no second board. The extra memory is a few integer variables, which is $\Theta(1)$.

Edge cases:

- An empty grid has no cells, and both loops do nothing.
- A single alive cell has no neighbours and dies.
- In a 3 by 3 grid with every cell alive, the corners have 3 neighbours, the edge cells have 5 and the centre has 8. Only the four corners survive.
- A column of three alive cells in a 3 by 3 grid turns into a row of three, and back again after the next step.
- A 2 by 2 block of alive cells stays unchanged, because every cell has exactly 3 alive neighbours.
- A grid with only dead cells stays dead.
- A row of three alive cells, as a grid with one row, keeps only its middle cell, because the middle cell has 2 neighbours and the end cells have 1.

> [!NOTE] Interview corner
> **What to say aloud.** "Each new state depends on the old states of the neighbours, so I cannot overwrite as I go, and I do not want a second grid. I store $\text{old} + 2 \cdot \text{new}$ in each cell. I read the old state with `% 2`, I write the new state by adding 2, and a last pass divides by 2. The time is $O(\text{rows} \cdot \text{cols})$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** For a very large board that is mostly dead, store only the coordinates of the alive cells and examine those cells and their neighbours. If the board wraps around at its edges, use `(i + rows) % rows` and the same for columns. To run several generations, call the function again. The two states can also be kept in two bits, with `& 1` for the old state and `>> 1` for the new one. Detecting a still shape or a repeating shape means comparing the grid with an earlier generation.
>
> **Classic mistakes.** Counting the cell itself as a neighbour. Testing `g != 0` instead of `g % 2` in the first pass, so that cells holding 2 or 3 are counted as alive by mistake. Forgetting the second pass. Treating the cells outside the grid as alive, or reading outside the array. Applying the rules to the new states. Mixing up "dead with 3" and "alive with 2".

<Quiz id="q3" />
<Quiz id="q4" />

## Keeping information inside the grid {#inside}

Both problems ask for a change of the grid itself, and in both the difficulty is that an update destroys information that later steps still need. In the first problem the original zeros are overwritten by zeros that the function wrote, and the answer is to store the verdicts about rows and columns in the first row and the first column, with two variables for the cells those flags replace. In the second problem the old states are overwritten by new states, and the answer is to store both in one integer as $\text{old} + 2 \cdot \text{new}$.

Each solution has a fixed order of passes, and most mistakes come from changing that order: reading the saved variables late, clearing the flag strip before the fill, or dividing before every cell has been judged. When a new in-place grid problem appears, a useful question is which piece of old information a cell still needs after an update, and where in the grid that piece can be parked.

As an exercise, run the second problem by hand on the 3 by 3 grid with an alive column in the middle, 0 1 0, then 0 1 0, then 0 1 0, and write the encoded grid after the first pass before dividing.

<Quiz id="q5" />
