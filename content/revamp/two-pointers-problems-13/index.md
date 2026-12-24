---
title: "Two Pointers, Round 2, 13: Shortest Removal to Make Sorted and Letting Stones Fall Sideways"
slug: "two-pointers-problems-13"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two array problems solved with two indexes that only move forward: the shortest stretch to remove so that the rest is sorted, and sliding stones to one side of every row before turning a box."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 205
teaches: [lc1574-shortest-subarray-to-be-removed-to-make-array-sorted, lc1861-rotating-the-box]
mentions: [two-sum-sorted, remove-duplicates-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-12]
merged_from: []
---

Two pointers is the habit of keeping two indexes into an array and moving them so that neither ever goes back. The [array patterns chapter](/array-problem-patterns#two-sum-sorted) showed two shapes: one index at each end moving inwards, as in a pair with a given sum, and a reader and a writer moving the same way, as in [read and write pointers](/array-problem-patterns#read-write). Because no index returns to a cell it has left, one pass costs time proportional to the length of the array.

Both problems below use the second shape in disguise. The first asks for the shortest stretch of an array to cut out so that the remaining values are in order. The second tips a box of stones on its side, and a reader and a writer slide the stones in each row before one turn of the grid.

## Cut once, keep it sorted {#lc1574}

Practise it on LeetCode: 1574. Shortest Subarray to be Removed to Make Array Sorted.

An array `a` of `n` integers is given. We may cut out one stretch of neighbouring values, and the stretch may be empty. The values that stay must be in increasing order, where equal neighbours count as in order. The task is to return the smallest number of values that have to be cut.

Our example is `a = {1, 3, 5, 9, 4, 2, 6, 7, 10}` with `n = 9`. The answer is 3: cut 9, 4, 2 and the values 1, 3, 5, 6, 7, 10 stay in order. Cutting only the 4, or only 4 and 2, does not work, because the 9 would still stand before the 6.

### Brute force {#lc1574-brute}

Try every stretch `a[l..r]` to cut out, plus the empty cut, and check whether the values left over are in order. There are about $n^2/2$ stretches and each check reads up to $n$ values, so the cost is about $n^3/2$. For $n = 100000$ that is about 500 trillion steps, far too many. The program below prints 3 on our example, so it serves as a reference for testing.

<details><summary>Brute force program</summary>

```c title="shortest_cut_brute.c"
#include <stdio.h>

/* Brute force: try every stretch a[l..r] to cut out (and the empty
   cut), and check whether the values that stay are in order.
   About n * n stretches, each checked in n steps: n cubed. */
int shortest_cut_brute(const int a[], int n)
{
    int l, r, k, prev, ok, have, best = n;
    for (l = 0; l <= n; l++)
        for (r = l - 1; r < n; r++) {
            ok = 1;
            have = 0;
            prev = 0;
            for (k = 0; k < n && ok; k++) {
                if (k >= l && k <= r)
                    continue;          /* cut out */
                if (have && a[k] < prev)
                    ok = 0;
                prev = a[k];
                have = 1;
            }
            if (ok && r - l + 1 < best)
                best = r - l + 1;
        }
    return best;
}

int main(void)
{
    int a[] = {1, 3, 5, 9, 4, 2, 6, 7, 10};
    printf("%d\n", shortest_cut_brute(a, 9));
    return 0;
}
```

```text output-of="shortest_cut_brute.c"
3
```

</details>

### The key observation {#lc1574-idea}

Whatever stretch is cut out, what stays is a prefix `a[0..i]` followed by a suffix `a[j..n-1]`, and either of them may be empty. Three facts follow.

- The prefix must be sorted, so `i` can never go beyond `left`, the end of the longest sorted prefix of the array.
- The suffix must be sorted, so `j` can never be smaller than `right`, the start of the longest sorted suffix.
- The two parts must fit together: `a[i] <= a[j]`. When they do, the cut has `j - i - 1` values.

For a fixed `i`, the best `j` is the first position from `right` onwards with `a[j] >= a[i]`. Now let `i` move one step right. The prefix is sorted, so `a[i]` has not become smaller, and every `j` that was too small for the old `i` is still too small. The index `j` therefore never has to move left, and both indexes only travel to the right. The two one-sided answers also need to be considered: keep only the prefix, which cuts `n - left - 1` values, or keep only the suffix, which cuts `right` values.

### The solution in C {#lc1574-code}

The function first finds `left` and `right` with two plain scans. If the prefix scan reaches the last cell, the array is already sorted, which also covers `n <= 1`, and the function returns 0 before it touches `right`. Then `best` is set from the two one-sided answers.

The join loop then walks `i` over the prefix and `j` over the suffix. When `a[i] <= a[j]` the join is valid, so the cut between them is a candidate and `i` moves on. When `a[i] > a[j]`, the value `a[j]` is too small for this `i` and for every later one, so `j` moves on. The loop stops when `i` passes `left` or `j` falls off the end.

```c id="lc1574-core"
int shortest_cut(const int a[], int n)
{
    int left = 0, right = n - 1, i = 0, j, best;
    while (left + 1 < n && a[left] <= a[left + 1])
        left++;               /* prefix grows */
    if (left >= n - 1)
        return 0;             /* sorted, or n <= 1 */
    while (right > 0 && a[right - 1] <= a[right])
        right--;              /* suffix grows */
    best = n - left - 1;      /* keep prefix only */
    if (right < best)
        best = right;         /* keep suffix only */
    j = right;
    while (i <= left && j < n) {
        if (a[i] <= a[j]) {   /* the join works */
            if (j - i - 1 < best)
                best = j - i - 1;
            i++;
        } else
            j++;              /* a[j] too small */
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="shortest_cut.c"
#include <stdio.h>

/* Fewest values to cut out of a[0..n-1], all from one stretch of
   neighbours, so that what stays is in increasing order (repeats
   allowed). What stays is a sorted prefix a[0..i] joined to a
   sorted suffix a[j..n-1] with a[i] <= a[j]. */
int shortest_cut(const int a[], int n)
{
    int left = 0, right = n - 1, i = 0, j, best;
    while (left + 1 < n && a[left] <= a[left + 1])
        left++;               /* prefix grows */
    if (left >= n - 1)
        return 0;             /* sorted, or n <= 1 */
    while (right > 0 && a[right - 1] <= a[right])
        right--;              /* suffix grows */
    best = n - left - 1;      /* keep prefix only */
    if (right < best)
        best = right;         /* keep suffix only */
    j = right;
    while (i <= left && j < n) {
        if (a[i] <= a[j]) {   /* the join works */
            if (j - i - 1 < best)
                best = j - i - 1;
            i++;
        } else
            j++;              /* a[j] too small */
    }
    return best;
}

int main(void)
{
    int a[] = {1, 3, 5, 9, 4, 2, 6, 7, 10};
    printf("%d\n", shortest_cut(a, 9));
    return 0;
}
```

</details>

```text id="lc1574-out" output-of="shortest_cut.c"
3
```

<SeeLink src="verify/see/shortest_cut.c" output="lc1574-out" label="Step through this in See" />

### Trace on our example {#lc1574-trace}

The scans find a sorted prefix ending at index 3 (the values 1, 3, 5, 9) and a sorted suffix starting at index 5 (the values 2, 6, 7, 10). Keeping only the prefix cuts 5 values and keeping only the suffix cuts 5 values, so `best` starts at 5. Then the join loop runs.

1. With `i = 0` and `j = 5` we compare 1 and 2. They fit, the cut between them has $5 - 0 - 1 = 4$ values, and `best` becomes 4. Then `i` moves to 1.
2. With `i = 1` and `j = 5`, the value 3 is larger than 2, so `j` moves to 6.
3. With `i = 1` and `j = 6` we compare 3 and 6. They fit, the cut has $6 - 1 - 1 = 4$ values, which does not improve `best`, and `i` moves to 2.
4. With `i = 2` and `j = 6` we compare 5 and 6. They fit and the cut has $6 - 2 - 1 = 3$ values, so `best` becomes 3. Then `i` moves to 3.
5. With `i = 3` the value is 9. It is larger than 6 and larger than 7, so `j` moves to 7 and then to 8.
6. With `i = 3` and `j = 8` we compare 9 and 10. They fit, the cut has $8 - 3 - 1 = 4$ values, and `i` moves to 4.

Now `i` is past `left`, so the loop stops with `best` equal to 3. The best join keeps 1, 3, 5 and then 6, 7, 10 and cuts 9, 4, 2.

<details><summary>Trace of the run</summary>

```text id="lc1574-trace" output-of="shortest_cut_trace.c"
sorted prefix ends at left = 3 (a[left] = 9)
sorted suffix starts at right = 5 (a[right] = 2)
keep the prefix only: cut 5
keep the suffix only: cut 5, best so far 5
i = 0, j = 5: a[i] = 1, a[j] = 2, a[i] <= a[j], cut between = j - i - 1 = 4 (new best), i moves to 1
i = 1, j = 5: a[i] = 3, a[j] = 2, a[i] > a[j], j moves to 6
i = 1, j = 6: a[i] = 3, a[j] = 6, a[i] <= a[j], cut between = j - i - 1 = 4, i moves to 2
i = 2, j = 6: a[i] = 5, a[j] = 6, a[i] <= a[j], cut between = j - i - 1 = 3 (new best), i moves to 3
i = 3, j = 6: a[i] = 9, a[j] = 6, a[i] > a[j], j moves to 7
i = 3, j = 7: a[i] = 9, a[j] = 7, a[i] > a[j], j moves to 8
i = 3, j = 8: a[i] = 9, a[j] = 10, a[i] <= a[j], cut between = j - i - 1 = 4, i moves to 4
stop: i = 4, j = 8, answer 3
```

</details>

### Cost and edge cases {#lc1574-cost}

The prefix scan takes at most $n$ steps and so does the suffix scan. In the join loop every step moves `i` or `j` one cell to the right. The index `i` stops after `left + 1` moves and `j` after $n - \text{right}$ moves, so the loop runs at most $n + 1$ times. The total is at most $3n + 1$ steps, which is $\Theta(n)$ time. The function keeps `left`, `right`, `i`, `j` and `best`, so the extra space is $\Theta(1)$. For 100000 values that is roughly 300000 steps, against 500 trillion for the brute force.

Edge cases:

- An empty array or a single value returns 0 through the first scan, so `right` is never read.
- An array that is already sorted returns 0, and so does an array whose values are all equal, because the scans use `<=`.
- A strictly falling array such as 3, 2, 1 keeps one value and cuts the other two.
- In 4, 1, 1, 1, 4 the sorted prefix is just the first 4, and the one-sided answer wins: cut the first 4 and keep 1, 1, 1, 4.
- Values are only compared and never added, so even the extreme values $\pm 2\,000\,000\,000$ cannot overflow.

> [!NOTE] Interview corner
> **What to say aloud.** What stays is a sorted prefix joined to a sorted suffix. I find the longest of each, then walk `i` over the prefix and `j` over the suffix, and `j` never goes back because `a[i]` only grows. That is $O(n)$ time and $O(1)$ space.
>
> **Follow-ups.** To return the cut itself, remember `i` and `j` when `best` improves. If the values that stay must be strictly increasing, every `<=` in the scans and in the join becomes `<`. A binary search for `j` for every `i` also works in $O(n \log n)$ time, and the interviewer may ask why it is not needed.
>
> **Classic mistakes.** Forgetting the two one-sided answers is the most common one, and so is counting the suffix-only answer as `n - right` instead of `right`: on 3, 2, 1 that gives 1 instead of 2. Using `<` where repeats are allowed breaks equal neighbours. Restarting `j` at `right` for every `i` makes the loop quadratic. Skipping the guard for `n <= 1` leaves `right` at -1 and `best` negative.

<Quiz id="q1" />

<Quiz id="q2" />

## Stones in a tipped box {#lc1861}

Practise it on LeetCode: 1861. Rotating the Box.

A box has `m` rows and `n` columns. Each cell holds a stone `#`, a fixed block `*` or nothing `.`. The box is turned a quarter turn clockwise. Then the stones fall straight down until they rest on a block, on another stone or on the floor, and the blocks never move. The task is to return the turned box, which has `n` rows and `m` columns.

Our box has `m = 3` rows and `n = 5` columns:

```text
#.#*.        ...
.#..#   ->   #.#
#.*.#        *.#
             .#*
             ##.
```

The left picture is the box before the turn and the right picture is the result after the turn and the fall.

### Brute force {#lc1861-brute}

Turn the box first, then simulate gravity one step at a time. In every pass, a stone with an empty cell under it drops one row, and the passes repeat until a whole pass moves nothing. A pass looks at all $m \cdot n$ cells and a stone may have to drop up to $n - 1$ times, so the cost is about $m \cdot n^2$. For a box of 500 rows and 500 columns that is 125 million steps. The method is correct, but slow and clumsy to write.

<details><summary>Brute force program</summary>

```c title="tip_box_brute.c"
#include <stdio.h>
#define MAXR 8
#define MAXC 8

/* Brute force: turn the box first, then let gravity work one cell
   at a time: any stone with an empty cell under it drops one row,
   pass after pass, until a whole pass moves nothing. Each pass is
   n * m cells and a stone can drop up to n - 1 times. */
void tip_box_brute(char box[][MAXC], int m, int n,
                   char out[][MAXC])
{
    int i, j, moved = 1;
    for (i = 0; i < m; i++)     /* turn first */
        for (j = 0; j < n; j++)
            out[j][m - 1 - i] = box[i][j];
    while (moved) {             /* then gravity */
        moved = 0;
        for (i = n - 2; i >= 0; i--)
            for (j = 0; j < m; j++)
                if (out[i][j] == '#' &&
                    out[i + 1][j] == '.') {
                    out[i][j] = '.';
                    out[i + 1][j] = '#';
                    moved = 1;
                }
    }
}

int main(void)
{
    char box[MAXR][MAXC] = {"#.#*.", ".#..#", "#.*.#"};
    char out[MAXR][MAXC];
    int j, k;
    tip_box_brute(box, 3, 5, out);
    for (j = 0; j < 5; j++) {
        for (k = 0; k < 3; k++)
            putchar(out[j][k]);
        putchar('\n');
    }
    return 0;
}
```

```text output-of="tip_box_brute.c"
...
#.#
*.#
.#*
##.
```

</details>

### The key observation {#lc1861-idea}

After a clockwise quarter turn, the old right side of the box becomes the bottom. Falling after the turn is therefore the same as sliding every stone to the right before the turn, inside its own row, and a stone cannot pass a block. All stones look alike, so in each stretch between blocks we only need the stones packed at the right end of the stretch.

That is the reader and writer shape. In one row, a reader `r` walks from the right end to the left. A writer `w` marks the rightmost cell that is still free. A stone found at `r` lands at `w`, and then `w` moves one cell left. A block ends the stretch, so `w` jumps to `r - 1`, the cell just left of the block. After all rows have slid, one plain turn copies row `i` into column `m - 1 - i` of the answer.

### The solution in C {#lc1861-code}

In the code, `w` starts at the last column. The block case sets `w = r - 1`, which keeps stones from landing on or beyond the block. The stone case writes `'.'` at `r` first and `'#'` at `w` second. When `w` equals `r` the stone does not move, and the order of the two writes matters: the second write wins, so the stone stays. The last two loops perform the turn into `out`.

```c id="lc1861-core"
/* A box of m rows and n columns: '#' is a stone, '*' a fixed block,
   '.' empty. The box is turned a quarter turn clockwise and the
   stones fall. The result has n rows and m columns, in out. */
void tip_box(char box[][MAXC], int m, int n,
             char out[][MAXC])
{
    int i, j, r, w;
    for (i = 0; i < m; i++) {
        w = n - 1;                  /* writer */
        for (r = n - 1; r >= 0; r--) { /* reader */
            if (box[i][r] == '*')
                w = r - 1;          /* a block */
            else if (box[i][r] == '#') {
                box[i][r] = '.';
                box[i][w] = '#';    /* lands at w */
                w--;
            }
        }
    }
    /* the turn: row i becomes column m - 1 - i */
    for (i = 0; i < m; i++)
        for (j = 0; j < n; j++)
            out[j][m - 1 - i] = box[i][j];
}
```

<details><summary>Full program</summary>

```c title="tip_box.c"
#include <stdio.h>
#define MAXR 8
#define MAXC 8

/* A box of m rows and n columns: '#' is a stone, '*' a fixed block,
   '.' empty. The box is turned a quarter turn clockwise and the
   stones fall. The result has n rows and m columns, in out. */
void tip_box(char box[][MAXC], int m, int n,
             char out[][MAXC])
{
    int i, j, r, w;
    for (i = 0; i < m; i++) {
        w = n - 1;                  /* writer */
        for (r = n - 1; r >= 0; r--) { /* reader */
            if (box[i][r] == '*')
                w = r - 1;          /* a block */
            else if (box[i][r] == '#') {
                box[i][r] = '.';
                box[i][w] = '#';    /* lands at w */
                w--;
            }
        }
    }
    /* the turn: row i becomes column m - 1 - i */
    for (i = 0; i < m; i++)
        for (j = 0; j < n; j++)
            out[j][m - 1 - i] = box[i][j];
}

int main(void)
{
    char box[MAXR][MAXC] = {"#.#*.", ".#..#", "#.*.#"};
    char out[MAXR][MAXC];
    int j, k;
    tip_box(box, 3, 5, out);
    for (j = 0; j < 5; j++) {
        for (k = 0; k < 3; k++)
            putchar(out[j][k]);
        putchar('\n');
    }
    return 0;
}
```

</details>

```text id="lc1861-out" output-of="tip_box.c"
...
#.#
*.#
.#*
##.
```

<SeeLink src="verify/see/tip_box.c" output="lc1861-out" label="Step through this in See" />

### Trace on our example {#lc1861-trace}

Take row 0, which is `#.#*.`. The writer starts at 4. The reader finds an empty cell at 4 and a block at 3, so `w` becomes 2. At 2 there is a stone, which lands at 2 (it does not move) and `w` becomes 1. Cell 1 is empty. At 0 there is a stone, which lands at 1, and the row becomes `.##*.`.

Row 1, `.#..#`, starts with `w` at 4. The stone at 4 lands at 4 and `w` becomes 3. The cells 3 and 2 are empty. The stone at 1 lands at 3, `w` becomes 2, and the row is `...##`.

Row 2, `#.*.#`, starts with `w` at 4. The stone at 4 stays and `w` becomes 3. The cell 3 is empty, and the block at 2 moves `w` to 1. The stone at 0 lands at 1 and the row becomes `.#*.#`. Notice that it cannot jump over the block.

The turn sends row 0 to column 2, row 1 to column 1 and row 2 to column 0. Reading the answer row by row gives `...`, `#.#`, `*.#`, `.#*` and `##.`, the picture shown at the start.

<details><summary>Trace of the run</summary>

```text id="lc1861-trace" output-of="tip_box_trace.c"
row 0: #.#*., w = 4
  r = 4, box[0][4] = '.': empty, nothing happens, row = #.#*.
  r = 3, box[0][3] = '*': block, w = r - 1 = 2, row = #.#*.
  r = 2, box[0][2] = '#': stone lands at w = 2, w becomes 1, row = #.#*.
  r = 1, box[0][1] = '.': empty, nothing happens, row = #.#*.
  r = 0, box[0][0] = '#': stone lands at w = 1, w becomes 0, row = .##*.
row 1: .#..#, w = 4
  r = 4, box[1][4] = '#': stone lands at w = 4, w becomes 3, row = .#..#
  r = 3, box[1][3] = '.': empty, nothing happens, row = .#..#
  r = 2, box[1][2] = '.': empty, nothing happens, row = .#..#
  r = 1, box[1][1] = '#': stone lands at w = 3, w becomes 2, row = ...##
  r = 0, box[1][0] = '.': empty, nothing happens, row = ...##
row 2: #.*.#, w = 4
  r = 4, box[2][4] = '#': stone lands at w = 4, w becomes 3, row = #.*.#
  r = 3, box[2][3] = '.': empty, nothing happens, row = #.*.#
  r = 2, box[2][2] = '*': block, w = r - 1 = 1, row = #.*.#
  r = 1, box[2][1] = '.': empty, nothing happens, row = #.*.#
  r = 0, box[2][0] = '#': stone lands at w = 1, w becomes 0, row = .#*.#
turn: row i becomes column m - 1 - i
out row 0: ...
out row 1: #.#
out row 2: *.#
out row 3: .#*
out row 4: ##.
```

</details>

### Cost and edge cases {#lc1861-cost}

In each row the reader visits every cell once and the writer only moves left, so a row costs $n$ steps and the $m$ rows cost $m \cdot n$. The turn writes each of the $m \cdot n$ cells once. The time is $\Theta(m \cdot n)$, against $\Theta(m \cdot n^2)$ for the brute force. The sliding happens in place inside `box`. The only extra memory is the answer `out`, which the problem asks for anyway.

Edge cases:

- A box with one cell, whether stone, block or empty, comes back unchanged.
- A box with one row becomes one column, and the stones end at the bottom of it.
- A box with one column becomes one row. Nothing falls in a row of height one, and the turn only reverses the order of the cells.
- A box of only stones or only blocks is unchanged by the sliding.
- A block at the right end of a row, or a stone right after a block, is handled by the reset `w = r - 1`.
- A box with no rows has nothing to slide or turn.

> [!NOTE] Interview corner
> **What to say aloud.** Falling after the turn is the same as sliding right before it. Each row has one reader and one writer, both going right to left, and every block resets the writer. Then one rotation. That is $O(m \cdot n)$ time and no extra memory beyond the answer.
>
> **Follow-ups.** For a counter-clockwise turn, slide the stones to the left and use `out[n - 1 - j][i] = box[i][j]`. Another way to slide is to count the stones between two blocks and refill that stretch, which has the same cost. The turn cannot be done in place because a 3 by 5 box becomes a 5 by 3 box, a different shape. The order of the stones inside a stretch does not matter, since they are identical.
>
> **Classic mistakes.** Simulating gravity one cell at a time costs too much. Forgetting to reset `w` at a block lets stones fly through it, and resetting it to `r` instead of `r - 1` puts a stone on the block itself. The turn formula is `out[j][m - 1 - i]`. Writing `out[j][i]` gives a transpose and `out[m - 1 - i][j]` gives an upside-down copy.

<Quiz id="q3" />

<Quiz id="q4" />

## Two indexes that move forward {#shapes}

Both solutions keep two indexes that never go back. In the first problem, `i` walks over the sorted prefix and `j` over the sorted suffix, and the whole search takes $O(n)$ steps. In the second, a reader and a writer slide the stones of each row in a single sweep, and the box is then turned once.

As practice, change each problem a little. Ask for the cut with strictly increasing values left over. Tip the box counter-clockwise. Return the positions of the cut and not only its length. After each change, compare the new version with a brute force on many random inputs.

<Quiz id="q5" />
