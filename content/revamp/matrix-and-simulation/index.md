---
title: "Matrix and Simulation: Layouts, Boundaries and In-Place Tricks"
slug: "matrix-and-simulation"
date: "2026-12-24"
updated: "2026-12-24"
description: "Grid problems keep reaching for the same few tools. This chapter covers finding cell (i, j) in a flat block of memory, walking a matrix ring by ring with four walls and two guards, moving through a grid with direction vectors, rotating a square matrix with a transpose and a reversal, and keeping the old and new state of a cell in one int so a whole board can be updated in place."
tags: [data-structures, algorithms, matrix, row-major, spiral-order, simulation, game-of-life, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 9
teaches: [row-major-index-arithmetic, flat-matrix-in-c, flat-index-inverse, diagonal-index-sums, boundary-walking-spiral, spiral-guards, direction-vectors, in-bounds-check, grid-simulation, transpose-and-reverse-rotation, rotation-variants, in-place-state-encoding]
mentions: [row-major-order, column-major-order, matrix-transpose-in-place, spiral-traversal, variable-length-arrays, int-pointer-pointer-vs-2d-array, cache-locality, game-of-life, layer-by-layer-rotation, first-row-column-flags]
prerequisites: [dsa-arrays]
merged_from: []
---

An image is a matrix of pixels, a game board is a matrix of squares, and a seating plan or a map of land and water is a matrix too. Problems about such grids look different from one another, but their code is built from a small set of tools. The first is the arithmetic that finds cell (i, j) in memory. The second walks a matrix along its boundary, one ring at a time. The third moves through a grid one cell at a time with direction vectors, which is how most simulations are written. The fourth turns a square matrix by a transpose and a reversal without a second matrix, and the fifth keeps the old and the new state of a cell in the same int, so that a whole board can be updated in place.

[Arrays as a data structure](/dsa-arrays#two-d) derived the address formulas and showed a transpose and a spiral walk. This chapter recalls those in a few lines and goes further: matrices as flat arrays in C functions, the guards that make the spiral correct on every shape, direction vectors and simulation, rotation in every direction, and in-place state encoding.

**Prerequisites:** [Arrays as a data structure](/dsa-arrays) for row-major order and the in-place transpose. The animations come from [Strux](/strux-the-dsa-workbench).

## A matrix is one strip of memory {#row-major}

C stores `int a[3][4]` as twelve ints in a row: all of row 0, then all of row 1, then all of row 2. This is row-major order, derived in [the arrays chapter](/dsa-arrays#row-major). Element `a[i][j]` has i whole rows of 4 elements before it and then j more, so its position in the strip, its **flat index**, is

$$
k = i \times \text{cols} + j.
$$

Multiplying the flat index by the size of one element gives the **byte offset** from the start of the matrix. With 4-byte ints and the matrix starting at address 1000, `a[1][2]` has flat index $1 \times 4 + 2 = 6$ and lives at address $1000 + 6 \times 4 = 1024$.

![Top: a 3 by 4 grid with rows 11 12 13 14, 21 22 23 24 and 31 32 33 34, with a[1][2] = 23 highlighted. Bottom: the same twelve values in one strip, row 0 then row 1 then row 2, with flat indices 0 to 11 above the cells. An arrow joins a[1][2] to flat index 6. Addresses under the strip start at 1000 and grow by 4 per int, with 1016 at index 4, 1024 at index 6 and 1032 at index 8.](figures/layout.svg)

*Figure 1. Row-major order: the grid is how we draw the matrix, and the strip is how memory holds it.*

The formula also runs backwards. Flat index k belongs to row `k / cols` and column `k % cols`, with C's integer division and remainder, so flat index 9 of a matrix with 4 columns is row 2, column 1. Programs that keep a matrix in a plain one-dimensional array use both directions all the time.

```c title="rowmajor.c"
#include <stdio.h>

// cell (i, j) of a rows x cols matrix is element i * cols + j
int sum_all(const int *m, int rows, int cols)
{
    int s = 0;
    for (int i = 0; i < rows; i++)        // rows outside, columns inside
        for (int j = 0; j < cols; j++)
            s += m[i * cols + j];
    return s;
}

int main(void)
{
    int a[3][4] = {{11, 12, 13, 14}, {21, 22, 23, 24}, {31, 32, 33, 34}};
    int m[12] = {11, 12, 13, 14, 21, 22, 23, 24, 31, 32, 33, 34};
    char *base = (char *)a;
    printf("sizeof a = %zu bytes\n", sizeof a);
    printf("a[1][2] = %d, byte offset %td\n", a[1][2], (char *)&a[1][2] - base);
    printf("a[2][3] = %d, byte offset %td\n", a[2][3], (char *)&a[2][3] - base);
    printf("m[1 * 4 + 2] = %d\n", m[1 * 4 + 2]);
    printf("flat index 9 is row %d, column %d\n", 9 / 4, 9 % 4);
    printf("sum = %d\n", sum_all(m, 3, 4));
    return 0;
}
```

```text id="rowmajor-out" output-of="rowmajor"
sizeof a = 48 bytes
a[1][2] = 23, byte offset 24
a[2][3] = 34, byte offset 44
m[1 * 4 + 2] = 23
flat index 9 is row 2, column 1
sum = 270
```

The program fills a real two-dimensional `int a[3][4]` and a flat `int m[12]` with the same values. The byte offsets come from subtracting real addresses, and they are 24 and 44, the flat indices 6 and 11 times 4. `sum_all` reads the flat array as a matrix with `m[i * cols + j]`, and because the outer loop runs over rows and the inner loop over columns, it reads memory from the first int to the last in order.

Two more index facts come up again and again in grid problems. All cells on one diagonal running down to the right share the same value of $i - j$, and all cells on one anti-diagonal, running down to the left, share the same $i + j$. In an R × C matrix, $i + j$ runs from 0 to $R + C - 2$, so there are $R + C - 1$ anti-diagonals: 6 in a 3 × 4 matrix. A walk along the diagonals is therefore a loop over that sum. In a square n × n matrix the main diagonal is $i = j$ and the anti-diagonal is $i + j = n - 1$.

<Quiz id="q1" />

### Passing a matrix to a function {#passing}

[The pointer chapter](/pointer-arithmetic-and-arrays#passing-2d) explains the two forms C offers for a real two-dimensional array. A parameter declared `int m[][4]` receives a pointer to rows of 4 ints, so the column count is fixed when the program is compiled; a variable-length array parameter `int m[rows][cols]` lets both sizes vary. [An `int **`](/pointer-arithmetic-and-arrays#int-pp-vs-2d) is something else: a pointer to an array of row pointers. Passing `int a[3][4]` where an `int **` is expected is a type error, and forcing it with a cast makes the function read ints as if they were addresses.

This chapter uses a third form that works for any shape in every version of C. The matrix lives in one flat block, and the function receives a pointer to the first element together with both sizes, `const int *m, int rows, int cols`, and reads `m[i * cols + j]`. A matrix whose size is known only at run time then costs one allocation, `malloc(rows * cols * sizeof *m)`, and one `free`. An array of row pointers allocated row by row costs $\text{rows} + 1$ allocations, its rows can lie anywhere in memory, and every access first loads a row pointer. In return the rows may have different lengths, and two rows can be swapped by swapping two pointers.

The order of the loops affects speed, as the arrays chapter measured for [column-major walks](/dsa-arrays#column-major). Walking along a row touches neighbouring ints, so each cache line the processor loads is used in full. Walking down a column jumps a whole row at every step, cols × 4 bytes, and on a large matrix each step can land in a different cache line. Both orders visit the same cells, but only the row-by-row order reads memory in sequence.

<StruxReplay input="verify/strux/mat-colmajor.json" label="Watch the column-by-column walk in Strux" />

In Strux the same 3 × 4 matrix is walked column by column: every step down a column jumps 4 ints, 16 bytes, ahead in the strip, and the step to the next column jumps back.

> [!DEEPER] Going deeper
> Passing `&a[0][0]` of an `int a[3][4]` to a function that expects a flat `const int *`, and reading 12 ints through it, works with every mainstream compiler, and a lot of real code does it. A strict reading of the C standard says that pointer arithmetic is defined only within one array object, and `&a[0][0]` points into the row `a[0]`, which has 4 elements, so indexing it at 6 is formally undefined behaviour. Keeping the matrix in a flat array from the start, as the programs here do, avoids the question. The same standard made variable-length arrays optional in C11 (a compiler without them defines `__STDC_NO_VLA__`), which is one more reason the flat form is common in portable code. C23 made variably modified types mandatory again, so a parameter such as `int m[rows][cols]` must be accepted, but declaring a local VLA is still optional. The flat formula extends to more dimensions: in an X × Y × Z array, element (i, j, k) has flat index $(i \times Y + j) \times Z + k$.

<Quiz id="q2" />

## Walking the boundary in a spiral {#spiral}

Spiral order lists a matrix clockwise from the outside in. [The arrays chapter](/dsa-arrays#spiral) introduced the method with four walls: `top` and `bottom` are the first and last rows not yet printed, and `left` and `right` are the first and last columns not yet printed. One round prints four sides and moves one wall inwards after each side:

1. the top row, left to right, and then `top` moves down;
2. the right column, top to bottom, and then `right` moves left;
3. the bottom row, right to left, and then `bottom` moves up;
4. the left column, bottom to top, and then `left` moves right.

The loop runs while top ≤ bottom and left ≤ right, that is, while some cell still lies between the walls.

![A 3 by 4 grid holding 1 to 12 row by row, with the cells coloured by the side that prints them: the top row 1 2 3 4, the right column 8 12, the bottom row 11 10 9 and the left column 5 in the first round, and 6 7 in the second round. Thick lines mark the walls at the start of the second round, top and bottom at row 1, left at column 1 and right at column 2.](figures/spiral.svg)

*Figure 2. Spiral order on a 3 by 4 matrix, coloured by the side that prints each cell.*

On the 3 × 4 matrix holding 1 to 12, the first round prints 1 2 3 4, then 8 12, then 11 10 9, then 5. The walls now stand at top = bottom = 1, left = 1 and right = 2, so one row of two cells remains. The second round prints 6 7 along its top row and moves `top` to 2. The right column from row 2 down to row 1 is empty, and the walls have crossed.

```c id="spiral-fn"
// spiral order of a rows x cols matrix (flat, row-major) into out[]
int spiral(const int *m, int rows, int cols, int out[])
{
    int top = 0, bottom = rows - 1, left = 0, right = cols - 1;
    int k = 0;
    while (top <= bottom && left <= right) {
        for (int j = left; j <= right; j++)       // top row, left to right
            out[k++] = m[top * cols + j];
        top++;
        for (int i = top; i <= bottom; i++)       // right column, downwards
            out[k++] = m[i * cols + right];
        right--;
        if (top <= bottom) {                      // is a row still left?
            for (int j = right; j >= left; j--)   // bottom row, right to left
                out[k++] = m[bottom * cols + j];
            bottom--;
        }
        if (left <= right) {                      // is a column still left?
            for (int i = bottom; i >= top; i--)   // left column, upwards
                out[k++] = m[i * cols + left];
            left++;
        }
    }
    return k;
}
```

The function writes the cells into `out[]` instead of printing them, so that a caller can test the result or use it. The full program runs it on five shapes cut from the same twelve numbers.

<details><summary>Full program</summary>

```c title="spiral.c"
#include <stdio.h>

// spiral order of a rows x cols matrix (flat, row-major) into out[]
int spiral(const int *m, int rows, int cols, int out[])
{
    int top = 0, bottom = rows - 1, left = 0, right = cols - 1;
    int k = 0;
    while (top <= bottom && left <= right) {
        for (int j = left; j <= right; j++)       // top row, left to right
            out[k++] = m[top * cols + j];
        top++;
        for (int i = top; i <= bottom; i++)       // right column, downwards
            out[k++] = m[i * cols + right];
        right--;
        if (top <= bottom) {                      // is a row still left?
            for (int j = right; j >= left; j--)   // bottom row, right to left
                out[k++] = m[bottom * cols + j];
            bottom--;
        }
        if (left <= right) {                      // is a column still left?
            for (int i = bottom; i >= top; i--)   // left column, upwards
                out[k++] = m[i * cols + left];
            left++;
        }
    }
    return k;
}

void show(const int *m, int rows, int cols)
{
    int out[64];
    int n = spiral(m, rows, cols, out);
    printf("%d x %d:", rows, cols);
    for (int k = 0; k < n; k++)
        printf(" %d", out[k]);
    printf("\n");
}

int main(void)
{
    int a[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    show(a, 3, 4);      // wide
    show(a, 4, 3);      // tall
    show(a, 3, 3);      // square: a centre is left over
    show(a, 1, 4);      // one row
    show(a, 4, 1);      // one column
    return 0;
}
```

</details>

```text id="spiral-out" output-of="spiral"
3 x 4: 1 2 3 4 8 12 11 10 9 5 6 7
4 x 3: 1 2 3 6 9 12 11 10 7 4 5 8
3 x 3: 1 2 3 6 9 8 7 4 5
1 x 4: 1 2 3 4
4 x 1: 1 2 3 4
```

Every cell is written exactly once, and each wall moves at most once per side, so the time is $\Theta(\text{rows} \times \text{cols})$ and the only extra memory beyond `out[]` is the four walls and a counter.

<StruxReplay input="verify/strux/spiral-3x4.json" label="Watch the 3 by 4 spiral in Strux" />

<Quiz id="q3" />

### The two guards {#guards}

The two `if` tests inside the loop are where most spiral bugs live. After the top row is printed and `top` moves down, there may be no row left between the walls; after the right column is printed and `right` moves in, there may be no column left. So the bottom row is printed only if top ≤ bottom, and the left column only if left ≤ right.

Without the first guard, a single remaining row is printed twice, once forwards as a top row and once backwards as a bottom row. On a 1 × 4 matrix the output becomes 1 2 3 4 3 2 1: after the top row, `right` has moved to column 2, and the bottom-row loop walks row 0 again from column 2 back to column 0. On the 3 × 4 matrix the same bug prints 6 a second time after 6 7. Without the second guard, a single remaining column is printed twice in the same way, and a 4 × 1 matrix gives 1 2 3 4 3 2.

Square matrices hide both bugs. Their walls cross only after complete rounds, and when n is odd the last round is a single centre cell, which the top-row loop prints; the later loops are empty with or without the guards. A spiral should therefore be tested on a wide matrix, a tall one, a single row, a single column and a 1 × 1 matrix, which is why the program above runs five shapes.

<Quiz id="q4" />

> [!STRUX] Practice in Strux
> - [Spiral order](strux:topic/mat-spiral) has presets for a wide, a tall and a one-row matrix; predict which guard stops a side before you play each one.
> - [Row-major layout in memory](strux:topic/mat-rowmajor) shows every `m[i][j]` beside its place in the strip; switch between row and column order and compare the jumps.

## Direction vectors and grid simulation {#directions}

The spiral moves along straight sides, but many grid problems move one cell at a time: a robot that follows commands, a snake in a game, a fire that spreads to the cells around it. Such code keeps a position (r, c) and a direction d, and stores the four moves in two small arrays, `dr = {-1, 0, 1, 0}` and `dc = {0, 1, 0, -1}`. Direction 0 is up, 1 is right, 2 is down and 3 is left, so the next cell in direction d is `(r + dr[d], c + dc[d])`. Because the directions are listed clockwise, turning right is `d = (d + 1) % 4` and turning round is `(d + 2) % 4`.

![Left: a cell (r, c) with four arrows: d = 0 up, adding (−1, 0); d = 1 right, adding (0, 1); d = 2 down, adding (1, 0); d = 3 left, adding (0, −1). Below it, turn right: d = (d + 1) % 4. Right: a 3 by 4 grid in which each cell shows how many of its 8 surrounding cells lie inside the grid, 3 in the corners, 5 along the edges and 8 in the two middle cells.](figures/directions.svg)

*Figure 3. The four direction vectors, and the number of neighbours inside a 3 by 4 grid.*

Turning left is one step anticlockwise, and it must be written `(d + 3) % 4`. The tempting `(d - 1) % 4` fails when d is 0, because the result of C's `%` takes the sign of its left operand: $(0 - 1)$ % 4 is −1, and `dr[-1]` reads outside the array. A board that wraps around at its edges, like a torus, needs the same care. The row above r is `(r - 1 + rows) % rows`, where adding rows keeps the left operand from going negative.

Before a simulation reads a cell, it checks that the cell lies inside the grid, $0 \le r < \text{rows}$ and $0 \le c < \text{cols}$. The test comes first and is joined to the read with `&&`, so that C's short-circuit evaluation stops before `m[-1]` or `m[rows]` is touched. Counting the cells around (r, c) uses the same test inside two nested loops over the offsets −1, 0 and 1, skipping the pair (0, 0). As Figure 3 shows, a corner cell has 3 neighbours inside the grid, a cell on an edge has 5 and an inner cell has 8.

Every grid simulation comes down to three decisions: the state (here a position, a direction and which cells have been seen), the rule for one step, and the condition that stops it. Its cost is the number of steps times the cost of one step.

<Quiz id="q5" />

### The spiral as a simulation {#walk}

The spiral can also be produced by a simulation instead of walls. Start at (0, 0) facing right. At every step, record the cell and look at the next one; if it is outside the grid or already seen, turn right once; then move. After rows × cols steps every cell has been visited.

```c id="walk-fn"
int dr[4] = {-1, 0, 1, 0};   // d = 0 up, 1 right, 2 down, 3 left
int dc[4] = {0, 1, 0, -1};

// visit every cell: start at (0, 0) facing right, and turn right
// whenever the next cell is outside or already seen
void walk(int rows, int cols, int order[])
{
    char seen[MAX * MAX] = {0};
    int r = 0, c = 0, d = 1;
    for (int k = 0; k < rows * cols; k++) {
        order[k] = r * cols + c;
        seen[r * cols + c] = 1;
        int nr = r + dr[d], nc = c + dc[d];
        if (!inside(nr, nc, rows, cols) || seen[nr * cols + nc]) {
            d = (d + 1) % 4;                       // turn right
            nr = r + dr[d];
            nc = c + dc[d];
        }
        r = nr;
        c = nc;
    }
}
```

On the 3 × 4 matrix the walk visits (0,0) (0,1) (0,2) (0,3) (1,3) (2,3) (2,2) (2,1) (2,0) (1,0) (1,1) (1,2), the same twelve cells in the same order as the walls give, and it turns at (0,3), (2,3), (2,0) and (1,0). The `seen` array is flat too, indexed by `r * cols + c`. Until the last cell, one turn always leads to a free cell, so each step costs O(1) and the walk takes $\Theta(\text{rows} \times \text{cols})$ time, like the walls. The difference is memory: the walk needs a `seen` array as large as the matrix, and the walls need four ints. The simulation is the more general tool, because it still works when the moves stop being a neat spiral, for example when a robot follows a list of commands or turns at obstacles.

<details><summary>Full program</summary>

```c title="dirs.c"
#include <stdio.h>

#define MAX 64

int dr[4] = {-1, 0, 1, 0};   // d = 0 up, 1 right, 2 down, 3 left
int dc[4] = {0, 1, 0, -1};

int inside(int r, int c, int rows, int cols)
{
    return r >= 0 && r < rows && c >= 0 && c < cols;
}

// visit every cell: start at (0, 0) facing right, and turn right
// whenever the next cell is outside or already seen
void walk(int rows, int cols, int order[])
{
    char seen[MAX * MAX] = {0};
    int r = 0, c = 0, d = 1;
    for (int k = 0; k < rows * cols; k++) {
        order[k] = r * cols + c;
        seen[r * cols + c] = 1;
        int nr = r + dr[d], nc = c + dc[d];
        if (!inside(nr, nc, rows, cols) || seen[nr * cols + nc]) {
            d = (d + 1) % 4;                       // turn right
            nr = r + dr[d];
            nc = c + dc[d];
        }
        r = nr;
        c = nc;
    }
}

// how many of the 8 cells around (r, c) exist
int neighbours(int r, int c, int rows, int cols)
{
    int count = 0;
    for (int i = -1; i <= 1; i++)
        for (int j = -1; j <= 1; j++)
            if ((i != 0 || j != 0) && inside(r + i, c + j, rows, cols))
                count++;
    return count;
}

int main(void)
{
    int order[12];
    walk(3, 4, order);
    printf("walk 3 x 4:");
    for (int k = 0; k < 12; k++)
        printf(" (%d,%d)", order[k] / 4, order[k] % 4);
    printf("\nneighbours: corner %d, edge %d, middle %d\n",
           neighbours(0, 0, 3, 4), neighbours(0, 2, 3, 4),
           neighbours(1, 1, 3, 4));
    return 0;
}
```

```text id="dirs-out" output-of="dirs"
walk 3 x 4: (0,0) (0,1) (0,2) (0,3) (1,3) (2,3) (2,2) (2,1) (2,0) (1,0) (1,1) (1,2)
neighbours: corner 3, edge 5, middle 8
```

</details>

## Rotating by transpose and reverse {#rotate}

Rotating an n × n image by 90 degrees clockwise sends the element in row i, column j to row j, column $n - 1 - i$: the first row becomes the last column, the second row the column before it, and so on. With a second matrix the rotation is one assignment per cell, `b[j][n - 1 - i] = a[i][j]`, at the cost of $n^2$ extra cells. Two simple in-place steps give the same result with no second matrix.

The transpose, as in [the arrays chapter](/dsa-arrays#transpose), swaps `a[i][j]` with `a[j][i]` for every pair above the main diagonal, so it sends (i, j) to (j, i). [Reversing](/dsa-arrays#reverse) every row then sends column j of each row to column $n - 1 - j$. Done in this order, the two steps send

$$
(i, j) \to (j, i) \to (j,\, n - 1 - i),
$$

which is exactly the clockwise rotation.

![Three 3 by 3 grids. The start holds 1 2 3, 4 5 6, 7 8 9 with the diagonal 1, 5, 9 shaded. After the transpose the rows read 1 4 7, 2 5 8, 3 6 9. After reversing each row they read 7 4 1, 8 5 2, 9 6 3, the start turned 90 degrees clockwise.](figures/rotate.svg)

*Figure 4. A clockwise quarter turn as a transpose followed by a reversal of each row.*

```c id="rotate-fn"
// n x n matrix, flat and row-major: a[i * n + j] is row i, column j
void swap(int *x, int *y) { int t = *x; *x = *y; *y = t; }

void transpose(int *a, int n)              // mirror in the main diagonal
{
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)    // above the diagonal only
            swap(&a[i * n + j], &a[j * n + i]);
}

void reverse_rows(int *a, int n)           // mirror left to right
{
    for (int i = 0; i < n; i++)
        for (int l = 0, r = n - 1; l < r; l++, r--)
            swap(&a[i * n + l], &a[i * n + r]);
}

void rotate_cw(int *a, int n)              // 90 degrees clockwise
{
    transpose(a, n);
    reverse_rows(a, n);
}
```

```text id="rotate-out" output-of="rotate"
after transpose:
  1  4  7
  2  5  8
  3  6  9
then each row reversed (clockwise):
  7  4  1
  8  5  2
  9  6  3
the start turned anticlockwise:
  3  6  9
  2  5  8
  1  4  7
```

For the matrix holding 1 to 9, the transpose swaps 2 with 4, 3 with 7 and 6 with 8, and the diagonal 1, 5, 9 stays. Reversing the rows then swaps 1 with 7, 2 with 8 and 3 with 9. The inner loop of the transpose must start at `j = i + 1`; starting it at 0 would swap every pair twice and leave the matrix as it was. In general the transpose makes $n(n - 1)/2$ swaps and the row reversal $n \lfloor n/2 \rfloor$, here 3 and 3, so the rotation takes $\Theta(n^2)$ time and needs one temporary int of extra memory.

<StruxReplay input="verify/strux/transpose-3x3.json" label="Watch the transpose step in Strux" />

<details><summary>Full program</summary>

```c title="rotate.c"
#include <stdio.h>

// n x n matrix, flat and row-major: a[i * n + j] is row i, column j
void swap(int *x, int *y) { int t = *x; *x = *y; *y = t; }

void transpose(int *a, int n)              // mirror in the main diagonal
{
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)    // above the diagonal only
            swap(&a[i * n + j], &a[j * n + i]);
}

void reverse_rows(int *a, int n)           // mirror left to right
{
    for (int i = 0; i < n; i++)
        for (int l = 0, r = n - 1; l < r; l++, r--)
            swap(&a[i * n + l], &a[i * n + r]);
}

void rotate_cw(int *a, int n)              // 90 degrees clockwise
{
    transpose(a, n);
    reverse_rows(a, n);
}

void reverse_cols(int *a, int n)           // mirror top to bottom
{
    for (int j = 0; j < n; j++)
        for (int t = 0, b = n - 1; t < b; t++, b--)
            swap(&a[t * n + j], &a[b * n + j]);
}

void rotate_ccw(int *a, int n)             // 90 degrees anticlockwise
{
    transpose(a, n);
    reverse_cols(a, n);
}

void show(const char *title, const int *a, int n)
{
    printf("%s\n", title);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++)
            printf("%3d", a[i * n + j]);
        printf("\n");
    }
}

int main(void)
{
    int a[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    int b[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    transpose(a, 3);
    show("after transpose:", a, 3);
    reverse_rows(a, 3);
    show("then each row reversed (clockwise):", a, 3);
    rotate_ccw(b, 3);
    show("the start turned anticlockwise:", b, 3);
    return 0;
}
```

</details>

<SeeLink src="verify/see/rotate.c" label="Step through the rotation in See" />

### Other turns and non-square matrices {#other-turns}

A quarter turn anticlockwise sends (i, j) to $(n - 1 - j,\, i)$. It is the transpose followed by a reversal of every column, or equally a reversal of every row followed by the transpose, and on the example it gives 3 6 9 / 2 5 8 / 1 4 7, the last grid of the output. A half turn sends (i, j) to $(n - 1 - i,\, n - 1 - j)$, which is a reversal of the rows followed by a reversal of the columns. In flat terms it is simpler still. For an R × C matrix the half turn moves flat index $k = i \times C + j$ to

$$
\begin{aligned}
&(R - 1 - i) \times C + (C - 1 - j)\\
&\quad = RC - 1 - k,
\end{aligned}
$$

so a half turn is a reversal of the whole flat array, and it works for any R × C matrix because the shape does not change.

A quarter turn of a matrix that is not square changes its shape: an R × C matrix becomes C × R, and the transpose trick needs a square. The usual answer is a new array b with C rows and R columns, filled by `b[j][R - 1 - i] = a[i][j]`. Transposing a non-square matrix in place is possible by following the cycles of the index permutation, but it is far more involved and seldom needed.

> [!DEEPER] Going deeper
> The other standard in-place rotation works ring by ring. In an n × n matrix the cell (i, j) goes to (j, n − 1 − i), that one to (n − 1 − i, n − 1 − j), that one to (n − 1 − j, i), and that one back to (i, j), so the cells move in groups of four. Saving one cell of a group in a temporary and shifting the other three one place along the cycle rotates the group with four writes. There are $\lfloor n/2 \rfloor$ rings and $\lfloor n^2/4 \rfloor$ groups: 2 groups for a 3 × 3 matrix and 4 for a 4 × 4. Every element moves once, where the transpose-and-reverse method moves most elements twice, but the two-step method is much easier to write correctly and to explain, and both take $\Theta(n^2)$ time.

<Quiz id="q6" />

> [!STRUX] Practice in Strux
> - [Transpose in place](strux:topic/mat-transpose) has 2 × 2, 3 × 3 and 4 × 4 presets and an already symmetric one; predict the number of swaps before you play.
> - [Reverse in place](strux:topic/arr-reverse) is the row-reversal step on its own; count the swaps for an odd and an even length.

## Keeping two states in one cell {#state-encoding}

Some simulations update every cell of a grid at once from the cells around it. The best known is John Conway's Game of Life, published in 1970. Every cell is alive (1) or dead (0), and the next generation follows from the number of live cells among its 8 neighbours:

- a live cell with 2 or 3 live neighbours stays alive;
- a dead cell with exactly 3 live neighbours becomes alive;
- every other cell is dead in the next generation.

All cells change at the same moment, so every count must use the old generation. Updating the grid cell by cell in place breaks that rule. Take the blinker of Figure 5, a vertical line of three live cells in column 1 of a 4 × 4 grid. Cell (0, 1) has 1 live neighbour and dies. If it were written as 0 straight away, cell (1, 0), visited a few steps later in row-major order, would count 2 live neighbours instead of 3 and would not be born, and cell (1, 1) would count 1 instead of 2 and would die. A copy of the grid avoids the problem at the cost of rows × cols extra cells. In-place state encoding avoids it with no copy.

### The encoding old + 2 × new {#encoding}

A cell only ever holds 0 or 1, but an int has room for much more. Pass 1 visits every cell, works out its next state from the old states around it, and stores both states in the cell as

$$
v = \text{old} + 2 \times \text{new}.
$$

The four possible values mean: 0, dead and stays dead; 1, alive and dies; 2, dead and is born; 3, alive and survives. The old state is `v % 2` and the new state is `v / 2`. During pass 1 every neighbour is read with `% 2`. A cell not yet visited still holds 0 or 1, which `% 2` leaves unchanged, and a cell already visited holds a value from 0 to 3, from which `% 2` recovers the old state. Pass 2 then divides every cell by 2, which keeps only the new state.

```c id="life-fn"
// Each cell holds old + 2 * new: old = g % 2, new = g / 2.
int alive_around(const int *g, int rows, int cols, int r, int c)
{
    int count = 0;
    for (int i = r - 1; i <= r + 1; i++)
        for (int j = c - 1; j <= c + 1; j++)
            if ((i != r || j != c) && i >= 0 && i < rows && j >= 0 && j < cols)
                count += g[i * cols + j] % 2;      // the OLD state only
    return count;
}

void encode(int *g, int rows, int cols)            // pass 1
{
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++) {
            int n = alive_around(g, rows, cols, r, c);
            int old = g[r * cols + c] % 2;
            int next = old ? (n == 2 || n == 3) : (n == 3);
            g[r * cols + c] = old + 2 * next;      // 0, 1, 2 or 3
        }
}
```

![Three 4 by 4 grids. Generation 0 has a vertical line of three live cells in column 1. After pass 1 the rows read 0 1 0 0, 2 3 2 0, 0 1 0 0 and 0 0 0 0. Generation 1, after dividing by 2, is a horizontal line of three live cells in row 1. A legend says 0 stays dead, 1 dies, 2 is born and 3 survives.](figures/life.svg)

*Figure 5. One generation of the blinker in place: pass 1 stores both states, pass 2 keeps the new one.*

On the blinker, pass 1 leaves the rows 0 1 0 0, 2 3 2 0, 0 1 0 0 and 0 0 0 0. The 1s at (0, 1) and (2, 1) are live cells with one live neighbour, which die. The 3 at (1, 1) is a live cell with two, which survives. The 2s at (1, 0) and (1, 2) are dead cells with exactly three, which are born. Pass 2 leaves the horizontal line in row 1, and one more generation brings the vertical line back, so the blinker repeats every 2 generations. Each cell reads at most 8 neighbours, so one generation takes $\Theta(\text{rows} \times \text{cols})$ time with $\Theta(1)$ extra memory, where the copy would need rows × cols more cells.

<details><summary>Full program</summary>

```c title="life.c"
#include <stdio.h>

// Each cell holds old + 2 * new: old = g % 2, new = g / 2.
int alive_around(const int *g, int rows, int cols, int r, int c)
{
    int count = 0;
    for (int i = r - 1; i <= r + 1; i++)
        for (int j = c - 1; j <= c + 1; j++)
            if ((i != r || j != c) && i >= 0 && i < rows && j >= 0 && j < cols)
                count += g[i * cols + j] % 2;      // the OLD state only
    return count;
}

void encode(int *g, int rows, int cols)            // pass 1
{
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++) {
            int n = alive_around(g, rows, cols, r, c);
            int old = g[r * cols + c] % 2;
            int next = old ? (n == 2 || n == 3) : (n == 3);
            g[r * cols + c] = old + 2 * next;      // 0, 1, 2 or 3
        }
}

void decode(int *g, int rows, int cols)            // pass 2
{
    for (int k = 0; k < rows * cols; k++)
        g[k] /= 2;                                 // keep the new state
}

void show(const char *title, const int *g, int rows, int cols)
{
    printf("%s\n", title);
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++)
            printf(" %d", g[r * cols + c]);
        printf("\n");
    }
}

int main(void)
{
    int g[16] = {0, 1, 0, 0,
                 0, 1, 0, 0,
                 0, 1, 0, 0,
                 0, 0, 0, 0};
    show("generation 0:", g, 4, 4);
    encode(g, 4, 4);
    show("after pass 1 (old + 2 * new):", g, 4, 4);
    decode(g, 4, 4);
    show("generation 1:", g, 4, 4);
    encode(g, 4, 4);
    decode(g, 4, 4);
    show("generation 2:", g, 4, 4);
    return 0;
}
```

```text id="life-out" output-of="life"
generation 0:
 0 1 0 0
 0 1 0 0
 0 1 0 0
 0 0 0 0
after pass 1 (old + 2 * new):
 0 1 0 0
 2 3 2 0
 0 1 0 0
 0 0 0 0
generation 1:
 0 0 0 0
 1 1 1 0
 0 0 0 0
 0 0 0 0
generation 2:
 0 1 0 0
 0 1 0 0
 0 1 0 0
 0 0 0 0
```

</details>

<SeeLink src="verify/see/life.c" label="Step through one generation in See" />

The classic mistake is to count a neighbour as alive whenever its value is not 0. A cell holding 2 is dead in the old generation, so a test with `!= 0` counts a newborn cell as a live neighbour, and the result then depends on the order of the scan. While pass 1 runs, every read has to decode the old state.

The idea works whenever the values in use leave spare room in the cell. With states 0 to s − 1, store old + s × new and decode with `% s` and `/ s`; a negative sign or an unused value can serve as a marker in the same way. A related trick keeps one flag per row and one per column inside the matrix's own first row and first column, so that whole rows and columns can be marked with O(1) extra memory. When memory is not tight, two grids that swap roles after every generation are simpler to write and to check.

<Quiz id="q7" />

<Quiz id="q8" />

## Recognising matrix and simulation problems {#recognise}

A problem belongs to this family when its input is a grid, or a position and a direction, and the work is a walk over cells in some order or a step-by-step update. The table collects the tools of this chapter.

| Tool | Rule and cost | Classic mistake |
|:--|:--|:--|
| flat index | `i * cols + j`, back with `/` and `%`; $O(1)$ | rows and cols swapped |
| four walls | one side per wall, then move it in; $\Theta(RC)$ | last row or column twice |
| directions | `dr`, `dc`, turn with `% 4`; $O(1)$ a step | reading outside; `(d - 1) % 4` |
| transpose, reverse | swap above the diagonal, reverse rows; $\Theta(n^2)$ time, $O(1)$ extra | swapping every pair twice |
| state encoding | old + 2 × new; $\Theta(RC)$ time, $O(1)$ extra | reading a new state |

A few questions settle most designs. Does the order of visits follow the shape of the matrix, by rows, columns, rings or diagonals, or does it follow a moving agent? The first calls for index arithmetic or walls, the second for direction vectors and an inside test. Does every cell change at once from its neighbours? Then every read must see the old generation, through a copy or an encoding. Must the work happen in place? Then look for a sequence of simple in-place steps, such as a transpose and a reversal, or for spare values in the cells.

The problem chapters that follow use these tools one problem at a time: reading a matrix in a spiral and rotating it in place, filling a spiral and walking the diagonals, and later zeroing rows and columns and running the Game of Life in place.

## Exercise: a full 3 by 3 board {#exercise}

**Problem.** Every cell of a 3 × 3 Life board is alive. Write down the values the cells hold after pass 1 of the encoding, the board after pass 2, and the board one generation later.

> [!SOLUTION] Show solution
>
> 1. Every cell is alive, so its live neighbours are all its neighbours inside the board. A corner has 3, a cell in the middle of an edge has 5 and the centre has 8, as in Figure 3.
> 2. A corner is alive with 3 live neighbours, so it survives and holds $1 + 2 \times 1 = 3$. An edge cell is alive with 5 and the centre is alive with 8, so both die and hold $1 + 2 \times 0 = 1$.
> 3. After pass 1 the rows read 3 1 3, 1 1 1 and 3 1 3.
> 4. Pass 2 divides by 2 and leaves the rows 1 0 1, 0 0 0 and 1 0 1: only the four corners are alive.
> 5. One generation later, each corner has 0 live neighbours and dies. Each edge cell is dead with 2 live neighbours and the centre is dead with 4, so none is born, and the board is empty.

## Practice {#practice}

> [!NOTE] Practice
> - [Labels for the numbers 1 to n](/matrix-and-simulation-problems-1#lc412); [Drinks from exchanging empties](/matrix-and-simulation-problems-1#lc1518)
> - [Reading a matrix in a spiral](/matrix-and-simulation-problems-2#lc54); [Turning a matrix in place](/matrix-and-simulation-problems-2#lc48)
> - [Filling a matrix in a spiral](/matrix-and-simulation-problems-3#lc59); [Reading a matrix by diagonals](/matrix-and-simulation-problems-3#lc498)
> - Harder: [Zero out the row and the column of every 0](/matrix-and-simulation-problems-4#lc73); [Crush runs of 3 or more candies and let the rest fall, again and again](/matrix-and-simulation-problems-5#lc723); [The product of two mostly empty (sparse) matrices](/matrix-and-simulation-problems-6#lc311)
