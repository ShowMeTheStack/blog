---
title: "DP Grids, Round 2, 4: Collecting Cherries on a Round Trip"
slug: "dp-grids-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Pick the most cherries on a walk from the top-left to the bottom-right corner of a grid and back again. Moving two walkers together turns the round trip into one table with three indices."
tags: [data-structures, algorithms, interview-problems, dp-grids, c]
series: "Data Structures and Algorithms"
series_order: 343
teaches: [lc741-cherry-pickup]
mentions: [dp-on-trees]
prerequisites: [dynamic-programming-patterns, dp-grids-problems-3]
merged_from: []
---

The grid chapters so far gave every cell one question to answer. [Counting routes](/dp-grids-problems-1) asked how many routes end at a cell, [the cheapest route](/dp-grids-problems-2#lc64) asked for the smallest cost of arriving there, and [the largest square](/dp-grids-problems-3#lc221) asked for the biggest square of ones ending there. In each of them the state of the table was the cell itself, and the four questions of [the DP patterns chapter](/dynamic-programming-patterns#recognise) (what a cell means, how it follows from smaller cells, what is known at the start, in which order to fill) had short answers.

This chapter opens the second round of grid problems. The table is still filled from a small set of neighbours, but a cell is no longer enough to describe the situation, so the state grows. There is one problem, a round trip across a grid in which the cherries on the way are picked up.

## How to recognise this pattern {#recognise}

A problem is probably a grid DP when several of these signs appear together.

- The input is a grid, and the moves are small steps in fixed directions, such as right and down.
- Each cell has a value or a rule, and the answer is a count, a best total or a minimum over all routes.
- A route is built from one step at a time, and the best way to finish depends only on where you are now (and a little more, as below).

The second-round twist is that the cell alone does not say enough. Two travellers may be on the grid at the same time, and then the state is the pair of their positions. In other problems the state carries a number that the cell does not show.

A problem is not of this kind when the moves can go in every direction. Then a route can return to a cell it has left, the table has no order in which it can be filled, and the right tools are a breadth-first search or a shortest-path algorithm. It is also not of this kind when the order of the steps matters beyond the cell you stand on, which calls for backtracking.

## Most cherries on a round trip {#lc741}

Practise it on LeetCode: 741. Cherry Pickup.

A square grid has n rows and n columns. Each cell holds 0 (empty), 1 (a tree with one cherry) or -1 (a wall that cannot be entered). You start in the top-left cell, walk to the bottom-right cell moving only right or down, and then walk back to the top-left cell moving only left or up. Walls are avoided on both walks. Whenever you stand on a cherry you pick it, and the cell becomes empty. The task is to return the largest number of cherries that can be picked on the whole round trip. If there is no way across, the answer is 0. The start and end cells are never walls in the problem, and the function below also returns 0 if they are.

Our example has n equal to 4.

```text
0 1 -1 0
0 1 0 -1
1 1 0 1
1 1 1 0
```

The grid holds 8 cherries, and the answer is 8: a round trip exists that picks every one of them. It is not found by the obvious plan, which is worth seeing before the solution.

The best single walk across picks 5 cherries, for example along (0, 0), (0, 1), (1, 1), (2, 1), (3, 1), (3, 2), (3, 3). That walk empties five cells. The three cherries left are at (2, 0), (3, 0) and (2, 3), and no walk back can collect more than 2 of them, so the plan gives 5 + 2 = 7. The best plan walks across along the left column and the bottom row, which picks 4 cherries, and walks back along a different route that picks the other 4. The two routes meet only at the start and at the end.

### Brute force {#lc741-brute}

The brute force follows the problem statement. It tries every way across, picks the cherries on it, and then looks for the best way back on the grid that is left. A way back read from the end to the start is again a right and down walk across, so the best way back is the best way across of the emptied grid. That is a small table in itself and costs about n squared steps.

On our example 14 ways across avoid the walls (an open 4 by 4 grid has 20, which is the number of ways to choose which 3 of the 6 steps go down). The program tries all 14 and finds 8.

The number of ways across grows quickly. An open grid with n rows and n columns has $\binom{2n-2}{n-1}$ ways across: 20 for n = 4, 48620 for n = 10, and about $2.5 \times 10^{28}$ for n = 50, each followed by a table of 2500 cells. No computer finishes that. The waste is the same as in the earlier grid chapters: the search rediscovers the same partial situations over and over, and it also ties the second walk to a fixed first walk, which the greedy example above shows to be a poor choice.

<details><summary>Brute force program</summary>

```c title="cherry_trip_brute.c"
#include <stdio.h>

#define N 50            /* the grid is at most N by N */

/* Brute force with no two-person idea. Try EVERY way across
   (right or down, never onto a -1). For each one pick its
   cherries, then find the best way back on what is left: the
   way back, read backwards, is again a right/down way across,
   so it is the best way across of the emptied grid. */
static int paths;               /* complete ways across tried */
static int top;                 /* the way being built */
static int pr[2 * N], pc[2 * N];
static int champion;            /* best total so far */

/* most cherries on one right/down way across h, -1 if none */
static int best_across(int h[][N], int n)
{
    static int d[N][N];
    int r, c, up, left;
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++) {
            if (h[r][c] == -1) {
                d[r][c] = -1;
            } else if (r == 0 && c == 0) {
                d[r][c] = h[r][c];
            } else {
                up = r > 0 ? d[r - 1][c] : -1;
                left = c > 0 ? d[r][c - 1] : -1;
                d[r][c] = up > left ? up : left;
                if (d[r][c] >= 0)
                    d[r][c] += h[r][c];
            }
        }
    return d[n - 1][n - 1];
}

/* the way across is complete: pick it, then the best way back */
static void finish(int g[][N], int n)
{
    int h[N][N], r, c, i, got = 0, back;
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++)
            h[r][c] = g[r][c];
    for (i = 0; i < top; i++) {
        got += h[pr[i]][pc[i]];
        h[pr[i]][pc[i]] = 0;
    }
    back = best_across(h, n);
    paths++;
    if (got + back > champion)
        champion = got + back;
}

static void walk(int g[][N], int n, int r, int c)
{
    if (g[r][c] == -1)
        return;
    pr[top] = r;
    pc[top] = c;
    top++;
    if (r == n - 1 && c == n - 1) {
        finish(g, n);
    } else {
        if (r + 1 < n)
            walk(g, n, r + 1, c);
        if (c + 1 < n)
            walk(g, n, r, c + 1);
    }
    top--;
}

int cherry_trip_brute(int g[][N], int n)
{
    paths = 0;
    top = 0;
    champion = 0;
    if (g[0][0] != -1)
        walk(g, n, 0, 0);
    return champion;
}

int main(void)
{
    static int g[N][N] = {
        {0, 1, -1, 0},
        {0, 1, 0, -1},
        {1, 1, 0, 1},
        {1, 1, 1, 0}};
    int v = cherry_trip_brute(g, 4);
    printf("most cherries: %d, %d ways across tried\n", v, paths);
    return 0;
}
```

```text output-of="cherry_trip_brute.c"
most cherries: 8, 14 ways across tried
```

</details>

<Quiz id="q1" />

### The key observation {#lc741-idea}

The first step is a change of view. The way back, read from the end to the start, is a right and down walk across the grid. So the round trip is two people who both walk from the top-left to the bottom-right cell, each moving right or down. A cherry is picked once, even if both people pass over the cell.

The second step is to move the two people together, one step each, instead of planning one after the other. Planning one after the other is the greedy plan that gave 7. After t steps both people stand on the diagonal where row plus column equals t. Person 1 is in row a, and therefore in column t - a. Person 2 is in row b, and therefore in column t - b. The step number and the two rows describe the whole situation, so the state is (t, a, b). Each diagonal has at most n cells, which gives at most n times n pairs (a, b) for each t.

Let cur[a][b] be the most cherries that the two people can have picked together when they stand at those cells after t steps. Each person arrived either from the left, which keeps the same row, or from above, which is one row lower. So the previous state was one of four pairs: (a, b), (a - 1, b), (a, b - 1) or (a - 1, b - 1). The new value is the best of those four plus the cherries on the cells they stand on now. When both people are on the same cell (a equals b) its cherry counts once. When they stand on different cells of the diagonal, both cherries count.

A state that cannot be reached, because a wall or the edge of the grid is in the way, is marked NONE, which is -1. Cherry counts are never negative, so -1 cannot be confused with a real value. The answer is the state where both people stand on the bottom-right cell after the last step, or 0 if that state is NONE.

<Quiz id="q2" />

### The solution in C {#lc741-code}

The function keeps two tables of n by n entries. Table `cur` holds the values for step t - 1 and table `nxt` receives those for step t. The first block of code sets everything to NONE and places the two people on the start cell, where they have picked its cherry (0 in our example).

```c id="lc741-core"
/* g[r][c] is 0 (empty), 1 (cherry) or -1 (blocked); g[0][0] and
   g[n-1][n-1] are not blocked. Walk from (0,0) to (n-1,n-1) going
   right or down, then back going left or up, picking every cherry
   you stand on (it becomes 0). Return the most cherries, 0 when
   there is no way across. The way back is the way across reversed,
   so we walk TWO people across together: after t steps person 1 is
   in row a (column t - a) and person 2 in row b (column t - b).
   cur[a][b] = most cherries picked by both when they stand there. */
int cherry_trip(int g[][N], int n)
{
    static int cur[N][N], nxt[N][N];
    int t, a, b, pa, pb, best, gain, v;
    for (a = 0; a < n; a++)
        for (b = 0; b < n; b++)
            cur[a][b] = NONE;
    if (g[0][0] == -1)
        return 0;
    cur[0][0] = g[0][0];
```

The next block is the loop over the steps. For each step it clears `nxt` and then visits every pair (a, b). A pair is skipped when a person would stand outside the grid (the column t - a or t - b is out of range) or on a wall. For the others the loop looks at the four predecessors and keeps the best value in `best`. The test `pa >= 0 && pb >= 0` removes predecessors in row -1, and an unreachable predecessor holds NONE, so it never beats a real value.

```c id="lc741-core2"
    for (t = 1; t <= 2 * (n - 1); t++) {
        for (a = 0; a < n; a++)
            for (b = 0; b < n; b++)
                nxt[a][b] = NONE;
        for (a = 0; a < n; a++) {
            for (b = 0; b < n; b++) {
                if (t - a < 0 || t - a >= n ||
                    t - b < 0 || t - b >= n)
                    continue;       /* off the grid */
                if (g[a][t - a] == -1 ||
                    g[b][t - b] == -1)
                    continue;       /* blocked */
                best = NONE;
                for (pa = a - 1; pa <= a; pa++)
                    for (pb = b - 1; pb <= b; pb++)
                        if (pa >= 0 && pb >= 0 &&
                            cur[pa][pb] > best)
                            best = cur[pa][pb];
                if (best == NONE)
                    continue;   /* cannot get here */
```

The last block adds the cherries. The first person stands on g[a][t - a]. The second person adds g[b][t - b] only when a differs from b, because the same cell is picked once. After the pairs of one step are done, `nxt` is copied into `cur`. Writing straight into `cur` would be wrong, since the same loop still reads the old values of `cur`. The function returns 0 when the final state is NONE.

```c id="lc741-core3"
                gain = g[a][t - a];
                if (a != b)     /* a shared cell */
                    gain += g[b][t - b];
                nxt[a][b] = best + gain;
            }
        }
        for (a = 0; a < n; a++)
            for (b = 0; b < n; b++)
                cur[a][b] = nxt[a][b];
    }
    v = cur[n - 1][n - 1];
    return v == NONE ? 0 : v;
}
```

<details><summary>Full program</summary>

```c title="cherry_trip.c"
#include <stdio.h>

#define N 50            /* the grid is at most N by N */
#define NONE (-1)       /* no way to stand here at this step */

/* g[r][c] is 0 (empty), 1 (cherry) or -1 (blocked); g[0][0] and
   g[n-1][n-1] are not blocked. Walk from (0,0) to (n-1,n-1) going
   right or down, then back going left or up, picking every cherry
   you stand on (it becomes 0). Return the most cherries, 0 when
   there is no way across. The way back is the way across reversed,
   so we walk TWO people across together: after t steps person 1 is
   in row a (column t - a) and person 2 in row b (column t - b).
   cur[a][b] = most cherries picked by both when they stand there. */
int cherry_trip(int g[][N], int n)
{
    static int cur[N][N], nxt[N][N];
    int t, a, b, pa, pb, best, gain, v;
    for (a = 0; a < n; a++)
        for (b = 0; b < n; b++)
            cur[a][b] = NONE;
    if (g[0][0] == -1)
        return 0;
    cur[0][0] = g[0][0];
    for (t = 1; t <= 2 * (n - 1); t++) {
        for (a = 0; a < n; a++)
            for (b = 0; b < n; b++)
                nxt[a][b] = NONE;
        for (a = 0; a < n; a++) {
            for (b = 0; b < n; b++) {
                if (t - a < 0 || t - a >= n ||
                    t - b < 0 || t - b >= n)
                    continue;       /* off the grid */
                if (g[a][t - a] == -1 ||
                    g[b][t - b] == -1)
                    continue;       /* blocked */
                best = NONE;
                for (pa = a - 1; pa <= a; pa++)
                    for (pb = b - 1; pb <= b; pb++)
                        if (pa >= 0 && pb >= 0 &&
                            cur[pa][pb] > best)
                            best = cur[pa][pb];
                if (best == NONE)
                    continue;   /* cannot get here */
                gain = g[a][t - a];
                if (a != b)     /* a shared cell */
                    gain += g[b][t - b];
                nxt[a][b] = best + gain;
            }
        }
        for (a = 0; a < n; a++)
            for (b = 0; b < n; b++)
                cur[a][b] = nxt[a][b];
    }
    v = cur[n - 1][n - 1];
    return v == NONE ? 0 : v;
}

int main(void)
{
    static int g[N][N] = {
        {0, 1, -1, 0},
        {0, 1, 0, -1},
        {1, 1, 0, 1},
        {1, 1, 1, 0}};
    printf("most cherries on the round trip: %d\n",
           cherry_trip(g, 4));
    return 0;
}
```

</details>

```text id="lc741-out" output-of="cherry_trip.c"
most cherries on the round trip: 8
```

<SeeLink src="verify/see/cherry_trip.c" output="lc741-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc741-trace}

The program prints one line for every reachable state. A line names the pair (a, b), the two cells the people stand on, the earlier states it came from with their values, and the new value. The full listing is in the box below, and the steps are described here.

At t = 0 both people are on the start cell, which is empty, so the value is 0. At t = 1 the diagonal holds the cells (0, 1) and (1, 0). The cell (0, 1) has a cherry and (1, 0) is empty. If both people stand on (0, 1), the pair (0, 0) gets 1. If they stand on different cells, the pairs (0, 1) and (1, 0) get 1 as well, because one of the two stands on the cherry. The pair (1, 1) has both people on the empty cell (1, 0) and gets 0.

At t = 2 the pair (1, 1) is the shared-cell case. Both people stand on the cell (1, 1), which has a cherry. The best predecessor holds 1, the gain is 1 and not 2, and the value is 2. For the pair (1, 2) the people stand on (1, 1) and (2, 0), two different cells with a cherry each. The best predecessor holds 1 and the gain is 2, so the value is 3.

The numbers of reachable states for t from 0 to 6 are 1, 4, 4, 9, 4, 4 and 1. The nine at t = 3 come from three rows for each person. The fourth row would be the cell (0, 3), which no walk reaches, because the wall at (0, 2) blocks the only way into it. At t = 4 the rows 0 and 1 are missing, because the cells (0, 4) and (1, 3) do not exist or are walls, and only rows 2 and 3 remain.

The pair (2, 3) at t = 5 shows the four predecessors at work. The people stand on (2, 3) and (3, 2), and each cell holds a cherry. Of the four earlier states (1, 2), (1, 3), (2, 2) and (2, 3), the first two are unreachable and the others hold 4 and 6. The best is 6, the gain is 2, and the value is 8.

At t = 6 only the pair (3, 3) remains. It looks at the states (2, 2), (2, 3), (3, 2) and (3, 3) of the previous step, which hold 5, 8, 8 and 7. The best is 8 and the gain is 0, because the end cell is empty. The answer cur[3][3] is 8, as the program printed.

<details><summary>Trace of the run</summary>

```text id="lc741-trace" output-of="cherry_trip_trace.c"
t = 0: (0,0) = 0
t = 1
  (0,0) cells (0,1) and (0,1), from (0,0)=0: best 0 + gain 1 = 1
  (0,1) cells (0,1) and (1,0), from (0,0)=0: best 0 + gain 1 = 1
  (1,0) cells (1,0) and (0,1), from (0,0)=0: best 0 + gain 1 = 1
  (1,1) cells (1,0) and (1,0), from (0,0)=0: best 0 + gain 0 = 0
t = 2
  (1,1) cells (1,1) and (1,1), from (0,0)=1, (0,1)=1, (1,0)=1, (1,1)=0: best 1 + gain 1 = 2
  (1,2) cells (1,1) and (2,0), from (0,1)=1, (1,1)=0: best 1 + gain 2 = 3
  (2,1) cells (2,0) and (1,1), from (1,0)=1, (1,1)=0: best 1 + gain 2 = 3
  (2,2) cells (2,0) and (2,0), from (1,1)=0: best 0 + gain 1 = 1
t = 3
  (1,1) cells (1,2) and (1,2), from (1,1)=2: best 2 + gain 0 = 2
  (1,2) cells (1,2) and (2,1), from (1,1)=2, (1,2)=3: best 3 + gain 1 = 4
  (1,3) cells (1,2) and (3,0), from (1,2)=3: best 3 + gain 1 = 4
  (2,1) cells (2,1) and (1,2), from (1,1)=2, (2,1)=3: best 3 + gain 1 = 4
  (2,2) cells (2,1) and (2,1), from (1,1)=2, (1,2)=3, (2,1)=3, (2,2)=1: best 3 + gain 1 = 4
  (2,3) cells (2,1) and (3,0), from (1,2)=3, (2,2)=1: best 3 + gain 2 = 5
  (3,1) cells (3,0) and (1,2), from (2,1)=3: best 3 + gain 1 = 4
  (3,2) cells (3,0) and (2,1), from (2,1)=3, (2,2)=1: best 3 + gain 2 = 5
  (3,3) cells (3,0) and (3,0), from (2,2)=1: best 1 + gain 1 = 2
t = 4
  (2,2) cells (2,2) and (2,2), from (1,1)=2, (1,2)=4, (2,1)=4, (2,2)=4: best 4 + gain 0 = 4
  (2,3) cells (2,2) and (3,1), from (1,2)=4, (1,3)=4, (2,2)=4, (2,3)=5: best 5 + gain 1 = 6
  (3,2) cells (3,1) and (2,2), from (2,1)=4, (2,2)=4, (3,1)=4, (3,2)=5: best 5 + gain 1 = 6
  (3,3) cells (3,1) and (3,1), from (2,2)=4, (2,3)=5, (3,2)=5, (3,3)=2: best 5 + gain 1 = 6
t = 5
  (2,2) cells (2,3) and (2,3), from (2,2)=4: best 4 + gain 1 = 5
  (2,3) cells (2,3) and (3,2), from (2,2)=4, (2,3)=6: best 6 + gain 2 = 8
  (3,2) cells (3,2) and (2,3), from (2,2)=4, (3,2)=6: best 6 + gain 2 = 8
  (3,3) cells (3,2) and (3,2), from (2,2)=4, (2,3)=6, (3,2)=6, (3,3)=6: best 6 + gain 1 = 7
t = 6
  (3,3) cells (3,3) and (3,3), from (2,2)=5, (2,3)=8, (3,2)=8, (3,3)=7: best 8 + gain 0 = 8
answer cur[3][3] = 8
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc741-cost}

The loop over t runs 2n - 2 times, because each person needs n - 1 steps down and n - 1 steps right. Inside it, the program visits n times n pairs (a, b) and does a fixed amount of work for each one, which is four predecessors and one addition. The time is therefore $O(n \cdot n^2) = O(n^3)$. For n = 50 that is 98 steps, 2500 pairs per step and 4 predecessors, which is about a million operations. The brute force needed about $2.5 \times 10^{28}$ ways across.

Only two layers of n by n numbers are alive at any time, so the space is $O(n^2)$, which is 5000 integers for n = 50. A table over all steps would need $O(n^3)$ entries, which is also fine at this size, but the rolling pair is smaller and enough for the answer.

Edge cases:

- A grid with one cell gives 0 for [0] and 1 for [1]. The start is also the end, and its cherry is picked once.
- If walls block every way across, the end state stays NONE and the function returns 0. The function also returns 0 when the end cell itself is a wall.
- A grid without cherries gives 0.
- A full 3 by 3 grid of cherries gives 8 and not 9. Every way across has 5 cells and the two ways share at least the start and the end, so at most 5 + 5 - 2 = 8 different cells can be picked.
- Two walls on the two routes of a 2 by 2 grid give 0, because no way across remains.

> [!NOTE] Interview corner
> **Say aloud.** "Picking the best way across first and then the best way back fails, because the first walk can take cherries the second needs. The way back, read backwards, is a way across, so I move two walkers together from the top-left corner. After t steps both are on the diagonal where row plus column is t, so the state is (t, row of person 1, row of person 2). Each state looks at four predecessors, and a cherry on a shared cell counts once. That is $O(n^3)$ time, and two layers give $O(n^2)$ space."
>
> **Follow-ups.**
> - Print the two routes. Store a parent for every state (t, a, b), which costs $O(n^3)$ memory, and walk back from the end.
> - Three walkers instead of two. A layer then has $n^3$ states, so the time becomes $O(n^4)$.
> - A rectangular grid with m rows and n columns. The steps run to m + n - 2 and the row index is bounded by m.
> - Moves in all four directions. This is no longer a table that can be filled in order, because routes can run in cycles.
> - Halve the work. Swapping the two people gives the same total, so only the pairs with a at most b are needed.
>
> **Classic mistakes.**
> - Counting a shared cherry twice.
> - Taking the best way across greedily and then the best way back.
> - Writing into the table that is being read, instead of a second table.
> - Looking at the column t - a without checking that it lies between 0 and n - 1.
> - Adding -1 for a wall, or returning -1 when the end is unreachable.
> - Using only two predecessors, when the two people move independently and four combinations are possible.

<Quiz id="q5" />

## What to remember {#lc741-summary}

The round trip is two walks across the grid, because the way back read backwards is a right and down walk. Planning the walks one after the other fails on our example (7 against 8), so the two people move together. After t steps both stand on the diagonal where row plus column is t, and the state (t, a, b) holds the most cherries picked so far. Each state is the best of four predecessors plus the cherries on the cells it stands on, counted once when the cells are the same. The time is $O(n^3)$ and the space $O(n^2)$ with two layers, against about $2.5 \times 10^{28}$ ways across for the brute force at n = 50.
