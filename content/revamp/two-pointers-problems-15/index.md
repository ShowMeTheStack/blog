---
title: "Two Pointers, Round 2, 15: Water Trapped Between Walls"
slug: "two-pointers-problems-15"
date: "2026-12-24"
updated: "2026-12-24"
description: "One problem on two pointers: counting the water that stays between walls of different heights, solved first cell by cell and then in one pass with two pointers and no extra memory."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 207
teaches: [lc42-trapping-rain-water]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-14]
merged_from: []
---

[Two pointers](/array-problem-patterns#two-sum-sorted) keeps two indices that move in one direction each, so the work grows with the length of the array and not with the number of pairs of positions. In the shape used here, the indices start at the two ends and move towards each other, and at every step the lower side is the one that moves. The [container with the most water](/array-problem-patterns#container) uses exactly this move: the lower wall limits the water, so keeping it and moving the taller one can never give a larger container.

This is the last two pointers chapter of the series, and it has one problem. The move is the same, but the water is counted cell by cell instead of being measured for one container.

## Water trapped between walls {#lc42}

Practise it on LeetCode: 42. Trapping Rain Water.

A row of $n$ walls stands side by side. Wall $i$ is `h[i]` units tall and 1 unit wide, with no gaps between neighbours. It rains. Water stays wherever a lower place has taller walls on both sides, and everything else runs off at the two ends of the row. The task is to count the unit squares of water that stay.

Our example is `h` = {3, 0, 2, 0, 4, 1, 2} with $n = 7$. After the rain there are 3 squares of water over index 1, 1 square over index 2, 3 squares over index 3 and 1 square over index 5. Indices 0, 4 and 6 hold nothing, so the answer is $3 + 1 + 3 + 1 = 8$.

Before any algorithm, we need the rule for a single cell. Over cell $i$ the water stands up to the lower of two heights: the tallest wall at or to the left of $i$, and the tallest wall at or to the right of $i$. The water over the cell is that level minus the cell's own height. The result is never negative, because the cell itself is included in both maxima. For cell 1 the left maximum is 3 and the right maximum is 4, so the level is 3 and the water is $3 - 0 = 3$. For cell 2 the level is also 3, and the water is $3 - 2 = 1$. For cell 5 the left maximum is 4 and the right maximum is 2, so the level is 2 and the water is $2 - 1 = 1$. For cell 6 the level is 2 and the wall is 2 tall, so the water is 0.

### Brute force {#lc42-brute}

The rule can be applied directly. For every cell, scan from the left end up to the cell to find the tallest wall, scan from the cell to the right end to find the tallest wall, and add the lower of the two minus the cell's height to the total. Each of the $n$ cells scans up to $n$ walls, so the time is $\Theta(n^2)$. With $n = 20000$ walls that is about $4 \times 10^8$ steps, which is too slow for a typical time limit. The extra memory is constant.

<details><summary>Brute force program</summary>

```c title="trapped_water_brute.c"
#include <stdio.h>

/* Brute force: for every cell look left for the tallest wall and
   right for the tallest wall; the water over the cell is the lower
   of the two minus the cell's own height. n cells, n steps each. */
int trapped_water_brute(const int h[], int n)
{
    int i, k, lmax, rmax, water = 0;
    for (i = 0; i < n; i++) {
        lmax = 0;
        for (k = 0; k <= i; k++)
            if (h[k] > lmax)
                lmax = h[k];
        rmax = 0;
        for (k = i; k < n; k++)
            if (h[k] > rmax)
                rmax = h[k];
        water += (lmax < rmax ? lmax : rmax) - h[i];
    }
    return water;
}

int main(void)
{
    int h[] = {3, 0, 2, 0, 4, 1, 2};
    printf("%d\n", trapped_water_brute(h, 7));
    return 0;
}
```

```text output-of="trapped_water_brute.c"
8
```

</details>

### The key observation {#lc42-idea}

An interviewer usually expects one improvement first. The two scans for each cell repeat work, so compute every left maximum once and every right maximum once. Let $L[i]$ be the tallest wall among `h[0..i]`, found by one pass from the left, and $R[i]$ the tallest among `h[i..n-1]`, found by one pass from the right. The water is the sum of $\min(L[i], R[i]) - h[i]$. For our example $L$ is 3 3 3 3 4 4 4 and $R$ is 4 4 4 4 4 2 2. The minima minus the heights are 0 3 1 3 0 1 0, and they add up to 8. This takes $\Theta(n)$ time but $\Theta(n)$ extra memory for the two arrays, and the next question is whether the arrays can go.

We only ever use the smaller of $L[i]$ and $R[i]$, so we may not need both exactly. Keep `lo` at the left end and `hi` at the right end. Let `lmax` be the tallest wall seen so far from the left, in `h[0..lo]`, and `rmax` the tallest seen from the right, in `h[hi..n-1]`. Suppose `lmax <= rmax`. The true tallest wall to the right of `lo` is at least `rmax`, because `rmax` is a wall that lies to the right of `lo`, and `rmax` is at least `lmax`. So the minimum of the two true maxima for cell `lo` is `lmax`, even though we have not looked at the cells between the pointers. The cell `lo` can be settled now: add `lmax - h[lo]` and move `lo` one step right. If instead `lmax > rmax`, the same argument with the sides exchanged settles cell `hi` using `rmax`. Every step settles one cell from the lower side, and this is the move of the container problem done cell by cell.

<Quiz id="q1" />

### The solution in C {#lc42-code}

The function keeps the two pointers and the two running maxima. In each pass of the loop, the side with the smaller maximum is processed. The first `if` inside each branch updates the maximum when the current wall is a new tallest one, and the next line adds the water above that wall, which is 0 when the wall itself is the maximum. The loop condition is `lo <= hi`, so that the last cell, where the pointers meet, is also settled.

```c id="lc42-core"
int trapped_water(const int h[], int n)
{
    int lo = 0, hi = n - 1, lmax = 0, rmax = 0;
    int water = 0;
    while (lo <= hi) {
        if (lmax <= rmax) {     /* left is lower */
            if (h[lo] > lmax)
                lmax = h[lo];   /* new tallest */
            water += lmax - h[lo];
            lo++;
        } else {                /* right is lower */
            if (h[hi] > rmax)
                rmax = h[hi];
            water += rmax - h[hi];
            hi--;
        }
    }
    return water;
}
```

<details><summary>Full program</summary>

```c title="trapped_water.c"
#include <stdio.h>

/* Walls of height h[0..n-1], each 1 wide. Returns the units of
   water that stay between them after rain. Over a cell the water
   stands up to the lower of the tallest wall on its left and the
   tallest on its right. lmax is the tallest wall seen from the
   left end so far, rmax the tallest seen from the right end. */
int trapped_water(const int h[], int n)
{
    int lo = 0, hi = n - 1, lmax = 0, rmax = 0;
    int water = 0;
    while (lo <= hi) {
        if (lmax <= rmax) {     /* left is lower */
            if (h[lo] > lmax)
                lmax = h[lo];   /* new tallest */
            water += lmax - h[lo];
            lo++;
        } else {                /* right is lower */
            if (h[hi] > rmax)
                rmax = h[hi];
            water += rmax - h[hi];
            hi--;
        }
    }
    return water;
}

int main(void)
{
    int h[] = {3, 0, 2, 0, 4, 1, 2};
    printf("%d\n", trapped_water(h, 7));
    return 0;
}
```

</details>

```text id="lc42-out" output-of="trapped_water.c"
8
```

<SeeLink src="verify/see/trapped_water.c" output="lc42-out" label="Step through this in See" />

### Trace on our example {#lc42-trace}

The first line of the trace shows the start with `lo` at 0, `hi` at 6, both maxima 0 and no water. Since `lmax <= rmax` holds (0 and 0), the left side moves. The wall `h[0]` is 3, a new `lmax`, and it holds no water. Then `lmax` is 3 and `rmax` is 0, so the right side is the lower one. The wall `h[6]` is 2, a new `rmax`, and again no water. Next, `h[5]` is 1 with `rmax` 2, so one square of water is added and the total is 1. Then `h[4]` is 4, which raises `rmax` to 4 and adds nothing.

Now `lmax` is 3 and `rmax` is 4, so the left side moves from here on. The wall `h[1]` is 0, which adds $3 - 0 = 3$ and gives a total of 4. The wall `h[2]` is 2, which adds 1 and gives 5. Finally `lo` and `hi` both stand on index 3, the wall is 0, and 3 more squares make the total 8. Then `lo` becomes 4, which is larger than `hi`, and the loop stops. The total matches the answer from the cell-by-cell rule.

<details><summary>Trace of the run</summary>

```text id="lc42-trace" output-of="trapped_water_trace.c"
start: lo = 0, hi = 6, lmax = 0, rmax = 0, water = 0
lo = 0, hi = 6, lmax = 0, rmax = 0: left side, h[lo] = 3; new lmax = 3, water += lmax - h[lo] = 0, water = 0, lo moves to 1
lo = 1, hi = 6, lmax = 3, rmax = 0: right side, h[hi] = 2; new rmax = 2, water += rmax - h[hi] = 0, water = 0, hi moves to 5
lo = 1, hi = 5, lmax = 3, rmax = 2: right side, h[hi] = 1; water += rmax - h[hi] = 1, water = 1, hi moves to 4
lo = 1, hi = 4, lmax = 3, rmax = 2: right side, h[hi] = 4; new rmax = 4, water += rmax - h[hi] = 0, water = 1, hi moves to 3
lo = 1, hi = 3, lmax = 3, rmax = 4: left side, h[lo] = 0; water += lmax - h[lo] = 3, water = 4, lo moves to 2
lo = 2, hi = 3, lmax = 3, rmax = 4: left side, h[lo] = 2; water += lmax - h[lo] = 1, water = 5, lo moves to 3
lo = 3, hi = 3, lmax = 3, rmax = 4: left side, h[lo] = 0; water += lmax - h[lo] = 3, water = 8, lo moves to 4
stop: lo = 4, hi = 3, water = 8
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc42-cost}

Each pass of the loop settles exactly one cell, either by moving `lo` to the right or `hi` to the left, and the loop stops when they cross. So the loop runs exactly $n$ times with a constant amount of work each, and the time is $\Theta(n)$. The memory is the five variables `lo`, `hi`, `lmax`, `rmax` and `water`, which is $O(1)$. This compares with $\Theta(n^2)$ time for the brute force and $\Theta(n)$ extra memory for the two arrays.

Edge cases follow from the rule. With no walls, `hi` starts at $-1$, the loop does not run and the answer is 0. With one wall, the single cell is its own maximum and holds 0. With two walls there is never water, because each end wall is its own maximum on one side. Walls that are all equal, such as 3 3 3, rising, such as 1 2 3 4, or falling, such as 4 3 2 1, hold no water either, since no cell is lower than both of its sides. The walls 3, 0, 3 hold 3 squares, and the walls 5, 0, 0, 5 hold $2 \times 5 = 10$, a flat bottom between two walls. Water over a cell can be as tall as the lower end wall, so for heights up to 100000 and $n$ up to 20000 the total stays below $2 \times 10^9$ and fits in an `int`. For larger limits, use a `long`.

> [!NOTE] Interview corner
> **Say aloud.** "The water over a cell is the lower of the tallest wall on its left and the tallest on its right, minus the cell's height. Doing that for every cell is quadratic. Two arrays of prefix and suffix maxima give linear time with linear memory. With two pointers I keep the maximum seen from each end and settle the cell on the lower side, because the other side is guaranteed to hold a wall at least as tall. That is $\Theta(n)$ time and $O(1)$ memory."
>
> **Follow-ups.** Prove the pointer step: if `lmax <= rmax`, the right side holds a wall of height at least `rmax`, which is at least `lmax`, so `lmax` is the limiting level for the cell at `lo`. A stack version also works: keep a stack of wall indices, and when a taller wall closes a valley, fill the water layer by layer; it is also linear. For a grid of heights instead of a row, the water level depends on the lowest point of the border around a region, which is a much harder problem. Compare with the container problem, which measures one pair of walls instead of every cell.
>
> **Classic mistakes.** Comparing `h[lo]` with `h[hi]` instead of the two maxima. Forgetting to update the maximum before using it, which gives negative water. Moving the taller side. Stopping at `lo < hi`, which skips the middle cell, and the answer is only right by luck when that cell happens to be a maximum. Offering the quadratic scan as the final answer.

<Quiz id="q3" />
<Quiz id="q4" />

## One cell at a time, from the lower side {#summary}

The problem has three solutions that build on each other. The brute force finds both maxima for every cell and takes $\Theta(n^2)$ time. Two arrays of maxima compute them once each and bring the time to $\Theta(n)$ at the cost of $\Theta(n)$ memory. The two pointers keep only one running maximum per side and use the fact that the lower side is safe to settle, which leaves $\Theta(n)$ time and $O(1)$ memory. The same lower-side rule drives the container problem and the pair-sum search in a sorted array, so it is worth recognising in a new problem.

As a last exercise, change the 4 in our example to a 1 and trace the loop by hand. The tallest wall on the right is now 2, and the answer becomes 6.
