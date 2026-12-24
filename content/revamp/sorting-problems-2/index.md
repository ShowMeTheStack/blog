---
title: "Sorting 2: Sorting Without Library Help and Three-Way Partition of Colors"
slug: "sorting-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems that sort an array: a full sort with guaranteed speed, and a one-pass sort of an array that holds only three different values."
tags: [data-structures, algorithms, interview-problems, sorting, c]
series: "Data Structures and Algorithms"
series_order: 99
teaches: [lc912-sort-an-array, lc75-sort-colors]
mentions: [comparison-sort-lower-bound, counting-sort, stable-counting-sort-prefix-sums, radix-sort-lsd]
prerequisites: [sorting-lower-bound-and-linear-sorts, sorting-problems-1]
merged_from: []
---

Some sorting problems ask for a sorted array, and others use an idea from inside sorting to answer a narrower question faster than a full sort would. This chapter has one of each, and both use tools from earlier chapters. A [merge](/merge-sort#merge) joins two sorted runs by comparing their fronts. A [partition](/quick-sort#partitioning) puts small values on one side of a wall and large values on the other by swapping pairs that sit on the wrong side. The [comparison lower bound](/sorting-lower-bound-and-linear-sorts#lower-bound) says that no sort based on comparisons beats about $n \log n$ steps, and [counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort) gets around it when the range of values is small.

The first problem is to sort an array without the library sort and with a speed that holds even in the worst case. The second sorts an array of 0s, 1s and 2s in a single pass.

## Sort it yourself {#lc912}

Practise it on LeetCode: 912. Sort an Array.

An array holds up to 50000 integers, each between -50000 and 50000, and values may repeat. The task is to return the array in increasing order. The library sort is not allowed, and the method must be fast on every input, including the ones an adversary would choose. Our example is the eight values 5, -2, 9, 1, 5, 6, -2, 3, and the answer is -2, -2, 1, 3, 5, 5, 6, 9. The repeated 5 and the repeated -2 check that duplicates survive.

### Brute force {#lc912-brute}

The simplest sort from the earlier chapters is [insertion sort](/insertion-sort): take each value in turn and slide it left past every larger value. The program below does this and prints the right answer on the example, so correctness is not in question. The cost is. On an array in reverse order, the value at position $i$ slides past all $i$ values before it, so the total is $1 + 2 + \dots + (n-1) = n(n-1)/2$ moves. For $n = 50000$ that is 1,249,975,000 moves, more than a billion, which is too slow when a test holds several large inputs. On an array that is already sorted the same program needs only about $n$ steps, which is why the worst case has to be tested on purpose.

<details><summary>Brute force program</summary>

```c title="sort_array_brute.c"
#include <stdio.h>

/* Brute force: insertion sort. Up to n * n / 2 steps. */
void sort_brute(int a[], int n)
{
    int i, j, key;
    for (i = 1; i < n; i++) {
        key = a[i];
        j = i - 1;
        while (j >= 0 && a[j] > key) {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = key;
    }
}

int main(void)
{
    int a[] = {5, -2, 9, 1, 5, 6, -2, 3};
    int i;
    sort_brute(a, 8);
    for (i = 0; i < 8; i++)
        printf("%d%c", a[i], i < 7 ? ' ' : '\n');
    return 0;
}
```

```text output-of="sort_array_brute.c"
-2 -2 1 3 5 5 6 9
```

</details>

### The key observation {#lc912-idea}

Two facts combine into a faster method. The first is that merging two sorted arrays with $p$ and $q$ values takes at most $p + q - 1$ comparisons: every comparison places one value in the output, and the merge ends as soon as one side runs out. The second is that an array of one value is already sorted.

So split the range into two halves, sort each half by the same method, and merge the sorted halves. The splitting continues until a piece holds a single value, and then nothing is left to do. Every level of splitting merges each value once, so a level costs about $n$ steps, and halving $n$ values down to single values takes about $\log_2 n$ levels. Nothing in this argument looks at the order of the input, so the bound holds for every input.

An interviewer usually raises quicksort at this point. A quicksort whose pivot is the first value takes $n(n-1)/2$ steps on sorted input and on input of equal values, the same count as the brute force above, because each partition peels off only one value. Saying this aloud shows why the merge-based method is chosen.

### The solution in C {#lc912-code}

`merge_sort` receives the array, a work array `tmp` of the same size, and a half-open range: the values `a[lo]` to `a[hi-1]`, with `hi` itself excluded. A range with fewer than two values is already sorted, so the function returns, and this single test covers the empty array too. Otherwise `mid` splits the range into `lo..mid-1` and `mid..hi-1`, both halves are sorted recursively and `merge` joins them. The midpoint is written `lo + (hi - lo) / 2` because `lo + hi` could overflow an `int` for very large ranges, while the difference cannot.

The helper `merge`, shown in the full program, walks `i` through the left half, `j` through the right half and `k` through the output in `tmp`. At each step it copies the smaller front value. The test is `a[i] <= a[j]`, so on a tie the left value goes first and equal values keep their original order. When one half is empty, the rest of the other half is copied, and finally the merged run is copied back from `tmp` into `a`.

```c id="lc912-core"
/* Sorts a[lo..hi-1] in increasing order. tmp is a work array of the
   same size as a. Always about n log n steps. */
void merge_sort(int a[], int tmp[],
                int lo, int hi)
{
    int mid;
    if (hi - lo < 2)
        return;
    /* lo + hi could overflow, this cannot */
    mid = lo + (hi - lo) / 2;
    merge_sort(a, tmp, lo, mid);
    merge_sort(a, tmp, mid, hi);
    merge(a, tmp, lo, mid, hi);
}
```

<details><summary>Full program</summary>

```c title="sort_array.c"
#include <stdio.h>

/* Merges the sorted halves a[lo..mid-1] and a[mid..hi-1]
   through tmp. */
static void merge(int a[], int tmp[],
                  int lo, int mid, int hi)
{
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        /* <= keeps equal values in order */
        if (a[i] <= a[j])
            tmp[k++] = a[i++];
        else
            tmp[k++] = a[j++];
    }
    while (i < mid)
        tmp[k++] = a[i++];
    while (j < hi)
        tmp[k++] = a[j++];
    for (k = lo; k < hi; k++)
        a[k] = tmp[k];
}

/* Sorts a[lo..hi-1] in increasing order. tmp is a work array of the
   same size as a. Always about n log n steps. */
void merge_sort(int a[], int tmp[],
                int lo, int hi)
{
    int mid;
    if (hi - lo < 2)
        return;
    /* lo + hi could overflow, this cannot */
    mid = lo + (hi - lo) / 2;
    merge_sort(a, tmp, lo, mid);
    merge_sort(a, tmp, mid, hi);
    merge(a, tmp, lo, mid, hi);
}

int main(void)
{
    int a[] = {5, -2, 9, 1, 5, 6, -2, 3}, tmp[8];
    int i;
    merge_sort(a, tmp, 0, 8);
    for (i = 0; i < 8; i++)
        printf("%d%c", a[i], i < 7 ? ' ' : '\n');
    return 0;
}
```

</details>

```text id="lc912-out" output-of="sort_array.c"
-2 -2 1 3 5 5 6 9
```

<SeeLink src="verify/see/sort_array.c" output="lc912-out" label="Step through this in See" />

<Quiz id="q1" />

### Trace on our example {#lc912-trace}

The trace prints every call and every merge. The call on the whole range 0 to 8 splits at 4, the call on 0 to 4 splits at 2, and the calls keep splitting until the pieces are single values. Then the merges begin from the bottom.

The first merge joins 5 and -2. The comparison finds 5 larger than -2, so -2 goes out first, and then the left side is the only one left, so 5 is copied: the run is -2, 5. The second merge turns 9 and 1 into 1, 9. The merge of -2, 5 with 1, 9 compares -2 with 1 and takes -2, compares 5 with 1 and takes 1, compares 5 with 9 and takes 5, and then copies 9, which gives -2, 1, 5, 9. The right half of the array goes through the same steps. Its merges give 5, 6 and then -2, 3, and the merge of those two runs gives -2, 3, 5, 6.

The final merge joins -2, 1, 5, 9 with -2, 3, 5, 6. Its first comparison sees -2 on both sides. Because the test is `<=`, the left -2 goes out first, so equal values keep their original order. Seven comparisons place seven values, and the last value, 9, is copied without a comparison. The whole run makes 7 merges and 16 comparisons, and the array ends as -2, -2, 1, 3, 5, 5, 6, 9.

<details><summary>Trace of the run</summary>

```text id="lc912-trace" output-of="sort_array_trace.c"
call merge_sort(lo = 0, hi = 8): mid = 4
  call merge_sort(lo = 0, hi = 4): mid = 2
    call merge_sort(lo = 0, hi = 2): mid = 1
      call merge_sort(lo = 0, hi = 1): one element or none, return
      call merge_sort(lo = 1, hi = 2): one element or none, return
MERGE left 5 | right -2   (lo = 0, mid = 1, hi = 2)
  i = 0, j = 1, k = 0: a[i] = 5 >  a[j] = -2, take right -2
  i = 0, j = 2, k = 1: right is empty, copy left 5
  result -2 5
    call merge_sort(lo = 2, hi = 4): mid = 3
      call merge_sort(lo = 2, hi = 3): one element or none, return
      call merge_sort(lo = 3, hi = 4): one element or none, return
MERGE left 9 | right 1   (lo = 2, mid = 3, hi = 4)
  i = 2, j = 3, k = 2: a[i] = 9 >  a[j] = 1, take right 1
  i = 2, j = 4, k = 3: right is empty, copy left 9
  result 1 9
MERGE left -2 5 | right 1 9   (lo = 0, mid = 2, hi = 4)
  i = 0, j = 2, k = 0: a[i] = -2 <= a[j] = 1, take left -2
  i = 1, j = 2, k = 1: a[i] = 5 >  a[j] = 1, take right 1
  i = 1, j = 3, k = 2: a[i] = 5 <= a[j] = 9, take left 5
  i = 2, j = 3, k = 3: left is empty, copy right 9
  result -2 1 5 9
  call merge_sort(lo = 4, hi = 8): mid = 6
    call merge_sort(lo = 4, hi = 6): mid = 5
      call merge_sort(lo = 4, hi = 5): one element or none, return
      call merge_sort(lo = 5, hi = 6): one element or none, return
MERGE left 5 | right 6   (lo = 4, mid = 5, hi = 6)
  i = 4, j = 5, k = 4: a[i] = 5 <= a[j] = 6, take left 5
  i = 5, j = 5, k = 5: left is empty, copy right 6
  result 5 6
    call merge_sort(lo = 6, hi = 8): mid = 7
      call merge_sort(lo = 6, hi = 7): one element or none, return
      call merge_sort(lo = 7, hi = 8): one element or none, return
MERGE left -2 | right 3   (lo = 6, mid = 7, hi = 8)
  i = 6, j = 7, k = 6: a[i] = -2 <= a[j] = 3, take left -2
  i = 7, j = 7, k = 7: left is empty, copy right 3
  result -2 3
MERGE left 5 6 | right -2 3   (lo = 4, mid = 6, hi = 8)
  i = 4, j = 6, k = 4: a[i] = 5 >  a[j] = -2, take right -2
  i = 4, j = 7, k = 5: a[i] = 5 >  a[j] = 3, take right 3
  i = 4, j = 8, k = 6: right is empty, copy left 5
  i = 5, j = 8, k = 7: right is empty, copy left 6
  result -2 3 5 6
MERGE left -2 1 5 9 | right -2 3 5 6   (lo = 0, mid = 4, hi = 8)
  i = 0, j = 4, k = 0: a[i] = -2 <= a[j] = -2, take left -2
  i = 1, j = 4, k = 1: a[i] = 1 >  a[j] = -2, take right -2
  i = 1, j = 5, k = 2: a[i] = 1 <= a[j] = 3, take left 1
  i = 2, j = 5, k = 3: a[i] = 5 >  a[j] = 3, take right 3
  i = 2, j = 6, k = 4: a[i] = 5 <= a[j] = 5, take left 5
  i = 3, j = 6, k = 5: a[i] = 9 >  a[j] = 5, take right 5
  i = 3, j = 7, k = 6: a[i] = 9 >  a[j] = 6, take right 6
  i = 3, j = 8, k = 7: right is empty, copy left 9
  result -2 -2 1 3 5 5 6 9
sorted: -2 -2 1 3 5 5 6 9
```

</details>

### Cost and edge cases {#lc912-cost}

**Time.** Let $T(n)$ be the cost of sorting $n$ values. The two recursive calls each sort about $n/2$ values and the merge costs at most $n$ steps, so $T(n) = 2\,T(n/2) + n$. Unrolling this by levels is clearer. Level 0 is one merge of $n$ values. Level 1 is two merges of $n/2$ values, level 2 is four merges of $n/4$ values, and level $j$ is $2^j$ merges of $n/2^j$ values. Each level therefore handles $n$ values in total. Splitting stops at single values, so the number of levels is the number of halvings needed to reach 1, which is $\lceil \log_2 n \rceil$. For 8 values that is 3 levels, and the merges at those levels number $1 + 2 + 4 = 7$, as in the trace. For $n = 50000$ there are 16 levels, because $2^{15} = 32768$ is below 50000 and $2^{16} = 65536$ is above it. The work is about $50000 \times 16 = 800000$ steps, against 1,249,975,000 for insertion sort on reversed input. The running time is $\Theta(n \log n)$ for every input order, and by the comparison lower bound no comparison sort can do better in the worst case.

**Space.** The work array `tmp` holds $n$ values, and the recursion is about $\log_2 n$ calls deep, so the extra space is $O(n)$.

**Edge cases.**
- An empty array and an array of one value return at once, because the range has fewer than two values.
- All values equal: the cost is still $n \log n$, and the order of equal values is unchanged.
- Sorted and reversed input cost the same as any other order.
- Extreme values such as the smallest and largest `int` are safe, because the values are only compared and never added or subtracted. The arithmetic is on indices.
- When the range of values is small, as here with 100001 possible values, counting sort is an alternative. It keeps one counter for each possible value and needs $n$ steps plus a pass over the 100001 counters, with no comparisons at all. Merge sort is the answer that does not depend on the range.

> [!NOTE] Interview corner
> **What to say aloud.** Insertion sort is quadratic, 1,249,975,000 moves at the largest input. I need a worst case of $n \log n$, so I split in half, sort both halves and merge them. Each level of the recursion costs $n$ and there are about $\log_2 n$ levels. I use one work array and take from the left on ties so equal values keep their order.
>
> **Follow-ups.** Is it stable? Yes, because of `<=`. Can it be done in place? Not simply with arrays; a linked list can be merged without a work array, as in [merge sort on linked lists](/merge-sort#linked-lists). How would you count inversions? While merging, whenever a right value goes out before the remaining left values, add the number of left values still waiting. What if the range of values is small? Use counting sort.
>
> **Classic mistakes.** Writing `<` in the merge loses stability. Forgetting to copy the merged run back into `a`, or forgetting to copy the leftover values, gives wrong output. Allocating `tmp` inside every call spends time on memory. Choosing quicksort with the first value as pivot gives the quadratic worst case on sorted input.

<Quiz id="q2" />

## Sort three kinds in one pass {#lc75}

Practise it on LeetCode: 75. Sort Colors.

An array holds only the values 0, 1 and 2, which we can read as three colours. The task is to sort it in place, in a single pass over the array, without a library sort. Our example is 1, 2, 0, 2, 1, 0, 0, and the answer is 0, 0, 0, 1, 1, 2, 2. The values are not general numbers, so the problem has more structure than the previous one, and the solution should use it.

### Brute force {#lc75-brute}

Count how many 0s, 1s and 2s the array holds in one pass, then write that many 0s, then 1s, then 2s in a second pass. This takes $2n$ steps and three counters, so it is $O(n)$, and it is a correct answer when two passes are allowed. On the example the counts are 3, 2 and 2. It is worth saying first in an interview. The statement here asks for one pass, and the count-and-rewrite method also fails when the array holds records that carry a colour field, because rewriting from counts would discard the rest of each record. A method that moves the records themselves is needed.

<details><summary>Brute force program</summary>

```c title="sort_colors_brute.c"
#include <stdio.h>

/* Brute force: pass 1 counts the 0s, 1s and 2s,
   pass 2 writes them back in order. */
void sort_colors_brute(int a[], int n)
{
    int count[3] = {0, 0, 0}, i, v, k = 0;
    for (i = 0; i < n; i++)
        count[a[i]]++;
    for (v = 0; v < 3; v++)
        for (i = 0; i < count[v]; i++)
            a[k++] = v;
}

int main(void)
{
    int a[] = {1, 2, 0, 2, 1, 0, 0};
    int i;
    sort_colors_brute(a, 7);
    for (i = 0; i < 7; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
```

```text output-of="sort_colors_brute.c"
0 0 0 1 1 2 2 
```

</details>

### The key observation {#lc75-idea}

The partition step from [quick sort with three-way partitioning](/quick-sort#three-way) solves this directly. Take the middle colour 1 as the pivot. Three indices `lo`, `mid` and `hi` cut the array into four regions:

- `a[0..lo-1]` holds 0s,
- `a[lo..mid-1]` holds 1s,
- `a[mid..hi]` has not been looked at yet,
- `a[hi+1..]` holds 2s.

At the start the first three regions other than the unseen one are empty, and the unseen region is the whole array. Each step looks at `a[mid]`.

- A 1 is already in the right region, so `mid` moves one place right.
- A 0 belongs on the left. The value at `a[lo]` is a 1, or `lo` equals `mid` and it is the same cell, so swapping puts the 0 in place and sends a 1 to `mid`. Both `lo` and `mid` move right.
- A 2 belongs on the right. Swap it with `a[hi]` and move `hi` one place left. The value that arrived at `a[mid]` came from the unseen region and has not been looked at, so `mid` stays where it is.

In every case the unseen region loses exactly one cell, so the loop runs until the region is empty, in exactly $n$ steps.

### The solution in C {#lc75-code}

The loop condition is `mid <= hi`: when `mid` equals `hi` one unseen value is left, and a test of `mid < hi` would skip it. The `swap` helper exchanges two cells through a temporary. The three branches of the loop are the three cases above, and the only difference between the 0 branch and the 2 branch is which index moves: after the swap with `lo` both `lo` and `mid` advance, after the swap with `hi` only `hi` moves.

```c id="lc75-core"
static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

/* a holds only 0, 1 and 2. Sorts it in one pass,
   in place: a[0..lo-1] is 0, a[lo..mid-1] is 1,
   a[mid..hi] is not looked at yet, a[hi+1..] is 2. */
void sort_colors(int a[], int n)
{
    int lo = 0, mid = 0, hi = n - 1;
    while (mid <= hi) {
        if (a[mid] == 0) {
            swap(&a[lo], &a[mid]);
            lo++;
            mid++;
        } else if (a[mid] == 1) {
            mid++;
        } else {
            swap(&a[mid], &a[hi]);
            hi--;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="sort_colors.c"
#include <stdio.h>

static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

/* a holds only 0, 1 and 2. Sorts it in one pass,
   in place: a[0..lo-1] is 0, a[lo..mid-1] is 1,
   a[mid..hi] is not looked at yet, a[hi+1..] is 2. */
void sort_colors(int a[], int n)
{
    int lo = 0, mid = 0, hi = n - 1;
    while (mid <= hi) {
        if (a[mid] == 0) {
            swap(&a[lo], &a[mid]);
            lo++;
            mid++;
        } else if (a[mid] == 1) {
            mid++;
        } else {
            swap(&a[mid], &a[hi]);
            hi--;
        }
    }
}

int main(void)
{
    int a[] = {1, 2, 0, 2, 1, 0, 0};
    int i;
    sort_colors(a, 7);
    for (i = 0; i < 7; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc75-out" output-of="sort_colors.c"
0 0 0 1 1 2 2 
```

<SeeLink src="verify/see/sort_colors.c" output="lc75-out" label="Step through this in See" />

### Trace on our example {#lc75-trace}

The trace prints one line per step, with the value at `mid`, the action, the three indices after the step, and the array. Our array is 1, 2, 0, 2, 1, 0, 0, with `lo` and `mid` at 0 and `hi` at 6.

1. `a[mid]` is 1, so `mid` moves to 1.
2. `a[mid]` is 2. It swaps with the last cell, which holds a 0, and `hi` becomes 5. The array is 1, 0, 0, 2, 1, 0, 2, and `mid` stays at 1 because the new value there, a 0, is still unseen.
3. `a[mid]` is 0. It swaps with `a[lo]`, which holds the 1 at index 0, and `lo` and `mid` become 1 and 2. The array is 0, 1, 0, 2, 1, 0, 2.
4. `a[mid]` is 0 again, and swapping with `a[lo]` gives 0, 0, 1, 2, 1, 0, 2 with `lo` at 2 and `mid` at 3.
5. `a[mid]` is 2. It swaps with `a[5]`, which holds a 0, and `hi` becomes 4. The array is 0, 0, 1, 0, 1, 2, 2.
6. `a[mid]` is 0 and swaps with `a[lo]`, so the array is 0, 0, 0, 1, 1, 2, 2, with `lo` at 3 and `mid` at 4.
7. `a[mid]` is 1, so `mid` becomes 5, which is past `hi`. The loop ends.

The run takes 7 steps, one for each value, and 5 swaps. The two steps that did not swap were the two 1s examined in place, in steps 1 and 7.

<details><summary>Trace of the run</summary>

```text id="lc75-trace" output-of="trace_sort_colors.c"
start            lo=0 mid=0 hi=6  1 2 0 2 1 0 0 
step a[mid] action              lo mid hi  array after
   1      1 mid++                    0   1  6  1 2 0 2 1 0 0 
   2      2 swap mid,hi; hi--        0   1  5  1 0 0 2 1 0 2 
   3      0 swap lo,mid; lo++ mid++  1   2  5  0 1 0 2 1 0 2 
   4      0 swap lo,mid; lo++ mid++  2   3  5  0 0 1 2 1 0 2 
   5      2 swap mid,hi; hi--        2   3  4  0 0 1 0 1 2 2 
   6      0 swap lo,mid; lo++ mid++  3   4  4  0 0 0 1 1 2 2 
   7      1 mid++                    3   5  4  0 0 0 1 1 2 2 
7 steps, 5 swaps
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc75-cost}

**Time.** Every step shrinks the unseen region, which has `hi - mid + 1` cells, by exactly one cell, so the loop runs exactly $n$ steps and does at most one swap in each. The time is $O(n)$ in one pass. The example took 7 steps and 5 swaps. The extra space is three indices and a temporary, which is $O(1)$.

**Edge cases.**
- An empty array has `hi = -1`, so the loop never starts.
- A single value takes one step and stays.
- All values equal, such as 2, 2, 2, 2, still takes $n$ steps. Each swap exchanges a cell with another cell holding the same value.
- An array that is already sorted, such as 0, 1, 2, and the reverse, 2, 1, 0, both come out as 0, 1, 2.
- The method assumes every value is 0, 1 or 2. Any other value would be treated as a 2 by the last branch.
- The method is not stable. A swap with `a[hi]` can change the order of equal values. For plain numbers this makes no difference, and for records it does.

> [!NOTE] Interview corner
> **What to say aloud.** Counting the three values and rewriting is linear with two passes. For one pass I keep three regions, 0s on the left, 2s on the right and the unseen values between, and I look at `a[mid]`. A 0 swaps with the left boundary and both indices advance. A 1 advances `mid`. A 2 swaps with the right boundary and `hi` retreats. The unseen region shrinks by one each step, so the cost is exactly $n$ steps and constant space.
>
> **Follow-ups.** Why does `mid` stay after a swap with `hi`? The value that arrives has not been examined yet. Why does `mid` advance after a swap with `lo`? The value that arrives came from the region of 1s. Is it stable? No. For four kinds, run two partitions, or use counting sort. For many values with few distinct kinds, counting sort is the natural tool.
>
> **Classic mistakes.** Advancing `mid` after the swap with `hi` is the most common bug: on 1, 2, 0 it ends with 1, 0, 2. A loop condition of `mid < hi` skips the last unseen value. Forgetting to move `lo` after a swap with a 0 loses the boundary.

<Quiz id="q4" />

## What the two problems share {#shared}

Both solutions keep the array divided into regions whose state is known, and each step grows one region. In merge sort the regions are sorted runs, and a merge joins two of them. In the colour sort they are the 0s, the 1s, the unseen values and the 2s, and each step moves one value into its region.

The choice between them depends on the keys. When the keys are general numbers, merge sort gives $n \log n$ steps on every input, and the comparison lower bound shows that this cannot be improved with comparisons alone. When the keys take a handful of known values, a partition sorts in one pass of $n$ steps, and counting sort extends the same idea to a larger range of small keys. The quadratic insertion sort and the count-and-rewrite pass are the brute forces, and each is a good first answer to state before moving to the faster method.
