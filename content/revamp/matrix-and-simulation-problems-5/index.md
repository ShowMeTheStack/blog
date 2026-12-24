---
title: "Matrix and Simulation, Round 2, 5: Crushing Candies in Rounds and Robot Loop Detection"
slug: "matrix-and-simulation-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two simulation problems solved in C. A candy board is crushed and dropped round by round with signs as marks, and a robot that repeats its instructions is judged bounded or not from a single pass."
tags: [data-structures, algorithms, interview-problems, matrix-and-simulation, c]
series: "Data Structures and Algorithms"
series_order: 180
teaches: [lc723-candy-crush, lc1041-robot-bounded-in-circle]
mentions: [matrix-and-simulation]
prerequisites: [matrix-and-simulation, matrix-and-simulation-problems-4]
merged_from: []
---

A matrix and simulation problem gives a grid as the state and a few lines of rules as one step. The tools from [direction vectors and grid simulation](/matrix-and-simulation#directions) and [keeping two states in one cell](/matrix-and-simulation#state-encoding) carry over: the grid is one flat array indexed by `b[i * cols + j]`, a heading is an index into a table of steps with a turn written `d = (d + 1) % 4`, and extra information can live inside the grid itself. The [previous chapter](/matrix-and-simulation-problems-4) did this with flags in the first row and column and with an old and a new value packed into one int. Every simulation has the same four parts: the state, one step, a test for stopping and a bound on how many steps can happen, and that bound is its cost.

This chapter has two problems. In the first, candies are crushed in rounds, and the sign of a number records that a candy is marked. In the second, a robot repeats its walk for ever, and we decide its fate by looking at one pass instead of simulating an endless run.

## Crush runs of 3 or more candies and let the rest fall, again and again {#lc723}

Practise it on LeetCode: 723. Candy Crush.

The board `b` is a grid of whole numbers with `rows` rows and `cols` columns. The value 0 is an empty cell, and the values 1, 2, 3 and so on are kinds of candy. One round has two parts. First, every candy that belongs to a run of 3 or more equal candies, in a row or in a column, is crushed, and all the runs of the round are decided at the same moment. A candy that lies in a row run and in a column run, as in an L or a T, is crushed as well. Second, the board falls: in every column the remaining candies slide down until each rests on the bottom or on another candy, and the empty cells collect at the top. Rounds repeat until a round crushes nothing. The function returns the number of rounds that crushed something and leaves the final board in `b`.

Our example is the 5 by 5 board below, with row 0 at the top.

```text
3 1 4 3 3
2 2 1 3 2
4 4 4 4 3
1 2 1 4 4
4 1 1 4 4
```

Row 2 holds a run of four 4s, and column 3 holds a run of three 4s in rows 2 to 4. They share the cell in row 2 and column 3, so round 1 crushes 6 candies. After the fall, column 2 reads 1, 1, 1 from row 2 downward, which is a new run that did not exist before. Round 2 crushes those 3 candies, and round 3 finds nothing, so the answer is 2 rounds.

### Brute force {#lc723-brute}

A direct program looks at each cell separately. For every candy it walks left and right and up and down to measure the run through it, records the result in a second grid, empties the recorded cells, and then lets the candies fall one cell at a time, repeating until nothing moves. The program is in the box below.

The walks make marking expensive. A cell may walk up to `rows` or `cols` steps in each direction, so one round of marking costs about $rows \cdot cols \cdot (rows + cols)$ steps. On a 50 by 50 board that is $2500 \cdot 100 = 250000$ steps. Dropping one cell at a time needs up to `rows` passes over the board, which is up to $50 \cdot 2500 = 125000$ more steps, and the second grid costs memory. The number of rounds is the same for every method, so the work inside a round is what we can improve. We aim for work proportional to the number of cells, $rows \cdot cols$.

<details><summary>Brute force program</summary>

```c title="candy_crush_brute.c"
#include <stdio.h>

/* Brute force: for every cell, walk left and right, up and
   down to measure its run; mark it in a separate grid, empty
   the marked cells, then let candies fall one cell at a time
   until nothing moves. */
#define CR 64
#define CC 64

/* how many equal candies follow cell p in direction d:
   0 left, 1 right, 2 up, 3 down */
static int reach(const int b[], int rows, int cols,
                 int p, int d)
{
    static const int dr[4] = {0, 0, -1, 1};
    static const int dc[4] = {-1, 1, 0, 0};
    int n = 0, r = p / cols + dr[d], c = p % cols + dc[d];
    while (r >= 0 && r < rows && c >= 0 && c < cols
           && b[r * cols + c] == b[p]) {
        n++;
        r += dr[d];
        c += dc[d];
    }
    return n;
}

int candy_crush_brute(int b[], int rows, int cols)
{
    static int gone[CR * CC];
    int rounds = 0, p, any, moved, h, v;
    for (;;) {
        any = 0;
        for (p = 0; p < rows * cols; p++) {
            gone[p] = 0;
            if (b[p] == 0)
                continue;
            h = 1 + reach(b, rows, cols, p, 0)
                  + reach(b, rows, cols, p, 1);
            v = 1 + reach(b, rows, cols, p, 2)
                  + reach(b, rows, cols, p, 3);
            if (h >= 3 || v >= 3)
                gone[p] = 1;
        }
        for (p = 0; p < rows * cols; p++)
            if (gone[p]) {
                b[p] = 0;
                any = 1;
            }
        if (!any)
            return rounds;
        rounds++;
        do {
            moved = 0;
            for (p = rows * cols - 1; p >= cols; p--)
                if (b[p] == 0 && b[p - cols] != 0) {
                    b[p] = b[p - cols];
                    b[p - cols] = 0;
                    moved = 1;
                }
        } while (moved);
    }
}

int main(void)
{
    int b[5][5] = {{3, 1, 4, 3, 3}, {2, 2, 1, 3, 2},
                   {4, 4, 4, 4, 3}, {1, 2, 1, 4, 4},
                   {4, 1, 1, 4, 4}};
    int i, j, r;
    r = candy_crush_brute(&b[0][0], 5, 5);
    printf("rounds %d\n", r);
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 5; j++)
            printf(j ? " %d" : "%d", b[i][j]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="candy_crush_brute.c"
rounds 2
0 0 0 0 3
3 1 0 0 2
2 2 0 0 3
1 2 0 3 4
4 1 4 3 4
```

</details>

### The key observation {#lc723-idea}

The brute force fails to use the structure of a run. A run of 3 or more equal candies is made of overlapping windows of exactly 3 cells, so a candy is in a run exactly when it lies in some window of 3 equal candies. There are only about $2 \cdot rows \cdot cols$ windows, and each can be tested in constant time. One sweep over the windows in each direction finds every candy to crush.

Two questions remain: how to remember the decision and how to keep it consistent. Writing 0 into a cell as soon as its run is found is wrong. In the L shape of our example the row sweep would empty the cell in row 2 and column 3 first, and the column sweep would then see a 0 where the run of three 4s needs a 4, so the two 4s below it would survive. Every decision of a round must come from the board as it stood at the start of the round. The way out is to mark a candy by changing its sign to negative. The kind of candy is still there as an absolute value, so the later sweep compares absolute values and still recognises the run. No second grid is needed, which is the idea of keeping information inside the grid.

The fall is a second sweep, one column at a time. A write pointer `w` starts at the bottom row, and a reader walks up from the bottom. Each positive candy is copied to the cell at `w`, and `w` moves up. Marked and empty cells are skipped, and the cells left above `w` become 0. After the fall, a marking sweep runs again, and the loop stops when a sweep marks nothing.

### The solution in C {#lc723-code}

The solution has four small functions. `mark3` tests one window of 3 cells and flips them to negative when they hold the same candy. The step between the cells is 1 along a row and `cols` down a column, so a single function serves both directions. `mark_runs` slides the window over the whole board in both directions and counts the negative cells. `drop` applies gravity, and `candy_crush` joins them. The full program, with the three helpers, is in the box below, and the function that drives the rounds is short.

```c id="lc723-core"
/* Crushes and drops until nothing more can be crushed.
   Returns the number of rounds that crushed something. */
int candy_crush(int b[], int rows, int cols)
{
    int rounds = 0;
    while (mark_runs(b, rows, cols) > 0) {
        drop(b, rows, cols);
        rounds++;
    }
    return rounds;
}
```

<details><summary>Full program</summary>

```c title="candy_crush.c"
#include <stdio.h>
#include <stdlib.h>

/* If the 3 cells b[p], b[p + step], b[p + 2 * step] hold
   the same candy (ignoring the sign), turn all 3 negative.
   step is 1 along a row and cols down a column. */
static void mark3(int b[], int p, int step)
{
    int v = abs(b[p]);
    if (v != 0 && abs(b[p + step]) == v
        && abs(b[p + 2 * step]) == v) {
        b[p] = -v;
        b[p + step] = -v;
        b[p + 2 * step] = -v;
    }
}

/* b is rows x cols, stored row by row (b[i * cols + j]).
   0 = empty, 1, 2, 3 ... = kinds of candy. Marks (makes
   negative) every candy that lies in a run of 3 or more
   equal candies, along a row or down a column.
   Returns how many candies are marked. */
static int mark_runs(int b[], int rows, int cols)
{
    int i, j, count = 0;
    for (i = 0; i < rows; i++)
        for (j = 0; j + 2 < cols; j++)
            mark3(b, i * cols + j, 1);
    for (i = 0; i + 2 < rows; i++)
        for (j = 0; j < cols; j++)
            mark3(b, i * cols + j, cols);
    for (i = 0; i < rows * cols; i++)
        if (b[i] < 0)
            count++;
    return count;
}

/* Gravity: in every column the candies that are still
   positive slide down, the marked ones vanish, and the
   cells left at the top become 0. */
static void drop(int b[], int rows, int cols)
{
    int i, j, w;
    for (j = 0; j < cols; j++) {
        w = rows - 1;
        for (i = rows - 1; i >= 0; i--)
            if (b[i * cols + j] > 0) {
                b[w * cols + j] = b[i * cols + j];
                w--;
            }
        while (w >= 0) {
            b[w * cols + j] = 0;
            w--;
        }
    }
}

/* Crushes and drops until nothing more can be crushed.
   Returns the number of rounds that crushed something. */
int candy_crush(int b[], int rows, int cols)
{
    int rounds = 0;
    while (mark_runs(b, rows, cols) > 0) {
        drop(b, rows, cols);
        rounds++;
    }
    return rounds;
}

int main(void)
{
    int b[5][5] = {{3, 1, 4, 3, 3}, {2, 2, 1, 3, 2},
                   {4, 4, 4, 4, 3}, {1, 2, 1, 4, 4},
                   {4, 1, 1, 4, 4}};
    int i, j, r;
    r = candy_crush(&b[0][0], 5, 5);
    printf("rounds %d\n", r);
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 5; j++)
            printf(j ? " %d" : "%d", b[i][j]);
        printf("\n");
    }
    return 0;
}
```

</details>

```text id="lc723-out" output-of="candy_crush.c"
rounds 2
0 0 0 0 3
3 1 0 0 2
2 2 0 0 3
1 2 0 3 4
4 1 4 3 4
```

<SeeLink src="verify/see/candy_crush.c" output="lc723-out" label="Step through this in See" />

### Trace on our example {#lc723-trace}

The trace shows the board after marking and after the fall, with marked candies shown as negative numbers. Round 1 marks 6 candies. The row sweep finds the window at columns 0 to 2 of row 2 and then the window at columns 1 to 3, which together flip the four 4s of that row. The column sweep finds the window in rows 2 to 4 of column 3. Its first cell is already negative, and the comparison by absolute value still counts it as a 4, so the three 4s of the column are marked and the shared cell is marked once. The negative cells number 6.

The fall then works column by column. Column 0 holds 3, 2, 4, 1, 4 from the top, the 4 in row 2 is marked, and the four others slide down to rows 1 to 4. Column 2 holds 4, 1, 4, 1, 1 and the marked 4 in row 2 disappears, which leaves 4, 1, 1, 1 in rows 1 to 4. Column 3 holds 3, 3, 4, 4, 4, so the three marked 4s vanish and the two 3s settle in rows 3 and 4. Column 4 has nothing marked and stays as it was.

Round 2 marks the three 1s in rows 2 to 4 of column 2. Their removal lets the 4 above them fall to the bottom, giving the final board of the program. Round 3 marks nothing, so the loop ends. The function reports 2 rounds, because the last pass, which only checked, does not count.

<details><summary>Trace of the run</summary>

```text id="lc723-trace" output-of="candy_crush_trace.c"
start
   3  1  4  3  3
   2  2  1  3  2
   4  4  4  4  3
   1  2  1  4  4
   4  1  1  4  4
round 1: marked 6 candies
after marking
   3  1  4  3  3
   2  2  1  3  2
  -4 -4 -4 -4  3
   1  2  1 -4  4
   4  1  1 -4  4
after the drop
   0  0  0  0  3
   3  1  4  0  2
   2  2  1  0  3
   1  2  1  3  4
   4  1  1  3  4
round 2: marked 3 candies
after marking
   0  0  0  0  3
   3  1  4  0  2
   2  2 -1  0  3
   1  2 -1  3  4
   4  1 -1  3  4
after the drop
   0  0  0  0  3
   3  1  0  0  2
   2  2  0  0  3
   1  2  0  3  4
   4  1  4  3  4
round 3: marked 0 candies
rounds 2
trace matches the real function: yes
```

</details>

### Cost and edge cases {#lc723-cost}

One round costs time proportional to the number of cells. `mark_runs` tests about $rows \cdot cols$ windows in each direction and then counts the negative cells in one more pass, and `drop` reads and writes every cell once. The extra memory is a few integers. Each round crushes at least 3 candies, so a board of $rows \cdot cols$ cells allows at most $rows \cdot cols / 3$ rounds; for the 5 by 5 board that is $25 / 3$, so at most 8 rounds, although the example needs only 2. The worst case is therefore about $(rows \cdot cols)^2 / 3$ steps, and typical boards finish much sooner. The brute force has the same bound on rounds with an extra factor of $rows + cols$ in every round.

The edge cases all follow from the rules. A board with one candy, a board of empty cells and a 2 by 2 board of equal candies have no run, so they need 0 rounds. A row `1 1 1` or a column of three 1s vanishes in 1 round, and a column of 5 equal candies vanishes whole in 1 round, because a run longer than 3 is crushed completely. A 3 by 3 board of one kind also needs only 1 round, since all the runs belong to the same round. The row `1 1 0 1` has no run, because the empty cell is not a candy and breaks the line. An empty board does nothing.

> [!NOTE] Interview corner
> **What to say aloud.** "I work in rounds. In each round I first find everything to crush on the board as it is, and only then crush. I mark by flipping the sign and compare absolute values, so an L shape is handled correctly. Then I apply gravity column by column with a write pointer, and I stop when a round marks nothing. A round is $O(rows \cdot cols)$."
>
> **Usual follow-ups.** Count the candies crushed in total or the score. Crush only runs of exactly 3, which changes the test in `mark3`. Add diagonal runs with a third sweep whose step is `cols + 1`. Fill the empty cells at the top from a queue of new candies, which keeps the same fall loop. Explain why handling one run at a time would make the answer depend on the order.
>
> **Classic mistakes.** Writing 0 as soon as a run is found, which breaks the L shape. Crushing only runs of exactly 3, so a run of 4 stays. Moving a candy only one cell per round, so candies hang in the air. Starting the write pointer at the top instead of the bottom. Copying negative cells in `drop`, so the loop never ends. Reading past the edge by forgetting that a window needs `j + 2 < cols` or `i + 2 < rows`.

<Quiz id="q1" />

<Quiz id="q2" />

<Quiz id="q3" />

## Does the robot that repeats its instructions stay inside a circle {#lc1041}

Practise it on LeetCode: 1041. Robot Bounded In Circle.

A robot stands at the point $(0, 0)$ facing north. The string `s` is made of the letters `G` (go one step forward), `L` (turn left 90 degrees on the spot) and `R` (turn right 90 degrees). The robot carries out all of `s`, then all of `s` again, and so on for ever. We return 1 when it stays inside some circle around the start and 0 when it gets farther and farther away. A program must not simulate for ever.

For `s = GRG` the first pass goes one step north to $(0, 1)$, turns to face east, and goes one step east to $(1, 1)$. So after one pass the robot is at $(1, 1)$ facing east. The second pass ends at $(2, 0)$ facing south, the third at $(1, -1)$ facing west and the fourth at $(0, 0)$ facing north. After four passes the robot is back where it began, so it walks a square loop and stays bounded. The string `GGLLGG` also stays bounded, and `GG` escapes, because every pass takes it two more steps north.

### Brute force {#lc1041-brute}

We can repeat the instructions many times and record the farthest distance from the start. A robot that stays inside a circle is back at the start after at most 4 passes, so it is never farther than $4 \cdot len$ steps away, where $len$ is the length of `s`. A robot that escapes goes beyond that bound. The program in the box repeats the instructions 1000 times and compares the farthest distance with $4 \cdot len$. The cost is $1000 \cdot len$ steps, which is 3000 steps for `GRG`. The weakness is the number 1000: it is a guess, and the program offers no reason why 1000 passes are enough for every string.

<details><summary>Brute force program</summary>

```c title="robot_loop_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: really repeat the instructions 1000 times and
   watch how far from (0, 0) the robot ever gets. A robot that
   stays inside a circle never gets farther than 4 times the
   length of s (it is back at the start after at most 4 passes);
   one that escapes is more than 1000 steps away in the end. */
int robot_loop_brute(const char *s)
{
    static const int dx[4] = {0, 1, 0, -1};
    static const int dy[4] = {1, 0, -1, 0};
    int x = 0, y = 0, d = 0, i, pass, len = 0;
    int far = 0, dist;
    while (s[len] != '\0')
        len++;
    for (pass = 0; pass < 1000; pass++)
        for (i = 0; i < len; i++) {
            if (s[i] == 'G') {
                x += dx[d];
                y += dy[d];
            } else if (s[i] == 'R')
                d = (d + 1) % 4;
            else if (s[i] == 'L')
                d = (d + 3) % 4;
            dist = abs(x) + abs(y);
            if (dist > far)
                far = dist;
        }
    return far <= 4 * len;
}

int main(void)
{
    const char *tests[3] = {"GRG", "GGLLGG", "GG"};
    int t;
    for (t = 0; t < 3; t++)
        printf("%s: %s\n", tests[t],
               robot_loop_brute(tests[t]) ? "bounded" : "escapes");
    return 0;
}
```

```text output-of="robot_loop_brute.c"
GRG: bounded
GGLLGG: bounded
GG: escapes
```

</details>

### The key observation {#lc1041-idea}

Only the state after one pass matters. After one pass the robot has a position $p$ and a heading, and the whole future follows from them. Three cases cover everything.

1. The robot is back at $(0, 0)$. Then every pass starts from the start and it stays bounded, whatever its heading is.
2. The robot is not at the start and faces north again. Each pass then adds the same step $p$, so after $m$ passes it is $m$ times $p$ away from the start, which grows without limit. It escapes.
3. The robot faces another direction. Each pass adds the step $p$ turned by a fixed rotation. A right turn by 90 degrees sends $(x, y)$ to $(y, -x)$, and turning four times gives the vectors $(x, y)$, $(y, -x)$, $(-x, -y)$ and $(-y, x)$. Their sum is $(0, 0)$, as for the four sides of a square. If the heading changed by 90 or 270 degrees per pass, four passes use exactly these four vectors. If it changed by 180 degrees, the passes alternate between $p$ and its opposite, which also sums to zero over four passes. So the robot is back at the start, facing north, after 4 passes. It stays bounded.

The robot therefore stays in a circle exactly when it is at $(0, 0)$ after one pass or its heading is not north.

### The solution in C {#lc1041-code}

The program simulates one pass. The tables `dx` and `dy` list the steps for north, east, south and west, so the heading `d` is an index into them. A right turn is `d = (d + 1) % 4`. A left turn is written `(d + 3) % 4`, three right turns, which avoids a negative remainder in C. The last line is the whole decision. The full program with its `main` is in the box below.

```c id="lc1041-core"
int robot_loop(const char *s)
{
    static const int dx[4] = {0, 1, 0, -1};   /* north, east, south, west */
    static const int dy[4] = {1, 0, -1, 0};
    int x = 0, y = 0, d = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == 'G') {
            x += dx[d];
            y += dy[d];
        } else if (s[i] == 'R')
            d = (d + 1) % 4;
        else if (s[i] == 'L')
            d = (d + 3) % 4;
    }
    return (x == 0 && y == 0) || d != 0;
}
```

<details><summary>Full program</summary>

```c title="robot_loop.c"
#include <stdio.h>

/* s is made of 'G' (go 1 step forward), 'L' (turn left 90
   degrees) and 'R' (turn right 90 degrees). The robot starts
   at (0, 0) facing north and repeats s for ever.
   Returns 1 if it stays inside some circle, else 0. */
int robot_loop(const char *s)
{
    static const int dx[4] = {0, 1, 0, -1};   /* north, east, south, west */
    static const int dy[4] = {1, 0, -1, 0};
    int x = 0, y = 0, d = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == 'G') {
            x += dx[d];
            y += dy[d];
        } else if (s[i] == 'R')
            d = (d + 1) % 4;
        else if (s[i] == 'L')
            d = (d + 3) % 4;
    }
    return (x == 0 && y == 0) || d != 0;
}

int main(void)
{
    const char *tests[3] = {"GRG", "GGLLGG", "GG"};
    int t;
    for (t = 0; t < 3; t++)
        printf("%s: %s\n", tests[t],
               robot_loop(tests[t]) ? "bounded" : "escapes");
    return 0;
}
```

</details>

```text id="lc1041-out" output-of="robot_loop.c"
GRG: bounded
GGLLGG: bounded
GG: escapes
```

<SeeLink src="verify/see/robot_loop.c" output="lc1041-out" label="Step through this in See" />

### Trace on our example {#lc1041-trace}

The trace lists every instruction of the four passes for `GRG`. Pass 1 moves north to $(0, 1)$, turns east and moves to $(1, 1)$. Pass 2 starts facing east and moves to $(2, 1)$. It then turns south and moves to $(2, 0)$. Pass 3 moves to $(2, -1)$, turns west and ends at $(1, -1)$. Pass 4 moves to $(0, -1)$, turns north and ends at $(0, 0)$ facing north. The end-of-pass positions $(1, 1)$, $(2, 0)$, $(1, -1)$ and $(0, 0)$ are the vector $(1, 1)$ turned through four headings and added up. The function does only the first pass, sees the heading east, and answers bounded without walking the other three.

<details><summary>Trace of the run</summary>

```text id="lc1041-trace" output-of="robot_loop_trace.c"
pass 1, G: at (0,1) facing N
pass 1, R: at (0,1) facing E
pass 1, G: at (1,1) facing E
end of pass 1: (1,1) facing E
pass 2, G: at (2,1) facing E
pass 2, R: at (2,1) facing S
pass 2, G: at (2,0) facing S
end of pass 2: (2,0) facing S
pass 3, G: at (2,-1) facing S
pass 3, R: at (2,-1) facing W
pass 3, G: at (1,-1) facing W
end of pass 3: (1,-1) facing W
pass 4, G: at (0,-1) facing W
pass 4, R: at (0,-1) facing N
pass 4, G: at (0,0) facing N
end of pass 4: (0,0) facing N
trace matches the real function: yes
```

</details>

### Cost and edge cases {#lc1041-cost}

The function reads each letter once, so it takes $O(len)$ time and constant extra memory. The coordinates stay within $len$ in absolute value, so an int cannot overflow for any string that fits in memory. The brute force takes $1000 \cdot len$ steps and depends on a guessed constant.

Some edge cases follow from the rule. The empty string leaves the robot at the start, so it is bounded. A string with no `G`, such as `LR`, never moves it. The string `G` escapes, because it ends one step north and faces north. The string `GL` turns after every step and walks a small square, so it is bounded. The string `GLR` turns left and then right, so the turns cancel and the robot gains one step north per pass, which makes it escape.

> [!NOTE] Interview corner
> **What to say aloud.** "After one pass the robot has a position and a heading. If it is back at the origin, it is bounded. If it faces north away from the origin, every pass repeats the same displacement and it escapes. If it faces any other way, four passes turn the displacement through all four headings and add to zero, so it returns. So the answer is yes when the position is the origin or the heading is not north. That is a single pass in $O(len)$ time."
>
> **Usual follow-ups.** Why four passes are enough, with the sum of the four rotated vectors. How many passes it takes to return, which is 1, 2 or 4. What changes when the robot may also step back or turn 45 degrees. How to prove the brute force constant is large enough.
>
> **Classic mistakes.** Checking only the position after one pass and forgetting the heading. Requiring the heading to be north for a bounded robot. Using `(d - 1) % 4` for a left turn, which is negative in C when `d` is 0. Starting the heading at the wrong index, so the table no longer means north.

<Quiz id="q4" />

<Quiz id="q5" />

## Two ways to stop a simulation {#stopping}

Both problems ask when a repeated process ends, and both avoid running it blindly. In the candy problem the bound is a count: each round removes at least 3 candies, so the rounds are limited by the size of the board, and one round costs a sweep over the grid. A sign in the grid records the decision of the round while the old values remain readable. In the robot problem the process never ends, so we prove a fact about one pass instead. The state after a single pass, a position and a heading, decides the whole future, and four rotated copies of a vector add to zero.

A last exercise: for the string `GGLGGL`, find the position and heading after one pass and decide whether the robot is bounded, then check the answer by writing out four passes.
