---
title: "Two Pointers 2: Removing Duplicates from a Sorted Array, Removing a Value in Place and More"
slug: "two-pointers-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three in-place array problems solved with two pointers: keeping one copy of each value of a sorted array, deleting every copy of a given value, and squaring a sorted array so that the squares come out sorted. Each is solved from a brute force through the key observation to a linear-time solution."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 30
teaches: [lc26-remove-duplicates-from-sorted-array, lc27-remove-element, lc977-squares-of-a-sorted-array]
mentions: [two-sum-sorted, remove-duplicates-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-1]
merged_from: []
---

Two pointers work in two shapes. In the first, one pointer starts at each end of a sorted array and the pair walks inwards, as in the [pair with a given sum](/array-problem-patterns#two-sum-sorted). In the second, a reader and a writer move in the same direction and the front of the array holds the answer built so far, as described in [read and write pointers](/array-problem-patterns#read-write). The [previous chapter](/two-pointers-problems-1) practised both shapes, and this chapter does the same with three more problems: keeping one copy of each value of a sorted array, deleting every copy of a given value, and squaring a sorted array so that the squares come out sorted. The first two use the reader and the writer with two different tests, and the third works from both ends.

## One of each, in a sorted array {#lc26}

Practise it on LeetCode: 26. Remove Duplicates from Sorted Array.

A sorted array `a` holds `n` integers, so equal values sit next to each other. The task is to keep one copy of each value at the front of the array, in the original order, and to return how many values are kept. Call that count `k`. The caller looks only at the first `k` cells, and whatever lies beyond them does not matter. C cannot shrink an array, so the returned length is the only way to say where the answer ends.

For the array 1 1 2 2 2 3 5 5 the answer is `k = 4` and the first four cells become 1 2 3 5.

### Brute force {#lc26-brute}

The direct approach scans the array and, whenever a value equals the one before it, deletes that value by shifting everything after it one place to the left. One deletion can move almost all `n` cells, and an array can need almost `n` deletions, so the work grows like $n^2$. When all 100000 values are equal, the deletions shift 99999, 99998, 99997 cells and so on, about 5 billion moves in total. The program below does exactly this and prints the same answer as the fast version.

<details><summary>Brute force program</summary>

```c title="dedup_sorted_brute.c"
#include <stdio.h>

/* Brute force: whenever a value equals the one before it, delete it
   by shifting everything after it one place left. About n * n steps. */
int dedup_brute(int a[], int n)
{
    int i = 1, j;
    while (i < n) {
        if (a[i] == a[i - 1]) {
            for (j = i; j + 1 < n; j++)
                a[j] = a[j + 1];
            n--;
        } else
            i++;
    }
    return n;
}

int main(void)
{
    int a[] = {1, 1, 2, 2, 2, 3, 5, 5};
    int i, k = dedup_brute(a, 8);
    printf("k = %d:", k);
    for (i = 0; i < k; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

```text output-of="dedup_sorted_brute.c"
k = 4: 1 2 3 5
```

</details>

### The key observation {#lc26-idea}

The array is sorted, so the repeats of a value form one block, and the first element of every block is a value that has to be kept. That means the kept values can be collected at the front, in one pass, with two indices. The reader `r` visits every cell once. The writer `w` marks the end of the kept part, so `a[0..w-1]` holds the answer built so far and `a[w]` is the next free cell.

The value `a[r]` is new exactly when it differs from the last kept value `a[w - 1]`. In that case it is copied to `a[w]` and `w` moves one step to the right. Otherwise it is a repeat and is skipped. The first element has no predecessor, so it is always kept, which is why `w` starts at 1 and `r` starts at 1.

The invariant is that `a[0..w-1]` holds one copy of every distinct value in `a[0..r-1]`, in order, and that `w <= r`. The second part is what makes the copy safe: `a[w]` is either a cell the reader has already passed or the cell `a[r]` itself, so a write can never destroy a value that has not been read yet.

### The solution in C {#lc26-code}

The function first handles the empty array, because the next steps read `a[0]`, which does not exist in an array with no cells. After that, `w = 1` records that `a[0]` is kept, and the loop starts at `r = 1`. The test compares `a[r]` with `a[w - 1]`, the last value kept so far, and `a[w++] = a[r]` copies the new value and moves the writer in one statement. The function returns `w`, the number of kept values.

```c title="dedup_sorted.c"
#include <stdio.h>

/* a[0..n-1] is sorted. Keeps one copy of every value at the front
   and returns how many values are kept. */
int dedup_sorted(int a[], int n)
{
    int w, r;
    if (n == 0)
        return 0;
    /* a[0..w-1] holds the kept values */
    w = 1;
    for (r = 1; r < n; r++)
        if (a[r] != a[w - 1])
            a[w++] = a[r];
    return w;
}

int main(void)
{
    int a[] = {1, 1, 2, 2, 2, 3, 5, 5};
    int i, k = dedup_sorted(a, 8);
    printf("k = %d:", k);
    for (i = 0; i < k; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

```text id="lc26-out" output-of="dedup_sorted.c"
k = 4: 1 2 3 5
```

<SeeLink src="verify/see/dedup_sorted.c" output="lc26-out" label="Step through this in See" />

### Trace on our example {#lc26-trace}

The trace below runs the function on 1 1 2 2 2 3 5 5. At the start `w` is 1 and the kept part is the single value 1.

- At `r = 1` the value is 1, equal to the last kept value, so it is skipped.
- At `r = 2` the value is 2, which differs from 1. It is copied to `a[1]` and `w` becomes 2.
- At `r = 3` and `r = 4` the value is 2 again and is skipped both times.
- At `r = 5` the value 3 is new. It goes to `a[2]` and `w` becomes 3.
- At `r = 6` the value 5 is new. It goes to `a[3]` and `w` becomes 4.
- At `r = 7` the value is 5, equal to the last kept value, and is skipped.

The function returns `w = 4`, and the kept part reads 1 2 3 5. Three values were copied and four were skipped. The cells after the first four still hold old values, so the whole array is now 1 2 3 5 2 3 5 5. The returned count says that only the first four cells belong to the answer.

<StruxReplay input="verify/strux/dedup-8.json" label="Watch the reader and the writer in Strux" />

<details><summary>Trace of the run</summary>

```text id="lc26-trace" output-of="dedup_sorted_trace.c"
start: w = 1, a = 1 1 2 2 2 3 5 5
r = 1, a[r] = 1, a[w-1] = 1, w = 1: same as the last kept value, skip; kept part = 1
r = 2, a[r] = 2, a[w-1] = 1, w = 1: new value, copy it to a[1], w becomes 2; kept part = 1 2
r = 3, a[r] = 2, a[w-1] = 2, w = 2: same as the last kept value, skip; kept part = 1 2
r = 4, a[r] = 2, a[w-1] = 2, w = 2: same as the last kept value, skip; kept part = 1 2
r = 5, a[r] = 3, a[w-1] = 2, w = 2: new value, copy it to a[2], w becomes 3; kept part = 1 2 3
r = 6, a[r] = 5, a[w-1] = 3, w = 3: new value, copy it to a[3], w becomes 4; kept part = 1 2 3 5
r = 7, a[r] = 5, a[w-1] = 5, w = 4: same as the last kept value, skip; kept part = 1 2 3 5
returns w = 4
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc26-cost}

The loop runs `n - 1` times. Each round makes one comparison and at most one copy, and `w` and `r` are the only extra variables, so the time is $O(n)$ and the extra space is $O(1)$. The brute force takes $\Theta(n^2)$ in the worst case.

The edge cases follow from the code. An empty array returns 0 before `a[0]` is touched. A one-element array skips the loop and returns 1. When all values are equal, as in 7 7 7 7, nothing is copied and the answer is 1. When no value repeats, as in 1 2 3, every value is copied onto its own cell, which does no harm, and the answer is `n`. Negative values need no care because the code only compares them, as in -3 -3 0 0 5 where the answer is 3. If the array is not sorted the code removes only repeats that sit next to each other, so the sortedness assumption has to be stated.

> [!NOTE] Interview corner
> **Say aloud.** The array is sorted, so repeats are neighbours. The kept values form a prefix of the array, and a writer index marks its end. I read each element once and copy it only when it differs from the last kept value. It takes one pass, $O(n)$ time and $O(1)$ extra space, and I return the new length.
>
> **Follow-ups.** To allow each value at most twice, compare `a[r]` with `a[w - 2]`, start `w` at 2 and return `n` at once when `n` is at most 2. If the array is not sorted, sort it first at a cost of $O(n \log n)$, or say that only neighbouring repeats are removed.
>
> **Classic mistakes.** Reading `a[0]` of an empty array. Returning the index of the last kept value instead of the count. Shifting the rest of the array on every repeat, which turns the pass into $O(n^2)$.

## Remove every copy of one value, in place {#lc27}

Practise it on LeetCode: 27. Remove Element.

An array `a` of `n` integers and a value `v` are given. Remove every cell equal to `v`, in place, so that the remaining values stay in their original order at the front, and return how many remain, `k`. As before, the cells after the first `k` do not matter.

Take `a = 4 2 4 9 4 4 7` and `v = 4`. Three values remain and the first three cells become 2 9 7.

### Brute force {#lc27-brute}

One version finds a copy of `v`, shifts everything after it one place to the left, and searches again. Each deletion costs up to `n` moves and there can be up to `n` deletions, so the work is again $\Theta(n^2)$. With 100000 cells all equal to `v` it is about 5 billion moves. Copying the values that are not `v` into a second array takes $O(n)$ time but needs $O(n)$ extra memory, and the problem asks for the work to be done in place.

<details><summary>Brute force program</summary>

```c title="remove_value_brute.c"
#include <stdio.h>

/* Brute force: find a copy of v, delete it by shifting everything
   after it one place left, and look again. About n * n steps. */
int remove_brute(int a[], int n, int v)
{
    int i = 0, j;
    while (i < n) {
        if (a[i] == v) {
            for (j = i; j + 1 < n; j++)
                a[j] = a[j + 1];
            n--;
        } else
            i++;
    }
    return n;
}

int main(void)
{
    int a[] = {4, 2, 4, 9, 4, 4, 7};
    int i, k = remove_brute(a, 7, 4);
    printf("k = %d:", k);
    for (i = 0; i < k; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

```text output-of="remove_value_brute.c"
k = 3: 2 9 7
```

</details>

### The key observation {#lc27-idea}

This is the same reader and writer as in the previous problem, with a different test. The reader `r` visits every cell. The writer `w` is the next free cell of the kept part. The invariant is that `a[0..w-1]` holds the values of `a[0..r-1]` that differ from `v`, in their original order, and that `w <= r`, so a write never lands on an unread cell. The only change is the condition for copying: `a[r]` is copied when it differs from `v`.

Nothing is kept at the start, so `w` begins at 0 and `r` at 0. An empty array then needs no special case, because the loop does not run and the function returns 0. Setting `v` to 0 gives the problem of moving zeros to the end from the [previous chapter](/two-pointers-problems-1), except that nobody asks for the cells after the first `k` to be filled.

<Quiz id="q2" />

### The solution in C {#lc27-code}

The function is the shortest of the three. The test `a[r] != v` decides whether the cell stays, `a[w++] = a[r]` copies it to the front and advances the writer, and the return value `w` is the count of values that remain. Comparing with `a[w - 1]` out of habit from the previous problem would remove repeated values and leave `v` alone, so the test has to name `v`.

```c title="remove_value.c"
#include <stdio.h>

/* Removes every copy of v from a[0..n-1] in place. The other
   values keep their order at the front. Returns how many stay. */
int remove_value(int a[], int n, int v)
{
    int w = 0, r;
    for (r = 0; r < n; r++)
        if (a[r] != v)
            a[w++] = a[r];
    return w;
}

int main(void)
{
    int a[] = {4, 2, 4, 9, 4, 4, 7};
    int i, k = remove_value(a, 7, 4);
    printf("k = %d:", k);
    for (i = 0; i < k; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

```text id="lc27-out" output-of="remove_value.c"
k = 3: 2 9 7
```

<SeeLink src="verify/see/remove_value.c" output="lc27-out" label="Step through this in See" />

### Trace on our example {#lc27-trace}

The trace shows `a = 4 2 4 9 4 4 7` with `v = 4`. The writer `w` starts at 0.

- At `r = 0` the value is 4, equal to `v`, so it is skipped and the kept part is still empty.
- At `r = 1` the value 2 differs from `v`. It is copied to `a[0]` and `w` becomes 1.
- At `r = 2` the value is 4 and is skipped.
- At `r = 3` the value 9 is copied to `a[1]` and `w` becomes 2.
- At `r = 4` and `r = 5` the value is 4 and is skipped both times.
- At `r = 6` the value 7 is copied to `a[2]` and `w` becomes 3.

The function returns `w = 3`. Three cells were copied and four were skipped. The whole array now reads 2 9 7 9 4 4 7, where the first three cells are the answer and the last four are leftovers that the returned count excludes.

<details><summary>Trace of the run</summary>

```text id="lc27-trace" output-of="remove_value_trace.c"
start: w = 0, v = 4, a = 4 2 4 9 4 4 7
r = 0, a[r] = 4, w = 0: equals v, skip; kept part =
r = 1, a[r] = 2, w = 0: not v, copy it to a[0], w becomes 1; kept part = 2
r = 2, a[r] = 4, w = 1: equals v, skip; kept part = 2
r = 3, a[r] = 9, w = 1: not v, copy it to a[1], w becomes 2; kept part = 2 9
r = 4, a[r] = 4, w = 2: equals v, skip; kept part = 2 9
r = 5, a[r] = 4, w = 2: equals v, skip; kept part = 2 9
r = 6, a[r] = 7, w = 2: not v, copy it to a[2], w becomes 3; kept part = 2 9 7
returns w = 3; whole array now = 2 9 7 9 4 4 7
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc27-cost}

The reader visits each of the `n` cells once, makes one comparison and at most one copy, so the time is $O(n)$. The extra space is the two indices, $O(1)$.

An empty array returns 0. A single cell equal to `v` returns 0, and a single cell different from `v` returns 1. When every cell equals `v`, as in 3 3 3 with `v = 3`, nothing is copied and the answer is 0. When `v` does not occur, as in 1 2 3 with `v = 9`, every cell is copied onto itself and the answer is `n`; the test `w != r` before the copy would save those writes. A negative `v` works because the test is plain equality, and no value is ever added to another, so there is no overflow.

> [!NOTE] Interview corner
> **Say aloud.** I use a reader and a writer. I copy every value that differs from `v` to `a[w]` and advance `w`, so the rest keep their order. One pass, $O(n)$ time, $O(1)$ extra space, and I return `w` as the new length. The cells after it are leftovers.
>
> **Follow-ups.** If the order of the remaining values does not matter and `v` is rare, scan from the left and, whenever `a[i]` equals `v`, copy the last cell into `a[i]` and shrink `n`; that makes at most as many writes as there are copies of `v`. To remove every value from a small set, use the same loop with a test that checks membership in the set. If the removed values are needed too, partition the array as quicksort does, at the price of losing the order.
>
> **Classic mistakes.** Shifting the array on every hit. Comparing with `a[w - 1]`. Returning `n` instead of `w`. Starting both indices at 1 and losing `a[0]`.

## Squares in sorted order {#lc977}

Practise it on LeetCode: 977. Squares of a Sorted Array.

An array `a` of integers is sorted in increasing order and may contain negative numbers. Build a new array `out` that holds the square of every element, also in increasing order.

For `a = -7 -3 2 3 11` the squares are 49, 9, 4, 9 and 121, and the answer is 4 9 9 49 121. Squaring does not preserve the order of the input, because -7 is smaller than 2 but its square is larger.

### Brute force {#lc977-brute}

Square every element and sort the result. Squaring takes $n$ steps and a comparison sort takes $\Theta(n \log n)$, so the sort dominates. For $n = 10000$ that is roughly 130000 comparisons, against 10000 rounds for the method below.

The squares of a sorted array are not random, though. The negative elements give a decreasing run of squares (49 then 9 in our example) and the non-negative elements give an increasing run (4, 9, 121). The array of squares consists of two sorted runs, and the brute force ignores that structure.

<details><summary>Brute force program</summary>

```c title="sorted_squares_brute.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Brute force: square every element, then sort. */
void sorted_squares_brute(const int a[], int n,
                          int out[])
{
    int i;
    for (i = 0; i < n; i++)
        out[i] = a[i] * a[i];
    qsort(out, n, sizeof out[0], cmp_int);
}

int main(void)
{
    int a[] = {-7, -3, 2, 3, 11};
    int out[5], i;
    sorted_squares_brute(a, 5, out);
    for (i = 0; i < 5; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="sorted_squares_brute.c"
4 9 9 49 121 
```

</details>

### The key observation {#lc977-idea}

The largest square belongs to the element with the largest absolute value, and in a sorted array that element is either the first one (the most negative) or the last one (the most positive). So the largest square is always at one of the two ends. Put `lo` at the first element and `hi` at the last, compare the two squares, write the larger of them into the last free cell of `out`, and move that pointer inwards. The next largest square is then again at one of the two ends of what remains.

The answer is therefore filled from the back. The invariant is that `out[k+1..n-1]` holds the largest squares in order, and that the squares not yet used are those of `a[lo..hi]`, so the largest of them is `a[lo]` squared or `a[hi]` squared. The comparison has to be between the squares: in our example `a[lo] = -7` is smaller than `a[hi] = 3`, yet 49 is larger than 9.

<Quiz id="q4" />

### The solution in C {#lc977-code}

The loop keeps going while `lo <= hi`, so the last remaining element, where `lo` equals `hi`, is processed too. Each round computes `L` and `R`, the squares at the two ends. If `L > R` the left square is written to `out[k]` and `lo` moves right. Otherwise the right square is written and `hi` moves left. Either way `k` moves one cell towards the front. When the two squares are equal, either side may be taken, and the written value is the same. The complete program is in the box below the function.

```c id="lc977-core"
void sorted_squares(const int a[], int n, int out[])
{
    int lo = 0, hi = n - 1, k = n - 1;
    while (lo <= hi) {
        int L = a[lo] * a[lo];
        int R = a[hi] * a[hi];
        if (L > R) {
            out[k--] = L;
            lo++;
        } else {
            out[k--] = R;
            hi--;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="sorted_squares.c"
#include <stdio.h>

/* a is sorted, may hold negatives. Stores the squares
   of its elements, in increasing order, in out[0..n-1]. */
void sorted_squares(const int a[], int n, int out[])
{
    int lo = 0, hi = n - 1, k = n - 1;
    while (lo <= hi) {
        int L = a[lo] * a[lo];
        int R = a[hi] * a[hi];
        if (L > R) {
            out[k--] = L;
            lo++;
        } else {
            out[k--] = R;
            hi--;
        }
    }
}

int main(void)
{
    int a[] = {-7, -3, 2, 3, 11};
    int out[5], i;
    sorted_squares(a, 5, out);
    for (i = 0; i < 5; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc977-out" output-of="sorted_squares.c"
4 9 9 49 121 
```

<SeeLink src="verify/see/sorted_squares.c" output="lc977-out" label="Step through this in See" />

### Trace on our example {#lc977-trace}

Each row of the trace is one round on `a = -7 -3 2 3 11`. The columns `L` and `R` are the squares at the two ends, and the last column shows `out` with the unwritten cells shown as 0.

- Step 1: `lo = 0`, `hi = 4`. The squares are 49 and 121. The right one is larger, so 121 goes to `out[4]` and `hi` becomes 3.
- Step 2: the squares are 49 and 9. The left one is larger, so 49 goes to `out[3]` and `lo` becomes 1.
- Step 3: `a[lo]` is -3 and `a[hi]` is 3, and both squares are 9. The test `L > R` is false, so the right square is taken, 9 goes to `out[2]` and `hi` becomes 2. Taking the left one would give the same array.
- Step 4: the squares are 9 and 4, so the left 9 goes to `out[1]` and `lo` becomes 2.
- Step 5: `lo` and `hi` are both 2, the one element left, whose square 4 goes to `out[0]`.

After five rounds `out` is 4 9 9 49 121.

<details><summary>Trace of the run</summary>

```text id="lc977-trace" output-of="trace_sorted_squares.c"
step lo hi k  a[lo] a[hi]   L   R  take  out
   1  0  4 4    -7    11  49 121  R    0 0 0 0 121
   2  0  3 3    -7     3  49   9  L    0 0 0 49 121
   3  1  3 2    -3     3   9   9  R    0 0 9 49 121
   4  1  2 1    -3     2   9   4  L    0 9 9 49 121
   5  2  2 0     2     2   4   4  R    4 9 9 49 121
```

</details>

<Quiz id="q5" />

### Cost and edge cases {#lc977-cost}

Every round writes one cell of `out` and removes one element from `a[lo..hi]`, so the loop runs exactly `n` times with constant work in each, which gives $\Theta(n)$ time. Besides `out`, which is the answer, the function uses `lo`, `hi`, `k`, `L` and `R`, so the extra space is $\Theta(1)$. The brute force takes $\Theta(n \log n)$.

An empty array makes the loop skip, and `out` stays untouched. A one-element array runs one round. When all values are negative, as in -3 -2 -1, the left square wins every round and the answer is 1 4 9. When all values are zero or positive, the right square wins every round. The product `a[i] * a[i]` fits in a 32-bit `int` only while $|a[i]| \le 46340$, because 46340 squared is 2147395600 and `INT_MAX` is 2147483647. For larger values compute the squares in a wider type such as `long long`, and ask the interviewer about the value range.

> [!NOTE] Interview corner
> **Say aloud.** The brute force squares and sorts, in $O(n \log n)$. The squares form two sorted runs, a decreasing one from the negatives and an increasing one from the rest, so the largest square is at one of the two ends. I compare the two end squares, write the larger at the back of the result and move that pointer inwards, which takes $O(n)$.
>
> **Follow-ups.** The result can also be built from the front: find where the negatives end and merge the two runs, starting from the smallest square. Doing the job in place is hard, because the position of a square in the answer differs from the position of its element. If the array is not sorted, square and sort, at $O(n \log n)$.
>
> **Classic mistakes.** Filling `out` from the front, where the smallest square can be in the middle. Comparing `a[lo]` with `a[hi]` instead of their squares. Writing `lo < hi` and missing the last element. Forgetting overflow for large inputs.

## What the three problems share {#shared}

Problems 1 and 2 are one idea with two tests. The writer marks the end of the answer, the reader looks at every cell once, and the test decides whether the cell joins the answer: it differs from the last kept value in the first problem and it differs from `v` in the second. The invariant `w <= r` explains why the front of the array can be overwritten safely during the pass. A third variant, such as removing every value that is negative, only changes the test.

The squares problem uses the other shape. Its pointers start at the two ends, and every round settles one cell of the answer for good, so the work is $n$ rounds. All three problems run in linear time with constant extra space, and in each of them the brute force differs by a factor of $n$ or of $\log n$.

As a last exercise, change `dedup_sorted` so that each value may stay twice, and check by hand that 1 1 1 2 2 3 becomes 1 1 2 2 3.
