---
title: "Weighted Graphs 3: Water Trapped on a 2D Map"
slug: "weighted-graphs-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Trapping rain water on a two-dimensional height map. Water leaves only over the border, so the lowest wall is handled first with a min-heap, which is Dijkstra with max in place of plus."
tags: [data-structures, algorithms, interview-problems, weighted-graphs, c]
series: "Data Structures and Algorithms"
series_order: 137
teaches: [lc407-trapping-rain-water-ii]
mentions: [minimum-spanning-tree, cut-property, cycle-property, prim]
prerequisites: [minimum-spanning-trees, weighted-graphs-problems-2]
merged_from: []
---

[Dijkstra](/shortest-paths#dijkstra-heap) and [Prim](/minimum-spanning-trees#prim-heap) both grow a settled set of vertices. The vertices next to the set form a frontier that is kept in a min-heap, and the cheapest frontier item can always be settled, because every other way to reach the outside costs at least as much. The earlier chapters of this pattern used that idea for signal spread, for [a route whose cost is its largest step](/weighted-graphs-problems-1#lc1631), for limited stops and for cheapest wiring.

This chapter has one hard problem, and its graph is a grid. The frontier is the border of the map, the key of a cell is the height of the water over it, and the cost rule takes a maximum where Dijkstra adds. The heap itself is the one from [heaps](/heaps-priority-queues-and-heapsort#sift-up).

## Water trapped on a 2D height map {#lc407}

Practise it on LeetCode: 407. Trapping Rain Water II.

A rectangular map has $m$ rows and $n$ columns. Every cell is a square column of whole-number height. Rain falls until every hollow is full. Water moves between cells that share a side, so up, down, left and right, and never across a corner. Water that reaches a cell on the border of the map flows off and is lost. The task is to count the units of water that stay on the map, where one unit is one cell filled one unit deep.

Our example has 4 rows and 5 columns.

```text
4 4 4 4 4
4 1 4 2 3
4 1 4 1 4
4 4 4 4 4
```

Look for the two pits before reading on. The left pit is the two cells of height 1 in the second column. They are walled by 4s on every side, so the water over them rises to 4, and each cell holds 3 units: 3 + 3 = 6. The right pit is the cell of height 2 and the cell of height 1 below it. Its walls are not all 4: the cell at the right end of the second row has height 3 and lies on the border. Water over the right pit rises to 3 and then runs off over that cell. The two cells hold 1 and 2 units, which is 3 in all. The map holds 6 + 3 = 9 units. The 4s around the right pit do not matter; the lowest cell in the wall decides the level, and the lower cell of the pit drains through its neighbour around a corner.

### Brute force {#lc407-brute}

The brute force follows the physics slowly. Start by flooding every inside cell up to the tallest height on the map, which is 4 here. Border cells keep their own height, because nothing stays on them. Then sweep over the grid. In each sweep, the water over an inside cell drops to the larger of its own height and the lowest water level among its four neighbours. Repeat the sweeps until one of them changes nothing. The answer is the sum, over all cells, of the water level minus the height.

On our example the first sweep lowers the two cells of the right pit to level 3, and the second sweep changes nothing, so the program stops after 2 passes and reports 9.

One sweep costs $O(mn)$. The number of sweeps is the problem. A level can only move down by passing through a neighbour, so on a winding corridor of cells a drop at the exit needs about one sweep per cell to travel back to the far end. The number of sweeps can therefore grow in proportion to $mn$, and the total time is $O(m^2 n^2)$. On a map of 200 by 200 cells that is $1.6 \times 10^9$ steps in the worst case.

<details><summary>Brute force program</summary>

```c title="water2d_brute.c"
/* water2d_brute.c: the slow way. Flood every inside cell up to the tallest wall, then let the
   water drain: a cell's surface drops to the higher of its own height and its lowest neighbour's
   surface, pass after pass over the whole grid, until a pass changes nothing. */
#include <stdio.h>

#define MAXC 40000

static int brute_passes;

long trapped_water_brute(const int h[], int m, int n)
{
    static int lev[MAXC];
    long water = 0;
    int at, r, c, top = 0, low, want, changed;
    for (at = 0; at < m * n; at++)
        if (h[at] > top)
            top = h[at];
    for (at = 0; at < m * n; at++) {
        r = at / n;
        c = at % n;
        if (r == 0 || r == m - 1 || c == 0 || c == n - 1)
            lev[at] = h[at];       /* the border holds no water */
        else
            lev[at] = top;         /* flooded to the tallest wall */
    }
    brute_passes = 0;
    do {
        changed = 0;
        brute_passes++;
        for (r = 1; r < m - 1; r++)
            for (c = 1; c < n - 1; c++) {
                at = r * n + c;
                low = lev[at - n];
                if (lev[at + n] < low)
                    low = lev[at + n];
                if (lev[at - 1] < low)
                    low = lev[at - 1];
                if (lev[at + 1] < low)
                    low = lev[at + 1];
                want = h[at] > low ? h[at] : low;
                if (want < lev[at]) {   /* water drains to the lowest neighbour */
                    lev[at] = want;
                    changed = 1;
                }
            }
    } while (changed);
    for (at = 0; at < m * n; at++)
        water += lev[at] - h[at];
    return water;
}

int main(void)
{
    int h[] = {4, 4, 4, 4, 4,
               4, 1, 4, 2, 3,
               4, 1, 4, 1, 4,
               4, 4, 4, 4, 4};
    long w = trapped_water_brute(h, 4, 5);
    printf("water held: %ld (%d passes)\n", w, brute_passes);
    return 0;
}
```

```text output-of="water2d_brute.c"
water held: 9 (2 passes)
```

</details>

### The key observation {#lc407-idea}

A tempting shortcut comes from the one-dimensional version of this question, where the water over a cell is limited by the tallest wall on its left and the tallest wall on its right. Copying it to two dimensions, the surface over a cell would be the lowest of the four walls found by looking straight up, down, left and right. That rule is wrong. For the cell of height 1 in the right pit, all four straight lines end at a 4, so the rule predicts a surface of 4 and a total of 10 for the map. The water, however, steps up to the neighbouring cell of height 2 and leaves over the 3, so the true surface is 3. Water goes around corners, and straight lines cannot see that. A search over the grid as a graph can.

Water can only leave a map over its border. So the border is the frontier, and the **key** of a cell is the height of the water over it. For a border cell that is its own height, since nothing stays on it.

Now take the frontier cell with the lowest key, and call the key $w$. Look at an unseen neighbour whose own height is $h$. Its water level is at least $w$, because every way out of the map from that neighbour crosses the frontier somewhere, and the lowest crossing has key $w$. Its level is also at most $\max(h, w)$: water over the neighbour can step onto the popped cell, where the level is $w$, and leave from there. The two bounds meet at $\max(h, w)$, so that is the exact level over the neighbour. If $h < w$ the difference $w - h$ is trapped water. If $h \ge w$ the cell is a dry wall and becomes a frontier cell with key $h$.

This is Dijkstra, started from all border cells at once, with $\max$ in the place of plus. It has the same shape as the smallest-effort route of the earlier chapter, where the cost of a path is its largest step.

<Quiz id="q1" />

### The solution in C {#lc407-code}

The min-heap stores `struct cell` values. The field `key` is the water level over a cell and `at` is the cell number `r * n + c`. The functions `push` and `pop` are the sift-up and sift-down of an ordinary binary heap, each in $O(\log n)$ time, and they sit in the full program below. The function `trapped_water` starts with the border. The array `seen` marks cells that have entered the heap, and every border cell is marked and pushed with its own height as key.

```c id="lc407-core-a"
/* h[r * n + c] = height of cell (r, c). Returns the total water held. */
long trapped_water(const int h[], int m, int n)
{
    static int seen[MAXC];
    static const int dr[] = {-1, 1, 0, 0};
    static const int dc[] = {0, 0, -1, 1};
    struct cell cur;
    long water = 0;
    int at, r, c, k, nr, nc;
    hn = 0;
    for (at = 0; at < m * n; at++) {
        r = at / n;
        c = at % n;
        seen[at] = r == 0 || r == m - 1
                || c == 0 || c == n - 1;
        if (seen[at])            /* the border */
            push(h[at], at);
    }
```

The second block repeats the step of the key observation. It pops the lowest wall and looks at its four neighbours. The bounds test skips neighbours that fall off the map, and `seen` skips cells that are already in the heap. A new neighbour is marked at once and pushed with the key `max(h, key)`: a lower cell is covered up to the current level and a taller cell becomes a wall with its own height. The test `h[at] < cur.key` adds the trapped water.

A cell is marked at the moment it is pushed, before it is ever popped. A cell can touch up to four cells on the frontier, and marking at push time means it enters the heap once, so its water is counted once.

<Quiz id="q2" />

```c id="lc407-core-b"
    while (hn > 0) {
        cur = pop();             /* lowest wall */
        r = cur.at / n;
        c = cur.at % n;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= m || nc < 0 || nc >= n)
                continue;
            at = nr * n + nc;
            if (seen[at])
                continue;
            seen[at] = 1;
            if (h[at] < cur.key)
                water += cur.key - h[at];
            push(h[at] > cur.key ? h[at] : cur.key, at);
        }
    }
    return water;
}
```

<details><summary>Full program</summary>

```c title="water2d.c"
/* water2d.c: rain water held on a grid of heights. Water can only leave over the border,
   so the lowest cell of the wall is handled first, with a min-heap (the idea of Dijkstra). */
#include <stdio.h>

#define MAXC 40000                 /* at most 200 x 200 cells */

struct cell { int key; int at; };  /* key = water surface over the cell, at = row * n + col */

static struct cell heap[MAXC];
static int hn;

static void push(int key, int at)
{
    int i = hn++, p;
    while (i > 0) {
        p = (i - 1) / 2;
        if (heap[p].key <= key)
            break;
        heap[i] = heap[p];
        i = p;
    }
    heap[i].key = key;
    heap[i].at = at;
}

static struct cell pop(void)
{
    struct cell top = heap[0], last = heap[--hn];
    int i = 0, c;
    while ((c = 2 * i + 1) < hn) {
        if (c + 1 < hn && heap[c + 1].key < heap[c].key)
            c++;
        if (heap[c].key >= last.key)
            break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = last;
    return top;
}

/* h[r * n + c] = height of cell (r, c). Returns the total water held. */
long trapped_water(const int h[], int m, int n)
{
    static int seen[MAXC];
    static const int dr[] = {-1, 1, 0, 0};
    static const int dc[] = {0, 0, -1, 1};
    struct cell cur;
    long water = 0;
    int at, r, c, k, nr, nc;
    hn = 0;
    for (at = 0; at < m * n; at++) {
        r = at / n;
        c = at % n;
        seen[at] = r == 0 || r == m - 1
                || c == 0 || c == n - 1;
        if (seen[at])            /* the border */
            push(h[at], at);
    }
    while (hn > 0) {
        cur = pop();             /* lowest wall */
        r = cur.at / n;
        c = cur.at % n;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= m || nc < 0 || nc >= n)
                continue;
            at = nr * n + nc;
            if (seen[at])
                continue;
            seen[at] = 1;
            if (h[at] < cur.key)
                water += cur.key - h[at];
            push(h[at] > cur.key ? h[at] : cur.key, at);
        }
    }
    return water;
}

int main(void)
{
    int h[] = {4, 4, 4, 4, 4,
               4, 1, 4, 2, 3,
               4, 1, 4, 1, 4,
               4, 4, 4, 4, 4};
    printf("water held: %ld\n", trapped_water(h, 4, 5));
    return 0;
}
```

</details>

```text id="lc407-out" output-of="water2d.c"
water held: 9
```

<SeeLink src="verify/see/water2d.c" output="lc407-out" label="Step through this in See" />

### Trace on our example {#lc407-trace}

The trace prints the heap after every step. The program starts with the 14 border cells in the heap and the water at 0. The lowest key is 3, at the border cell in row 1 and column 4, which is written (1,4).

1. The first pop is (1,4) with key 3. Its unseen neighbour (1,3) has height 2, which is under 3, so it holds 1 unit. The total is 1 and the cell is pushed with key 3.
2. The second pop is (1,3) with key 3. The cell (2,3) has height 1, so it holds 2 units and the total is 3. The cell (1,2) has height 4, which is not under 3, so it is dry and enters the heap as a wall with key 4.
3. The third pop is (2,3) with key 3. Its only new neighbour is (2,2), a 4. It is dry and enters with key 4. The right pit is finished at level 3.
4. The fourth pop is (1,2) with key 4. The water level has risen to 4, and the new neighbour (1,1) has height 1, so it holds 3 units. The total is 6.
5. The fifth pop is (2,2) with key 4. The neighbour (2,1) also has height 1 and holds 3 units, which makes the total 9.
6. The sixth and seventh pops are (1,1) and (2,1). All their neighbours are already seen, so nothing changes.
7. The remaining 13 pops are border cells with key 4. Every cell has been seen by then, so nothing more is added. The program prints the answer, 9.

The right pit was settled while the lowest key was 3, and the left pit only after the keys had risen to 4. That order is the reason for the min-heap: the water behind a wall is decided by the lowest cell of the wall.

<details><summary>Trace of the run</summary>

```text id="lc407-trace" output-of="water2d_trace.c"
start: 14 border cells in the heap, water 0
  heap now: 3@(1,4) 4@(0,1) 4@(0,0) 4@(0,3) 4@(0,4) 4@(1,0) 4@(0,2) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3) 4@(3,4)
pop 1: (1,4) key 3
  (1,3) h 2 under 3: water 1, total 1, push key 3
  heap now: 3@(1,3) 4@(0,1) 4@(3,4) 4@(0,3) 4@(0,4) 4@(1,0) 4@(0,0) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3) 4@(0,2)
pop 2: (1,3) key 3
  (2,3) h 1 under 3: water 2, total 3, push key 3
  (1,2) h 4 not under 3: dry, push key 4
  heap now: 3@(2,3) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3) 4@(0,0) 4@(1,2)
pop 3: (2,3) key 3
  (2,2) h 4 not under 3: dry, push key 4
  heap now: 4@(1,2) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3) 4@(0,0) 4@(2,2)
pop 4: (1,2) key 4
  (1,1) h 1 under 4: water 3, total 6, push key 4
  heap now: 4@(2,2) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3) 4@(0,0) 4@(1,1)
pop 5: (2,2) key 4
  (2,1) h 1 under 4: water 3, total 9, push key 4
  heap now: 4@(1,1) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3) 4@(0,0) 4@(2,1)
pop 6: (1,1) key 4
  heap now: 4@(2,1) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3) 4@(0,0)
pop 7: (2,1) key 4
  heap now: 4@(0,0) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2) 4@(3,3)
pop 8: (0,0) key 4
  heap now: 4@(3,3) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1) 4@(3,2)
pop 9: (3,3) key 4
  heap now: 4@(3,2) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0) 4@(3,1)
pop 10: (3,2) key 4
  heap now: 4@(3,1) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4) 4@(3,0)
pop 11: (3,1) key 4
  heap now: 4@(3,0) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0) 4@(2,4)
pop 12: (3,0) key 4
  heap now: 4@(2,4) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4) 4@(2,0)
pop 13: (2,4) key 4
  heap now: 4@(2,0) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0) 4@(3,4)
pop 14: (2,0) key 4
  heap now: 4@(3,4) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4) 4@(1,0)
pop 15: (3,4) key 4
  heap now: 4@(1,0) 4@(0,1) 4@(0,2) 4@(0,3) 4@(0,4)
pop 16: (1,0) key 4
  heap now: 4@(0,4) 4@(0,1) 4@(0,2) 4@(0,3)
pop 17: (0,4) key 4
  heap now: 4@(0,3) 4@(0,1) 4@(0,2)
pop 18: (0,3) key 4
  heap now: 4@(0,2) 4@(0,1)
pop 19: (0,2) key 4
  heap now: 4@(0,1)
pop 20: (0,1) key 4
  heap now:
answer 9
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc407-cost}

Every cell enters the heap once, because `seen` is set at the push, and leaves it once. On our 4 by 5 map that is 20 pushes and 20 pops. For $m n$ cells there are $m n$ pushes and $m n$ pops. Each costs $O(\log(mn))$, because the heap never holds more than $m n$ items. The four neighbour checks per pop add $O(mn)$ in all. The time is therefore $O(mn \log(mn))$.

For the largest map of 200 by 200, there are 40,000 cells. The logarithm of 40,000 to base 2 is about 15, so the heap does about 15 steps for each of 80,000 pushes and pops, which is roughly 1.2 million steps. Flood and drain needs up to $1.6 \times 10^9$ in the worst case. The space is $O(mn)$ for the heap and for `seen`. The answer itself is at most 200 by 200 by 20,000, which is about 800 million and fits an `int`, but the code keeps it in a `long`, which is the safe choice when the limits are not known.

Edge cases, all of which the same code handles without special treatment:

- A map with fewer than three rows or fewer than three columns has no inside cell. A single cell, one row of 6 cells and a 2 by 2 map all give 0, because the border loop marks every cell and no pop finds anything new.
- A cup, which is a 3 by 3 map with walls of height 5 around a single cell of height 0, holds 5 units.
- A map whose cells are all equal holds nothing, and so does a pillar taller than its walls.
- Diagonal contact does not let water through. In the map with rows 1 9 9, 9 0 9 and 9 9 9, the 1 touches the 0 only at a corner, so the 0 fills to 9 and holds 9 units.
- If the 3 in our example is raised to 4, the right pit has no lower exit and fills to 4. It then holds 2 + 3 = 5 units, and the total becomes 6 + 5 = 11.
- A map of 200 by 200 with walls of height 20,000 around a floor of height 0 holds $198 \times 198 \times 20{,}000 = 784{,}080{,}000$ units. The sum is large, which is another reason for the `long`.

<Quiz id="q4" />

> [!NOTE] Interview corner
> **Say aloud.** "Water leaves only over the border, so I put every border cell into a min-heap keyed by height. I pop the lowest cell. Each unseen neighbour has water level max of its height and the popped key. The difference is trapped water, and I push the neighbour with that level. Each cell is pushed and popped once, so the time is $O(mn \log(mn))$ and the space is $O(mn)$. It is Dijkstra with max in place of plus."
>
> **Usual follow-ups.**
> - Why does the straight-line rule of the one-dimensional problem fail? Water goes around corners, and on our example the rule gives 10 instead of 9.
> - Prove that the level of the neighbour is exact. The popped cell is the lowest crossing of the frontier, which gives the lower bound, and the water can leave over the popped cell itself, which gives the upper bound.
> - Return the water level of every cell. The keys that are pushed are exactly those levels.
> - Allow diagonal flow. Use eight directions in the same loop.
> - Make the map very large. The heap holds only the frontier, but `seen` has one entry per cell, so use a bit array or process the map in strips.
>
> **Classic mistakes.**
> - Pushing a neighbour with its own height instead of `max(h, key)`, so a lower cell is treated as a wall.
> - Marking `seen` at pop time, so a cell pushed from two sides is counted twice.
> - Forgetting one side of the border, for example the last column.
> - Using a max-heap or a plain queue. A tall wall popped early floods cells that still have a lower exit.
> - Using `int` for the total when the limits are bigger than the ones in the problem.

## The lowest wall decides {#lowest-wall}

On a height map, the water behind a wall is limited by the lowest cell of that wall, and that cell may be anywhere around the pit. The border cells therefore go into a min-heap first. Each pop takes the lowest wall, and each unseen neighbour gets the level `max(height, key)`, with the difference counted as water. The method is Dijkstra from many sources, with a maximum in the place of a sum, and it runs in $O(mn \log(mn))$ time.

A good exercise is to change the program so that it prints the water level of every cell instead of the total. Another is to build a spiral corridor and count how many sweeps flood and drain needs on it.

<Quiz id="q5" />
