---
title: "Binary Search, Round 2, 6: The Unpaired Element in Sorted Pairs and Searching a Sorted Grid as One Line"
slug: "binary-search-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary searches on sorted data that is hiding in a different shape: the one value without a partner in an array of sorted pairs, and a key in a grid whose rows chain into one sorted line. Both run in logarithmic time."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 183
teaches: [lc540-single-element-in-a-sorted-array, lc74-search-a-2d-matrix]
mentions: [binary-search, sorted-precondition, search-insert-position, binary-search-on-answer]
prerequisites: [binary-search, binary-search-problems-5]
merged_from: []
---

Binary search keeps a range that must contain the answer, asks one question at the middle and throws away the half that cannot hold the answer. The [binary search chapter](/binary-search#invariant) proved this correct with a loop invariant, and the [previous chapter](/binary-search-problems-5) used a slope instead of a key to find a peak. The easier problems of this round were solved by the idea alone: search in a sorted array, a value's insertion place, the first and last copy, a rotated array. The two problems here ask for more care, because the sorted line is not given to us and has to be found first.

In the first problem the array is sorted in pairs, and the question at the middle is whether the pair that starts there is still intact. In the second problem a grid is read row by row and turns out to be one sorted line, so the classic loop of the [binary search chapter](/binary-search#algorithm) works on it unchanged.

## The one value without a partner {#lc540}

Practise it on LeetCode: 540. Single Element in a Sorted Array.

The array `a` holds $n$ values in non-decreasing order, and $n$ is odd. Every value appears exactly twice, except one value that appears once. Report the index of that single value, in logarithmic time.

Our example is

`2 2 3 3 5 5 7 8 8 10 10`

with $n = 11$. The pairs are (2 2), (3 3), (5 5), (8 8) and (10 10), and the value 7 stands alone at index 6. Before reading on, find the answer for `1 1 4 4 6 9 9` yourself: the single value is 6, at index 4.

### Brute force {#lc540-brute}

For each index, count how often its value occurs in the whole array, and return the first index whose count is 1. Each count is a full scan, so the work is $\Theta(n^2)$: for a thousand values that is about a million comparisons. The program below does exactly this. It does not use the sorting at all.

Two cheaper ideas are worth saying aloud before the real one. Walking along the pairs (0 and 1, then 2 and 3, and so on) until a pair breaks takes $\Theta(n)$ time. Combining all values with the bitwise exclusive or (xor) also takes $\Theta(n)$: equal values cancel each other, so the result is the single value, but it works on unsorted data and gives the value rather than the index. When an interviewer says "the array is sorted, do it in $O(\log n)$", the order has to be used.

<details><summary>Brute force program</summary>

```c title="unpaired_brute.c"
#include <stdio.h>

/* Counts how often each value occurs and returns the index
   of the one that occurs once. Does not even need the
   array to be sorted. */
int unpaired_brute(const int a[], int n)
{
    int i, j, count;
    for (i = 0; i < n; i++) {
        count = 0;
        for (j = 0; j < n; j++)
            if (a[j] == a[i])
                count++;
        if (count == 1)
            return i;
    }
    return -1;
}

int main(void)
{
    int a[] = {2, 2, 3, 3, 5, 5, 7, 8, 8, 10, 10};
    int r;
    r = unpaired_brute(a, 11);
    printf("single value %d at index %d\n", a[r], r);
    return 0;
}
```

```text output-of="unpaired_brute.c"
single value 7 at index 6
```

</details>

### The key observation {#lc540-idea}

Look at where the pairs start. Before the single value, the pairs occupy indices 0 and 1, then 2 and 3, then 4 and 5, so every pair starts at an even index. The single value shifts everything after it by one place. In our example the pairs (8 8) and (10 10) occupy indices 7 and 8, then 9 and 10, so after the single value every pair starts at an odd index.

This gives a yes or no question for every even index $i$: "is the pair starting here intact, that is, is `a[i] == a[i + 1]`?" The answer is yes for every even index left of the single value. At the index of the single value itself the answer is no, because the next value differs, and it stays no further right, because the pairs there are shifted. On our example the even indices 0, 2 and 4 say yes, and the even indices 6, 8 and 10 would say no. The answers flip once, so we can binary search for the first even index that says no. That index is the single value.

In an interview one sentence carries the idea: "Left of the single value pairs start at even indices, right of it at odd indices, so the test 'the pair at even $i$ is intact' flips once."

The single value always sits at an even index, because the part to its left holds whole pairs and so has an even length. That is why the search may look at even indices only. If the single value is the very last element, every pair is intact and the answer is the last index, which is even as well.

### The solution in C {#lc540-code}

The loop below keeps the invariant that the answer lies in `lo..hi` and that both `lo` and `hi` are even. Line by line:

- `lo = 0, hi = n - 1` starts with the whole array. Both are even, because $n$ is odd.
- `while (lo < hi)` runs while more than one candidate is left. When `lo == hi` there is exactly one, and it is the answer.
- `mid = lo + (hi - lo) / 2` is the usual middle that cannot overflow.
- `if (mid % 2 == 1) mid--;` moves `mid` one place left when it is odd, so that it is always the start of a possible pair.
- `a[mid] == a[mid + 1]` asks whether that pair is intact. The read of `a[mid + 1]` is safe: `mid` and `hi` are both even and `mid < hi`, so `mid + 1 <= hi - 1`.
- If the pair is intact, the single value lies after it, so `lo = mid + 2`. The step is 2 and not 1, which keeps `lo` even. With `lo = mid + 1` the value of `lo` would become odd, the next `mid` would be moved back to the old place, and the loop would never end.
- Otherwise `mid` may itself be the answer, so `hi = mid` and not `mid - 1`. This keeps `hi` even and keeps the answer inside the range.

```c id="lc540-core"
int unpaired(const int a[], int n)
{
    int lo = 0, hi = n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (mid % 2 == 1)
            mid--;  /* pair starts even */
        if (a[mid] == a[mid + 1])
            lo = mid + 2;  /* in step */
        else
            hi = mid;      /* step broken */
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="unpaired.c"
#include <stdio.h>

/* a[0..n-1] is sorted, n is odd, and every value appears
   exactly twice except one value that appears once.
   Returns the index of that single value. */
int unpaired(const int a[], int n)
{
    int lo = 0, hi = n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (mid % 2 == 1)
            mid--;  /* pair starts even */
        if (a[mid] == a[mid + 1])
            lo = mid + 2;  /* in step */
        else
            hi = mid;      /* step broken */
    }
    return lo;
}

int main(void)
{
    int a[] = {2, 2, 3, 3, 5, 5, 7, 8, 8, 10, 10};
    int r;
    r = unpaired(a, 11);
    printf("single value %d at index %d\n", a[r], r);
    return 0;
}
```

</details>

```text id="lc540-out" output-of="unpaired.c"
single value 7 at index 6
```

<SeeLink src="verify/see/unpaired.c" output="lc540-out" label="Step through this in See" />

### Trace on our example {#lc540-trace}

We run the function on our example. The range starts as `lo = 0` and `hi = 10`.

**Step 1.** The middle is `mid = 5`, which is odd, so it moves to 4. The pair at indices 4 and 5 holds 5 and 5, which are equal, so the pairs are still in step and `lo = 6`.

**Step 2.** Now `lo = 6` and `hi = 10`, so `mid = 8`, which is even. The values `a[8] = 8` and `a[9] = 10` differ. The pair (8 8) really starts at index 7, so the step is broken here and `hi = 8`.

**Step 3.** With `lo = 6` and `hi = 8` the middle is 7, which is odd, so it moves to 6. The values `a[6] = 7` and `a[7] = 8` differ, so `hi = 6`.

Now `lo == hi == 6` and the loop stops. The single value is `a[6] = 7` at index 6, which matches the brute force. The range held 11 positions, then 5, then 3 and finally 1.

<details><summary>Trace of the run</summary>

```text id="lc540-trace"
unpaired: start lo=0 hi=10
 step 1: lo=0 hi=10 mid=5 (odd, so mid=4) a[mid]=5 a[mid+1]=5, equal is yes -> pairs in step, lo=6
 step 2: lo=6 hi=10 mid=8 a[mid]=8 a[mid+1]=10, equal is no -> step broken, hi=8
 step 3: lo=6 hi=8 mid=7 (odd, so mid=6) a[mid]=7 a[mid+1]=8, equal is no -> step broken, hi=6
 stop: lo=hi=6, single value a[6]=7
```

</details>

### Cost and edge cases {#lc540-cost}

**Time.** Each step looks at one pair and keeps at most about half of the positions, so the range shrinks like 11, 5, 3, 1 in our trace. Halving $n$ down to a single position takes about $\log_2 n$ steps, and each step costs one comparison, so the time is $\Theta(\log n)$. For a million values that is about 20 steps, against up to about a million comparisons for walking the pairs.

**Space.** Only `lo`, `hi` and `mid` are stored, so the extra space is $\Theta(1)$.

**Edge cases.** These give the right answer without a special case.

- One element. For `7` we have `lo = hi = 0`, the loop never runs and the answer is index 0.
- The single value first. For `3 5 5 8 8` every pair test says no, `hi` falls to 0 and the answer is index 0.
- The single value last. For `1 1 2 2 9` every pair test says yes, `lo` climbs to 4 and the answer is index 4.
- Negative values. For `-5 -5 0 3 3` the answer is index 2. Only equality is tested, so there is no overflow, and the same holds for the smallest and largest int.
- An even length. The promise of the problem is broken then, and the right reply is to say so instead of guessing.

> [!NOTE] Interview corner
> **What to say aloud.** "Left of the single value every pair starts at an even index, and right of it at an odd index. So the question 'is `a[i] == a[i + 1]` for even $i$' flips once. I make `mid` even, and if the pair is intact I set `lo = mid + 2`, otherwise `hi = mid`. That is $O(\log n)$ time and $O(1)$ space."
>
> **Follow-ups.** What if the array is not sorted? The xor of all values gives the single value in $O(n)$ time, but not its index. What if every value appears three times except one? Count the bits at each position modulo 3. What if the answer should be the value instead of the index? Return `a[lo]`. What if the length is even? The input breaks the promise.
>
> **Classic mistakes.** Forgetting to make `mid` even, so that the comparison joins the second half of one pair with the first half of the next. Writing `lo = mid + 1`, which makes `lo` odd and the loop endless. Comparing with `a[mid - 1]`, which reads `a[-1]` when `mid` is 0. Returning `a[lo]` when the index was asked. Reaching for xor when the whole point of the question is the logarithmic time.

<Quiz id="q1" />

<Quiz id="q2" />

## A sorted grid as one line {#lc74}

Practise it on LeetCode: 74. Search a 2D Matrix.

A grid has `rows` rows and `cols` columns of whole numbers. Every row is sorted from left to right, and the first value of each row is larger than the last value of the row before it. Given a key, report its row and column, or say that it is not in the grid, in time $O(\log(\text{rows} \cdot \text{cols}))$. We count rows and columns from 0.

Our example is a grid with 3 rows and 4 columns:

```text
 2  5  8 12
15 17 21 26
30 33 38 44
```

The key 21 sits at row 1, column 2, and the key 20 is not in the grid. Try the keys 44 and 1 yourself: 44 is at row 2, column 3, and 1 is missing.

### Brute force {#lc74-brute}

Look at every cell row by row and stop when a cell equals the key. A grid with `rows` rows and `cols` columns has `rows * cols` cells, so the work is $\Theta(\text{rows} \cdot \text{cols})$. For a grid of a thousand rows and a thousand columns that is a million looks. The program below does this, and it ignores the order of the values.

A first improvement uses two searches: binary search over the rows by their first value to find the one row that may hold the key, then binary search inside that row. That costs $O(\log \text{rows} + \log \text{cols})$, which is the same order as the solution below, but it needs two loops and some care at the borders. The next section shows how one loop does the whole job.

<details><summary>Brute force program</summary>

```c title="grid_search_brute.c"
#include <stdio.h>

/* Looks at every cell, row by row. */
int grid_search_brute(const int g[], int rows, int cols,
                      int key, int *r, int *c)
{
    int i, j;
    for (i = 0; i < rows; i++)
        for (j = 0; j < cols; j++)
            if (g[i * cols + j] == key) {
                *r = i;
                *c = j;
                return 1;
            }
    return 0;
}

int main(void)
{
    int g[] = {2, 5, 8, 12,
               15, 17, 21, 26,
               30, 33, 38, 44};
    int r, c, found;
    found = grid_search_brute(g, 3, 4, 21, &r, &c);
    if (found)
        printf("21 found at row %d, column %d\n", r, c);
    found = grid_search_brute(g, 3, 4, 20, &r, &c);
    if (!found)
        printf("20 is not in the grid\n");
    return 0;
}
```

```text output-of="grid_search_brute.c"
21 found at row 1, column 2
20 is not in the grid
```

</details>

### The key observation {#lc74-idea}

Read the grid row by row. Each row is sorted, and each row starts above the end of the row before it, so the cells in this order form one sorted line of `rows * cols` values. In our example the line is

`2 5 8 12 15 17 21 26 30 33 38 44`

with 12 cells at line indices 0 to 11. The line exists only in our heads: we never copy the grid. We only need to translate a line index $k$ into a cell. Row $i$ and column $j$ sit at line index $k = i \cdot \text{cols} + j$, and going back gives $i = k / \text{cols}$ with integer division and $j = k \bmod \text{cols}$. For example $k = 5$ is row 1, column 1, which holds 17, and $k = 8$ is row 2, column 0, which holds 30.

So the key observation is: binary search the line index from 0 to `rows * cols - 1`, and convert each probe into a row and a column. This is the classic search with `lo <= hi` from the [binary search chapter](/binary-search#algorithm), applied to a line that is only imagined. Note that the rule "rows chain" matters. A grid in which every row and every column is sorted, but where a row may start below the end of the previous row, does not form a sorted line, and this method fails on it.

### The solution in C {#lc74-code}

The grid is stored in a C array `g`, row after row, so cell $(i, j)$ is `g[i * cols + j]`. The function does the following.

- `lo = 0, hi = rows * cols - 1` is the whole line. For an empty grid `hi` is -1 and the loop never runs.
- `while (lo <= hi)` is the closed-range loop of the classic search: the key may be found at the last remaining position.
- `mid = lo + (hi - lo) / 2` is the middle of the line.
- `i = mid / cols` and `j = mid % cols` turn the line index into the row and the column.
- If the cell equals the key, we store the row and column through the pointers `r` and `c` and return 1.
- If the cell is smaller than the key, the key can only be later in the line, so `lo = mid + 1`. Otherwise `hi = mid - 1`.
- After the loop the line is used up and the function returns 0.

A reader may notice that `g[i * cols + j]` is the same cell as `g[mid]`, because the array is stored row after row. That is true, but the row and column are what the problem asks for, so the function computes them.

```c id="lc74-core"
int grid_search(const int g[], int rows, int cols,
                int key, int *r, int *c)
{
    int lo = 0, hi = rows * cols - 1, mid, i, j;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        i = mid / cols;    /* row */
        j = mid % cols;    /* column */
        if (g[i * cols + j] == key) {
            *r = i;
            *c = j;
            return 1;
        }
        if (g[i * cols + j] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="grid_search.c"
#include <stdio.h>

/* g holds rows x cols values, row after row, so cell
   (i, j) is g[i * cols + j]. Every row is sorted, and each
   row starts above the end of the row before it. Read row
   by row, the grid is one sorted line of rows * cols
   values. Finds key: returns 1 and fills *r, *c, else 0. */
int grid_search(const int g[], int rows, int cols,
                int key, int *r, int *c)
{
    int lo = 0, hi = rows * cols - 1, mid, i, j;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        i = mid / cols;    /* row */
        j = mid % cols;    /* column */
        if (g[i * cols + j] == key) {
            *r = i;
            *c = j;
            return 1;
        }
        if (g[i * cols + j] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0;
}

int main(void)
{
    int g[] = {2, 5, 8, 12,
               15, 17, 21, 26,
               30, 33, 38, 44};
    int r, c, found;
    found = grid_search(g, 3, 4, 21, &r, &c);
    if (found)
        printf("21 found at row %d, column %d\n", r, c);
    found = grid_search(g, 3, 4, 20, &r, &c);
    if (!found)
        printf("20 is not in the grid\n");
    return 0;
}
```

</details>

```text id="lc74-out" output-of="grid_search.c"
21 found at row 1, column 2
20 is not in the grid
```

<SeeLink src="verify/see/grid_search.c" output="lc74-out" label="Step through this in See" />

### Trace on our example {#lc74-trace}

We search for the key 21 first, with `lo = 0` and `hi = 11`.

**Step 1.** `mid = 5` is row 1, column 1, which holds 17. This is smaller than 21, so the key lies later in the line and `lo = 6`.

**Step 2.** With `lo = 6` and `hi = 11` we get `mid = 8`, which is row 2, column 0 and holds 30. This is larger than 21, so `hi = 7`.

**Step 3.** With `lo = 6` and `hi = 7` we get `mid = 6`, which is row 1, column 2 and holds 21. The cell equals the key, so the function reports row 1, column 2.

The search for 20 makes the same first two steps. At step 3 the cell at `mid = 6` holds 21, which is larger than 20, so `hi = 5`. Now `lo = 6` is larger than `hi = 5`, the line is used up and the answer is that 20 is not in the grid.

<details><summary>Trace of the run</summary>

```text id="lc74-trace"
grid_search(key=21): start lo=0 hi=11 (12 cells as one line)
 step 1: lo=0 hi=11 mid=5 -> row 1 col 1, value 17 < 21 -> lo=6
 step 2: lo=6 hi=11 mid=8 -> row 2 col 0, value 30 > 21 -> hi=7
 step 3: lo=6 hi=7 mid=6 -> row 1 col 2, value 21 == 21 -> found at row 1, column 2
grid_search(key=20): start lo=0 hi=11 (12 cells as one line)
 step 1: lo=0 hi=11 mid=5 -> row 1 col 1, value 17 < 20 -> lo=6
 step 2: lo=6 hi=11 mid=8 -> row 2 col 0, value 30 > 20 -> hi=7
 step 3: lo=6 hi=7 mid=6 -> row 1 col 2, value 21 > 20 -> hi=5
 stop: lo=6 > hi=5, the line is used up -> not found
trace matches the real functions: yes
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc74-cost}

**Time.** The line has `rows * cols` cells and every step discards at least half of the cells still in the range, so the loop runs at most $\lfloor \log_2(\text{rows} \cdot \text{cols}) \rfloor + 1$ times. For our 12 cells that is at most 4 probes, and both searches above used 3. Each probe does one division, one modulo and one comparison. Since $\log_2(\text{rows} \cdot \text{cols}) = \log_2 \text{rows} + \log_2 \text{cols}$, this matches the cost of the two-search version. For a thousand rows and a thousand columns that is at most 20 probes, against a million looks for the brute force. The time is $\Theta(\log(\text{rows} \cdot \text{cols}))$.

**Space.** Only a few integers are stored, so the extra space is $\Theta(1)$.

**Edge cases.** The code handles all of these without a special case.

- An empty grid. With 0 rows and 0 columns `hi` is -1, so there is no probe and the answer is not found.
- One cell. For a grid holding only 7, the key 7 is at row 0, column 0 and the key 3 is not found.
- One row or one column. The line is then the row or the column itself, and the search is a plain binary search.
- The first and the last cell. In our example the keys 2 and 44 are found at row 0, column 0 and at row 2, column 3.
- A key below everything or above everything. The keys 1 and 50 are not found.
- Repeated values inside a row. For the grid with rows `1 1 1` and `2 2 2` the key 2 is found, and any cell that holds the key is a right answer.
- Extreme values. Only comparisons are made, so the smallest and largest int are safe. The number `rows * cols` itself must fit in an int; for a huge grid use a wider type for the line index.

> [!NOTE] Interview corner
> **What to say aloud.** "Row by row, the grid is one sorted line, because each row starts above the end of the previous one. I binary search the line index and map it to a cell with division and modulo by the number of columns. One search, $O(\log(\text{rows} \cdot \text{cols}))$ time and $O(1)$ space."
>
> **Follow-ups.** What if every row and every column is sorted, but the rows do not chain? Then no single line exists, and a different walk through the grid is needed. How many cells hold the key? Use the first and last position search on the line. What if the rows have different lengths? There is no single formula, so search the row first. What if `rows * cols` may not fit in an int? Use the two-search version or a wider type for the line index.
>
> **Classic mistakes.** Writing `mid / rows` or `mid % cols` for the row. Starting with `hi = rows * cols`, which probes a cell outside the grid. Forgetting the empty grid, where a two-search version divides by 0. Returning the line index when the row and column were asked. Computing `(lo + hi) / 2` on a very long line.

## What both problems have in common {#shared}

Both problems hid an ordinary sorted line. In the first, the line is the sequence of yes and no answers to "is the pair at this even index intact?", which flips once, so the search looks for the first no. In the second, the line is the grid read row by row, and the search is the classic one with a translation from line index to row and column.

The same checklist helps on the next problem of this kind. Decide which positions can hold the answer, find the single question at the middle that removes half of them for certain, and choose the updates (`mid + 2` or `mid`, `mid + 1` or `mid - 1`) that keep the invariant true. Test the code on a range of one element, an empty range and both ends before trusting it.

<Quiz id="q4" />

<Quiz id="q5" />
