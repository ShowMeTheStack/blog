---
title: "Shortest Steps by BFS, Round 2, 9: Best Building Spot by Total Distance"
slug: "shortest-steps-by-bfs-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the empty plot of a town grid with the smallest total walking distance to every building, using one breadth-first search per building and a shared table of sums."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 299
teaches: [lc317-shortest-distance-from-all-buildings]
mentions: [bfs-unweighted-shortest-paths]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-8]
merged_from: []
---

A breadth-first search from one cell visits the cells of a grid in layers: first the neighbours at distance 1, then those at distance 2, and so on, and it gives every reachable cell its fewest number of steps in one sweep. The [chapter on graph traversal](/graph-traversal#bfs) explains why a queue produces this order, and its section on [grids as graphs](/graph-traversal#grids) shows how the four neighbours of a cell play the role of edges. The [previous chapter](/shortest-steps-by-bfs-problems-8) searched over pairs of a cell and a number of walls still allowed.

Every problem in this pattern so far used one wave: one starting cell, or many starting cells released at the same moment. This last chapter of the pattern has several starting points whose waves must stay apart, because the answer adds up their distances instead of taking the smallest one. The single problem is to find the best empty plot for a new house in a town with several buildings.

## Best empty plot by total walking distance {#lc317}

Practise it on LeetCode: 317. Shortest Distance from All Buildings.

A town map is a grid. A cell holding 0 is an empty plot, 1 is a building and 2 is a blocked cell, such as a lake. A person walks one cell at a time, up, down, left or right, and only over empty plots. A building is entered only as the last step of a walk, so one building cannot be used as a shortcut to another. We want the empty plot whose **total walking distance** to all the buildings is the smallest, and the function returns that total. If no empty plot can reach every building, it returns -1.

Our example has 4 rows and 5 columns, with 3 buildings (B), 3 blocked cells (#) and 14 empty plots:

```text
B . . . B
. . # . .
. # . . #
. . . B .
```

The buildings stand at (0,0), (0,4) and (3,3), written as (row, column). The plot at (0,3) is 3 steps from the first building, 1 step from the second and 3 steps from the third, a total of 7. No other plot does better, so the answer is 7. The plot at (3,4) is a trap: its only neighbours are a blocked cell and a building, so nobody can walk to it, and it can never be chosen.

### Brute force {#lc317-brute}

The direct method treats every empty plot as a candidate. For each candidate it runs a fresh BFS over the empty land until it has found every building, adds up the distances, and keeps the smallest total. If the grid has $R$ rows and $C$ columns, $E$ empty plots and $B$ buildings, there are $E \times B$ searches if each one looks for a single building, and each search may visit all $R \times C$ cells. On our example that is 14 plots times 3 buildings, 42 searches over at most 20 cells each, which is trivial. On a 50 by 50 map with about 1500 empty plots and 1000 buildings it is 3,750,000,000 cell visits, far too many.

<details><summary>Brute force program</summary>

```c title="best_plot_brute.c"
/* Brute force for the best empty plot: for every
   empty cell and every building, a fresh BFS from
   the cell over empty land until it steps onto
   that building.
   Sum the distances, keep the minimum. Cost: empty
   cells x buildings x one BFS over the grid. */
#include <stdio.h>

#define MAXR 50
#define MAXC 50

static int bd[MAXR][MAXC];
static int bqr[MAXR * MAXC], bqc[MAXR * MAXC];
static const int bdr[4] = {-1, 1, 0, 0};
static const int bdc[4] = {0, 0, -1, 1};

/* steps from empty (sr, sc) to building (tr, tc) */
static int walk_to(int g[][MAXC], int rows, int cols,
                   int sr, int sc, int tr, int tc)
{
    int head = 0, tail = 0, r, c, i;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            bd[r][c] = -1;
    bd[sr][sc] = 0;
    bqr[tail] = sr; bqc[tail] = sc; tail++;
    while (head < tail) {
        r = bqr[head]; c = bqc[head]; head++;
        for (i = 0; i < 4; i++) {
            int nr = r + bdr[i], nc = c + bdc[i];
            if (nr < 0 || nr >= rows) continue;
            if (nc < 0 || nc >= cols) continue;
            if (bd[nr][nc] != -1) continue;
            if (nr == tr && nc == tc)
                return bd[r][c] + 1;
            if (g[nr][nc] != 0) continue;
            bd[nr][nc] = bd[r][c] + 1;
            bqr[tail] = nr; bqc[tail] = nc; tail++;
        }
    }
    return -1;
}

/* walks from empty (r, c) to each building, -1 */
static int total_for(int g[][MAXC], int rows,
                     int cols, int r, int c)
{
    int br, bc, s, total = 0;
    for (br = 0; br < rows; br++)
        for (bc = 0; bc < cols; bc++) {
            if (g[br][bc] != 1)
                continue;
            s = walk_to(g, rows, cols, r, c, br, bc);
            if (s < 0)
                return -1;
            total += s;
        }
    return total;
}

int best_plot_brute(int g[][MAXC],
                    int rows, int cols)
{
    int r, c, t, best = -1;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            if (g[r][c] != 0)
                continue;
            t = total_for(g, rows, cols, r, c);
            if (t >= 0 && (best < 0 || t < best))
                best = t;
        }
    return best;
}

int main(void)
{
    int g[4][MAXC] = {{1, 0, 0, 0, 1},
                      {0, 0, 2, 0, 0},
                      {0, 2, 0, 0, 2},
                      {0, 0, 0, 1, 0}};
    printf("smallest total distance: %d\n",
           best_plot_brute(g, 4, 5));
    return 0;
}
```

```text output-of="best_plot_brute.c"
smallest total distance: 7
```

</details>

### The key observation {#lc317-idea}

Reverse the direction of the search. Walking from a plot to a building takes as many steps as walking from the building to the plot, so a BFS started at a **building** gives that building's distance to every plot in a single sweep of the grid. After one BFS per building, each plot has received one distance from each building that can reach it. Two tables are enough to hold what we need:

- `dist[r][c]` is the sum of the distances received so far by the plot at row `r`, column `c`.
- `reach[r][c]` is the number of buildings whose BFS has reached that plot.

When all buildings have spread their waves, a plot is a valid candidate exactly when `reach` equals the number of buildings. The answer is the smallest `dist` among the valid candidates. The cost is $B$ searches of $R \times C$ cells each, independent of how many empty plots there are.

An interviewer also likes to hear a second idea, a speed-up. The BFS of the building numbered `k`, counting from 0, may step only on plots whose `reach` is exactly `k`, that is, plots that every earlier building reached. This is safe because every plot on a road to a good plot is itself a good plot: if a plot can be reached from all buildings, so can each plot on the road that leads to it. A plot that some earlier building missed can never be the answer, so later searches do not waste time on it, and nothing worth finding lies behind it. A tempting shortcut is to start one BFS from all buildings at the same time, as the earlier multi-source problems in this pattern did. That wave gives each plot the distance to its nearest building. Our question asks for the sum over all buildings, so the waves cannot be merged: a plot's distance to building 1 and its distance to building 2 are two separate numbers that must both be added. One search per building keeps them apart.

To see the reach rule at work on our example, look at the plot (3,4). Its neighbours are the blocked cell above and the building on its left, so the first two searches never reach it, and its `reach` stays 0. When the third search, whose `k` is 2, looks at that plot from the building next to it, `reach` is 0 while `k` is 2, so the plot is skipped. This particular plot has no road at all, but the same test also cuts off whole pockets of the map that an earlier building could not enter.

The rule changes only the speed. The correctness comes from the final check that `reach` equals the number of buildings.

<Quiz id="q1" />

### The solution in C {#lc317-code}

The program keeps the tables `dist` and `reach`, a table `d` of distances for the BFS that is running now (-1 means not seen yet), and a queue stored in two arrays, one for rows and one for columns. The arrays `dr` and `dc` list the four directions. The function `spread` runs one BFS from one building:

```c id="lc317-spread"
/* BFS number k (from 0) from building (sr, sc) */
static void spread(int g[][MAXC], int rows, int cols,
                   int sr, int sc, int k)
{
    int head = 0, tail = 0, r, c, i;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            d[r][c] = -1;
    d[sr][sc] = 0;
    qr[tail] = sr; qc[tail] = sc; tail++;
```

The main loop takes one cell at a time from the queue:

```c id="lc317-spread2"
    while (head < tail) {
        r = qr[head]; c = qc[head]; head++;
        for (i = 0; i < 4; i++) {
            int nr = r + dr[i], nc = c + dc[i];
            if (nr < 0 || nr >= rows) continue;
            if (nc < 0 || nc >= cols) continue;
            if (g[nr][nc] != 0) continue;
            if (d[nr][nc] != -1) continue;
            if (reach[nr][nc] != k) continue;
            d[nr][nc] = d[r][c] + 1;
            dist[nr][nc] += d[nr][nc];
            reach[nr][nc]++;
            qr[tail] = nr; qc[tail] = nc; tail++;
        }
    }
}
```

The first loop clears `d` for the new search, because every building needs fresh distances. The building goes into the queue with distance 0. In the main loop, each cell taken from the queue looks at its four neighbours, and five tests can reject a neighbour: it lies outside the grid (two tests, rows and columns), it is not empty land (a building or a blocked cell), it was already seen in this search, or an earlier building missed it (`reach` is not `k`). A neighbour that passes gets its distance, adds that distance to its running sum, counts one more building in `reach` and joins the queue. A cell is marked when it enters the queue, not when it leaves, so no cell is queued twice.

The caller starts one `spread` for every building and then scans for the answer:

```c id="lc317-core"
/* smallest total distance, -1 if no cell works */
int best_plot(int g[][MAXC], int rows, int cols)
{
    int r, c, nb = 0, best = -1;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = 0;
            reach[r][c] = 0;
        }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 1)
                spread(g, rows, cols, r, c, nb++);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 0 && reach[r][c] == nb)
                if (best < 0 || dist[r][c] < best)
                    best = dist[r][c];
    return best;
}
```

The function `best_plot` first zeroes both tables. It then calls `spread` once per building, passing `nb++` so that the first building gets `k` equal to 0, the second 1 and so on. The last loop looks only at empty plots with `reach` equal to `nb` and keeps the smallest `dist`. The program below this text contains the whole file, and running it on our example prints:

<details><summary>Full program</summary>

```c title="best_plot.c"
/* Best empty plot: the empty cell whose total
   walking distance from every building is the
   smallest. 0 = empty land, 1 = building,
   2 = blocked. Walks go up, down, left, right
   over empty land only. One BFS
   per building adds its distances into dist[][]; a
   cell that an earlier building could not reach is
   skipped by every later BFS. */
#include <stdio.h>

#define MAXR 50
#define MAXC 50

static int dist[MAXR][MAXC];   /* sum so far */
static int reach[MAXR][MAXC];  /* buildings here */
static int d[MAXR][MAXC];      /* this BFS only */
static int qr[MAXR * MAXC], qc[MAXR * MAXC];
static const int dr[4] = {-1, 1, 0, 0};
static const int dc[4] = {0, 0, -1, 1};

/* BFS number k (from 0) from building (sr, sc) */
static void spread(int g[][MAXC], int rows, int cols,
                   int sr, int sc, int k)
{
    int head = 0, tail = 0, r, c, i;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            d[r][c] = -1;
    d[sr][sc] = 0;
    qr[tail] = sr; qc[tail] = sc; tail++;
    while (head < tail) {
        r = qr[head]; c = qc[head]; head++;
        for (i = 0; i < 4; i++) {
            int nr = r + dr[i], nc = c + dc[i];
            if (nr < 0 || nr >= rows) continue;
            if (nc < 0 || nc >= cols) continue;
            if (g[nr][nc] != 0) continue;
            if (d[nr][nc] != -1) continue;
            if (reach[nr][nc] != k) continue;
            d[nr][nc] = d[r][c] + 1;
            dist[nr][nc] += d[nr][nc];
            reach[nr][nc]++;
            qr[tail] = nr; qc[tail] = nc; tail++;
        }
    }
}

/* smallest total distance, -1 if no cell works */
int best_plot(int g[][MAXC], int rows, int cols)
{
    int r, c, nb = 0, best = -1;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            dist[r][c] = 0;
            reach[r][c] = 0;
        }
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 1)
                spread(g, rows, cols, r, c, nb++);
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (g[r][c] == 0 && reach[r][c] == nb)
                if (best < 0 || dist[r][c] < best)
                    best = dist[r][c];
    return best;
}

int main(void)
{
    int g[4][MAXC] = {{1, 0, 0, 0, 1},
                      {0, 0, 2, 0, 0},
                      {0, 2, 0, 0, 2},
                      {0, 0, 0, 1, 0}};
    printf("smallest total distance: %d\n",
           best_plot(g, 4, 5));
    return 0;
}
```

</details>

```text id="lc317-out" output-of="best_plot.c"
smallest total distance: 7
```

<SeeLink src="verify/see/best_plot.c" output="lc317-out" label="Step through this in See" />

### Trace on our example {#lc317-trace}

The trace in the box below lists every discovery. We follow the three searches in the order of the buildings in the grid, which is row by row.

**Building 1 at (0,0).** The first layer holds (1,0) and (0,1), both at distance 1. The wave then moves down the left column and along the top row, and the layers grow: 2 cells at distance 1, 3 at distance 2, 2 at distance 3, 2 at distance 4, 3 at distance 5 and a single cell, (2,2), at distance 6. The search reaches 13 plots. The fourteenth plot, (3,4), is never reached. After this search the plot at (0,3) has `dist` 3 and `reach` 1.

**Building 2 at (0,4).** Its first layer is (1,4) and (0,3). The plot (0,3) is now 1 step away, so its `dist` becomes 3 + 1 = 4. The wave is longer here because it has to go around the blocked cells, and the farthest plot, (3,0), is 7 steps away. Again 13 plots are reached.

**Building 3 at (3,3).** The first neighbour tested is above it, (2,3), then the one on its left, (3,2). The plot (3,4) on its right has `reach` 0, while this is search number 2, so the rule `reach[nr][nc] != k` rejects it and the trace prints a skip line. The plot (0,3) is reached at distance 3, which makes its final sum 4 + 3 = 7.

**The final scan** visits the plots row by row. The first plot with `reach` 3 is (0,1) with sum 9, then (0,2) improves the best to 8, and (0,3) improves it to 7. No later plot beats 7, and the function returns 7. The plots on the left edge, such as (3,0), total 13, the largest, because that corner is far from both the buildings in the upper right and the one at the bottom.

<details><summary>Trace of the run</summary>

<details><summary>Trace of the run</summary>

```text id="lc317-trace" output-of="best_plot_trace.c"
grid 4 x 5
building 1 at (0,0): queue [(0,0)]
  (1,0) <- (0,0): d 1, dist 1, reach 1
  (0,1) <- (0,0): d 1, dist 1, reach 1
  layer 1: (1,0) (0,1) 
  (2,0) <- (1,0): d 2, dist 2, reach 1
  (1,1) <- (1,0): d 2, dist 2, reach 1
  (0,2) <- (0,1): d 2, dist 2, reach 1
  layer 2: (2,0) (1,1) (0,2) 
  (3,0) <- (2,0): d 3, dist 3, reach 1
  (0,3) <- (0,2): d 3, dist 3, reach 1
  layer 3: (3,0) (0,3) 
  (3,1) <- (3,0): d 4, dist 4, reach 1
  (1,3) <- (0,3): d 4, dist 4, reach 1
  layer 4: (3,1) (1,3) 
  (3,2) <- (3,1): d 5, dist 5, reach 1
  (2,3) <- (1,3): d 5, dist 5, reach 1
  (1,4) <- (1,3): d 5, dist 5, reach 1
  layer 5: (3,2) (2,3) (1,4) 
  (2,2) <- (3,2): d 6, dist 6, reach 1
  layer 6: (2,2) 
  reached 13 cells, 14 queue entries
  dist (B building, # blocked):
     B  1  2  3  B
     1  2  #  4  5
     2  #  6  5  #
     3  4  5  B  0
  reach:
     B  1  1  1  B
     1  1  #  1  1
     1  #  1  1  #
     1  1  1  B  0
building 2 at (0,4): queue [(0,4)]
  (1,4) <- (0,4): d 1, dist 6, reach 2
  (0,3) <- (0,4): d 1, dist 4, reach 2
  layer 1: (1,4) (0,3) 
  (1,3) <- (1,4): d 2, dist 6, reach 2
  (0,2) <- (0,3): d 2, dist 4, reach 2
  layer 2: (1,3) (0,2) 
  (2,3) <- (1,3): d 3, dist 8, reach 2
  (0,1) <- (0,2): d 3, dist 4, reach 2
  layer 3: (2,3) (0,1) 
  (2,2) <- (2,3): d 4, dist 10, reach 2
  (1,1) <- (0,1): d 4, dist 6, reach 2
  layer 4: (2,2) (1,1) 
  (3,2) <- (2,2): d 5, dist 10, reach 2
  (1,0) <- (1,1): d 5, dist 6, reach 2
  layer 5: (3,2) (1,0) 
  (3,1) <- (3,2): d 6, dist 10, reach 2
  (2,0) <- (1,0): d 6, dist 8, reach 2
  layer 6: (3,1) (2,0) 
  (3,0) <- (3,1): d 7, dist 10, reach 2
  layer 7: (3,0) 
  reached 13 cells, 14 queue entries
  dist (B building, # blocked):
     B  4  4  4  B
     6  6  #  6  6
     8  # 10  8  #
    10 10 10  B  0
  reach:
     B  2  2  2  B
     2  2  #  2  2
     2  #  2  2  #
     2  2  2  B  0
building 3 at (3,3): queue [(3,3)]
  (2,3) <- (3,3): d 1, dist 9, reach 3
  (3,2) <- (3,3): d 1, dist 11, reach 3
  skip (3,4): reach 0, not 2
  layer 1: (2,3) (3,2) 
  (1,3) <- (2,3): d 2, dist 8, reach 3
  (2,2) <- (2,3): d 2, dist 12, reach 3
  (3,1) <- (3,2): d 2, dist 12, reach 3
  layer 2: (1,3) (2,2) (3,1) 
  (0,3) <- (1,3): d 3, dist 7, reach 3
  (1,4) <- (1,3): d 3, dist 9, reach 3
  (3,0) <- (3,1): d 3, dist 13, reach 3
  layer 3: (0,3) (1,4) (3,0) 
  (0,2) <- (0,3): d 4, dist 8, reach 3
  (2,0) <- (3,0): d 4, dist 12, reach 3
  layer 4: (0,2) (2,0) 
  (0,1) <- (0,2): d 5, dist 9, reach 3
  (1,0) <- (2,0): d 5, dist 11, reach 3
  layer 5: (0,1) (1,0) 
  (1,1) <- (0,1): d 6, dist 12, reach 3
  layer 6: (1,1) 
  reached 13 cells, 14 queue entries
  dist (B building, # blocked):
     B  9  8  7  B
    11 12  #  8  9
    12  # 12  9  #
    13 12 11  B  0
  reach:
     B  3  3  3  B
     3  3  #  3  3
     3  #  3  3  #
     3  3  3  B  0
final scan, 3 buildings:
  (0,1) dist 9 new best
  (0,2) dist 8 new best
  (0,3) dist 7 new best
  (1,0) dist 11
  (1,1) dist 12
  (1,3) dist 8
  (1,4) dist 9
  (2,0) dist 12
  (2,2) dist 12
  (2,3) dist 9
  (3,0) dist 13
  (3,1) dist 12
  (3,2) dist 11
best 7 at (0,3)
smallest total distance: 7
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc317-cost}

**Time.** In one BFS every plot enters the queue at most once, and each plot taken from the queue examines 4 neighbours, so a search does work proportional to $R \times C$. Clearing the table `d` costs another $R \times C$. The $B$ searches therefore cost $O(B \times R \times C)$, and the final scan adds $O(R \times C)$. On a 50 by 50 grid with 1000 buildings that is 2,500,000 cell visits, against 3,750,000,000 for the brute force. The reach rule does not change this bound. It helps in practice: if the first building is walled in, every later search stops at once, because nothing has `reach` equal to 1.

**Space.** The tables `dist`, `reach` and `d` and the queue each hold at most $R \times C$ numbers, so the memory is $O(R \times C)$.

**Overflow.** A sum has at most $B$ terms, each below $R \times C$. With at most 1250 buildings on a 2500-cell grid the largest possible sum is 3,125,000, far below the largest `int`.

**Edge cases.**

- A map with no empty plot, or one where two buildings are separated by a blocked cell, has no plot that reaches every building, so the answer is -1.
- A building walled in on all sides reaches nothing, so no plot ever gets `reach` equal to `nb`, and the answer is -1.
- Two buildings side by side with an empty plot only next to one of them give -1, because a building cannot be walked through.
- With one building and one plot next to it, the answer is 1.
- With no buildings at all, every plot has the total 0 and `reach` equals `nb`, which is 0, so the function returns 0. LeetCode promises at least one building.
- Four buildings in the corners of a 3 by 3 map give the same total, 8, for every empty plot. Ties are harmless because the function returns the total and not the plot.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** "I run one BFS from each building. Each search adds its distances into a shared sum table and increases a reach counter. The answer is the smallest sum among plots whose counter equals the number of buildings. That is $O(B \times R \times C)$ time and $O(R \times C)$ memory. As a speed-up, a later search walks only on plots that every earlier building reached."
>
> **Usual follow-ups.**
> - Why not search from every empty plot? Empty plots usually outnumber buildings, so that wastes work, and each such search still has to find every building.
> - Can you prove the reach rule safe? Every plot on a road to a good plot is a good plot, as in the key observation above.
> - What changes if a walk may pass through buildings? The test `g[nr][nc] != 0` must also let value 1 through. Then (3,4) in our example becomes reachable.
> - What if diagonal steps are allowed? Use 8 directions in the same code.
> - Can you return the plot as well as the total? Remember the row and column whenever `best` improves.
> - Is there a better bound? With many buildings the cost approaches $(R \times C)^2$, and no better general bound is known, which is why the problem is rated hard.
>
> **Classic mistakes.** Searching from every empty plot, which is too slow. Treating a building as walkable. Returning a sum over fewer buildings for a plot that one building cannot reach. Allowing a building cell to be the answer. Mixing up `reach == k`, which says this search may enter, with `reach == nb`, which says the plot is a valid answer. Not clearing `d` between buildings. Marking a cell when it leaves the queue instead of when it enters, which queues cells twice and gives wrong sums. Returning 0 instead of -1 when nothing qualifies.

<Quiz id="q4" />

<Quiz id="q5" />

## What to remember {#summary}

Searching from every candidate answer is often the wrong direction. When the answer is a sum over a few special cells, run one BFS from each special cell and add the results into a shared table. Keep a counter beside the sums, so that a cell missed by any search is recognised and discarded. The key lines are the five tests inside `spread`, the two writes to `dist` and `reach`, and the final comparison of `reach` with the number of buildings. The cost is one BFS per building, $O(B \times R \times C)$, and the memory is $O(R \times C)$.
