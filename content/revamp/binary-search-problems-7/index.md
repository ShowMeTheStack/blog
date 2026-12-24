---
title: "Binary Search, Round 2, 7: Staircase Search in a Sorted Grid and Window of Closest Values"
slug: "binary-search-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary-search problems: finding a value in a grid whose rows and columns are both sorted, by walking in from a corner, and finding the k values closest to a target in a sorted list, by searching for the start of the window."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 184
teaches: [lc240-search-a-2d-matrix-ii, lc658-find-k-closest-elements]
mentions: [binary-search, sorted-precondition, search-insert-position, binary-search-on-answer]
prerequisites: [binary-search, binary-search-problems-6]
merged_from: []
---

[Binary search](/binary-search) keeps a range that must contain the answer and halves it with one comparison. The first round of binary-search problems used it for the plain sorted search, the [lower bound](/binary-search#lower-upper), the first and last position of a value, square roots, guessing an answer by halving, and rotated arrays. The previous chapter ended with a grid in which every row starts above the end of the row before. Such a grid reads as one sorted line, so [one binary search](/binary-search-problems-6#lc74) over the flattened index finds a value in it.

This chapter has two problems in which the sorted order is less direct. In the first, a grid is sorted along every row and down every column, and no single line exists, so a comparison has to discard a whole row or a whole column instead of half of a range. In the second, the sorted list is searched for the start of a window of $k$ values, because a yes/no question about window starts changes its answer only once, and that is all binary search needs.

## Find a number in a grid sorted both ways {#lc240}

Practise it on LeetCode: 240. Search a 2D Matrix II.

A grid has $m$ rows and $n$ columns of integers. Every row increases from left to right and every column increases from top to bottom; equal values are allowed. Given a target, we must say whether it occurs in the grid and, if it does, report its row and column, counted from 0. In the examples $m$ and $n$ are at most 300.

Our grid has 5 rows and 5 columns:

```text
 2   5   9  14  20
 4   8  12  18  23
 7  11  15  21  27
10  16  19  25  31
13  22  26  30  36
```

We look for 19, which sits at row 3, column 2, and for 17, which is absent. The grid is not one sorted list. The 14 at the end of row 0 is larger than the 13 at the start of row 4, so reading the rows one after another does not give an increasing sequence, and the single binary search of the previous chapter does not apply.

### Brute force {#lc240-brute}

The brute force looks at every cell, row by row, until it finds the target. A grid of $m$ rows and $n$ columns costs $m \cdot n$ reads when the target is absent. In our grid the target 19 is found after 18 reads, and the absent 17 needs all 25. With $m = n = 300$ this is 90000 reads. The program never uses the order of the grid.

<details><summary>Brute force program</summary>

```c title="grid_find_brute.c"
#include <stdio.h>
#ifndef COLS
#define COLS 5
#endif

/* Brute force: look at every cell, row by row. m * n steps. */
int grid_find_brute(int a[][COLS], int m, int n,
                    int target, int *r, int *c)
{
    int i, j;
    for (i = 0; i < m; i++)
        for (j = 0; j < n; j++)
            if (a[i][j] == target) {
                *r = i;
                *c = j;
                return 1;
            }
    return 0;
}

int main(void)
{
    int a[5][COLS] = {{2, 5, 9, 14, 20}, {4, 8, 12, 18, 23},
                      {7, 11, 15, 21, 27}, {10, 16, 19, 25, 31},
                      {13, 22, 26, 30, 36}};
    int r, c;
    if (grid_find_brute(a, 5, 5, 19, &r, &c))
        printf("found at row %d, column %d\n", r, c);
    else
        printf("not found\n");
    if (grid_find_brute(a, 5, 5, 17, &r, &c))
        printf("found at row %d, column %d\n", r, c);
    else
        printf("not found\n");
    return 0;
}
```

```text output-of="grid_find_brute.c"
found at row 3, column 2
not found
```

</details>

### The key observation {#lc240-idea}

Stand at the top right corner. Everything to its left in the same row is smaller, because the row increases to the right. Everything below it in the same column is larger, because the column increases downwards. So one comparison with the corner value $v$ settles a whole line:

- If $v$ is larger than the target, the target cannot be anywhere in this column, since every cell below $v$ is larger still. The column is out, and we move one column to the left.
- If $v$ is smaller than the target, the target cannot be anywhere in this row, since every cell to the left of $v$ is smaller still. The row is out, and we move one row down.
- If $v$ equals the target, we are done.

After either move we stand at the top right corner of a smaller grid, which is the same situation again. The invariant is that if the target is in the grid at all, it lies in the rows from $i$ down to the last row and in the columns from 0 up to $j$. The top left corner would not work: from there the cells to the right and the cells below are both larger, so a comparison could discard nothing. The bottom left corner works as well, with the two moves mirrored.

### The solution in C {#lc240-code}

The function starts at row `i = 0` and column `j = n - 1`. The loop runs while the position is still inside the grid, that is while `i < m` and `j >= 0`. If the cell holds the target, the function stores its row and column through the pointers `r` and `c` and returns 1. If the cell is larger than the target, `j--` removes the column; otherwise `i++` removes the row. When the position leaves the grid, every row and column has been ruled out and the function returns 0. The macro `COLS` is the fixed width of the array that C needs in the parameter type, and `n` may be smaller than it.

```c id="lc240-core"
#ifndef COLS
#define COLS 5
#endif

/* a has m rows and n columns (n <= COLS). Every row increases from
   left to right and every column increases from top to bottom.
   Looks for target; returns 1 and its row and column (from 0) in
   *r and *c, or returns 0. Starts at the top right corner. */
int grid_find(int a[][COLS], int m, int n,
              int target, int *r, int *c)
{
    int i = 0, j = n - 1;
    while (i < m && j >= 0) {
        if (a[i][j] == target) {
            *r = i;
            *c = j;
            return 1;
        }
        if (a[i][j] > target)
            j--; /* column j is out */
        else
            i++; /* row i is out */
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="grid_find.c"
#include <stdio.h>
#ifndef COLS
#define COLS 5
#endif

/* a has m rows and n columns (n <= COLS). Every row increases from
   left to right and every column increases from top to bottom.
   Looks for target; returns 1 and its row and column (from 0) in
   *r and *c, or returns 0. Starts at the top right corner. */
int grid_find(int a[][COLS], int m, int n,
              int target, int *r, int *c)
{
    int i = 0, j = n - 1;
    while (i < m && j >= 0) {
        if (a[i][j] == target) {
            *r = i;
            *c = j;
            return 1;
        }
        if (a[i][j] > target)
            j--; /* column j is out */
        else
            i++; /* row i is out */
    }
    return 0;
}

int main(void)
{
    int a[5][COLS] = {{2, 5, 9, 14, 20}, {4, 8, 12, 18, 23},
                      {7, 11, 15, 21, 27}, {10, 16, 19, 25, 31},
                      {13, 22, 26, 30, 36}};
    int r, c;
    if (grid_find(a, 5, 5, 19, &r, &c))
        printf("found at row %d, column %d\n", r, c);
    else
        printf("not found\n");
    if (grid_find(a, 5, 5, 17, &r, &c))
        printf("found at row %d, column %d\n", r, c);
    else
        printf("not found\n");
    return 0;
}
```

</details>

```text id="lc240-out" output-of="grid_find.c"
found at row 3, column 2
not found
```

<SeeLink src="verify/see/grid_find.c" output="lc240-out" label="Step through this in See" />

### Trace on our example {#lc240-trace}

For the target 19 the walk starts at the corner, which holds 20.

1. The cell (0, 4) holds 20, which is larger than 19. Column 4 is out and `j` becomes 3.
2. The cell (0, 3) holds 14, which is smaller. Row 0 is out and `i` becomes 1.
3. The cell (1, 3) holds 18, which is smaller, so `i` becomes 2.
4. The cell (2, 3) holds 21, which is larger, so `j` becomes 2.
5. The cell (2, 2) holds 15, which is smaller, so `i` becomes 3.
6. The cell (3, 2) holds 19, the target. The answer is row 3, column 2 after 6 reads.

The path goes down and to the left, like the edge of a staircase. For the absent 17 the walk takes the same first two steps and then reads 18, 12, 15, 19, 16, 22 and 13 in turn. After the read of 13 in row 4 the row is out, `i` becomes 5, and the loop ends with no match after 9 reads. The full trace is in the box below.

<details><summary>Trace of the run</summary>

```text id="lc240-trace" output-of="grid_find_trace.c"
target 19, start at the top right: i = 0, j = 4
step 1: i = 0, j = 4, a[i][j] = 20 > 19, column 4 has only bigger values below, j goes left to 3
step 2: i = 0, j = 3, a[i][j] = 14 < 19, row 0 has only smaller values to the left, i goes down to 1
step 3: i = 1, j = 3, a[i][j] = 18 < 19, row 1 has only smaller values to the left, i goes down to 2
step 4: i = 2, j = 3, a[i][j] = 21 > 19, column 3 has only bigger values below, j goes left to 2
step 5: i = 2, j = 2, a[i][j] = 15 < 19, row 2 has only smaller values to the left, i goes down to 3
step 6: i = 3, j = 2, a[i][j] = 19 == 19, found
found at row 3, column 2

target 17, start at the top right: i = 0, j = 4
step 1: i = 0, j = 4, a[i][j] = 20 > 17, column 4 has only bigger values below, j goes left to 3
step 2: i = 0, j = 3, a[i][j] = 14 < 17, row 0 has only smaller values to the left, i goes down to 1
step 3: i = 1, j = 3, a[i][j] = 18 > 17, column 3 has only bigger values below, j goes left to 2
step 4: i = 1, j = 2, a[i][j] = 12 < 17, row 1 has only smaller values to the left, i goes down to 2
step 5: i = 2, j = 2, a[i][j] = 15 < 17, row 2 has only smaller values to the left, i goes down to 3
step 6: i = 3, j = 2, a[i][j] = 19 > 17, column 2 has only bigger values below, j goes left to 1
step 7: i = 3, j = 1, a[i][j] = 16 < 17, row 3 has only smaller values to the left, i goes down to 4
step 8: i = 4, j = 1, a[i][j] = 22 > 17, column 1 has only bigger values below, j goes left to 0
step 9: i = 4, j = 0, a[i][j] = 13 < 17, row 4 has only smaller values to the left, i goes down to 5
left the grid: i = 5, j = 0
not found
```

</details>

### Cost and edge cases {#lc240-cost}

Every step moves exactly one of the two indices by one: `i` only grows and `j` only shrinks. Look at the quantity $i + (n - 1 - j)$. It is 0 at the start and grows by exactly 1 in each step. While the position is inside the grid, $i \le m - 1$ and $n - 1 - j \le n - 1$, so the quantity is at most $m + n - 2$. It therefore takes at most $m + n - 1$ different values, and the walk reads at most $m + n - 1$ cells. For our 5 by 5 grid this is 9, and the absent target 17 uses all 9. The time is $O(m + n)$ and the extra space is $O(1)$. For a 300 by 300 grid the walk needs at most 599 reads, against 90000 for the brute force.

Edge cases:

- An empty grid, with $m = 0$ or $n = 0$. The loop condition is false at once, so the function returns 0 and never reads `a[0][n - 1]`.
- A single cell. The first read decides the answer.
- All values equal, such as two rows of 7 7 7 with the target 7. The walk finds the cell at row 0, column 2, while the brute force reports row 0, column 0. Both are correct, because any cell that holds the target is a valid answer.
- Negative values, which behave like any other value, since only comparisons are used.
- A target below every value, which moves `j` left until it is $-1$, and a target above every value, which moves `i` down until it is $m$. Both end the loop with 0.

> [!NOTE] Interview corner
> **Say aloud.** "Rows and columns are both sorted, so I start at the top right corner. If the corner is larger than the target, its whole column is out and I go left. If it is smaller, its whole row is out and I go down. Each step removes one row or one column, so there are at most $m + n - 1$ steps. The time is $O(m + n)$ and the space is $O(1)$."
>
> **Usual follow-ups.**
> - Why not start at the top left? Both moves would lead to larger values, so a comparison could not discard anything.
> - Can the walk start at the bottom left? Yes, with the two moves mirrored: a larger value moves up and a smaller value moves right.
> - What if every row starts above the end of the row before? Then the grid is one sorted list and a single binary search over the flattened index takes $O(\log(mn))$ time, as in the previous chapter.
> - Can we do better than $O(m + n)$ for this grid? Binary searching every row costs $O(m \log n)$, which is better only when $m$ is much smaller than $n$.
>
> **Classic mistakes.** Starting at the top left corner. Mixing up `a[i][j]` and `a[j][i]`. Reading `a[0][n - 1]` before checking that the grid is not empty. Treating the grid as one sorted list and binary searching it as a whole.

<Quiz id="q1" />

<Quiz id="q2" />

## The k values closest to a target in a sorted list {#lc658}

Practise it on LeetCode: 658. Find K Closest Elements.

We have a sorted list `a` of $n$ integers, where repeats are allowed, a whole number $k$ with $1 \le k \le n$, and a target $x$ that need not be in the list. We must return the $k$ values of the list that are closest to $x$, in increasing order. Closest means the smallest $|a[i] - x|$. When two values are equally close, the smaller value wins. Values and $x$ lie between $-10^9$ and $10^9$, so every difference fits in an `int`. The list may hold up to 10000 values.

Our list is `1 3 5 8 12 15 19 24`, with $n = 8$, $k = 3$ and $x = 10$. The distances to 10 are 9, 7, 5, 2, 2, 5, 9 and 14. The values 8 and 12 are the closest, both at distance 2. For the third place, 5 and 15 are both at distance 5, and the tie goes to the smaller value, 5. The answer is `5 8 12`.

The $k$ closest values always sit next to each other in the list. Suppose a value inside the window were left out while a value farther from $x$ were kept; then swapping them would give a closer set, so the chosen set would not have been the closest one. The answer is therefore a window of $k$ neighbouring cells, and the only open question is where the window starts.

### Brute force {#lc658-brute}

The brute force ranks every value. Value $i$ is chosen when fewer than $k$ values beat it, where value $j$ beats value $i$ if it is closer to $x$, or equally close and earlier in the list, which means smaller. Two nested loops over the list give $n^2$ distance comparisons, which is $10^8$ for $n = 10^4$. Sorting the values by distance and taking the first $k$ costs $O(n \log n)$, but it also ignores that the list is already sorted.

<details><summary>Brute force program</summary>

```c title="closest_k_brute.c"
#include <stdio.h>

/* Brute force. a[0..n-1] is sorted. Value i is chosen when fewer
   than k values beat it: j beats i when it is closer to x, or as
   close and earlier (so smaller). Writes the chosen values, in
   order, into out and returns how many: always k. n * n steps. */
int closest_k_brute(const int a[], int n,
                    int k, int x, int out[])
{
    int i, j, m = 0, di, dj, beats;
    for (i = 0; i < n; i++) {
        di = a[i] > x ? a[i] - x : x - a[i];
        beats = 0;
        for (j = 0; j < n; j++) {
            dj = a[j] > x ? a[j] - x : x - a[j];
            if (dj < di || (dj == di && j < i))
                beats++;
        }
        if (beats < k)
            out[m++] = a[i];
    }
    return m;
}

int main(void)
{
    int a[] = {1, 3, 5, 8, 12, 15, 19, 24};
    int out[8], m, i;
    m = closest_k_brute(a, 8, 3, 10, out);
    for (i = 0; i < m; i++)
        printf(i ? " %d" : "%d", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="closest_k_brute.c"
5 8 12
```

</details>

### The key observation {#lc658-idea}

The window starts at some position $s$ between 0 and $n - k$. Compare the window starting at $s$ with the window starting at $s + 1$. They share $k - 1$ values and differ at the ends: `a[s]` leaves and `a[s + k]` enters. The window at $s + 1$ is better exactly when `a[s]` is farther from $x$ than `a[s + k]`. Written with subtractions, that is the test

$$x - a[s] > a[s + k] - x.$$

This test is true for small $s$ and false from some start on, and it never goes back to true. As $s$ grows, `a[s]` grows because the list is sorted, so $x - a[s]$ only shrinks. The value `a[s + k]` also grows, so $a[s + k] - x$ only grows. A left side that shrinks and a right side that grows cannot return to "larger" once they have crossed. We therefore binary search for the first start where the test is false. A tie makes the test false, so the left window is kept, and the left window holds the smaller values, which is what the tie rule asks for.

The subtraction form matters. Taking absolute values instead, $|x - a[s]| > |a[s + k] - x|$, breaks the flip-once property when the list has repeats and $x$ lies beyond the window. For `1 5 5 5 9` with $k = 2$ and $x = 20$, the two absolute distances at $s = 1$ are both 15, so the search stays on the left and answers `5 5`. The subtraction form gives $15 > -15$, moves right, and finds the correct window `5 9`.

### The solution in C {#lc658-code}

The search runs over the start positions $0, 1, \dots, n - k$, so `hi` begins at `n - k`. Inside the loop `mid` is less than `hi`, hence `mid + k` is less than $n$ and `a[mid + k]` is always a valid read. The shape is the lower bound of the theory chapter: when the test is true, `mid` is too far left and `lo` becomes `mid + 1`; otherwise `mid` stays a candidate and `hi` becomes `mid`. The function returns the start of the window, and the caller prints the $k$ values from there.

```c id="lc658-core"
int closest_k(const int a[], int n,
              int k, int x)
{
    int lo = 0, hi = n - k, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (x - a[mid] > a[mid + k] - x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="closest_k.c"
#include <stdio.h>

/* a[0..n-1] is sorted and 1 <= k <= n. The k values closest to
   x sit next to each other in a; returns the position where that
   window starts. On a tie the smaller values win. Values and x
   lie in -10^9..10^9, so every difference fits in an int.
   a[mid] farther from x than a[mid + k]: the window must move
   right past mid; otherwise mid or a start left of it is best. */
int closest_k(const int a[], int n,
              int k, int x)
{
    int lo = 0, hi = n - k, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (x - a[mid] > a[mid + k] - x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {1, 3, 5, 8, 12, 15, 19, 24};
    int s, i;
    s = closest_k(a, 8, 3, 10);
    for (i = s; i < s + 3; i++)
        printf(i > s ? " %d" : "%d", a[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc658-out" output-of="closest_k.c"
5 8 12
```

<SeeLink src="verify/see/closest_k.c" output="lc658-out" label="Step through this in See" />

### Trace on our example {#lc658-trace}

For $k = 3$ and $x = 10$ there are $n - k + 1 = 6$ possible starts, 0 to 5, so `lo = 0` and `hi = 5`.

1. `mid = 2`. The window at 2 is `5 8 12`. We compare `x - a[2] = 5` with `a[5] - x = 5`. The test $5 > 5$ is false, so the left window wins the tie and `hi` becomes 2.
2. `mid = 1`. The window at 1 is `3 5 8`. Now `x - a[1] = 7` and `a[4] - x = 2`. The test $7 > 2$ is true, so the value 3 is the farther end and `lo` becomes 2.

The loop stops with `lo = hi = 2`, and the window is `5 8 12`, as expected. The box shows a second query with $k = 2$ and $x = 20$. There $x$ lies beyond the window, so the right side of the test is negative, for example $a[5] - x = -5$ in the first step, and the test is true each time. The start moves to 4 and then to 6, and the answer is `19 24`. A third query with $k = 8$ has `hi = 0`, so the loop does not run and the window is the whole list.

<details><summary>Trace of the run</summary>

```text id="lc658-trace" output-of="closest_k_trace.c"
closest_k(k=3, x=10): start lo=0 hi=5 (n - k)
 step 1: lo=0 hi=5 mid=2 window a[2..4] = 5 8 12, a[mid]=5 a[mid+k]=15, x - a[mid] = 5, a[mid+k] - x = 5, 5 > 5 is no -> keep a[mid], hi=2
 step 2: lo=0 hi=2 mid=1 window a[1..3] = 3 5 8, a[mid]=3 a[mid+k]=12, x - a[mid] = 7, a[mid+k] - x = 2, 7 > 2 is yes -> a[mid] is farther, lo=2
 stop: lo=hi=2, window 5 8 12
closest_k(k=2, x=20): start lo=0 hi=6 (n - k)
 step 1: lo=0 hi=6 mid=3 window a[3..4] = 8 12, a[mid]=8 a[mid+k]=15, x - a[mid] = 12, a[mid+k] - x = -5, 12 > -5 is yes -> a[mid] is farther, lo=4
 step 2: lo=4 hi=6 mid=5 window a[5..6] = 15 19, a[mid]=15 a[mid+k]=24, x - a[mid] = 5, a[mid+k] - x = 4, 5 > 4 is yes -> a[mid] is farther, lo=6
 stop: lo=hi=6, window 19 24
closest_k(k=8, x=10): start lo=0 hi=0 (n - k)
 stop: lo=hi=0, window 1 3 5 8 12 15 19 24
trace matches the real function: yes
```

</details>

### Cost and edge cases {#lc658-cost}

There are $n - k + 1$ possible starts, and every step of the loop halves the range of candidates, so the loop runs about $\log_2(n - k + 1)$ times. Each step does one pair of subtractions. For our six starts that is at most 3 steps, and the first query needed 2. Printing the $k$ values adds $k$ more steps. The time is $O(\log n + k)$ and the extra space is $O(1)$. For $n = 10^4$ the search takes about 14 steps, against $10^8$ for the brute force.

Edge cases:

- $k = n$. Then `hi = 0`, the loop does not run, and the window is the whole list.
- $k = 1$. For `a` above with $x = 10$ the answer is 8, since 8 and 12 are equally close and the smaller wins.
- $x$ below every value, such as $x = -50$. The test is always false, and the window is the first $k$ values `1 3 5`.
- $x$ above every value, such as $x = 99$. The test is always true, and `lo` reaches $n - k$, giving `15 19 24`.
- One value. Then $k = 1$ and the answer is that value.
- All values equal, such as `4 4 4 4` with $k = 2$. Any window is correct and the search returns the first.
- Negative values with a tie, such as `-9 -5 -2 0 3` with $k = 2$ and $x = -1$. The values $-2$ and 0 are both at distance 1, and the window `-2 0` is chosen.
- Values near the limits. With values and $x$ between $-10^9$ and $10^9$, a difference is at most $2 \cdot 10^9$, which still fits in an `int`, whose largest value is 2147483647. That promise is why the code may subtract.

> [!NOTE] Interview corner
> **Say aloud.** "The $k$ closest values are next to each other in a sorted list, so I only search for the start of the window, between 0 and $n - k$. Comparing `a[mid]` with `a[mid + k]` tells me whether the window must move right, and that test flips once, so a binary search finds the first start where it is false. On a tie the smaller values win, and `hi = mid` keeps the left window. The time is $O(\log n + k)$."
>
> **Usual follow-ups.**
> - Why not compare absolute values? With repeats and $x$ beyond the window the two absolute distances tie, and the search goes the wrong way. The subtraction form always flips once.
> - Is there another way? Find the insertion point of $x$ with a lower bound, then grow a window outwards one value at a time, always taking the closer neighbour, for $k$ steps. This is also $O(\log n + k)$ and needs more code.
> - What if the list is not sorted? Sort it first, which costs $O(n \log n)$.
> - What if the values can be near the limits of `int`? Then the subtractions need a wider type, or the comparison needs a safe rewriting.
>
> **Classic mistakes.** Starting with `hi = n - 1`, so that `a[mid + k]` runs past the end. Taking absolute values. Moving `lo` on a tie, which prefers the larger values. Returning the values in order of distance instead of increasing order. Selecting $k$ values one by one without noticing that the answer is a window.

<Quiz id="q3" />

<Quiz id="q4" />

## Two questions that discard more than one cell {#lessons}

Both problems turn one comparison into a large cut of the search space. In the grid, a comparison with the top right corner removes a whole row or a whole column, which gives $m + n - 1$ steps instead of $mn$. In the window problem, the thing being searched is a start position, and the yes/no test at a start flips once, which gives about $\log_2 n$ steps instead of $n^2$. A useful habit with any new problem is to ask where the information from a single comparison lands, and whether the question can be made to flip only once.

A last exercise: run the grid walk by hand for the target 31, and then for the target 1. Then run `closest_k` by hand on the same list with $k = 2$ and $x = 6$, and write down `lo`, `hi` and `mid` for every step.

<Quiz id="q5" />
