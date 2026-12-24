---
title: "Monotonic Stack, Round 2, 7: Largest Rectangle of Ones in a Grid"
slug: "monotonic-stack-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the largest rectangle that contains only ones in a grid of zeros and ones. Each row becomes the floor of a bar chart, and the histogram routine from the previous chapter solves every row in linear time."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 237
teaches: [lc85-maximal-rectangle]
mentions: [multi-source-bfs-on-grid]
prerequisites: [dsa-queues, monotonic-stack-and-queue, monotonic-stack-problems-6]
merged_from: []
---

The [previous chapter](/monotonic-stack-problems-6#lc84) found the largest rectangle under a bar chart with a monotonic stack of bar positions. A bar is popped when the first lower bar arrives, and at that moment the bar below it on the stack and the arriving bar are exactly its left and right boundaries. The [theory chapter](/monotonic-stack-and-queue#histogram) explains why this takes time proportional to the number of bars. This chapter has one problem, and it reuses that routine unchanged: a grid of zeros and ones is turned into a sequence of bar charts, one per row.

## Biggest rectangle of ones {#lc85}

Practise it on LeetCode: 85. Maximal Rectangle.

A grid has `rows` rows and `cols` columns, and every cell holds 0 or 1. A rectangle is a block of whole rows and whole columns with its sides along the grid lines. The task is to find the largest rectangle whose cells are all 1 and to report its area, which is its number of cells. When the grid has no 1, the answer is 0.

Our example has 4 rows and 5 columns, and its rows are read from top to bottom:

```text
1 0 1 0 1
1 1 1 1 0
0 1 1 1 1
1 1 1 1 0
```

The answer is 9. The rectangle covers rows 1 to 3 and columns 1 to 3, counting from 0, and it is a block of 3 by 3 ones. No rectangle of area 8 exists. Rows 1 and 2 over columns 0 to 3 would have area 8, but the cell in row 2, column 0 is a 0. Rows 2 and 3 over columns 1 to 4 would also have area 8, but row 3, column 4 is a 0.

### Brute force {#lc85-brute}

A rectangle is named by its top left corner and its bottom right corner. The brute force tries every pair of corners, checks the cells of each rectangle one by one, and remembers the largest area that passed. The program below compares the area with the best so far before scanning the cells, so it only scans rectangles that could still win.

Count the work for a grid of 200 rows and 200 columns. The number of ways to choose two rows (equal rows allowed) is about $200^2/2$, and the same holds for columns, so there are roughly 400 million rectangles. Each one can need a scan of up to 40,000 cells. Even the improved idea of fixing a pair of rows and growing a run of columns that are all ones between them costs about $\text{rows}^2 \cdot \text{cols}$ steps, which is 8 million here. That is acceptable for this size, and the next sections reach $\text{rows} \cdot \text{cols}$, which is 40,000.

<details><summary>Brute force program</summary>

```c title="ones_rect_brute.c"
#include <stdio.h>

/* 1 when every cell of rows r1..r2, columns c1..c2 is '1' */
static int all_ones(const char *g[], int r1, int c1,
                    int r2, int c2)
{
    int r, c;
    for (r = r1; r <= r2; r++)
        for (c = c1; c <= c2; c++)
            if (g[r][c] != '1')
                return 0;
    return 1;
}

/* Brute force: every rectangle, named by its top left
   corner (r1, c1) and bottom right corner (r2, c2), is
   checked cell by cell. About rows^2 cols^2 / 4
   rectangles, up to rows * cols cells each. */
int ones_rect_brute(const char *g[],
                    int rows, int cols)
{
    int r1, c1, r2, c2, hgt, area, best = 0;
    for (r1 = 0; r1 < rows; r1++)
        for (c1 = 0; c1 < cols; c1++)
            for (r2 = r1; r2 < rows; r2++) {
                hgt = r2 - r1 + 1;
                for (c2 = c1; c2 < cols; c2++) {
                    area = hgt * (c2 - c1 + 1);
                    if (area > best &&
                        all_ones(g, r1, c1, r2, c2))
                        best = area;
                }
            }
    return best;
}

int main(void)
{
    const char *g[] = {"10101", "11110", "01111", "11110"};
    printf("largest rectangle of ones: %d\n", ones_rect_brute(g, 4, 5));
    return 0;
}
```

```text output-of="ones_rect_brute.c"
largest rectangle of ones: 9
```

</details>

### The key observation {#lc85-idea}

Look only at the last row of the example, `1 1 1 1 0`. Above every cell of that row, count the ones that stand in an unbroken stack in the same column, ending at that row. The counts are 1, 3, 4, 3 and 0. They form a bar chart whose floor is the last row.

The observation is that every rectangle of ones whose bottom edge lies on this row fits under that bar chart. A rectangle of ones that ends at this row can only cover columns where the stack of ones reaches at least as high as the rectangle, so its height is limited by the shortest bar it spans. Conversely, any rectangle under the bars consists of ones only. So the largest rectangle of ones with its bottom on this row is the largest rectangle under the bars, which is the problem of the previous chapter.

Every rectangle of ones has some bottom row. It is therefore enough to build the bar chart for each row in turn, solve it, and keep the largest answer.

The bar heights of one row come from the row above in a single step. If the cell is 1, the stack in that column grows by one, so the height becomes the old height plus 1. If the cell is 0, the stack is broken, and the height drops to 0, because no rectangle of ones can reach through a 0.

<Quiz id="q1" />

### The solution in C {#lc85-code}

The function `hist_rect` is the one from the previous chapter, copied without change; it appears in the full program below. The function `ones_rect` keeps one array `h` of column heights. For each row it first updates every height from the character in the grid, then calls `hist_rect` on the `cols` heights, and keeps the largest area seen.

```c id="lc85-core"
/* g[r] is a string of '0' and '1' of length cols; rows
   rows. Returns the area of the largest rectangle made
   of ones only. Row by row: h[c] counts the ones stacked
   on top of each other in column c that end at this row,
   so the row is the floor of a bar chart, and the best
   rectangle of ones whose bottom is this row is the
   largest rectangle under those bars. */
int ones_rect(const char *g[], int rows, int cols)
{
    int h[MAXN];
    int r, c, area, best = 0;
    for (c = 0; c < cols; c++)
        h[c] = 0;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            h[c] = g[r][c] == '1' ? h[c] + 1 : 0;
        area = hist_rect(h, cols);
        if (area > best)
            best = area;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="ones_rect.c"
#include <stdio.h>

#define MAXN 100

/* The previous episode's function, unchanged: the largest
   rectangle under bars of heights h[0..n-1]. */
int hist_rect(const int h[], int n)
{
    int st[MAXN + 1];
    int top = 0, i, best = 0;
    for (i = 0; i <= n; i++) {
        int cur = i < n ? h[i] : 0;
        while (top > 0 && h[st[top - 1]] >= cur) {
            int k = st[--top];
            int left = top > 0 ? st[top - 1] : -1;
            int area = h[k] * (i - left - 1);
            if (area > best)
                best = area;
        }
        st[top++] = i;
    }
    return best;
}

/* g[r] is a string of '0' and '1' of length cols; rows
   rows. Returns the area of the largest rectangle made
   of ones only. Row by row: h[c] counts the ones stacked
   on top of each other in column c that end at this row,
   so the row is the floor of a bar chart, and the best
   rectangle of ones whose bottom is this row is the
   largest rectangle under those bars. */
int ones_rect(const char *g[], int rows, int cols)
{
    int h[MAXN];
    int r, c, area, best = 0;
    for (c = 0; c < cols; c++)
        h[c] = 0;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            h[c] = g[r][c] == '1' ? h[c] + 1 : 0;
        area = hist_rect(h, cols);
        if (area > best)
            best = area;
    }
    return best;
}

int main(void)
{
    const char *g[] = {"10101", "11110", "01111", "11110"};
    printf("largest rectangle of ones: %d\n", ones_rect(g, 4, 5));
    return 0;
}
```

</details>

```text id="lc85-out" output-of="ones_rect.c"
largest rectangle of ones: 9
```

<SeeLink src="verify/see/ones_rect.c" output="lc85-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc85-trace}

The trace follows the four rows of the example. After each row the heights are listed, followed by the pops that `hist_rect` makes. In a line such as `pop 2 (h=4), left=1, width=1`, the number after `pop` is a column, `left` is the column of the bar now below it on the stack (or -1 when the stack is empty), and the width is `i - left - 1`.

Row 0 is `10101`, so the heights are 1, 0, 1, 0, 1. Every 1 sits alone, with a 0 on each side, so every bar is one cell wide and the best area is 1. The pops of zero-height bars give area 0.

Row 1 is `11110`. The columns that had a 1 above them grow, and the zero in column 4 resets that column. The heights are 2, 1, 2, 1, 0. When the bar of height 1 in column 1 is popped, the stack below it is empty, so it spans three columns and its area is 3. The bar of height 1 in column 3 is popped by the 0 at position 4. It reaches back to the left edge, so it spans 4 columns and gives 4. The best for this row is 4.

Row 2 is `01111`. Column 0 holds a 0 and resets to 0, and the other columns grow, so the heights are 0, 2, 3, 2, 1. The bar of height 2 in column 3 is popped when the shorter bar of height 1 arrives, and the column below it on the stack is 0, which has height 0. It therefore spans columns 1 to 3, a width of 3, and the area is 6. The best for this row is 6.

Row 3 is `11110`, and the heights are 1, 3, 4, 3, 0. The bar of height 4 is popped first by the equal-or-lower bar of height 3 that follows it, giving area 4. Then the bar of height 3 in column 1 is also popped, because the stack pops while the top is at least as high as the arriving bar. It gets width 2 and area 6. When the 0 in column 4 arrives, the bar of height 3 in column 3 is popped with the stack holding only column 0 below it. Its width is 3, from column 1 to column 3, and its area is 9. This is the answer for the whole grid. The last pops, of heights 1 and 0, give 4 and 0.

The four rows give the row bests 1, 4, 6 and 9, and the largest of them is 9. It comes from row 3, with the heights 3, 4, 3 over columns 1 to 3 supporting a block 3 wide and 3 high.

<details><summary>Trace of the run</summary>

```text id="lc85-trace" output-of="ones_rect_trace.c"
grid, 4 rows of 5:
  10101
  11110
  01111
  11110
start: h=[0 0 0 0 0] best=0
row 0 = 10101: h=[1 0 1 0 1] (a '1' adds 1 to the column, a '0' resets it)
    i=1 cur=0: pop 0 (h=1), left=-1, width=1, area=1*1=1, row best = 1
    i=3 cur=0: pop 2 (h=1), left=1, width=1, area=1*1=1, row best stays 1
    i=3 cur=0: pop 1 (h=0), left=-1, width=3, area=0*3=0, row best stays 1
    i=5 cur=0: pop 4 (h=1), left=3, width=1, area=1*1=1, row best stays 1
    i=5 cur=0: pop 3 (h=0), left=-1, width=5, area=0*5=0, row best stays 1
  hist_rect(h, 5) = 1, best = 1
row 1 = 11110: h=[2 1 2 1 0] (a '1' adds 1 to the column, a '0' resets it)
    i=1 cur=1: pop 0 (h=2), left=-1, width=1, area=2*1=2, row best = 2
    i=3 cur=1: pop 2 (h=2), left=1, width=1, area=2*1=2, row best stays 2
    i=3 cur=1: pop 1 (h=1), left=-1, width=3, area=1*3=3, row best = 3
    i=4 cur=0: pop 3 (h=1), left=-1, width=4, area=1*4=4, row best = 4
    i=5 cur=0: pop 4 (h=0), left=-1, width=5, area=0*5=0, row best stays 4
  hist_rect(h, 5) = 4, best = 4
row 2 = 01111: h=[0 2 3 2 1] (a '1' adds 1 to the column, a '0' resets it)
    i=3 cur=2: pop 2 (h=3), left=1, width=1, area=3*1=3, row best = 3
    i=3 cur=2: pop 1 (h=2), left=0, width=2, area=2*2=4, row best = 4
    i=4 cur=1: pop 3 (h=2), left=0, width=3, area=2*3=6, row best = 6
    i=5 cur=0: pop 4 (h=1), left=0, width=4, area=1*4=4, row best stays 6
    i=5 cur=0: pop 0 (h=0), left=-1, width=5, area=0*5=0, row best stays 6
  hist_rect(h, 5) = 6, best = 6
row 3 = 11110: h=[1 3 4 3 0] (a '1' adds 1 to the column, a '0' resets it)
    i=3 cur=3: pop 2 (h=4), left=1, width=1, area=4*1=4, row best = 4
    i=3 cur=3: pop 1 (h=3), left=0, width=2, area=3*2=6, row best = 6
    i=4 cur=0: pop 3 (h=3), left=0, width=3, area=3*3=9, row best = 9
    i=4 cur=0: pop 0 (h=1), left=-1, width=4, area=1*4=4, row best stays 9
    i=5 cur=0: pop 4 (h=0), left=-1, width=5, area=0*5=0, row best stays 9
  hist_rect(h, 5) = 9, best = 9
return best = 9
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc85-cost}

**Time.** For each of the `rows` rows, updating the heights costs `cols` steps of constant work. Then `hist_rect` runs once on `cols` bars. Each bar is pushed once and popped once, so the call costs time proportional to `cols`. The total is $\Theta(\text{rows} \cdot \text{cols})$, which means that every cell of the grid is handled a constant number of times. For the 200 by 200 grid this is about 40,000 steps, compared with hundreds of millions for the brute force.

**Space.** The array `h` holds `cols` heights, and the stack inside `hist_rect` holds at most `cols + 1` positions. The extra memory is $O(\text{cols})$. The grid itself can be read one row at a time, because the heights of a row depend only on the heights of the previous row and the current row of characters.

**Edge cases.**

- An empty grid, with no rows, never enters the row loop and returns 0.
- A grid of only zeros keeps every height at 0, so every area is 0 and the answer is 0.
- A single cell holding 1 gives 1.
- A grid of all ones with 3 rows and 4 columns gives 12: the heights grow 1, 2, 3 in every column, and the last row is a flat chart of four bars of height 3.
- A single row such as `0110111` reduces to the longest run of ones, which is 3.
- A single column holding 1, 1, 0, 1 from top to bottom reduces to the longest vertical run, which is 2.
- A diagonal of ones, with a 0 elsewhere, gives 1.

The code reads the grid as strings of the characters `'0'` and `'1'`, and it keeps heights in an array of 100 entries, so it accepts grids of up to 100 columns. The largest possible area is rows times columns, which is far below the limit of an `int` for any grid that fits in memory.

<Quiz id="q4" />

> [!NOTE] Interview corner
> **What to say aloud.** Start with the brute force: every rectangle named by its two corners, checked cell by cell, which is far too slow. Then give the observation: take each row as the floor, and let the height of a column be the length of the unbroken run of ones above that cell. The best rectangle of ones whose bottom is this row is the largest rectangle under those heights, which a monotonic stack finds in time proportional to the number of columns. Finally, say how the heights are updated, plus 1 for a 1 and reset to 0 for a 0, and state the total: time proportional to rows times columns and extra memory proportional to the number of columns. Then walk the example.
>
> **Usual follow-ups.**
> - The largest square of ones. A simpler table works: the side of the largest square ending at a cell is 1 plus the smallest of the sides at the cell above, to the left and diagonally up-left, when the cell holds 1.
> - Counting all rectangles of ones. The heights stay the same, and the stack also carries counts.
> - A solution without a stack. Keep for each column its height and the leftmost and rightmost columns its bar can stretch to, and update the three arrays from the previous row.
> - Memory for a huge grid. Only one row of heights is needed, so the grid can be streamed row by row.
> - Why not rebuild the heights from scratch for each row. That is correct but costs rows squared times cols.
>
> **Classic mistakes.**
> - Forgetting to reset the height at a 0. Heights then keep growing across zeros, and rectangles with holes are counted.
> - Using only the current row, which forgets the rows above.
> - Calling `hist_rect` with `cols - 1` bars, which loses the last column.
> - Comparing the character with the number 1 in `g[r][c] == 1`. The character `'1'` has a different value, so the test is never true.
> - Returning the best area of the last row instead of the best over all rows.

## The pattern in one line {#closing}

A grid problem about the largest block of ones was reduced to a problem already solved. Each row is the floor of a bar chart whose bar heights count the unbroken ones above, a 0 resets a height, and the histogram routine with its monotonic stack gives the best rectangle for that floor. The answer is the best over the rows. The time is proportional to the number of cells, and the extra memory to the number of columns. The next chapter closes the pattern with a falling stack that counts how many people each person in a line can see.

<Quiz id="q5" />
