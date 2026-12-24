---
title: "Math and Number Theory, Round 2, 9: Meeting Point by Medians"
slug: "math-and-number-theory-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finding the grid cell where all friends can meet with the least total walking: the walk splits into rows and columns, and on each line the best place is the median, found by pairing the smallest with the largest."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 197
teaches: [lc296-best-meeting-point]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-8]
merged_from: []
---

The [previous chapter](/math-and-number-theory-problems-8) counted points on one line with reduced slopes. This chapter uses a different tool from [math and number theory](/math-and-number-theory): the [median minimises total distance](/math-and-number-theory#median). For the five house numbers 1, 2, 7, 9 and 10 on a street, the median is 7, and the total walking to it is $6 + 5 + 0 + 2 + 3 = 16$, which no other meeting house beats. The reason was a pairing argument: the smallest and largest numbers cost the same total wherever you stand between them, and the same holds for the second smallest and second largest, and so on.

The single problem of this chapter moves that idea from a street to a grid. The walking splits into a horizontal part and a vertical part, each of which is a street problem of its own.

## The Best Meeting Cell on a Grid {#lc296}

Practise it on LeetCode: 296. Best Meeting Point.

A town is a grid of R rows and C columns. A 1 in a cell means a friend lives there and a 0 means the cell is empty. All friends want to meet in one cell, which may be any cell of the grid and need not be a home. Each friend walks one step at a time, up, down, left or right, so the walk from cell $(r_1, c_1)$ to cell $(r_2, c_2)$ takes $|r_1 - r_2| + |c_1 - c_2|$ steps. Find the smallest possible total number of steps over all friends.

Our example has 5 rows, 7 columns and 5 friends, who live at (row, column) positions (0, 1), (0, 5), (2, 3), (3, 0) and (4, 6), counting rows and columns from 0. The program below stores this grid as one flat array, row by row, so the cell in row r and column c is `g[r * C + c]`. If nobody lives in the town, the answer is 0.

### Brute force {#lc296-brute}

The direct method tries every cell as the meeting cell. For each candidate it scans the whole grid, finds every home and adds up the walking distance. The grid has R * C candidate cells and each scan visits R * C cells, so the work is $(R \cdot C)^2$ steps in the worst case. For our 5 by 7 grid that is $35 \cdot 35 = 1225$ cell visits, which is nothing. For a 200 by 200 town it is $40000 \cdot 40000 = 1.6 \cdot 10^9$ visits, which is too slow. The brute force still has a use: it is a trusted reference to compare a faster solution against.

<details><summary>Brute force program</summary>

```c title="meeting_brute.c"
#include <stdio.h>

/* Brute force: try every cell as the meeting
   cell, add up the walking of every home to it,
   keep the smallest. O(R * C * homes). */
int meeting_cost_brute(const int g[], int R, int C)
{
    int mr, mc, r, c, d, best = -1, s;
    for (mr = 0; mr < R; mr++)
        for (mc = 0; mc < C; mc++) {
            s = 0;
            for (r = 0; r < R; r++)
                for (c = 0; c < C; c++)
                    if (g[r * C + c]) {
                        d = r > mr ? r - mr : mr - r;
                        s += d;
                        d = c > mc ? c - mc : mc - c;
                        s += d;
                    }
            if (best < 0 || s < best)
                best = s;
        }
    return best < 0 ? 0 : best;
}

int main(void)
{
    int g[] = {
        0, 1, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0,
        1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 1
    };
    printf("total walking: %d\n",
           meeting_cost_brute(g, 5, 7));
    return 0;
}
```

```text output-of="meeting_brute.c"
total walking: 17
```

</details>

### The key observation {#lc296-idea}

Two observations turn the problem into something small.

First, the total walking is a sum of two independent parts:
$$\sum_{\text{homes}} |r - m_r| + \sum_{\text{homes}} |c - m_c|,$$
where $(m_r, m_c)$ is the meeting cell. The first sum depends only on the meeting row $m_r$ and the second only on the meeting column $m_c$. Choosing the best row and choosing the best column are therefore two separate problems, and each one is the street problem from the opener: given a list of numbers, find the one that minimises the total distance to them.

Second, the street problem has a clean answer. Take two numbers $a \le b$. For any target $x$ between them, $|a - x| + |b - x| = b - a$, and for a target outside that range the total is larger. Pair the smallest number with the largest, the second smallest with the second largest, and continue inwards. A target inside the innermost pair lies inside every pair, so every pair pays its minimum $b - a$ at once. If the count is odd, the middle number is left without a partner and costs 0 when the target equals it. Such a target is the median, the element at index `m / 2` of the sorted list. The minimum total is the sum of the pair gaps, and it can be computed without even finding the median.

The pairing argument needs sorted lists. The grid supplies them for free. Scanning the grid row by row lists the rows of the homes in increasing order. Scanning it column by column, with the loop over columns on the outside, lists the columns of the homes in increasing order. No sorting step is needed.

The average position does not give the answer, because a far-away home pulls the average towards itself, while the median ignores how far the outer numbers are.

<Quiz id="q1" />

### The solution in C {#lc296-code}

The solution has two parts: a helper `spread` that adds up the pair gaps of a sorted list, and the function `meeting_cost` that builds the two sorted lists and calls the helper on each. The helper appears in the full program below the core function. The core function follows, with `pos` as scratch space for the lists.

`meeting_cost` first scans rows on the outside and columns on the inside, and stores the row number of every home in `pos`. Here `m` counts the homes found so far. That list is sorted because the outer loop only moves forward. The call `spread(pos, m)` adds up the row part of the answer. Then `m` is reset to 0 and the scan runs again with the loops swapped, columns outside and rows inside, so that `pos` now holds the column numbers of the homes in increasing order. The result is the row part plus `spread(pos, m)`.

The helper `spread` runs `i` from 0 up to `m / 2 - 1` and adds `p[m - 1 - i] - p[i]`, the gap of the i-th pair counted from the two ends. For an odd `m` the integer division leaves the middle element out, which is right because it contributes 0.

```c id="lc296-core"
/* g is an R x C grid stored row by row, 1 marks
   a friend's home. Smallest total walking (one
   step up, down, left or right at a time) for all
   friends to meet in one cell. pos is room for
   R * C numbers. */
int meeting_cost(const int g[], int R, int C,
                 int pos[])
{
    int r, c, m = 0, cost;
    for (r = 0; r < R; r++)
        for (c = 0; c < C; c++)
            if (g[r * C + c])
                pos[m++] = r;
    cost = spread(pos, m);
    m = 0;
    for (c = 0; c < C; c++)
        for (r = 0; r < R; r++)
            if (g[r * C + c])
                pos[m++] = c;
    return cost + spread(pos, m);
}
```

<details><summary>Full program</summary>

```c title="meeting.c"
#include <stdio.h>

/* p[0..m-1] is sorted. The total distance from
   every p[i] to the middle one equals the gaps of
   the pairs (first, last), (second, second last)
   ... added up, because each pair adds the same
   amount for any target between its two ends. */
static int spread(const int p[], int m)
{
    int i, s = 0;
    for (i = 0; i < m / 2; i++)
        s += p[m - 1 - i] - p[i];
    return s;
}

/* g is an R x C grid stored row by row, 1 marks
   a friend's home. Smallest total walking (one
   step up, down, left or right at a time) for all
   friends to meet in one cell. pos is room for
   R * C numbers. */
int meeting_cost(const int g[], int R, int C,
                 int pos[])
{
    int r, c, m = 0, cost;
    for (r = 0; r < R; r++)
        for (c = 0; c < C; c++)
            if (g[r * C + c])
                pos[m++] = r;
    cost = spread(pos, m);
    m = 0;
    for (c = 0; c < C; c++)
        for (r = 0; r < R; r++)
            if (g[r * C + c])
                pos[m++] = c;
    return cost + spread(pos, m);
}

int main(void)
{
    int g[] = {
        0, 1, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0,
        1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 1
    };
    int pos[35];
    printf("total walking: %d\n",
           meeting_cost(g, 5, 7, pos));
    return 0;
}
```

</details>

```text id="lc296-out" output-of="meeting.c"
total walking: 17
```

<SeeLink src="verify/see/meeting.c" output="lc296-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc296-trace}

The trace prints the lists, the pairs and each friend's walk for our grid.

Scanning row by row finds the homes in rows 0, 0, 2, 3 and 4, so the list is 0 0 2 3 4. The first pair is the last and first elements, 4 and 0, with gap $4 - 0 = 4$. The second pair is 3 and 0, with gap $3 - 0 = 3$. The element in the middle, 2, has no partner and adds nothing. The row part is $4 + 3 = 7$, and the best meeting row is 2.

Scanning column by column gives the list 0 1 3 5 6. The first pair is 6 and 0, with gap 6. The second pair is 5 and 1, with gap 4. The middle element is 3. The column part is $6 + 4 = 10$, and the best meeting column is 3.

The meeting cell is therefore row 2, column 3, which happens to be a home, and the total is $7 + 10 = 17$. The last lines of the trace confirm this by walking each friend there. The home (0, 1) walks $2 + 2 = 4$ steps, (0, 5) walks $2 + 2 = 4$, (2, 3) walks 0, (3, 0) walks $1 + 3 = 4$ and (4, 6) walks $2 + 3 = 5$. The running totals are 4, 8, 8, 12 and 17, matching the answer.

<details><summary>Trace of the run</summary>

```text id="lc296-trace" output-of="meeting_trace.c"
rows of the homes, scanning row by row: 0 0 2 3 4
  pair 0: p[4] - p[0] = 4 - 0 = 4
  pair 1: p[3] - p[1] = 3 - 0 = 3
  middle p[2] = 2, row spread = 7
columns of the homes, scanning column by column: 0 1 3 5 6
  pair 0: p[4] - p[0] = 6 - 0 = 6
  pair 1: p[3] - p[1] = 5 - 1 = 4
  middle p[2] = 3, column spread = 10
meeting cell (row 2, column 3), total = 7 + 10 = 17
  home (0, 1) walks 4, running total 4
  home (0, 5) walks 4, running total 8
  home (2, 3) walks 0, running total 8
  home (3, 0) walks 4, running total 12
  home (4, 6) walks 5, running total 17
```

</details>

### Cost and edge cases {#lc296-cost}

**Time.** Each of the two scans visits R * C cells, and each pair loop runs at most `m / 2` times with $m \le R \cdot C$. The total is about $2 \cdot R \cdot C + R \cdot C$ steps, which is $O(R \cdot C)$. For the 200 by 200 town that is 120000 steps, compared with $1.6 \cdot 10^9$ for the brute force. The sum of the walking is at most $m \cdot (R + C)$, which is at most $40000 \cdot 400 = 1.6 \cdot 10^7$ here, so an int is large enough.

**Space.** The scratch array `pos` holds up to R * C numbers, so the space is $O(R \cdot C)$, and $O(m)$ is the amount really used.

**Edge cases.** The cases below were run against the brute force and agree with it.

- No homes, for example a 2 by 2 grid of zeros: `m` is 0, both loops do nothing and the answer is 0.
- One home: the list has one element, `m / 2` is 0, nothing is added, and the answer is 0 because that friend stays at home.
- Every cell is a home: in a 2 by 2 grid the rows are 0 0 1 1 and the columns are 0 0 1 1, each list has gaps 1 and 1, and the answer is $2 + 2 = 4$.
- Two friends at the two ends of a 1 by 6 grid: the only pair has gap 5, and every cell between them gives 5. The same holds for a 6 by 1 grid. With an even number of homes the best cell is not unique, and `spread` does not need to pick one.
- The meeting cell can be an empty cell. The answer only needs the median row and the median column, and they need not meet at a home.

> [!NOTE] Interview corner
> **What to say aloud.** "Walking distance is the sum of a row difference and a column difference, so I solve two one-dimensional problems. On a line the best meeting point is the median, because the outermost pair costs the same anywhere between its two ends. Scanning rows in order and then columns in order gives both lists already sorted, so no sort is needed and the time is $O(R \cdot C)$."
>
> **Usual follow-ups.**
> - Some cells are blocked. The distances are no longer Manhattan distances, so you need a breadth-first search from every home, which is a different problem.
> - The homes have weights, for example families of different sizes. Use the weighted median, the first point where the running weight reaches half of the total.
> - A different distance. For straight-line distance there is no closed form, and for the maximum of the row and column differences you rotate the coordinates.
> - Without a grid, with homes given as a list of pairs. Sort the rows, sort the columns and apply `spread` to each; the time becomes $O(m \log m)$.
>
> **Classic mistakes.**
> - Using the average row and the average column instead of the medians.
> - Collecting the columns in the row-by-row scan. That list is not sorted, so the pair gaps are wrong.
> - Mixing rows and columns into one list.
> - Looping over `m / 2 + 1` pairs, or forgetting that the middle element of an odd list has no partner.
> - Forgetting the case of zero or one home.

## What to remember about meeting points {#summary}

Manhattan distance separates into a row part and a column part, so a two-dimensional meeting problem becomes two problems on a line. On a line the median is the best meeting point, and the minimum total is the sum of the gaps between the smallest and largest, the second smallest and second largest, and so on. A row-major scan gives the rows already sorted and a column-major scan gives the columns already sorted, so the whole solution is two scans of the grid and runs in $O(R \cdot C)$ time.

<Quiz id="q3" />

<Quiz id="q4" />
