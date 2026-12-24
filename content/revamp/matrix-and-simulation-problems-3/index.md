---
title: "Matrix and Simulation 3: Filling a Spiral and Diagonal Order Walk"
slug: "matrix-and-simulation-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two matrix simulation problems: filling a square matrix with the numbers one to n squared in a clockwise spiral, and reading a rectangular matrix along its diagonals with a direction flag."
tags: [data-structures, algorithms, interview-problems, matrix-and-simulation, c]
series: "Data Structures and Algorithms"
series_order: 12
teaches: [lc59-spiral-matrix-ii, lc498-diagonal-traverse]
mentions: [matrix-and-simulation]
prerequisites: [matrix-and-simulation, matrix-and-simulation-problems-2]
merged_from: []
---

A matrix problem is usually a question about the order in which cells are visited. The chapter on [matrix and simulation](/matrix-and-simulation) stored a matrix as one strip of memory, with the cell in row `i` and column `j` at `m[i * cols + j]`, and walked it in a [spiral](/matrix-and-simulation#spiral) by moving four walls inward. The [previous chapter](/matrix-and-simulation-problems-2) read a matrix in a spiral and rotated it in place. This chapter has two more problems in the same family. The first writes a spiral instead of reading one, and the second reads a rectangular matrix along its diagonals.

## Filling a matrix in a spiral {#lc59}

Practise it on LeetCode: 59. Spiral Matrix II.

Given a whole number $n$, build a square matrix with $n$ rows and $n$ columns that holds the numbers $1, 2, 3, \dots, n \times n$ placed round and round, clockwise. The number 1 goes in the top left corner. The numbers continue to the right along the top row, down the right column, left along the bottom row and up the left column. Then the same four moves repeat on the ring inside, and so on until the middle is reached.

This is the spiral walk of the previous chapter run backwards: the walk read the cells in this order, and now we write into them in this order. For $n = 4$ the answer is the matrix printed below the code. The function receives `m`, an array of $n \times n$ integers that stands for the matrix row by row, and the number `n`.

### Brute force {#lc59-brute}

The most direct idea is to simulate a pen that writes the numbers. Clear the matrix to 0, which means "empty". Stand on the top left cell facing right. Write the next number, look at the cell ahead, and turn right if that cell is outside the matrix or already holds a nonzero number. Then step forward. The directions are kept in two small tables, one for the row change and one for the column change, and a turn is `d = (d + 1) % 4`.

Every one of the $n \times n$ numbers is written once, and each write costs a few comparisons, so the time is $O(n^2)$ and the space is $O(1)$ beyond the matrix. This is already as fast as possible in order of growth, because the output itself has $n^2$ numbers. What is left to improve is the code: the brute force needs the clearing pass, two direction tables, and a test that reads the matrix it is writing.

<details><summary>Brute force program</summary>

```c title="spiral_fill_brute.c"
#include <stdio.h>

/* Same fill by simulation: start on the top left
   cell facing right, write the next number, step
   ahead, and turn right whenever the next cell is
   off the matrix or already written (not 0). */
void spiral_fill_brute(int *m, int n)
{
    static const int dr[4] = {0, 1, 0, -1};
    static const int dc[4] = {1, 0, -1, 0};
    int r = 0, c = 0, d = 0, v, nr, nc;
    for (v = 0; v < n * n; v++)
        m[v] = 0;
    for (v = 1; v <= n * n; v++) {
        m[r * n + c] = v;
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr < 0 || nr >= n || nc < 0 ||
            nc >= n || m[nr * n + nc] != 0) {
            d = (d + 1) % 4;
            nr = r + dr[d];
            nc = c + dc[d];
        }
        r = nr;
        c = nc;
    }
}

int main(void)
{
    int m[16], i, j;
    spiral_fill_brute(m, 4);
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            printf("%2d%s", m[i * 4 + j], j < 3 ? " " : "\n");
    return 0;
}
```

```text output-of="spiral_fill_brute.c"
 1  2  3  4
12 13 14  5
11 16 15  6
10  9  8  7
```

</details>

### The key observation {#lc59-idea}

The four walls of the spiral walk describe the part of the matrix that is not yet filled: `top` and `bottom` are its first and last row, `left` and `right` its first and last column. Each side of a ring is a loop that writes the next number `v` into every cell of one wall and then increases `v` by one. After a side is written, that wall moves one step inward, because its row or column is now full.

The matrix is square, so the unfilled part shrinks in rows and in columns at the same moments. When a single cell is left, the top row writes it and `top` passes `bottom`. The remaining three loops start from values that already fail their own tests, so they write nothing. This is why the spiral walk of a general rectangle needed extra guards and this fill does not.

### The solution in C {#lc59-code}

The function keeps the four walls and the counter `v`, which starts at 1. Read it as one pass of the outer loop per ring.

```c id="lc59-core"
void spiral_fill(int *m, int n)
{
    int top = 0, bottom = n - 1;
    int left = 0, right = n - 1;
    int r, c, v = 1;
    while (top <= bottom) {
        for (c = left; c <= right; c++)
            m[top * n + c] = v++;
        top++;
        for (r = top; r <= bottom; r++)
            m[r * n + right] = v++;
        right--;
        for (c = right; c >= left; c--)
            m[bottom * n + c] = v++;
        bottom--;
        for (r = bottom; r >= top; r--)
            m[r * n + left] = v++;
        left++;
    }
}
```

<details><summary>Full program</summary>

```c title="spiral_fill.c"
#include <stdio.h>

/* m is an n x n matrix stored row by row.
   Fills it with 1, 2, 3 ... n * n going round
   in a spiral: along the top row, down the
   right column, back along the bottom row,
   up the left column, then the next ring in. */
void spiral_fill(int *m, int n)
{
    int top = 0, bottom = n - 1;
    int left = 0, right = n - 1;
    int r, c, v = 1;
    while (top <= bottom) {
        for (c = left; c <= right; c++)
            m[top * n + c] = v++;
        top++;
        for (r = top; r <= bottom; r++)
            m[r * n + right] = v++;
        right--;
        for (c = right; c >= left; c--)
            m[bottom * n + c] = v++;
        bottom--;
        for (r = bottom; r >= top; r--)
            m[r * n + left] = v++;
        left++;
    }
}

int main(void)
{
    int m[16], i, j;
    spiral_fill(m, 4);
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            printf("%2d%s", m[i * 4 + j], j < 3 ? " " : "\n");
    return 0;
}
```

</details>

```text id="lc59-out" output-of="spiral_fill.c"
 1  2  3  4
12 13 14  5
11 16 15  6
10  9  8  7
```

### Trace on our example {#lc59-trace}

Take $n = 4$. The program prints the walls and `v` after every side, and the matrix after every ring; the zeros in the printed matrix only mark cells that are still empty.

At the start the walls are rows 0 to 3 and columns 0 to 3, and `v` is 1. The top row writes 1, 2, 3 and 4 into row 0, so `v` becomes 5 and `top` becomes 1. The right column now writes rows 1 to 3 of column 3, which are 5, 6 and 7. Then `v` is 8 and `right` is 2. The bottom row runs from column 2 down to column 0 and writes 8, 9 and 10 into row 3, leaving `v` at 11 and `bottom` at 2. The left column runs from row 2 up to row 1 and writes 11 and 12, so `v` is 13 and `left` is 1. The matrix has an empty $2 \times 2$ square in the middle.

The second pass of the loop works on that $2 \times 2$ square. The top row writes 13 and 14, the right column writes 15, and the bottom row writes 16. The left column starts at row 1 and must go up to row 2 (`top`), so it writes nothing. The last line of the trace shows `top` at 2 and `bottom` at 1. The loop test `top <= bottom` fails, the function returns, and `v` is 17, one more than the last number written.

<details><summary>Trace of the run</summary>

```text id="lc59-trace" output-of="spiral_fill_trace.c"
start: top=0 bottom=3 left=0 right=3 v=1
top row:    top=1 bottom=3 left=0 right=3 v=5
right col:  top=1 bottom=3 left=0 right=2 v=8
bottom row: top=1 bottom=2 left=0 right=2 v=11
left col:   top=1 bottom=2 left=1 right=2 v=13
 1  2  3  4
12  0  0  5
11  0  0  6
10  9  8  7
top row:    top=2 bottom=2 left=1 right=2 v=15
right col:  top=2 bottom=2 left=1 right=1 v=16
bottom row: top=2 bottom=1 left=1 right=1 v=17
left col:   top=2 bottom=1 left=2 right=1 v=17
 1  2  3  4
12 13 14  5
11 16 15  6
10  9  8  7
```

</details>

### Cost and edge cases {#lc59-cost}

Every cell is written exactly once. In one pass of the outer loop the four sides write their cells and then remove them from the unfilled part, so the cells written by all passes add up to the $n \times n$ cells of the matrix. Each write is one multiplication, one addition and one increment, so the time is $O(n^2)$. This is optimal, because the output has $n^2$ numbers. The extra memory is the four walls, `v` and two loop counters, which is $O(1)$.

The ring sizes also show how many passes are needed. A ring of an $n \times n$ square holds $4(n - 1)$ cells, and the next ring is a square of side $n - 2$. For $n = 4$ the first ring holds 12 cells and the second holds 4, which matches the trace: `v` goes from 1 to 13 to 17.

Edge cases:

- $n = 1$: the top row writes 1, and the other three loops are empty, so the answer is the single number 1.
- $n = 2$: the answer is the rows 1 2 and 4 3.
- $n = 3$: the answer is the rows 1 2 3, then 8 9 4, then 7 6 5. An odd $n$ ends in the centre cell, which holds $n \times n$, here 9. An even $n$ ends next to the centre.
- $n = 0$: `bottom` is $-1$, so the loop does not start and nothing is written.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep four walls and a counter that starts at 1. I fill the top row left to right, the right column top to bottom, the bottom row right to left and the left column bottom to top, and I move each wall inward right after its side. Each cell is written once, so it is $O(n^2)$ time and $O(1)$ extra space. The matrix is square, so the walls meet together and I need no extra guards."
>
> **Usual follow-ups.** The same fill for a rectangle with `rows` rows and `cols` columns, where the second and fourth loops need a guard against a wall that has already been used; a counter-clockwise fill; computing the number at row `i` and column `j` for a given $n$ without building the matrix, from the ring number and the offset along that ring; and the direction-and-turn simulation, which is the brute force above.
>
> **Classic mistakes.** Forgetting to move a wall after its side, which overwrites numbers or loops forever; writing `top < bottom` in the loop test, which leaves the centre of an odd $n$ empty; running the bottom row left to right; resetting `v` inside the loop; and starting `v` at 0.

<Quiz id="q1" />

<Quiz id="q2" />

## Reading a matrix by diagonals {#lc498}

Practise it on LeetCode: 498. Diagonal Traverse.

Cells with the same row number plus column number lie on one diagonal. Take a matrix with `rows` rows and `cols` columns. Read it diagonal by diagonal, starting with the top left corner alone. The next diagonal is read going down and to the left, the one after that going up and to the right, and the direction keeps alternating until the bottom right corner is reached. Write the numbers in the order they are read into an array `out`.

Our example has 3 rows and 4 columns, and each number is its row digit followed by its column digit:

```text
11 12 13 14
21 22 23 24
31 32 33 34
```

The answer is 11 12 21 31 22 13 14 23 32 33 24 34. The diagonals, listed from the top, are 11; then 12 and 21; then 13, 22 and 31; then 14, 23 and 32; then 24 and 33; then 34. Those with an even sum of row and column are read upward, so 13, 22, 31 is read as 31 22 13.

### Brute force {#lc498-brute}

Handle one diagonal at a time. For each sum $s$ from 0 to `rows + cols - 2`, scan the whole matrix row by row and keep the cells whose row plus column equals $s$. They come out going down and to the left. For even $s$ reverse them, because those diagonals are read going up.

The matrix has `rows + cols - 1` diagonals and each scan looks at `rows * cols` cells, so the time is $O(\text{rows} \cdot \text{cols} \cdot (\text{rows} + \text{cols}))$. For our example that is 6 scans of 12 cells, which is 72 tests. For a $100 \times 100$ matrix it is 199 scans of 10,000 cells, about 2 million tests, while the walk below needs 10,000 steps.

<details><summary>Brute force program</summary>

```c title="diagonal_walk_brute.c"
#include <stdio.h>

/* Same walk, diagonal by diagonal: cells with the
   same r + c lie on one diagonal. For each sum s,
   scan the whole matrix row by row to collect
   its cells (they come out going down and to
   the left); for even s reverse them, because
   those diagonals are walked going up. */
void diagonal_walk_brute(const int *m, int rows,
                         int cols, int out[])
{
    int s, r, c, a, b, t, k = 0, start;
    for (s = 0; s <= rows + cols - 2; s++) {
        start = k;
        for (r = 0; r < rows; r++)
            for (c = 0; c < cols; c++)
                if (r + c == s)
                    out[k++] = m[r * cols + c];
        if (s % 2 == 0)
            for (a = start, b = k - 1; a < b; a++, b--) {
                t = out[a];
                out[a] = out[b];
                out[b] = t;
            }
    }
}

int main(void)
{
    int m[12] = {11, 12, 13, 14, 21, 22,
                 23, 24, 31, 32, 33, 34};
    int out[12], k;
    diagonal_walk_brute(m, 3, 4, out);
    for (k = 0; k < 12; k++)
        printf("%d%s", out[k], k < 11 ? " " : "\n");
    return 0;
}
```

```text output-of="diagonal_walk_brute.c"
11 12 21 31 22 13 14 23 32 33 24 34
```

</details>

### The key observation {#lc498-idea}

Moving up and to the right changes the row by $-1$ and the column by $+1$, and moving down and to the left does the opposite, so the sum of row and column does not change. Staying on a diagonal therefore needs no search. It is enough to take one step at a time in the current direction and keep a flag `up` that says which direction that is. The scan of the whole matrix for every diagonal disappears.

The only decisions are at the walls. When the next step would leave the matrix, the walk moves to the start of the next diagonal and flips the direction.

- Going up: if the walk is in the last column, step down one row. Otherwise, if it is in row 0, step right one column. In both cases the direction becomes down.
- Going down: if the walk is in the last row, step right one column. Otherwise, if it is in column 0, step down one row. In both cases the direction becomes up.

The order of the two tests matters. The top right corner touches the right wall and the top wall, and the walk must step down there, so the right wall is tested first. The bottom left corner is handled the same way, with the bottom wall tested first.

### The solution in C {#lc498-code}

The loop runs once for each of the `rows * cols` numbers. Each pass stores the number at `(r, c)` and then picks one of six moves.

```c id="lc498-core"
void diagonal_walk(const int *m, int rows,
                   int cols, int out[])
{
    int r = 0, c = 0, up = 1, k;
    for (k = 0; k < rows * cols; k++) {
        out[k] = m[r * cols + c];
        if (up && c == cols - 1) {  /* right wall */
            r++; up = 0;
        } else if (up && r == 0) {  /* top wall */
            c++; up = 0;
        } else if (up) {
            r--; c++;
        } else if (r == rows - 1) { /* bottom wall */
            c++; up = 1;
        } else if (c == 0) {        /* left wall */
            r++; up = 1;
        } else {
            r++; c--;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="diagonal_walk.c"
#include <stdio.h>

/* m is a matrix of rows x cols numbers stored
   row by row. Writes its numbers to out along the
   diagonals: start at the top left, go up and
   to the right, then down and to the left, and
   so on, bouncing off the walls. */
void diagonal_walk(const int *m, int rows,
                   int cols, int out[])
{
    int r = 0, c = 0, up = 1, k;
    for (k = 0; k < rows * cols; k++) {
        out[k] = m[r * cols + c];
        if (up && c == cols - 1) {  /* right wall */
            r++; up = 0;
        } else if (up && r == 0) {  /* top wall */
            c++; up = 0;
        } else if (up) {
            r--; c++;
        } else if (r == rows - 1) { /* bottom wall */
            c++; up = 1;
        } else if (c == 0) {        /* left wall */
            r++; up = 1;
        } else {
            r++; c--;
        }
    }
}

int main(void)
{
    int m[12] = {11, 12, 13, 14, 21, 22,
                 23, 24, 31, 32, 33, 34};
    int out[12], k;
    diagonal_walk(m, 3, 4, out);
    for (k = 0; k < 12; k++)
        printf("%d%s", out[k], k < 11 ? " " : "\n");
    return 0;
}
```

</details>

```text id="lc498-out" output-of="diagonal_walk.c"
11 12 21 31 22 13 14 23 32 33 24 34
```

<SeeLink src="verify/see/diagonal_walk.c" output="lc498-out" label="Step through this in See" />

### Trace on our example {#lc498-trace}

Each line of the trace shows `k`, the position, the direction, the number taken and the branch chosen for the next move.

- `k = 0`: the walk starts at 11 going up. Row 0 is the top wall, so it moves right one column and turns down.
- `k = 1` and `k = 2`: the walk takes 12 and moves down and to the left to 21. Column 0 is the left wall, so it moves down one row and turns up.
- `k = 3` and `k = 4`: from 31 the walk moves up and to the right through 22 to 13, taking each number on the way.
- `k = 5`: at 13 the walk is in row 0 again, so it moves right to 14 and turns down.
- `k = 6` to `k = 8`: the walk goes down and to the left through 14, 23 and 32. Row 2 is the bottom wall, so it moves right one column and turns up.
- `k = 9` and `k = 10`: it takes 33 and 24. The cell 24 is in the last column, so the walk moves down one row and turns down.
- `k = 11`: it takes 34 in the bottom right corner. The bottom wall branch computes a column outside the matrix, but the loop has taken all 12 numbers and stops, so that move is never used.

The six diagonals were read in the order 11; 12, 21; 31, 22, 13; 14, 23, 32; 33, 24; 34, and the walls were hit at `k = 0`, 2, 5, 8, 10 and 11.

<details><summary>Trace of the run</summary>

```text id="lc498-trace" output-of="diagonal_walk_trace.c"
k= 0 r=0 c=0 up   take 11  -> top wall: go right a column, turn down
k= 1 r=0 c=1 down take 12  -> down and left
k= 2 r=1 c=0 down take 21  -> left wall: go down a row, turn up
k= 3 r=2 c=0 up   take 31  -> up and right
k= 4 r=1 c=1 up   take 22  -> up and right
k= 5 r=0 c=2 up   take 13  -> top wall: go right a column, turn down
k= 6 r=0 c=3 down take 14  -> down and left
k= 7 r=1 c=2 down take 23  -> down and left
k= 8 r=2 c=1 down take 32  -> bottom wall: go right a column, turn up
k= 9 r=2 c=2 up   take 33  -> up and right
k=10 r=1 c=3 up   take 24  -> right wall: go down a row, turn down
k=11 r=2 c=3 down take 34  -> bottom wall: go right a column, turn up
```

</details>

### Cost and edge cases {#lc498-cost}

The loop makes `rows * cols` passes. Each pass writes one number and makes at most three comparisons and two increments, so the time is $O(\text{rows} \cdot \text{cols})$. Every cell must be read, so no method can do better. The extra memory is `r`, `c`, `up` and `k`, which is $O(1)$ besides `out`. For $100 \times 100$ this is 10,000 steps against about 2 million for the brute force.

Edge cases:

- One cell, such as the matrix holding 7: the answer is 7, and the move chosen after it is never used.
- One row, such as 1 2 3 4 5: the walk alternates between the top-wall branch and the bottom-wall branch and moves right each time, so the output is 1 2 3 4 5.
- One column with the numbers 1 to 5: the right-wall branch moves down at once, and then the left-wall branch moves down again, so the output is again 1 2 3 4 5.
- A $2 \times 2$ matrix with rows 1 2 and 3 4: the output is 1 2 3 4.
- A tall matrix with 4 rows and 3 columns, where the walk meets the left wall before the bottom wall. The rows 11 12 13, 14 21 22, 23 24 31 and 32 33 34 give 11 12 14 23 21 13 22 24 32 33 31 34.
- Duplicates and negative values do not matter, because the walk copies numbers without comparing them.

> [!NOTE] Interview corner
> **What to say aloud.** "Moving diagonally keeps row plus column constant, so I walk one cell at a time with a direction flag. When I hit a wall I step to the start of the next diagonal and flip the flag. Going up, I test the last column before row 0, because at the top right corner I must step down. Going down, I test the last row before column 0, because at the bottom left corner I must step right. It is $O(\text{rows} \cdot \text{cols})$ time and $O(1)$ extra space."
>
> **Usual follow-ups.** Collecting the cells of each diagonal in a list and reversing every other one, which is the brute force made efficient at the price of extra memory; reading the anti-diagonals starting from the top right corner; reading every diagonal in the same direction, where diagonal $s$ covers rows from `max(0, s - cols + 1)` to `min(s, rows - 1)`; and the count of diagonals, which is `rows + cols - 1`.
>
> **Classic mistakes.** Testing the top wall before the right wall, so that the walk at the top right corner steps right and leaves the matrix; forgetting to flip the direction; starting with the wrong direction; mixing `rows - 1` and `cols - 1` in the wall tests; and an off-by-one in the loop test, which must be `k < rows * cols`.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## Two ways to order the same cells {#shapes}

Both problems visit every cell of a matrix once in a prescribed order. The spiral fill keeps four walls around the cells that are still free and moves each wall inward after its side, which takes $O(n^2)$ time and constant extra memory. The diagonal walk keeps a position and a direction flag, relies on the fact that row plus column stays fixed along a diagonal, and decides only at the walls, which takes $O(\text{rows} \cdot \text{cols})$ time. In both, the brute force is a legitimate first answer: a pen that turns when blocked for the spiral, and a scan per diagonal for the walk. Writing it first is a good way to get small test cases against which the faster version can be compared.

As a last exercise, fill a rectangle with 3 rows and 5 columns with the numbers 1 to 15 in a clockwise spiral on paper, and then find which of the four loops needs a guard to stop writing once the unfilled part is a single row.
