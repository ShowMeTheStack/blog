---
title: "Backtracking, Round 2, 8: Placing Queens and Counting Queen Placements"
slug: "backtracking-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Place n queens on an n by n board so that none attacks another: first list every layout with three arrays of flags, then count the layouts with three integers used as bit sets. Both programs are backtracking searches that fill one row at a time."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 324
teaches: [lc51-n-queens, lc52-n-queens-ii]
mentions: [n-queens]
prerequisites: [backtracking, backtracking-problems-7]
merged_from: []
---

[Backtracking](/backtracking#choose-explore-unchoose) builds an answer one decision at a time: choose a value, explore everything that can follow from it, and undo the choice before trying the next value. The [previous chapter](/backtracking-problems-7) used this to follow a path through a letter grid and to split sticks into four equal sides. The two problems here return to the chessboard puzzle of the [N-Queens section](/backtracking#n-queens): place $n$ queens on an $n \times n$ board so that no two attack each other.

The first problem lists every layout and keeps the used columns and diagonals in three arrays of flags. The second only counts the layouts, which removes the need to store boards and lets the same three sets shrink into three integers.

## Queens that never attack each other {#lc51}

Practise it on LeetCode: 51. N-Queens.

A queen attacks every square in its row, in its column and on the two diagonals through its square, at any distance. The task is to put $n$ queens on an $n \times n$ board so that no queen attacks another, and to list every way of doing it. A layout is written as $n$ numbers: the column, counted from 0, of the queen in row 0, then in row 1, and so on. The layouts are listed in dictionary order.

For $n = 4$ there are two layouts, `1 3 0 2` and `2 0 3 1`. In the first one the queen of row 0 stands in column 1, the queen of row 1 in column 3, and so on. The two layouts are mirror images of each other, and the program output further down draws both boards. For $n = 2$ and $n = 3$ no layout exists, and for $n = 1$ the single queen gives one layout.

### Brute force {#lc51-brute}

Two queens in the same row attack each other, so a valid layout has exactly one queen in each of the $n$ rows. A layout is then a choice of one column for every row, and there are $n^n$ such choices: 256 for $n = 4$, 16,777,216 for $n = 8$ and 10,000,000,000 for $n = 10$.

The program in the box below counts through all of them like an odometer, with the last row changing fastest. For each choice it looks at every pair of rows $j < i$. With $d$ the distance between the two columns, the queens clash when $d = 0$ (same column) or when $d$ equals the row distance $i - j$ (same diagonal). A choice has $n(n-1)/2$ pairs, which is 28 for $n = 8$, so the total work is $O(n^n \cdot n^2)$. Even a choice whose first two queens already attack each other is examined to the end, and that waste is what the search below removes.

<details><summary>Brute force program</summary>

```c title="queens_brute.c"
#include <stdio.h>

#define MAXQ 12

/* Tries all n^n ways to choose a column for every row (col
   works like an odometer, last row fastest) and keeps those in
   which no two queens share a column or a diagonal.
   d is the column distance; the row distance is i - j. */
int queens_brute(int n, int out[][MAXQ])
{
    int col[MAXQ] = {0}, cnt = 0, i, j, ok, d;
    for (;;) {
        ok = 1;
        for (i = 0; i < n; i++)
            for (j = 0; j < i; j++) {
                d = col[i] - col[j];
                if (d < 0)
                    d = -d;
                if (d == 0 || d == i - j)
                    ok = 0;
            }
        if (ok) {
            for (i = 0; i < n; i++)
                out[cnt][i] = col[i];
            cnt++;
        }
        i = n - 1;
        while (i >= 0 && col[i] == n - 1)
            col[i--] = 0;
        if (i < 0)
            break;
        col[i]++;
    }
    return cnt;
}

int main(void)
{
    int out[4][MAXQ];
    int cnt = queens_brute(4, out), k, r;
    for (k = 0; k < cnt; k++) {
        printf("solution %d, columns:", k + 1);
        for (r = 0; r < 4; r++)
            printf(" %d", out[k][r]);
        printf("\n");
    }
    printf("%d solutions\n", cnt);
    return 0;
}
```

```text output-of="queens_brute.c"
solution 1, columns: 1 3 0 2
solution 2, columns: 2 0 3 1
2 solutions
```

</details>

### The key observation {#lc51-idea}

The brute force finishes a whole layout before noticing that its first two queens clash. Backtracking fills the rows from the top and tests each queen when it is placed, so a clash between rows 0 and 1 cuts off every layout that begins with those two queens. The test for a new queen only has to look at the queens above it.

Checking those queens one by one costs up to $n$ comparisons per square. Three arrays of flags make each test a constant-time lookup. A queen on square $(r, c)$, with $r$ the row and $c$ the column, takes away three things:

- Column $c$. The flag `colu[c]` records it.
- One diagonal running from upper right to lower left. All its squares have the same value of $r + c$, so the flag is `dia[r + c]`.
- One diagonal running from upper left to lower right. All its squares have the same value of $r - c$. This value can be negative, down to $-(n-1)$, so the index is $r - c + n - 1$, which runs from 0 to $2n - 2$. The flag is `ant[r - c + n - 1]`.

On a board with $n = 4$ the square $(0, 2)$ and the square $(1, 1)$ both have $r + c = 2$, so they share a diagonal. The squares $(0, 0)$ and $(1, 1)$ both have $r - c + 3 = 3$ and share the other kind. Each diagonal array needs $2n - 1$ entries, which is 7 for $n = 4$.

The undo of choose, explore, undo is the clearing of the same three flags when the search comes back from the row below. The explanation you can give aloud is short: one queen per row, so the state is the row and the column chosen; three flag arrays make each safety test constant time; the flags are set before the recursive call and cleared after it.

<Quiz id="q1" />

### The solution in C {#lc51-code}

The function `put` fills row `row` and is first called with row 0. It receives the board size, the array `col` that holds the column of each placed queen, the three flag arrays, and the output table with its counter. The first block holds the comment, the header and the base case.

```c id="lc51-put-a"
/* Puts a queen in every free column of row, one after the
   other. col[r] is the column of the queen in row r. colu[c]
   says column c is taken, dia[d] (d = r + c) and ant[a]
   (a = r - c + n - 1) say that the two diagonals through
   the square (r, c) are taken. */
static void put(int n, int row, int col[],
                int colu[], int dia[], int ant[],
                int out[][MAXQ], int *cnt)
{
    int c, d, a, j;
    if (row == n) {
        for (j = 0; j < n; j++)
            out[*cnt][j] = col[j];
        (*cnt)++;
        return;
    }
```

When `row` equals $n$, every row holds a queen. The loop copies `col` into the next free row of `out`, and `*cnt` counts the layouts found. The next block is the loop that tries the columns of the current row.

```c id="lc51-put-b"
    for (c = 0; c < n; c++) {
        d = row + c;
        a = row - c + n - 1;
        if (colu[c] || dia[d] || ant[a])
            continue;
        colu[c] = dia[d] = ant[a] = 1;
        col[row] = c;
        put(n, row + 1, col, colu, dia, ant,
            out, cnt);
        colu[c] = dia[d] = ant[a] = 0;
    }
}
```

For each column `c`, in increasing order, the loop computes the two diagonal numbers `d` and `a` and skips the square when any of the three flags is set. A free square is chosen by setting its three flags and recording `col[row] = c`. The recursive call explores row `row + 1`, and the last line of the loop undoes the choice by clearing the same three flags. Since the columns of every row are tried in increasing order, the layouts appear in dictionary order without any sorting.

The caller `queens` supplies the arrays, all zero at the start. The two diagonal arrays have `2 * MAXQ` entries, which is 24 and enough for any $n$ up to 12.

```c id="lc51-core"
/* Stores every way to put n queens on an n by n board so
   that no two attack each other: out[k][r] is the column of
   the queen in row r. Solutions come in dictionary order.
   Returns how many solutions there are. */
int queens(int n, int out[][MAXQ])
{
    int col[MAXQ], colu[MAXQ] = {0};
    int dia[2 * MAXQ] = {0};
    int ant[2 * MAXQ] = {0}, cnt = 0;
    put(n, 0, col, colu, dia, ant, out, &cnt);
    return cnt;
}
```

The Full program box also holds `main`, which prints each layout as a board.

<details><summary>Full program</summary>

```c title="queens.c"
#include <stdio.h>

#define MAXQ 12

/* Puts a queen in every free column of row, one after the
   other. col[r] is the column of the queen in row r. colu[c]
   says column c is taken, dia[d] (d = r + c) and ant[a]
   (a = r - c + n - 1) say that the two diagonals through
   the square (r, c) are taken. */
static void put(int n, int row, int col[],
                int colu[], int dia[], int ant[],
                int out[][MAXQ], int *cnt)
{
    int c, d, a, j;
    if (row == n) {
        for (j = 0; j < n; j++)
            out[*cnt][j] = col[j];
        (*cnt)++;
        return;
    }
    for (c = 0; c < n; c++) {
        d = row + c;
        a = row - c + n - 1;
        if (colu[c] || dia[d] || ant[a])
            continue;
        colu[c] = dia[d] = ant[a] = 1;
        col[row] = c;
        put(n, row + 1, col, colu, dia, ant,
            out, cnt);
        colu[c] = dia[d] = ant[a] = 0;
    }
}

/* Stores every way to put n queens on an n by n board so
   that no two attack each other: out[k][r] is the column of
   the queen in row r. Solutions come in dictionary order.
   Returns how many solutions there are. */
int queens(int n, int out[][MAXQ])
{
    int col[MAXQ], colu[MAXQ] = {0};
    int dia[2 * MAXQ] = {0};
    int ant[2 * MAXQ] = {0}, cnt = 0;
    put(n, 0, col, colu, dia, ant, out, &cnt);
    return cnt;
}

int main(void)
{
    int out[4][MAXQ];
    int cnt = queens(4, out), k, r, c;
    for (k = 0; k < cnt; k++) {
        printf("solution %d, columns:", k + 1);
        for (r = 0; r < 4; r++)
            printf(" %d", out[k][r]);
        printf("\n");
        for (r = 0; r < 4; r++) {
            for (c = 0; c < 4; c++)
                printf("%c", out[k][r] == c ? 'Q' : '.');
            printf("\n");
        }
    }
    printf("%d solutions\n", cnt);
    return 0;
}
```

</details>

```text id="lc51-out" output-of="queens.c"
solution 1, columns: 1 3 0 2
.Q..
...Q
Q...
..Q.
solution 2, columns: 2 0 3 1
..Q.
Q...
...Q
.Q..
2 solutions
```

<SeeLink src="verify/see/queens.c" output="lc51-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc51-trace}

The trace is for $n = 4$. Each call prints its row and the flags; each indented line shows the square tested, the three flag values and the verdict. A column is written from 0, and each flag string starts at index 0.

Call 1 handles row 0 and puts the first queen in column 0. Call 2 handles row 1. Column 0 is attacked because `colu[0]` is 1, and column 1 is attacked because `ant[3]` is 1: that is the diagonal of the queen at $(0, 0)$, since $0 - 0 + 3 = 3$ and $1 - 1 + 3 = 3$. Column 2 is free, so a second queen goes there. Call 3 handles row 2 and finds all four squares attacked, so it returns at once and call 2 clears the flags of its queen. Call 2 then tries column 3, and call 4 finds column 1 free in row 2. Call 5 finds every square of row 3 attacked. Both choices of row 1 have failed, so call 1 removes its queen and every layout with a queen in the corner has been ruled out after 5 calls.

Call 1 now puts its queen in column 1. In row 1 only column 3 is free (call 6), in row 2 only column 0 (call 7) and in row 3 only column 2 (call 8). Call 9 sees that `row` equals 4, which is $n$, and saves solution number 1, `1 3 0 2`. Starting with column 2 leads to solution number 2, `2 0 3 1`, in call 13. Starting with column 3 ends in dead ends in calls 14 to 17. The whole search makes 17 calls, while a tree that tries every column in every row has $1 + 4 + 16 + 64 + 256 = 341$ nodes.

<details><summary>Trace of the run</summary>

```text id="lc51-trace" output-of="trace_queens.c"
call 1: row=0 placed columns=[] colu=0000 dia=0000000 ant=0000000
  call 1: c=0 colu[0]=0 dia[0]=0 ant[3]=0 -> free, put queen, col[0]=0
  call 2: row=1 placed columns=[0] colu=1000 dia=1000000 ant=0001000
    call 2: c=0 colu[0]=1 dia[1]=0 ant[4]=0 -> attacked, skip
    call 2: c=1 colu[1]=0 dia[2]=0 ant[3]=1 -> attacked, skip
    call 2: c=2 colu[2]=0 dia[3]=0 ant[2]=0 -> free, put queen, col[1]=2
    call 3: row=2 placed columns=[0 2] colu=1010 dia=1001000 ant=0011000
      call 3: c=0 colu[0]=1 dia[2]=0 ant[5]=0 -> attacked, skip
      call 3: c=1 colu[1]=0 dia[3]=1 ant[4]=0 -> attacked, skip
      call 3: c=2 colu[2]=1 dia[4]=0 ant[3]=1 -> attacked, skip
      call 3: c=3 colu[3]=0 dia[5]=0 ant[2]=1 -> attacked, skip
      call 3: no column left in row 2, return
    call 2: back from c=2, take the queen away (3 flags to 0)
    call 2: c=3 colu[3]=0 dia[4]=0 ant[1]=0 -> free, put queen, col[1]=3
    call 4: row=2 placed columns=[0 3] colu=1001 dia=1000100 ant=0101000
      call 4: c=0 colu[0]=1 dia[2]=0 ant[5]=0 -> attacked, skip
      call 4: c=1 colu[1]=0 dia[3]=0 ant[4]=0 -> free, put queen, col[2]=1
      call 5: row=3 placed columns=[0 3 1] colu=1101 dia=1001100 ant=0101100
        call 5: c=0 colu[0]=1 dia[3]=1 ant[6]=0 -> attacked, skip
        call 5: c=1 colu[1]=1 dia[4]=1 ant[5]=0 -> attacked, skip
        call 5: c=2 colu[2]=0 dia[5]=0 ant[4]=1 -> attacked, skip
        call 5: c=3 colu[3]=1 dia[6]=0 ant[3]=1 -> attacked, skip
        call 5: no column left in row 3, return
      call 4: back from c=1, take the queen away (3 flags to 0)
      call 4: c=2 colu[2]=0 dia[4]=1 ant[3]=1 -> attacked, skip
      call 4: c=3 colu[3]=1 dia[5]=0 ant[2]=0 -> attacked, skip
      call 4: no column left in row 2, return
    call 2: back from c=3, take the queen away (3 flags to 0)
    call 2: no column left in row 1, return
  call 1: back from c=0, take the queen away (3 flags to 0)
  call 1: c=1 colu[1]=0 dia[1]=0 ant[2]=0 -> free, put queen, col[0]=1
  call 6: row=1 placed columns=[1] colu=0100 dia=0100000 ant=0010000
    call 6: c=0 colu[0]=0 dia[1]=1 ant[4]=0 -> attacked, skip
    call 6: c=1 colu[1]=1 dia[2]=0 ant[3]=0 -> attacked, skip
    call 6: c=2 colu[2]=0 dia[3]=0 ant[2]=1 -> attacked, skip
    call 6: c=3 colu[3]=0 dia[4]=0 ant[1]=0 -> free, put queen, col[1]=3
    call 7: row=2 placed columns=[1 3] colu=0101 dia=0100100 ant=0110000
      call 7: c=0 colu[0]=0 dia[2]=0 ant[5]=0 -> free, put queen, col[2]=0
      call 8: row=3 placed columns=[1 3 0] colu=1101 dia=0110100 ant=0110010
        call 8: c=0 colu[0]=1 dia[3]=0 ant[6]=0 -> attacked, skip
        call 8: c=1 colu[1]=1 dia[4]=1 ant[5]=1 -> attacked, skip
        call 8: c=2 colu[2]=0 dia[5]=0 ant[4]=0 -> free, put queen, col[3]=2
        call 9: row=4 placed columns=[1 3 0 2] colu=1111 dia=0110110 ant=0110110 -> row==n, save solution number 1, return
        call 8: back from c=2, take the queen away (3 flags to 0)
        call 8: c=3 colu[3]=1 dia[6]=0 ant[3]=0 -> attacked, skip
        call 8: no column left in row 3, return
      call 7: back from c=0, take the queen away (3 flags to 0)
      call 7: c=1 colu[1]=1 dia[3]=0 ant[4]=0 -> attacked, skip
      call 7: c=2 colu[2]=0 dia[4]=1 ant[3]=0 -> attacked, skip
      call 7: c=3 colu[3]=1 dia[5]=0 ant[2]=1 -> attacked, skip
      call 7: no column left in row 2, return
    call 6: back from c=3, take the queen away (3 flags to 0)
    call 6: no column left in row 1, return
  call 1: back from c=1, take the queen away (3 flags to 0)
  call 1: c=2 colu[2]=0 dia[2]=0 ant[1]=0 -> free, put queen, col[0]=2
  call 10: row=1 placed columns=[2] colu=0010 dia=0010000 ant=0100000
    call 10: c=0 colu[0]=0 dia[1]=0 ant[4]=0 -> free, put queen, col[1]=0
    call 11: row=2 placed columns=[2 0] colu=1010 dia=0110000 ant=0100100
      call 11: c=0 colu[0]=1 dia[2]=1 ant[5]=0 -> attacked, skip
      call 11: c=1 colu[1]=0 dia[3]=0 ant[4]=1 -> attacked, skip
      call 11: c=2 colu[2]=1 dia[4]=0 ant[3]=0 -> attacked, skip
      call 11: c=3 colu[3]=0 dia[5]=0 ant[2]=0 -> free, put queen, col[2]=3
      call 12: row=3 placed columns=[2 0 3] colu=1011 dia=0110010 ant=0110100
        call 12: c=0 colu[0]=1 dia[3]=0 ant[6]=0 -> attacked, skip
        call 12: c=1 colu[1]=0 dia[4]=0 ant[5]=0 -> free, put queen, col[3]=1
        call 13: row=4 placed columns=[2 0 3 1] colu=1111 dia=0110110 ant=0110110 -> row==n, save solution number 2, return
        call 12: back from c=1, take the queen away (3 flags to 0)
        call 12: c=2 colu[2]=1 dia[5]=1 ant[4]=1 -> attacked, skip
        call 12: c=3 colu[3]=1 dia[6]=0 ant[3]=0 -> attacked, skip
        call 12: no column left in row 3, return
      call 11: back from c=3, take the queen away (3 flags to 0)
      call 11: no column left in row 2, return
    call 10: back from c=0, take the queen away (3 flags to 0)
    call 10: c=1 colu[1]=0 dia[2]=1 ant[3]=0 -> attacked, skip
    call 10: c=2 colu[2]=1 dia[3]=0 ant[2]=0 -> attacked, skip
    call 10: c=3 colu[3]=0 dia[4]=0 ant[1]=1 -> attacked, skip
    call 10: no column left in row 1, return
  call 1: back from c=2, take the queen away (3 flags to 0)
  call 1: c=3 colu[3]=0 dia[3]=0 ant[0]=0 -> free, put queen, col[0]=3
  call 14: row=1 placed columns=[3] colu=0001 dia=0001000 ant=1000000
    call 14: c=0 colu[0]=0 dia[1]=0 ant[4]=0 -> free, put queen, col[1]=0
    call 15: row=2 placed columns=[3 0] colu=1001 dia=0101000 ant=1000100
      call 15: c=0 colu[0]=1 dia[2]=0 ant[5]=0 -> attacked, skip
      call 15: c=1 colu[1]=0 dia[3]=1 ant[4]=1 -> attacked, skip
      call 15: c=2 colu[2]=0 dia[4]=0 ant[3]=0 -> free, put queen, col[2]=2
      call 16: row=3 placed columns=[3 0 2] colu=1011 dia=0101100 ant=1001100
        call 16: c=0 colu[0]=1 dia[3]=1 ant[6]=0 -> attacked, skip
        call 16: c=1 colu[1]=0 dia[4]=1 ant[5]=0 -> attacked, skip
        call 16: c=2 colu[2]=1 dia[5]=0 ant[4]=1 -> attacked, skip
        call 16: c=3 colu[3]=1 dia[6]=0 ant[3]=1 -> attacked, skip
        call 16: no column left in row 3, return
      call 15: back from c=2, take the queen away (3 flags to 0)
      call 15: c=3 colu[3]=1 dia[5]=0 ant[2]=0 -> attacked, skip
      call 15: no column left in row 2, return
    call 14: back from c=0, take the queen away (3 flags to 0)
    call 14: c=1 colu[1]=0 dia[2]=0 ant[3]=0 -> free, put queen, col[1]=1
    call 17: row=2 placed columns=[3 1] colu=0101 dia=0011000 ant=1001000
      call 17: c=0 colu[0]=0 dia[2]=1 ant[5]=0 -> attacked, skip
      call 17: c=1 colu[1]=1 dia[3]=1 ant[4]=0 -> attacked, skip
      call 17: c=2 colu[2]=0 dia[4]=0 ant[3]=1 -> attacked, skip
      call 17: c=3 colu[3]=1 dia[5]=0 ant[2]=0 -> attacked, skip
      call 17: no column left in row 2, return
    call 14: back from c=1, take the queen away (3 flags to 0)
    call 14: c=2 colu[2]=0 dia[3]=1 ant[2]=0 -> attacked, skip
    call 14: c=3 colu[3]=1 dia[4]=0 ant[1]=0 -> attacked, skip
    call 14: no column left in row 1, return
  call 1: back from c=3, take the queen away (3 flags to 0)
  call 1: no column left in row 0, return
2 solutions, 17 calls
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc51-cost}

**Time.** A call for row $r$ has at most $n - r$ free columns, because the $r$ queens above occupy $r$ different columns. The tree has at most $n$ children below the root, at most $n - 1$ below each of those, and so on, so it has at most $n!$ leaves and at most $1 + n + n(n-1) + \dots + n!$ calls in total. That sum is smaller than $3 \cdot n!$. Each call runs a loop over $n$ columns with constant-time tests, so the time is $O(n \cdot n!)$. The bound is generous, because diagonal attacks prune far more. For $n = 8$ the search makes only 2057 calls, while $8! = 40320$ and $8^8 = 16777216$. For $n = 9$ it makes 8394 calls and finds 352 layouts.

**Space.** The recursion is $n + 1$ calls deep and the arrays have $O(n)$ entries, so the search needs $O(n)$ space, plus $n$ numbers for every layout stored in `out`.

**Edge cases.**

- $n = 1$ gives one layout, and $n = 2$ and $n = 3$ give none: the loop of row 0 finishes with `*cnt` still 0.
- The number of layouts does not grow steadily. It is 10 for $n = 5$ and only 4 for $n = 6$.
- $n = 0$ is outside the problem. The base case fires at once and returns the single empty layout.
- The program supports $n \le 12$. For $n = 12$ there are 14200 layouts, so the caller must give `out` room for all of them.
- Without the shift of $n - 1$ the index $r - c$ is negative and writes before the array.

> [!NOTE] Interview corner
> **Say aloud.** "Each row holds exactly one queen, so I place queens row by row and only choose the column. Three flag arrays record the used columns, the diagonals with equal $r + c$ and the diagonals with equal $r - c + n - 1$, so a safety test is one lookup. I set the flags, recurse, and clear them. The worst case is $O(n \cdot n!)$ and the real search is far smaller. The space is $O(n)$ besides the stored layouts."
>
> **Follow-ups.** Print the boards: build $n$ strings of dots with one `Q` from each `col[r]`. Stop at the first layout: return a flag up the chain as soon as one is found. Halve the work with the mirror symmetry: try only the left half of the columns in row 0 and mirror the results. Count only: that is the next problem.
>
> **Classic mistakes.** Using $r - c$ as an index without adding $n - 1$. Making the diagonal arrays $n$ entries long instead of $2n - 1$. Clearing only one or two of the three flags on the way back, or clearing them with the wrong index. Testing only the row above, although queens attack at any distance. Storing the pointer `col` instead of copying its values into `out`.

<Quiz id="q4" />

## Count the queen layouts {#lc52}

Practise it on LeetCode: 52. N-Queens II.

The board and the attack rule are the same, but now only the number of layouts is wanted: how many different ways are there to put $n$ queens on an $n \times n$ board so that no two attack each other? The function returns one integer. For $n = 4$ the answer is 2, the two layouts of the first problem, and for $n = 8$ it is 92.

### Brute force {#lc52-brute}

The brute force is the odometer of the first problem with a counter in place of the stored boards. It tries all $n^n$ choices of one column per row and tests every pair of queens, so it costs $O(n^n \cdot n^2)$: 16,777,216 choices for $n = 8$ and 10,000,000,000 for $n = 10$.

<details><summary>Brute force program</summary>

```c title="queen_count_brute.c"
#include <stdio.h>

#define MAXQ 12

/* Tries all n^n ways to choose a column for every row (col
   works like an odometer, last row fastest) and counts those
   in which no two queens share a column or a diagonal.
   d is the column distance; the row distance is i - j. */
int queen_count_brute(int n)
{
    int col[MAXQ] = {0}, cnt = 0, i, j, ok, d;
    for (;;) {
        ok = 1;
        for (i = 0; i < n; i++)
            for (j = 0; j < i; j++) {
                d = col[i] - col[j];
                if (d < 0)
                    d = -d;
                if (d == 0 || d == i - j)
                    ok = 0;
            }
        if (ok)
            cnt++;
        i = n - 1;
        while (i >= 0 && col[i] == n - 1)
            col[i--] = 0;
        if (i < 0)
            break;
        col[i]++;
    }
    return cnt;
}

int main(void)
{
    printf("n = 4: %d layouts\n", queen_count_brute(4));
    printf("n = 8: %d layouts\n", queen_count_brute(8));
    return 0;
}
```

```text output-of="queen_count_brute.c"
n = 4: 2 layouts
n = 8: 92 layouts
```

</details>

### The key observation {#lc52-idea}

No boards are stored, so `out` and `col` disappear. The recursion only needs to know which columns are taken and which squares of the current row are attacked along each diagonal direction. A set of at most 12 columns fits into the bits of one `int`: bit $c$ is 1 when column $c$ belongs to the set. The three sets become three integers that travel as arguments.

The operations needed are few. `a | b` has a 1 wherever `a` or `b` has one, which is the union of two sets. `a & b` keeps the bits that are 1 in both, `~a` flips every bit, `a << 1` slides every bit one place towards higher columns and `a >> 1` one place towards lower columns. The mask `all = (1 << n) - 1` has the lowest $n$ bits set, which is the set of all columns. The columns still free in a row are `all & ~(cols | d1 | d2)`: take everything, remove what is used or attacked.

To pick one free column the program uses `avail & -avail`, which keeps only the lowest 1 bit of `avail` (the trick is explained in [bit manipulation](/bit-manipulation#lowest-set-bit)). If `avail` is 6, so that columns 1 and 2 are free, then `-avail` is -6 and `6 & -6` is 2, the bit of column 1. Subtracting that bit removes the column from `avail`.

A queen in column $c$ attacks columns $c - 1$, $c$ and $c + 1$ in the next row, columns $c - 2$ and $c + 2$ in the row after, and so on. When the search goes down one row, the set `d1` therefore slides one place with `<< 1`, the set `d2` slides the other way with `>> 1`, and the column set stays where it is. The `& all` after `<< 1` drops a bit that slid off the board.

The sets are passed by value. The call below receives changed copies, and when it returns, the caller's own variables still hold the old values. So no line undoes a choice here.

<Quiz id="q5" />

### The solution in C {#lc52-code}

The function `count_from` returns the number of layouts that complete the rows below the current one. The current row is not passed, since it equals the number of bits set in `cols`. The base case `cols == all` means that every column holds a queen, which for one queen per row means that all $n$ rows are filled, so the call returns 1. When `avail` is 0 the loop body never runs and the call returns 0, a dead end. Otherwise the loop takes the free columns one by one, removes each from `avail`, and adds up what the recursive call returns for it. `queen_count` starts with three empty sets.

```c id="lc52-core"
int count_from(int n, int cols, int d1, int d2)
{
    int all = (1 << n) - 1;
    int avail = all & ~(cols | d1 | d2);
    int total = 0, bit;
    if (cols == all)
        return 1;
    while (avail) {
        bit = avail & -avail;
        avail -= bit;
        total += count_from(n, cols | bit,
                            ((d1 | bit) << 1) & all,
                            (d2 | bit) >> 1);
    }
    return total;
}

/* How many ways can n queens stand on an n by n board
   so that no 2 attack each other? Only the count. */
int queen_count(int n)
{
    return count_from(n, 0, 0, 0);
}
```

<details><summary>Full program</summary>

```c title="queen_count.c"
#include <stdio.h>

/* Counts the layouts of this row and the rows below it.
   Bit c of cols says column c already holds a queen.
   d1 and d2 are the 2 diagonal directions, already moved
   to this row: a 1 bit means that square is attacked. */
int count_from(int n, int cols, int d1, int d2)
{
    int all = (1 << n) - 1;
    int avail = all & ~(cols | d1 | d2);
    int total = 0, bit;
    if (cols == all)
        return 1;
    while (avail) {
        bit = avail & -avail;
        avail -= bit;
        total += count_from(n, cols | bit,
                            ((d1 | bit) << 1) & all,
                            (d2 | bit) >> 1);
    }
    return total;
}

/* How many ways can n queens stand on an n by n board
   so that no 2 attack each other? Only the count. */
int queen_count(int n)
{
    return count_from(n, 0, 0, 0);
}

int main(void)
{
    printf("n = 4: %d layouts\n", queen_count(4));
    printf("n = 8: %d layouts\n", queen_count(8));
    return 0;
}
```

</details>

```text id="lc52-out" output-of="queen_count.c"
n = 4: 2 layouts
n = 8: 92 layouts
```

<SeeLink src="verify/see/queen_count.c" output="lc52-out" label="Step through this in See" />

### Trace on our example {#lc52-trace}

In the trace each mask is printed as $n$ characters with column 0 at the left, so `1010` is columns 0 and 2. This is the reverse of the way an integer is written in binary.

Call 1 is row 0 with all four columns free (`avail=1111`). It chooses column 0 and passes `cols=1000`, `d1=0100` and `d2=0000`. Call 2, row 1, finds only columns 2 and 3 free. Column 2 leads to call 3, where `avail=0000`: a dead end that returns 0. Column 3 leads to call 4 with only column 1 free, and call 5 finds no free column, so the first column of row 0 has contributed 0.

Column 1 of row 0 gives calls 6 to 8, each with a single free column (3, then 0, then 2), and call 9 has `cols == all` and returns 1. The 1 climbs back up through calls 8, 7 and 6, so call 1 has a total of 1 after its second column. Column 2 gives calls 10 to 13 and a second 1, which makes the total 2. Column 3 gives calls 14 to 17, which all return 0. The final answer is 2 layouts from 17 calls, and the call tree is the same as the one of the first problem.

<details><summary>Trace of the run</summary>

```text id="lc52-trace" output-of="queen_count_trace.c"
call 1: row 0 cols=0000 d1=0000 d2=0000 -> avail=1111
  call 1: choose column 0, pass cols=1000 d1=0100 d2=0000
  call 2: row 1 cols=1000 d1=0100 d2=0000 -> avail=0011
    call 2: choose column 2, pass cols=1010 d1=0011 d2=0100
    call 3: row 2 cols=1010 d1=0011 d2=0100 -> avail=0000 (none: dead end, return 0)
      call 3: return 0
    call 2: back from column 2, total so far 0
    call 2: choose column 3, pass cols=1001 d1=0010 d2=0010
    call 4: row 2 cols=1001 d1=0010 d2=0010 -> avail=0100
      call 4: choose column 1, pass cols=1101 d1=0011 d2=1100
      call 5: row 3 cols=1101 d1=0011 d2=1100 -> avail=0000 (none: dead end, return 0)
        call 5: return 0
      call 4: back from column 1, total so far 0
      call 4: return 0
    call 2: back from column 3, total so far 0
    call 2: return 0
  call 1: back from column 0, total so far 0
  call 1: choose column 1, pass cols=0100 d1=0010 d2=1000
  call 6: row 1 cols=0100 d1=0010 d2=1000 -> avail=0001
    call 6: choose column 3, pass cols=0101 d1=0001 d2=0010
    call 7: row 2 cols=0101 d1=0001 d2=0010 -> avail=1000
      call 7: choose column 0, pass cols=1101 d1=0100 d2=0100
      call 8: row 3 cols=1101 d1=0100 d2=0100 -> avail=0010
        call 8: choose column 2, pass cols=1111 d1=0011 d2=1100
        call 9: row 4 cols=1111 d1=0011 d2=1100 -> cols == all, 1 layout, return 1
        call 8: back from column 2, total so far 1
        call 8: return 1
      call 7: back from column 0, total so far 1
      call 7: return 1
    call 6: back from column 3, total so far 1
    call 6: return 1
  call 1: back from column 1, total so far 1
  call 1: choose column 2, pass cols=0010 d1=0001 d2=0100
  call 10: row 1 cols=0010 d1=0001 d2=0100 -> avail=1000
    call 10: choose column 0, pass cols=1010 d1=0100 d2=1000
    call 11: row 2 cols=1010 d1=0100 d2=1000 -> avail=0001
      call 11: choose column 3, pass cols=1011 d1=0010 d2=0010
      call 12: row 3 cols=1011 d1=0010 d2=0010 -> avail=0100
        call 12: choose column 1, pass cols=1111 d1=0011 d2=1100
        call 13: row 4 cols=1111 d1=0011 d2=1100 -> cols == all, 1 layout, return 1
        call 12: back from column 1, total so far 1
        call 12: return 1
      call 11: back from column 3, total so far 1
      call 11: return 1
    call 10: back from column 0, total so far 1
    call 10: return 1
  call 1: back from column 2, total so far 2
  call 1: choose column 3, pass cols=0001 d1=0000 d2=0010
  call 14: row 1 cols=0001 d1=0000 d2=0010 -> avail=1100
    call 14: choose column 0, pass cols=1001 d1=0100 d2=0100
    call 15: row 2 cols=1001 d1=0100 d2=0100 -> avail=0010
      call 15: choose column 2, pass cols=1011 d1=0011 d2=1100
      call 16: row 3 cols=1011 d1=0011 d2=1100 -> avail=0000 (none: dead end, return 0)
        call 16: return 0
      call 15: back from column 2, total so far 0
      call 15: return 0
    call 14: back from column 0, total so far 0
    call 14: choose column 1, pass cols=0101 d1=0010 d2=1100
    call 17: row 2 cols=0101 d1=0010 d2=1100 -> avail=0000 (none: dead end, return 0)
      call 17: return 0
    call 14: back from column 1, total so far 0
    call 14: return 0
  call 1: back from column 3, total so far 2
  call 1: return 2
2 layouts, 17 calls
```

</details>

### Cost and edge cases {#lc52-cost}

**Time.** The tree of calls is the tree of the first problem, so there are at most $3 \cdot n!$ calls, and far fewer in practice: 17 for $n = 4$, 2057 for $n = 8$ and 856,189 for $n = 12$, where $12! = 479001600$. Here each call does constant work apart from its loop, and the loop runs once for every free column, which is once for every child call. The total work is therefore proportional to the number of calls, without the extra factor $n$ of the first problem, because no loop scans the columns and no array entry is set or cleared.

**Space.** There are $n + 1$ calls on the stack and each holds a few integers, so the space is $O(n)$ with no arrays at all.

**Edge cases.**

- $n = 1$ gives 1. $n = 2$ and $n = 3$ give 0, and the 0 of the dead ends climbs up unchanged.
- $n = 0$ is outside the problem; `all` is 0, so `cols == all` holds at once and the answer is 1.
- The count 4 for $n = 6$ is smaller than the 10 for $n = 5$. The values for $n = 9$ to 12 are 352, 724, 2680 and 14200.
- Overflow: `1 << n` is safe far beyond the sizes that run in reasonable time. The count fits an `int` up to $n = 18$, where it is 666,090,624. For $n = 19$ it is 4,968,057,848, which needs a wider integer type.

> [!NOTE] Interview corner
> **Say aloud.** "It is the same backtracking, but I only count, so I keep the used columns and the two diagonal directions as bits of three integers and pass them by value. The free columns are `all & ~(cols | d1 | d2)`, the lowest one is `avail & -avail`, and after a queen `d1` shifts left and `d2` shifts right. There is no undo because the caller's copies never changed. A full set of columns returns 1 and an empty `avail` returns 0. Time is $O(n!)$ in the worst case and much less in practice, space is $O(n)$."
>
> **Follow-ups.** Use the mirror symmetry: try only the left half of the columns in row 0 and double the count, taking the middle column once when $n$ is odd. Print one layout or all of them: store `col` and undo, as in the first problem. Stop at the first layout. Handle $n$ above 18 with a wider integer. Replace queens by rooks, which gives $n!$ layouts.
>
> **Classic mistakes.** Shifting both diagonal sets the same way. Forgetting `avail -= bit`, which loops forever. Writing `||` where `|` is meant. Using `int` for the count when $n \ge 19$. Keeping a separate row counter that falls out of step with `cols`.

<Quiz id="q6" />

## Sets of used squares, kept in two ways {#summary}

Both problems rest on one idea: a queen on a square makes a column and two diagonals unavailable, and each row chooses among the columns that remain. The first program keeps the three sets in arrays, so it must set the flags before the recursive call and clear them after it, and it can copy each finished layout into `out`. The second keeps them in three integers passed by value, so every call owns its own copies, nothing needs clearing, and a layout is only counted. The trees of calls are identical, with 17 calls for $n = 4$.

Try this: run the first program for $n = 5$ and check that it finds 10 layouts, then ask the second for $n = 10$ and compare it with 724. Next, change the shift of `d2` to `<< 1` and see how the count for $n = 4$ goes wrong.

