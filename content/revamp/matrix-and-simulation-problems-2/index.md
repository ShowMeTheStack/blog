---
title: "Matrix and Simulation 2: Walking a Matrix in a Spiral and Rotating a Matrix In Place"
slug: "matrix-and-simulation-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two matrix problems that need no more than index arithmetic: reading every number of a matrix in a clockwise spiral, and turning a square matrix a quarter turn inside itself."
tags: [data-structures, algorithms, interview-problems, matrix-and-simulation, c]
series: "Data Structures and Algorithms"
series_order: 11
teaches: [lc54-spiral-matrix, lc48-rotate-image]
mentions: [matrix-and-simulation]
prerequisites: [matrix-and-simulation, matrix-and-simulation-problems-1]
merged_from: []
---

Matrix and simulation problems give you a grid and ask for a walk over its cells in a fixed order, or for a rearrangement of the grid. [The matrix chapter](/matrix-and-simulation#row-major) stored a grid as one strip of memory, so that the number at row i and column j sits at `m[i * cols + j]`. It also taught two tools that this chapter uses on complete problems: [four walls](/matrix-and-simulation#spiral) that close in on the part of a matrix that is still unread, and [transpose followed by reverse](/matrix-and-simulation#rotate) for turning a square matrix. [The previous chapter](/matrix-and-simulation-problems-1) solved two plain simulations.

The first problem below reads a matrix in a spiral. The second turns a square matrix a quarter turn without building a second matrix.

## Reading a matrix in a spiral {#lc54}

Practise it on LeetCode: 54. Spiral Matrix.

A matrix has `rows` rows and `cols` columns. Walk along its outer edge clockwise, starting at the top left corner, then along the next ring inside it, and so on until every number has been visited once. Write the numbers down in the order of the visits.

Our example has 4 rows and 3 columns. Each number is its row digit followed by its column digit, so 32 is in row 3, column 2, and the path can be followed by eye.

```text
11 12 13
21 22 23
31 32 33
41 42 43
```

The outer ring starts with 11 12 13 along the top, continues down the right column and returns along the bottom row and up the left column. Then comes the inner ring, which holds only 22 and 32. The function `spiral_walk` receives the matrix `m` with its `rows` and `cols`, and fills the array `out` with the 12 numbers in visiting order.

### Brute force {#lc54-brute}

The most direct method simulates a walker. It stands on the top left cell facing right, takes the number there and marks the cell as seen. It then looks at the cell ahead. If that cell lies outside the matrix or is already marked, the walker turns right (right, down, left, up, right again, and so on) and then steps forward.

The walker takes one step per cell, and each step makes a few constant-time tests, so the time is $O(\text{rows} \cdot \text{cols})$. The price is memory: the table of seen marks has one entry per cell, and two small arrays hold the direction changes. The program below is that walker. Its running time already matches the best possible, because every number has to be written out at least once. What a better solution can save is the table and the direction bookkeeping.

<details><summary>Brute force program</summary>

```c title="spiral_walk_brute.c"
#include <stdio.h>

/* Same walk by simulation: stand on the top left
   cell facing right, take the cell, step ahead,
   and turn right whenever the next cell is off
   the matrix or already taken. Needs a seen
   table of rows * cols marks (at most 1024). */
void spiral_walk_brute(const int *m, int rows,
                       int cols, int out[])
{
    static const int dr[4] = {0, 1, 0, -1};
    static const int dc[4] = {1, 0, -1, 0};
    char seen[1024] = {0};
    int r = 0, c = 0, d = 0, k, nr, nc;
    for (k = 0; k < rows * cols; k++) {
        out[k] = m[r * cols + c];
        seen[r * cols + c] = 1;
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr < 0 || nr >= rows || nc < 0 ||
            nc >= cols || seen[nr * cols + nc]) {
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
    int m[12] = {11, 12, 13, 21, 22, 23,
                 31, 32, 33, 41, 42, 43};
    int out[12], k;
    spiral_walk_brute(m, 4, 3, out);
    for (k = 0; k < 12; k++)
        printf("%d%s", out[k], k < 11 ? " " : "\n");
    return 0;
}
```

```text output-of="spiral_walk_brute.c"
11 12 13 23 33 43 42 41 31 21 22 32
```

</details>

### The key observation {#lc54-idea}

The part of the matrix that has been read is always the outside of the matrix, and what remains is a smaller rectangle in the middle. A rectangle can be described by four numbers: `top` and `bottom`, the first and last unread rows, and `left` and `right`, the first and last unread columns. No table of marks is needed.

One round of the walk then reads four sides, and after each side one wall moves inwards:

1. read the top row from `left` to `right`, then move `top` down;
2. read the right column from `top` to `bottom`, then move `right` to the left;
3. read the bottom row from `right` to `left`, then move `bottom` up;
4. read the left column from `bottom` to `top`, then move `left` to the right.

The rounds repeat while `top <= bottom` and `left <= right`, that is, while at least one cell lies between the walls.

The rectangle may shrink to a single row or a single column, and then a side has already been read by the side before it. A single remaining row is read completely by step 1, and step 3 would read it again in the opposite direction. A single remaining column is read by step 2, and step 4 would read it again. For that reason steps 3 and 4 are protected by a test: the bottom row is read only if `top <= bottom` still holds after the top wall has moved, and the left column only if `left <= right` still holds after the right wall has moved. An interviewer who asks about this solution is usually waiting to hear exactly this reasoning about the two tests.

<Quiz id="q1" />

### The solution in C {#lc54-code}

The function keeps the four walls in local variables and a write position `k` in `out`. Each `for` loop reads one side. The first loop runs over the columns `left` to `right` along row `top`, and the cell is `m[top * cols + c]`. The second loop runs over the rows `top` to `bottom` along column `right`. The third and fourth loops count downwards, because the bottom row is read from right to left and the left column from bottom to top.

Every wall moves right after its side has been read. The top wall moves before the right column is read, which is correct, because the top row has already been taken and the corner cell must not be read twice.

```c id="lc54-core"
void spiral_walk(const int *m, int rows,
                 int cols, int out[])
{
    int top = 0, bottom = rows - 1;
    int left = 0, right = cols - 1;
    int r, c, k = 0;
    while (top <= bottom && left <= right) {
        for (c = left; c <= right; c++)
            out[k++] = m[top * cols + c];
        top++;
        for (r = top; r <= bottom; r++)
            out[k++] = m[r * cols + right];
        right--;
        if (top <= bottom) {
            for (c = right; c >= left; c--)
                out[k++] = m[bottom * cols + c];
            bottom--;
        }
        if (left <= right) {
            for (r = bottom; r >= top; r--)
                out[k++] = m[r * cols + left];
            left++;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="spiral_walk.c"
#include <stdio.h>

/* m is a matrix of rows x cols numbers stored
   row by row. Writes its numbers to out in
   spiral order: along the top row, down the
   right column, back along the bottom row,
   up the left column, then the next ring in. */
void spiral_walk(const int *m, int rows,
                 int cols, int out[])
{
    int top = 0, bottom = rows - 1;
    int left = 0, right = cols - 1;
    int r, c, k = 0;
    while (top <= bottom && left <= right) {
        for (c = left; c <= right; c++)
            out[k++] = m[top * cols + c];
        top++;
        for (r = top; r <= bottom; r++)
            out[k++] = m[r * cols + right];
        right--;
        if (top <= bottom) {
            for (c = right; c >= left; c--)
                out[k++] = m[bottom * cols + c];
            bottom--;
        }
        if (left <= right) {
            for (r = bottom; r >= top; r--)
                out[k++] = m[r * cols + left];
            left++;
        }
    }
}

int main(void)
{
    int m[12] = {11, 12, 13, 21, 22, 23,
                 31, 32, 33, 41, 42, 43};
    int out[12], k;
    spiral_walk(m, 4, 3, out);
    for (k = 0; k < 12; k++)
        printf("%d%s", out[k], k < 11 ? " " : "\n");
    return 0;
}
```

</details>

```text id="lc54-out" output-of="spiral_walk.c"
11 12 13 23 33 43 42 41 31 21 22 32
```

### Trace on our example {#lc54-trace}

The trace below prints the four walls after every side, together with the numbers taken so far. Reading it from the top:

- At the start the walls are `top=0 bottom=3 left=0 right=2`, so the whole matrix is unread.
- The top row gives 11 12 13, and `top` becomes 1.
- The right column now runs over rows 1 to 3 and gives 23 33 43, and `right` becomes 1.
- The bottom row runs from column 1 to column 0 and gives 42 41, and `bottom` becomes 2.
- The left column runs from row 2 to row 1 and gives 31 21, and `left` becomes 1. The first ring is complete, 10 numbers have been taken, and the walls enclose row 1 and 2 of column 1.
- In the second round the top row is the single cell 22, so `top` becomes 2.
- The right column, from row 2 to row 2, gives 32, and `right` becomes 0. Now `right` is smaller than `left`.
- The bottom row loop would run from column 0 down to column 1, which is empty, and it takes nothing; `bottom` becomes 1.
- The test for the left column fails, because `left` is 1 and `right` is 0, so the side is skipped. The main loop test fails as well, since `top` is 2 and `bottom` is 1, and the walk stops with 12 numbers.

The walk of the first ring and the two numbers of the second ring give the answer shown in the output block above.

<details><summary>Trace of the run</summary>

```text id="lc54-trace" output-of="spiral_walk_trace.c"
start: top=0 bottom=3 left=0 right=2
top row done:    top=1 bottom=3 left=0 right=2  taken 11 12 13
right col done:  top=1 bottom=3 left=0 right=1  taken 11 12 13 23 33 43
bottom row done: top=1 bottom=2 left=0 right=1  taken 11 12 13 23 33 43 42 41
left col done:   top=1 bottom=2 left=1 right=1  taken 11 12 13 23 33 43 42 41 31 21
top row done:    top=2 bottom=2 left=1 right=1  taken 11 12 13 23 33 43 42 41 31 21 22
right col done:  top=2 bottom=2 left=1 right=0  taken 11 12 13 23 33 43 42 41 31 21 22 32
bottom row done: top=2 bottom=1 left=1 right=0  taken 11 12 13 23 33 43 42 41 31 21 22 32
left col skipped: left=1 is right of right=0
stop: top=2 bottom=1 left=1 right=0, 12 numbers
```

</details>

### Cost and edge cases {#lc54-cost}

**Time.** Every pass of a `for` loop reads cells and every cell is read in exactly one pass, because the walls move past the cells that were read. The work is therefore proportional to the number of cells, $\Theta(\text{rows} \cdot \text{cols})$. The rounds themselves are few: each one removes a ring, so there are at most about half of the smaller side of them, which is 2 for our 4 by 3 matrix.

**Space.** Besides `out`, which needs `rows * cols` places, the function uses a handful of integers, so $O(1)$ extra space. The simulation of the brute force needs a table of size $O(\text{rows} \cdot \text{cols})$ on top of that.

**Edge cases.**

- A single row such as 1 2 3 4 5. The top row reads all five numbers. Without the test `top <= bottom`, the bottom row would then be read again from `right` down to `left`, writing 4 3 2 1 after the five numbers and overrunning `out`.
- A single column such as 1 2 3 4 5 from top to bottom. The top row reads 1 and the right column reads 2 3 4 5. Then `right` is smaller than `left`, and the test `left <= right` stops the left column from reading rows 4 to 2 a second time.
- A single number: the top row reads it, and every other side is empty.
- A 2 by 2 matrix holding 1 2 over 3 4 gives 1 2 4 3. A matrix whose numbers are all equal still gives one number per cell, since the walls, not the values, decide what is read.
- A matrix of 2 rows and 5 columns ends with a bottom row read from right to left, and a matrix of 5 rows and 2 columns ends with a left column read upwards. Every shape ends in one of the four sides.

> [!NOTE] Interview corner
> **What to say aloud.** "I keep four walls around the part that is still unread and move one wall in after each side. I stop when the walls cross. After the top row and the right column I check once more that a row, and then a column, is still left, because otherwise a single row or column would be read twice. That is $O(\text{rows} \cdot \text{cols})$ time and $O(1)$ extra space besides the output."
>
> **Usual follow-ups.** Go counter-clockwise, or start at another corner: change the order of the four sides. Compare with the walker that turns when it meets a marked cell or the edge, and say that it costs a table of marks. Return only the k-th number in spiral order: skip whole rings by counting their cells, since a ring of an a by b rectangle holds $2(a + b) - 4$ cells.
>
> **Classic mistakes.** Leaving out one of the two tests. Using `<` instead of `<=` in the loop test, which loses the middle cell of an odd square or the last strip. Moving a wall before its side has been read. Writing `m[r * cols + c]` with `rows` in place of `cols`. Allocating `out` smaller than `rows * cols`.

<Quiz id="q2" />

## Turning a matrix in place {#lc48}

Practise it on LeetCode: 48. Rotate Image.

A square matrix has `n` rows and `n` columns, and it is a picture. Turn the picture a quarter turn clockwise, so that the left column becomes the top row (read from bottom to top), and do it inside the same matrix without allocating a second one. The function has the signature `void turn_matrix(int *m, int n)`.

Our example is the 3 by 3 matrix with 11 12 13 in the top row, 21 22 23 in the middle row and 31 32 33 in the bottom row. After the turn the rows read 31 21 11, then 32 22 12, then 33 23 13. The rule behind this is that the number at row i and column j moves to row j and column n - 1 - i. The 13 in row 0, column 2 goes to row 2, column n - 1 - 0 = 2, which is the bottom right corner, and the answer above has it there.

### Brute force {#lc48-brute}

Make a second matrix `b`, copy each number to its new place `b[j][n - 1 - i] = m[i][j]`, and copy `b` back into `m`. This is correct and it is the first thing to say in an interview. It takes $n^2$ steps and $n^2$ extra memory. For a 1000 by 1000 matrix the second matrix holds a million numbers. The problem forbids the second matrix, and avoiding it is the real task.

<details><summary>Brute force program</summary>

```c title="turn_matrix_brute.c"
#include <stdio.h>

/* Same quarter turn clockwise with a second
   matrix: the number at row i, column j goes to
   row j, column n - 1 - i. Then copy back.
   Needs room for n * n numbers (n at most 32). */
void turn_matrix_brute(int *m, int n)
{
    int b[1024];
    int i, j;
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++)
            b[j * n + (n - 1 - i)] = m[i * n + j];
    for (i = 0; i < n * n; i++)
        m[i] = b[i];
}

int main(void)
{
    int m[9] = {11, 12, 13, 21, 22, 23, 31, 32, 33};
    int i, j;
    turn_matrix_brute(m, 3);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            printf("%d%s", m[i * 3 + j], j < 2 ? " " : "\n");
    return 0;
}
```

```text output-of="turn_matrix_brute.c"
31 21 11
32 22 12
33 23 13
```

</details>

### The key observation {#lc48-idea}

A clockwise quarter turn is two simple moves, and each of them is a set of swaps inside the matrix.

1. **Transpose.** Swap `m[i][j]` with `m[j][i]`, so every row becomes a column. The number at (i, j) is now at (j, i).
2. **Reverse every row.** The number now at (j, i) is in row j, and reversing the row sends column i to column n - 1 - i. It ends at (j, n - 1 - i), which is the place the rule asks for.

On our example the transpose gives 11 21 31 over 12 22 32 over 13 23 33, and reversing each row gives the answer 31 21 11 over 32 22 12 over 33 23 13.

One detail decides whether the transpose works. Only the pairs above the diagonal are swapped, that is, the pairs with j > i. A loop over all pairs would swap each pair twice, and the matrix would be back where it started.

<Quiz id="q3" />

### The solution in C {#lc48-code}

The first double loop is the transpose. The inner loop starts at `j = i + 1`, so each pair above the diagonal meets once and the diagonal cells, which stay where they are, are not touched. A temporary `t` holds one number during each swap.

The second double loop reverses each row. In row `i` it swaps the number in column `j` with the number in column `n - 1 - j`, and it continues while `j < n - 1 - j`, which means while the two columns are different and the left one is still left of the right one. The loop stops before the two positions meet, and for an odd `n` the middle column is never swapped with itself.

```c id="lc48-core"
void turn_matrix(int *m, int n)
{
    int i, j, t;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            t = m[i * n + j];
            m[i * n + j] = m[j * n + i];
            m[j * n + i] = t;
        }
    for (i = 0; i < n; i++)
        for (j = 0; j < n - 1 - j; j++) {
            t = m[i * n + j];
            m[i * n + j] = m[i * n + n - 1 - j];
            m[i * n + n - 1 - j] = t;
        }
}
```

<details><summary>Full program</summary>

```c title="turn_matrix.c"
#include <stdio.h>

/* m is an n x n matrix stored row by row.
   Turns it a quarter turn clockwise, in place:
   first swap m[i][j] with m[j][i] (transpose),
   then reverse every row. */
void turn_matrix(int *m, int n)
{
    int i, j, t;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            t = m[i * n + j];
            m[i * n + j] = m[j * n + i];
            m[j * n + i] = t;
        }
    for (i = 0; i < n; i++)
        for (j = 0; j < n - 1 - j; j++) {
            t = m[i * n + j];
            m[i * n + j] = m[i * n + n - 1 - j];
            m[i * n + n - 1 - j] = t;
        }
}

int main(void)
{
    int m[9] = {11, 12, 13, 21, 22, 23, 31, 32, 33};
    int i, j;
    turn_matrix(m, 3);
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            printf("%d%s", m[i * 3 + j], j < 2 ? " " : "\n");
    return 0;
}
```

</details>

```text id="lc48-out" output-of="turn_matrix.c"
31 21 11
32 22 12
33 23 13
```

### Trace on our example {#lc48-trace}

The trace prints the matrix after every swap, with rows separated by slashes.

- The three transpose swaps exchange (0,1) with (1,0), then (0,2) with (2,0), then (1,2) with (2,1). After them the rows read 11 21 31, 12 22 32 and 13 23 33. The diagonal numbers 11, 22 and 33 never moved.
- The row reversals then swap columns 0 and 2 in row 0, which gives 31 21 11, in row 1, which gives 32 22 12, and in row 2, which gives 33 23 13. The middle column does not change, because its number is the centre of its row.

There are 3 transpose swaps and 3 row swaps, 6 in all, and the last line of the trace is the answer.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc48-trace" output-of="turn_matrix_trace.c"
start:                   11 12 13 / 21 22 23 / 31 32 33
swap (0,1) with (1,0):  11 21 13 / 12 22 23 / 31 32 33
swap (0,2) with (2,0):  11 21 31 / 12 22 23 / 13 32 33
swap (1,2) with (2,1):  11 21 31 / 12 22 32 / 13 23 33
row 0: swap cols 0,2:   31 21 11 / 12 22 32 / 13 23 33
row 1: swap cols 0,2:   31 21 11 / 32 22 12 / 13 23 33
row 2: swap cols 0,2:   31 21 11 / 32 22 12 / 33 23 13
```

</details>

### Cost and edge cases {#lc48-cost}

**Time.** The transpose performs 1 + 2 + ... + (n - 1) = n(n - 1)/2 swaps, because row 0 has n - 1 cells to the right of the diagonal, row 1 has n - 2, and so on. Reversing the rows performs about n/2 swaps in each of n rows, which is n times the integer part of n/2. For n = 3 the two parts are 3 and 3, as in the trace, and for n = 1000 they are 499500 and 500000. Together the swaps move about $n^2$ numbers, so the time is $\Theta(n^2)$. No method can be faster, because every number except the centre of an odd matrix has to move.

**Space.** One temporary variable, so $O(1)$ extra space. The brute force needs $n^2$.

**Edge cases.**

- n = 1: both loops do nothing and the single number stays.
- n = 2: the smallest matrix that really changes. 1 2 over 3 4 becomes 3 1 over 4 2.
- An odd n: the middle number stays in place, since it lies on both diagonals and in the middle column.
- All numbers equal: the matrix is unchanged, which makes a poor test. Use distinct numbers, as in the example, to see that the code is right.
- Four turns return the original matrix, which gives a quick self-check.
- A rectangular matrix cannot be turned this way. A 2 by 3 matrix turns into a 3 by 2 matrix, whose shape differs, so the result needs a new array.

> [!NOTE] Interview corner
> **What to say aloud.** "A clockwise quarter turn is a transpose followed by reversing every row. A counter-clockwise turn is a transpose followed by reversing every column. Both are about $n^2$ swaps in place with one temporary variable."
>
> **Usual follow-ups.** Turn counter-clockwise. Turn by a half turn, which reverses the whole matrix as one flat array: swap `m[i]` with `m[n * n - 1 - i]`. Do the turn layer by layer: for each ring, four numbers move around in a cycle with one temporary, with the same $O(n^2)$ cost. Turn a rectangular matrix, where the answer must be a new matrix of the swapped shape.
>
> **Classic mistakes.** Transposing all pairs, so that nothing changes. Reversing the columns instead of the rows, which gives the counter-clockwise turn. Writing the wrong index when reversing, `m[j][i]` in place of `m[i][n - 1 - j]`. Reversing with the condition `j < n`, which swaps every pair twice. Building a second matrix when the question says in place.

> [!STRUX] Practice in Strux
> - [Spiral order](strux:topic/mat-spiral) shows the four walls moving on a matrix; use the 4 by 3 matrix of the first problem and predict the next number before each step.
> - [Transpose in place](strux:topic/mat-transpose) performs the first half of the turn on a 3 by 3 matrix; finish the turn by reversing each row on paper.

<Quiz id="q5" />

## What the two solutions have in common {#shared}

Both solutions avoid an auxiliary structure by looking at what the problem keeps fixed. The spiral reader needs no table of visited cells, because the unread cells always form a rectangle that four integers describe. The matrix turn needs no second matrix, because the move of each number is the composition of two swaps that happen inside the matrix. In both problems the key step is a statement about the index arithmetic that can be checked on a very small example before any code is written, and both have a small shape, a single row or a 1 by 1 matrix, where a careless loop fails.

Exercise: write the counter-clockwise turn by changing only the second loop of `turn_matrix`, and check it on the 3 by 3 example. Then write the spiral that starts at the top right corner and goes anticlockwise, and decide which of the two tests it needs after which side.
