---
title: "Backtracking, Round 2, 9: Solving a Sudoku"
slug: "backtracking-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to complete a partly filled 9 by 9 digit grid so that every row, column and 3 by 3 box holds each digit once. The chapter goes from trying every filling to a backtracking search that keeps the used digits of each row, column and box as bits."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 325
teaches: [lc37-sudoku-solver]
mentions: [sudoku-solver]
prerequisites: [backtracking, backtracking-problems-8]
merged_from: []
---

[Backtracking](/backtracking#choose-explore-unchoose) builds an answer one choice at a time: choose, explore the rest, and undo the choice when the rest fails. The [previous chapter](/backtracking-problems-8) placed queens and kept three small sets of "taken" lines so that the safety test took constant time. This chapter uses the same three kinds of sets on a larger puzzle, a digit grid, and the choice made at each step is a digit instead of a column.

There is one problem: completing a 9 by 9 grid of digits. The chapter starts with trying every filling, then adds the early check, then makes the check cheap with bits.

## Complete a 9 by 9 digit grid {#lc37}

Practise it on LeetCode: 37. Sudoku Solver.

A grid has 9 rows and 9 columns, and it is cut into nine boxes of 3 by 3 cells. Some cells already hold a digit from 1 to 9, and the other cells are blank. The task is to fill every blank with a digit so that each row, each column and each of the nine boxes contains each digit from 1 to 9 exactly once. The given digits must stay. The function returns whether this can be done and, if it can, leaves the completed grid in the array. In C a blank is stored as 0, and the program prints it as a dot.

Our example has 10 blanks and has exactly one solution. Rows and columns are counted from 0, so the blanks are at (0,2), (0,3), (0,5), (0,6), (0,7), (5,3), (5,8), (6,5), (7,2) and (8,4). Row 0 has five blanks next to each other, and this is where the search has to think. A real puzzle has 17 to 30 given digits, which means 51 to 64 blanks. Our grid is nearly complete so that the whole search fits on this page.

The question to ask first is which blank to fill and how to know whether a digit is allowed there. A digit is allowed in a blank when it is not yet in that row, that column or that box.

### Brute force {#lc37-brute}

The most direct plan puts every digit from 1 to 9 into every blank and tests the whole grid when the last blank is filled. With 10 blanks there are $9^{10}$ = 3486784401 fillings, about 3.5 billion, and each one needs a test of all rows, columns and boxes. A real puzzle with 60 blanks has $9^{60}$ fillings, about $1.8 \times 10^{57}$, which no computer can try. The first program below runs this plan only on a grid with 6 blanks, where $9^6$ = 531441 fillings are tried and exactly 1 is a solution.

The second improvement is to test a digit before it is placed. For the cell at hand the program reads the row, the column and the box, which is 27 cells, and goes on only if the digit is absent. A wrong digit that clashes at once is dropped at once. This version is real backtracking and solves our example with 15 calls, but every digit test costs 27 reads. Both programs are in the box.

<details><summary>Brute force program</summary>

```c title="grid_fill_brute.c"
#include <stdio.h>

/* Brute force 1: try every digit in every blank, check the whole grid at the end. 9 ^ blanks fillings. */
static int brute_ok(int g[9][9])                  /* no digit twice in a row, column or box */
{
    int r, c, k, d, seen;
    for (k = 0; k < 9; k++) {
        seen = 0;
        for (c = 0; c < 9; c++) {                 /* row k */
            d = g[k][c];
            if (d < 1 || d > 9 || (seen >> d & 1)) return 0;
            seen |= 1 << d;
        }
        seen = 0;
        for (r = 0; r < 9; r++) {                 /* column k */
            d = g[r][k];
            if (d < 1 || d > 9 || (seen >> d & 1)) return 0;
            seen |= 1 << d;
        }
        seen = 0;
        for (r = 0; r < 3; r++)                   /* box k */
            for (c = 0; c < 3; c++) {
                d = g[k / 3 * 3 + r][k % 3 * 3 + c];
                if (d < 1 || d > 9 || (seen >> d & 1)) return 0;
                seen |= 1 << d;
            }
    }
    return 1;
}

/* counts the complete grids reachable by filling the blanks from pos on (stops at limit) */
static int brute_all(int g[9][9], int pos, int limit)
{
    int d, total = 0;
    while (pos < 81 && g[pos / 9][pos % 9] != 0) pos++;
    if (pos == 81) return brute_ok(g);
    for (d = 1; d <= 9 && total < limit; d++) {
        g[pos / 9][pos % 9] = d;
        total += brute_all(g, pos + 1, limit - total);
    }
    g[pos / 9][pos % 9] = 0;
    return total;
}

/* Brute force 2: backtracking that checks a digit by scanning its row, column and box (27 reads). */
unsigned long scan_nodes, scan_cap;               /* nodes visited; stop when scan_cap is passed */

static int scan_fits(int g[9][9], int r, int c, int d)
{
    int k;
    for (k = 0; k < 9; k++)
        if (g[r][k] == d || g[k][c] == d)
            return 0;
    for (k = 0; k < 9; k++)
        if (g[r / 3 * 3 + k / 3][c / 3 * 3 + k % 3] == d)
            return 0;
    return 1;
}

/* number of solutions (at most limit) of the puzzle in g, or -1 if scan_cap was passed */
static int scan_count(int g[9][9], int pos, int limit)
{
    int d, total = 0, got;
    scan_nodes++;
    if (scan_cap && scan_nodes > scan_cap)
        return -1;
    while (pos < 81 && g[pos / 9][pos % 9] != 0) pos++;
    if (pos == 81) return 1;
    for (d = 1; d <= 9 && total < limit; d++)
        if (scan_fits(g, pos / 9, pos % 9, d)) {
            g[pos / 9][pos % 9] = d;
            got = scan_count(g, pos + 1, limit - total);
            g[pos / 9][pos % 9] = 0;
            if (got < 0) return -1;
            total += got;
        }
    return total;
}

/* the givens must not clash by themselves; then count solutions with scanning */
int grid_count_brute(int g[9][9], int limit)
{
    int r, c, d, k;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++) {
            d = g[r][c];
            if (d == 0) continue;
            if (d < 0 || d > 9) return 0;
            g[r][c] = 0;
            k = scan_fits(g, r, c, d);
            g[r][c] = d;
            if (!k) return 0;
        }
    scan_nodes = 0;
    return scan_count(g, 0, limit);
}

int main(void)
{
    int puzzle[9][9] = {{2, 9, 0, 0, 1, 0, 0, 0, 8},
                        {8, 5, 3, 9, 2, 7, 4, 6, 1},
                        {1, 6, 4, 5, 8, 3, 7, 9, 2},
                        {9, 4, 2, 3, 6, 1, 8, 7, 5},
                        {6, 3, 1, 7, 5, 8, 2, 4, 9},
                        {5, 7, 8, 0, 9, 2, 1, 3, 0},
                        {4, 1, 9, 8, 3, 0, 5, 2, 7},
                        {7, 2, 0, 1, 4, 9, 6, 8, 3},
                        {3, 8, 6, 2, 0, 5, 9, 1, 4}};
    int few[9][9] = {{2, 9, 7, 6, 1, 4, 3, 5, 8},
                     {8, 5, 3, 9, 2, 7, 4, 6, 1},
                     {1, 6, 4, 5, 8, 3, 7, 9, 2},
                     {9, 4, 2, 3, 6, 1, 8, 7, 5},
                     {6, 3, 1, 7, 5, 8, 2, 4, 9},
                     {5, 7, 8, 4, 9, 2, 1, 3, 6},
                     {4, 1, 9, 8, 3, 6, 5, 2, 7},
                     {7, 2, 5, 1, 4, 9, 6, 8, 3},
                     {3, 8, 6, 2, 7, 5, 9, 1, 4}};
    int n, s;
    few[0][2] = few[0][3] = few[0][5] = few[0][6] = few[5][3] = few[6][5] = 0;   /* 6 blanks: 9 ^ 6 fillings */
    n = grid_count_brute(puzzle, 2);
    s = (int)scan_nodes;
    printf("scanning backtracking on the 10-blank puzzle: %d solution(s), %d calls\n", n, s);
    printf("every digit in every blank, 6 blanks (9 ^ 6 = 531441 fillings): %d solution(s)\n",
           brute_all(few, 0, 2));
    return 0;
}
```

```text output-of="grid_fill_brute.c"
scanning backtracking on the 10-blank puzzle: 1 solution(s), 15 calls
every digit in every blank, 6 blanks (9 ^ 6 = 531441 fillings): 1 solution(s)
```

</details>

<Quiz id="q1" />

### The key observation {#lc37-idea}

A digit is allowed in a blank only if it is not in that row, that column and that box. Keep three small sets, one for each row, one for each column and one for each box, and store each set as the bits of an `int`: bit `d` is set when digit `d` is already used. The test "is `d` allowed" then needs one OR of three numbers and one bit test, which takes constant time instead of 27 reads.

With that test the search is the usual one. Fill the blanks in a fixed order, cell by cell in reading order. For the current blank choose an allowed digit, solve the rest, and if the rest fails take the digit back and try the next one. A wrong choice is dropped as soon as some later blank has no allowed digit left.

This search is correct because every complete grid that obeys the rules is reached by exactly one path of choices, since the blanks are filled in a fixed order. A path is cut only when a blank has no allowed digit, and then no completion exists below that point. So the search finds a solution if and only if one exists.

The box of cell $(r, c)$ is numbered `r / 3 * 3 + c / 3`. Integer division makes `r / 3` equal to 0, 1 or 2 for the three bands of rows, so `r / 3 * 3` is 0, 3 or 6, and `c / 3` adds 0, 1 or 2 for the band of columns. Cell (0,3) is in box 1, cell (5,3) is in box 4 and cell (7,2) is in box 6.

<Quiz id="q2" />

### The solution in C {#lc37-code}

The function `fill` works on the blanks from cell number `pos` onward, where the cell number is `row * 9 + column`. It starts by skipping given digits and stops with 1 when `pos` reaches 81, because then no blank is left. The first block reads the cell and builds the set of taken digits.

```c id="lc37-core"
/* fill the blanks from cell pos on; 1 when done */
static int fill(int g[9][9], int pos)
{
    int r, c, b, d, taken;
    fill_calls++;
    while (pos < 81 && g[pos / 9][pos % 9] != 0)
        pos++;                          /* a given */
    if (pos == 81) return 1;            /* no blank left */
    r = pos / 9;
    c = pos % 9;
    b = r / 3 * 3 + c / 3;              /* the box */
    taken = rows_used[r] | cols_used[c] | boxes_used[b];
```

The second block is the loop over the digits. Bit `d` of `taken` says that `d` clashes, and `taken >> d & 1` means `(taken >> d) & 1` because the shift binds tighter than `&`. A digit that passes is placed in the grid and added to the three sets (choose). The recursive call explores the rest. If it fails, the digit is removed from the grid and from the three sets (un-choose) and the loop tries the next digit. When every digit has failed, the function returns 0 and the caller undoes its own choice.

```c id="lc37-core-2"
    for (d = 1; d <= 9; d++) {
        if (taken >> d & 1) continue;   /* d clashes */
        g[r][c] = d;                    /* choose */
        rows_used[r] |= 1 << d;
        cols_used[c] |= 1 << d;
        boxes_used[b] |= 1 << d;
        if (fill(g, pos + 1)) return 1; /* explore */
        g[r][c] = 0;                    /* un-choose */
        rows_used[r] &= ~(1 << d);
        cols_used[c] &= ~(1 << d);
        boxes_used[b] &= ~(1 << d);
    }
    return 0;                           /* no digit fits */
}
```

The entry function `grid_fill` first builds the three sets from the given digits. It also rejects a grid in which two given digits already clash or in which a given is outside 1 to 9, because the search below assumes that the givens are consistent.

```c id="lc37-core-3"
/* 1 and the full grid in g, or 0: no solution */
int grid_fill(int g[9][9])
{
    int r, c, d, b, taken;
    for (r = 0; r < 9; r++)
        rows_used[r] = cols_used[r] = boxes_used[r] = 0;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++) {
            d = g[r][c];
            if (d == 0)
                continue;
            b = r / 3 * 3 + c / 3;
            taken = rows_used[r] | cols_used[c] | boxes_used[b];
            if (d < 0 || d > 9 || (taken >> d & 1))
                return 0;   /* bad digit or clash */
            rows_used[r] |= 1 << d;
            cols_used[c] |= 1 << d;
            boxes_used[b] |= 1 << d;
        }
    fill_calls = 0;
    return fill(g, 0);
}
```

<details><summary>Full program</summary>

```c title="grid_fill.c"
#include <stdio.h>

unsigned long fill_calls;                 /* calls made, for the cost slide */

/* bit d of rows_used[r] is set when digit d is already in row r;
   the same for columns and for the 9 boxes of 3 x 3 cells */
static int rows_used[9], cols_used[9], boxes_used[9];

/* fill the blanks from cell pos on; 1 when done */
static int fill(int g[9][9], int pos)
{
    int r, c, b, d, taken;
    fill_calls++;
    while (pos < 81 && g[pos / 9][pos % 9] != 0)
        pos++;                          /* a given */
    if (pos == 81) return 1;            /* no blank left */
    r = pos / 9;
    c = pos % 9;
    b = r / 3 * 3 + c / 3;              /* the box */
    taken = rows_used[r] | cols_used[c] | boxes_used[b];
    for (d = 1; d <= 9; d++) {
        if (taken >> d & 1) continue;   /* d clashes */
        g[r][c] = d;                    /* choose */
        rows_used[r] |= 1 << d;
        cols_used[c] |= 1 << d;
        boxes_used[b] |= 1 << d;
        if (fill(g, pos + 1)) return 1; /* explore */
        g[r][c] = 0;                    /* un-choose */
        rows_used[r] &= ~(1 << d);
        cols_used[c] &= ~(1 << d);
        boxes_used[b] &= ~(1 << d);
    }
    return 0;                           /* no digit fits */
}

/* 1 and the full grid in g, or 0: no solution */
int grid_fill(int g[9][9])
{
    int r, c, d, b, taken;
    for (r = 0; r < 9; r++)
        rows_used[r] = cols_used[r] = boxes_used[r] = 0;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++) {
            d = g[r][c];
            if (d == 0)
                continue;
            b = r / 3 * 3 + c / 3;
            taken = rows_used[r] | cols_used[c] | boxes_used[b];
            if (d < 0 || d > 9 || (taken >> d & 1))
                return 0;   /* bad digit or clash */
            rows_used[r] |= 1 << d;
            cols_used[c] |= 1 << d;
            boxes_used[b] |= 1 << d;
        }
    fill_calls = 0;
    return fill(g, 0);
}

static void show(int g[9][9])
{
    int r, c;
    for (r = 0; r < 9; r++) {
        for (c = 0; c < 9; c++) {
            if (g[r][c] == 0)
                printf(c ? " ." : ".");
            else
                printf(c ? " %d" : "%d", g[r][c]);
        }
        printf("\n");
    }
}

int main(void)
{
    int puzzle[9][9] = {{2, 9, 0, 0, 1, 0, 0, 0, 8},
                        {8, 5, 3, 9, 2, 7, 4, 6, 1},
                        {1, 6, 4, 5, 8, 3, 7, 9, 2},
                        {9, 4, 2, 3, 6, 1, 8, 7, 5},
                        {6, 3, 1, 7, 5, 8, 2, 4, 9},
                        {5, 7, 8, 0, 9, 2, 1, 3, 0},
                        {4, 1, 9, 8, 3, 0, 5, 2, 7},
                        {7, 2, 0, 1, 4, 9, 6, 8, 3},
                        {3, 8, 6, 2, 0, 5, 9, 1, 4}};
    printf("the puzzle (10 blanks):\n");
    show(puzzle);
    if (grid_fill(puzzle)) {
        printf("solved after %lu calls:\n", fill_calls);
        show(puzzle);
    } else
        printf("no solution\n");
    return 0;
}
```

</details>

```text id="lc37-out" output-of="grid_fill.c"
the puzzle (10 blanks):
2 9 . . 1 . . . 8
8 5 3 9 2 7 4 6 1
1 6 4 5 8 3 7 9 2
9 4 2 3 6 1 8 7 5
6 3 1 7 5 8 2 4 9
5 7 8 . 9 2 1 3 .
4 1 9 8 3 . 5 2 7
7 2 . 1 4 9 6 8 3
3 8 6 2 . 5 9 1 4
solved after 15 calls:
2 9 7 6 1 4 3 5 8
8 5 3 9 2 7 4 6 1
1 6 4 5 8 3 7 9 2
9 4 2 3 6 1 8 7 5
6 3 1 7 5 8 2 4 9
5 7 8 4 9 2 1 3 6
4 1 9 8 3 6 5 2 7
7 2 5 1 4 9 6 8 3
3 8 6 2 7 5 9 1 4
```

<SeeLink src="verify/see/grid_fill_see.c" output="lc37-out" label="Step through this in See" />

In See, a 32-bit machine, the version of the program for that tool prints one summary line with the call count and row 0 of the answer instead of the two grids.

### Trace on our example {#lc37-trace}

The trace lists every call of `fill` on our example. A call is named by its number, and the line for a call shows the cell it works on and the digits already present in that cell's row, column and box. The candidates are the digits missing from all three.

Call 1 works on the first blank, cell (0,2) in box 0. Its row holds 1, 2, 8 and 9, its column and its box hold the other digits, and together the three sets leave only 7. The program chooses 7. Call 2 is cell (0,3) in box 1, and now two digits are possible, 4 and 6. The program tries 4 first, and this is a wrong choice that will take a few calls to discover.

Calls 3, 4 and 5 fill the cells (0,5), (0,6) and (0,7) with 6, 3 and 5, each time the only candidate. Call 6 skips ahead to cell (5,3), which is cell number 48. Its row holds 1, 2, 3, 5, 7, 8 and 9, and its column holds 1, 2, 3, 4, 5, 7, 8 and 9, because the 4 that call 2 placed at (0,3) sits in the same column. The box adds 6. No digit is left, so call 6 returns 0.

Now the undo chain runs. Call 5 removes its 5 and has no other candidate, so it returns 0. Call 4 removes the 3, call 3 removes the 6, and each returns 0 in turn. Call 2 removes the 4 and moves on to the next digit in its loop, which is 6.

The second attempt makes calls 7 to 14. They place 4 at (0,5), 3 at (0,6), 5 at (0,7), 4 at (5,3), 6 at (5,8), 6 at (6,5), 5 at (7,2) and 7 at (8,4), and each time exactly one digit is possible. Call 15 finds that pos has reached 81, so no blank is left and it returns 1. That 1 travels up through all the calls and nothing is undone. In total there were 15 calls, and calls 3 to 6 were wasted by the wrong 4. The ten placed digits are the ten blanks, and the grid printed above is the answer.

<details><summary>Trace of the run</summary>

```text id="lc37-trace" output-of="grid_fill_trace.c"
call 1: pos 2 = cell (0,2) box 0; row {1 2 8 9} col {1 2 3 4 6 8 9} box {1 2 3 4 5 6 8 9} -> candidates {7}
  call 1 choose 7 at (0,2)
call 2: pos 3 = cell (0,3) box 1; row {1 2 7 8 9} col {1 2 3 5 7 8 9} box {1 2 3 5 7 8 9} -> candidates {4 6}
  call 2 choose 4 at (0,3)
call 3: pos 5 = cell (0,5) box 1; row {1 2 4 7 8 9} col {1 2 3 5 7 8 9} box {1 2 3 4 5 7 8 9} -> candidates {6}
  call 3 choose 6 at (0,5)
call 4: pos 6 = cell (0,6) box 2; row {1 2 4 6 7 8 9} col {1 2 4 5 6 7 8 9} box {1 2 4 6 7 8 9} -> candidates {3}
  call 4 choose 3 at (0,6)
call 5: pos 7 = cell (0,7) box 2; row {1 2 3 4 6 7 8 9} col {1 2 3 4 6 7 8 9} box {1 2 3 4 6 7 8 9} -> candidates {5}
  call 5 choose 5 at (0,7)
call 6: pos 48 = cell (5,3) box 4; row {1 2 3 5 7 8 9} col {1 2 3 4 5 7 8 9} box {1 2 3 5 6 7 8 9} -> candidates {}
  call 6: no digit left for (5,3), return 0
  call 5 undo 5 at (0,7), back to the loop in call 5
  call 5: no digit left for (0,7), return 0
  call 4 undo 3 at (0,6), back to the loop in call 4
  call 4: no digit left for (0,6), return 0
  call 3 undo 6 at (0,5), back to the loop in call 3
  call 3: no digit left for (0,5), return 0
  call 2 undo 4 at (0,3), back to the loop in call 2
  call 2 choose 6 at (0,3)
call 7: pos 5 = cell (0,5) box 1; row {1 2 6 7 8 9} col {1 2 3 5 7 8 9} box {1 2 3 5 6 7 8 9} -> candidates {4}
  call 7 choose 4 at (0,5)
call 8: pos 6 = cell (0,6) box 2; row {1 2 4 6 7 8 9} col {1 2 4 5 6 7 8 9} box {1 2 4 6 7 8 9} -> candidates {3}
  call 8 choose 3 at (0,6)
call 9: pos 7 = cell (0,7) box 2; row {1 2 3 4 6 7 8 9} col {1 2 3 4 6 7 8 9} box {1 2 3 4 6 7 8 9} -> candidates {5}
  call 9 choose 5 at (0,7)
call 10: pos 48 = cell (5,3) box 4; row {1 2 3 5 7 8 9} col {1 2 3 5 6 7 8 9} box {1 2 3 5 6 7 8 9} -> candidates {4}
  call 10 choose 4 at (5,3)
call 11: pos 53 = cell (5,8) box 5; row {1 2 3 4 5 7 8 9} col {1 2 3 4 5 7 8 9} box {1 2 3 4 5 7 8 9} -> candidates {6}
  call 11 choose 6 at (5,8)
call 12: pos 59 = cell (6,5) box 7; row {1 2 3 4 5 7 8 9} col {1 2 3 4 5 7 8 9} box {1 2 3 4 5 8 9} -> candidates {6}
  call 12 choose 6 at (6,5)
call 13: pos 65 = cell (7,2) box 6; row {1 2 3 4 6 7 8 9} col {1 2 3 4 6 7 8 9} box {1 2 3 4 6 7 8 9} -> candidates {5}
  call 13 choose 5 at (7,2)
call 14: pos 76 = cell (8,4) box 7; row {1 2 3 4 5 6 8 9} col {1 2 3 4 5 6 8 9} box {1 2 3 4 5 6 8 9} -> candidates {7}
  call 14 choose 7 at (8,4)
call 15: pos 81, no blank left, done
finished after 15 calls
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc37-cost}

**Time.** Each call tries at most 9 digits and each choice fills one blank, so the recursion is at most $k$ calls deep, where $k$ is the number of blanks. The number of calls is at most
$$1 + 9 + 9^2 + \dots + 9^k = \frac{9^{k+1} - 1}{8},$$
which is $O(9^k)$. The bound is the same as for the brute force. What the pruning changes is what happens in practice, because most branches die after a few levels. Our example needed 15 calls where the bound allows billions. Counting the calls of this program on other grids gives 49559 calls for a hard grid with 60 blanks and 392 calls for the grid with all 81 blanks empty.

Each call does constant work with the bit sets: three loads, one OR, and a loop over 9 digits. Scanning the grid instead reads 27 cells for every digit tried, which makes 243 reads for the 9 digits of one call, and it makes the same 15 calls on our example. Since the grid always has 81 cells, the worst case is a constant, but the right way to state it is exponential in the number of blanks.

**Space.** The grid has 81 cells and the three sets are 27 `int` values in total. The recursion is at most $k \le 81$ frames deep, so the extra space is $O(k)$, which is constant for a fixed 9 by 9 grid.

**Edge cases.** A grid with no blank returns 1 after a single call and is unchanged. A grid with one blank gets its only possible digit. The empty grid, with all 81 blanks, has many solutions, and the program returns the first one in reading order with digits tried in increasing order, after 392 calls. If the givens clash, for example a 5 twice in one row, in one column or in one box, `grid_fill` returns 0 while it builds the sets, before any search. A given outside the range 1 to 9, such as 10, is rejected the same way, which also keeps `1 << d` inside an `int`. A grid whose givens do not clash but which still has no solution, for instance a row that holds 1 to 8 and needs a 9 in a column that already has one, makes the first call fail and return 0. Because every choice was undone, the grid is exactly as it was.

> [!NOTE] Interview corner
> **What to say aloud.** Trying every filling is $9^k$ for $k$ blanks. I fill the blanks in a fixed order, keep the used digits of each row, column and box as three bit masks, and a digit is allowed when its bit is not set in the OR of the three masks. I choose, recurse, and undo the choice if the recursion fails. If the puzzle is not unique I return the first solution I meet. The worst case is still exponential in the number of blanks, but real puzzles finish quickly.
>
> **Follow-ups.** Count all solutions by not stopping at the first success. Check that a partly filled grid is valid, which is a single pass with a seen set per row, column and box and needs no search. Choose the blank with the fewest candidates first, which reduces the number of calls and is described below. Ask the interviewer whether a solution is guaranteed and whether the grid may be changed in place.
>
> **Classic mistakes.** Forgetting to undo the digit in all three sets, so that stale bits remain after a backtrack. A wrong box number such as `r / 3 + c / 3`. Using `1 << (d - 1)` in one place and `1 << d` in another. Returning 1 in the loop without leaving the full grid in place, and not restoring a blank to 0 when the search fails.


<Quiz id="q4" />

## Choosing which blank to fill {#order}

The solution above fills the blanks in reading order. Any order is correct, and the order changes how many calls are made. A common improvement picks, at each call, the blank with the fewest candidates. A blank with a single candidate is forced, and a blank with no candidate at all shows at once that the current path is dead, before anything else is tried. Each call has to examine all 81 cells to find that blank, so a call costs more, but the tree is much smaller. On our example this order needs 11 calls and makes no wrong turn. On the hard grid with 60 blanks it needs 10102 calls instead of 49559, and on the empty grid 82 calls instead of 392.

As practice, write that version. Keep the three bit sets, add a loop that finds the blank with the fewest candidates, count the set bits of the complement of its `taken` mask, and return failure when the count is 0. Compare its call counts with the ones above on the same grids.


