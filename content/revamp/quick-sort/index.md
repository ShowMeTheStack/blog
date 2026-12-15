---
title: "Quick Sort: Partitioning, Pivots and Quickselect"
slug: "quick-sort"
date: "2024-01-03T10:29:33.564Z"
updated: "2026-12-14"
description: "Quicksort partitions an array around a pivot and sorts the two sides in place. This chapter traces Lomuto's and Hoare's partitions, explains the quadratic worst case and how pivot choice avoids it, derives the 2n ln n average, bounds the stack, handles duplicates with three-way partitioning and finds the k-th smallest with quickselect."
tags: [data-structures, algorithms, sorting, quick-sort, partitioning, quickselect, divide-and-conquer, c]
series: "Data Structures and Algorithms"
series_order: 11
teaches: [partitioning, lomuto-partition, hoare-partition, pivot-selection, median-of-three, randomized-quicksort, worst-case-sorted-input, average-case-analysis, recursion-depth-and-stack-space, smaller-side-first-recursion, three-way-partition-duplicates, quickselect, introsort]
mentions: [divide-and-conquer, merge-sort, stability, in-place-sorting, comparison-sort-model, big-theta, best-worst-average-case, recursion-stack-space, stack-overflow, insertion-sort, small-n-cutoff-in-hybrid-sorts, heapsort, top-k-with-min-heap, dutch-national-flag, median-of-medians, recurrence-relations, master-theorem, qsort-comparator, strux-workbench]
prerequisites: [performance-of-algorithms, introduction-to-sorting, insertion-sort, merge-sort]
merged_from: [quick-sort]
---

[Merge sort](/merge-sort) splits an array without looking at the values and does its real work afterwards, in the merge, which needs a second array. Quicksort turns this around. It does its work first, by moving the small values to the left and the large values to the right of one chosen value, the pivot. After that the two sides can be sorted separately and nothing is left to combine. Quicksort needs no second array, its inner loop is one comparison and an occasional swap, and on random input it is usually the fastest comparison sort in practice. Its weakness is a quadratic worst case, which a simple version hits on input that is already sorted. Much of this chapter is about where that worst case comes from and how real implementations avoid it.

**Prerequisites:** [Sorting basics](/introduction-to-sorting) for stability and in-place sorting, [merge sort](/merge-sort#recurrence) for the $n \log n$ recurrence, and [recursion in C](/recursion-in-c) for call frames.

## Partitioning around a pivot {#partitioning}

To **partition** a range `a[lo..hi]` around a pivot value $x$ is to rearrange it so that, for some index $p$,

- every value in `a[lo..p-1]` is at most $x$,
- `a[p]` holds $x$,
- every value in `a[p+1..hi]` is at least $x$.

Take the eight values 6 3 9 1 8 2 7 5 and the pivot 5. Three values are smaller than 5, so any partition puts 3, 1 and 2 in some order at indices 0 to 2, then 5 at index 3, then 6, 9, 8 and 7 in some order. The two sides are not sorted; they are only separated.

The important fact is that the pivot is now in its **final place**. Everything to its left is no larger and everything to its right is no smaller, so in the sorted array 5 also sits at index 3. That gives the whole algorithm.

1. If the range has fewer than two elements, it is sorted; stop.
2. Partition the range. The pivot lands at some index $p$.
3. Sort `a[lo..p-1]` and `a[p+1..hi]` the same way.

Correctness follows by induction on the length of the range. Both sides are shorter than the range, so they come back sorted, and since no value on the left exceeds the pivot and no value on the right is below it, the whole range is sorted. In the language of [divide and conquer](/divide-and-conquer-and-recurrences#pattern), all the work is in the divide step and the combine step is empty. The quality of the split depends entirely on the pivot: if it is near the median, both sides are about half as long, and if it is the smallest or largest value, one side is empty.

## Lomuto's partition {#lomuto}

The simplest partition scheme is usually credited to Nico Lomuto. It takes the **last** element as the pivot and scans the range once from left to right with an index `j`. A second index `i` marks the end of a growing zone of values that are at most the pivot. It is also the version that Strux animates.

```c id="lomuto-key"
// Lomuto: the last element is the pivot.
int partition(int a[], int lo, int hi)
{
    int pivot = a[hi];
    int i = lo - 1;                  // a[lo..i] <= pivot
    for (int j = lo; j < hi; j++) {
        comparisons++;
        if (a[j] <= pivot) {
            i++;
            swap(&a[i], &a[j]);
        }
    }
    swap(&a[i + 1], &a[hi]);         // the pivot lands at i + 1
    return i + 1;
}

void quicksort(int a[], int lo, int hi)
{
    if (lo < hi) {
        int pivot = a[hi];
        int p = partition(a, lo, hi);
        show(lo, hi, pivot, p);      // print one line of the trace
        quicksort(a, lo, p - 1);
        quicksort(a, p + 1, hi);
    }
}
```

The loop keeps an **invariant**, a statement that is true before every iteration:

- `a[lo..i]` holds values at most the pivot,
- `a[i+1..j-1]` holds values greater than the pivot,
- `a[j..hi-1]` has not been examined yet, and `a[hi]` is the pivot.

When `a[j]` is greater than the pivot, the second zone simply grows by one as `j` moves on. When `a[j]` is at most the pivot, `i` moves up one place and the swap brings `a[j]` to the end of the first zone, while the value that stood there, the first of the greater values, moves to position `j`, the end of the second zone. Both zones stay intact. After the loop, the pivot is swapped into `i + 1`, the first slot of the greater zone, which is exactly its final place. Figure 1 traces the eight values from the previous section.

![Nine rows of eight cells. The first row is 6 3 9 1 8 2 7 5 with the pivot 5 in the last cell. In each following row j has visited one more cell. Values at most 5 collect in a blue zone on the left and larger values in an orange zone after it. The 3 is swapped to index 0, the 1 to index 1 and the 2 to index 2, each time trading places with the first orange value. The last row swaps the pivot into index 3, giving 3 1 2 5 8 9 7 6.](figures/lomuto-trace.svg)

*Figure 1. Lomuto's partition of 6 3 9 1 8 2 7 5. Blue: at most the pivot; orange: greater; white: not yet seen.*

The loop compares each of the other elements with the pivot exactly once, so partitioning a range of $m$ elements costs exactly $m - 1$ key comparisons, whatever the values are. Only the number of swaps depends on the data.

The complete program prints one line for each call that partitions; calls on one element or on an empty range return at once.

```text output-of="quick.c"
partition(0, 7) pivot 5 -> 3: 3 1 2 5 8 9 7 6
partition(0, 2) pivot 2 -> 1: 1 2 3 5 8 9 7 6
partition(4, 7) pivot 6 -> 4: 1 2 3 5 6 9 7 8
partition(5, 7) pivot 8 -> 6: 1 2 3 5 6 7 8 9
14 comparisons
```

<details><summary>Full program</summary>

```c title="quick.c"
// quick.c: quicksort with Lomuto's partition, printing each partition
#include <stdio.h>

static int a[] = {6, 3, 9, 1, 8, 2, 7, 5};
static const int n = sizeof a / sizeof a[0];
static long comparisons = 0;

static void show(int lo, int hi, int pivot, int p)
{
    printf("partition(%d, %d) pivot %d -> %d:", lo, hi, pivot, p);
    for (int k = 0; k < n; k++)
        printf(" %d", a[k]);
    printf("\n");
}

void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

// Lomuto: the last element is the pivot.
int partition(int a[], int lo, int hi)
{
    int pivot = a[hi];
    int i = lo - 1;                  // a[lo..i] <= pivot
    for (int j = lo; j < hi; j++) {
        comparisons++;
        if (a[j] <= pivot) {
            i++;
            swap(&a[i], &a[j]);
        }
    }
    swap(&a[i + 1], &a[hi]);         // the pivot lands at i + 1
    return i + 1;
}

void quicksort(int a[], int lo, int hi)
{
    if (lo < hi) {
        int pivot = a[hi];
        int p = partition(a, lo, hi);
        show(lo, hi, pivot, p);      // print one line of the trace
        quicksort(a, lo, p - 1);
        quicksort(a, p + 1, hi);
    }
}

int main(void)
{
    quicksort(a, 0, n - 1);
    printf("%ld comparisons\n", comparisons);
    return 0;
}
```

</details>

The four partitions work on ranges of 8, 3, 4 and 3 elements, so they make $7 + 2 + 3 + 2 = 14$ comparisons. The first pivot, 5, split the eight values into three and four, close to halves, and that is why the count is low.

**Problem.** Sort 5 3 7 2 8 with the same code. Which pivot does each partition use, where does it land, and how many comparisons are made in total?

> [!SOLUTION] Show solution
>
> 1. `partition(0, 4)` uses the pivot 8. All four other values are at most 8, so `i` keeps pace with `j` and every swap exchanges a value with itself. The pivot stays at index 4, and the call costs 4 comparisons. The right side is empty.
> 2. `partition(0, 3)` works on 5 3 7 2 with the pivot 2. No value is at most 2, so `i` stays at $-1$ and the pivot is swapped into index 0: the array becomes 2 3 7 5 8. This costs 3 comparisons, and now the left side is empty.
> 3. `partition(1, 3)` works on 3 7 5 with the pivot 5. The 3 stays where it is, the 7 is greater, and the pivot trades places with the 7: the array becomes 2 3 5 7 8, with the pivot at index 2. This costs 2 comparisons, and both sides have one element.
> 4. In total the sort makes
>
>    $$
>    4 + 3 + 2 = 9
>    $$
>
>    comparisons. Two of the three pivots were the largest or the smallest value of their range, which is the pattern behind the worst case in the next section.

<StruxReplay input="verify/strux/quick-old.json" label="Watch this sort in Strux" />

Strux reports 8 swaps for this run, because it counts every call of `swap`, including the 6 that exchange a value with itself; only 2 of them move anything.

<Quiz id="q1" />

## The worst case: sorted input {#worst-case}

Give the same code the eight values 5 12 19 26 33 40 47 54, which are already sorted. The pivot is always the last element, which is the largest value of its range. Every other value is at most the pivot, so the left side keeps all but one element and the right side is empty. Each call peels off a single element:

$$
7 + 6 + 5 + 4 + 3 + 2 + 1 = 28
$$

comparisons, as the lower half of Figure 2 shows. That is every pair of the eight values, the same count as [selection sort](/introduction-to-sorting#selection-counts).

<StruxReplay input="verify/strux/quick-sorted-8.json" label="Watch sorted input in Strux" />

For $n$ sorted values the count is

$$
\begin{aligned}
C(n) &= (n-1) + (n-2) + \dots + 1\\
&= \frac{n(n-1)}{2},
\end{aligned}
$$

which is $\Theta(n^2)$. In recurrence form, $C(n) = C(n-1) + (n-1)$ with $C(1) = 0$. Input sorted in reverse is just as bad. The first pivot is the smallest value, and its swap moves the largest value to the end, so from then on the pivots alternate between the largest and the smallest value of their range. Every split is still $n - 1$ and $0$. So is an array of equal values: every element is at most the pivot, so the split is again $n - 1$ and $0$. The recursion is $n$ calls deep in all three cases, a cost the section on [stack space](#stack-space) returns to.

![Top: the recursion tree for 6 3 9 1 8 2 7 5. The root call partitions all eight values with 7 comparisons, the two calls below it work on 3 1 2 and 8 9 7 6 with 2 and 3 comparisons, and one more call works on 9 7 8 with 2 comparisons, 14 in total. Bottom: for sorted input the calls form a path of ranges of size 8, 7, down to 2, costing 7, 6, down to 1 comparisons, 28 in total.](figures/recursion-trees.svg)

*Figure 2. Good pivots give a bushy, shallow tree; sorted input with the last element as pivot gives a path.*

The problem is not the particular choice of the last element. For any rule that picks the pivot from fixed positions, there are inputs on which it always picks an extreme value; for the first or last element, the most common such input is one that is already sorted, which occurs often in practice.

### The best case {#best-case}

The best case is a pivot that is always the median, so that a range of $m$ elements splits into two parts of about $m/2$. Then each level of the recursion tree compares fewer than $n$ elements with pivots, there are about $\log_2 n$ levels, and

$$
C(n) = 2\,C(n/2) + (n - 1)
$$

gives about $n \log_2 n$ comparisons, the same as merge sort. For eight values the fewest possible is 13, one fewer than the 14 of the running example. Solving such recurrences in general is the subject of [divide and conquer](/divide-and-conquer-and-recurrences#master).

> [!STRUX] Practice in Strux
> - [Quick sort](strux:topic/quick-sort) has presets for already sorted and reverse sorted input; predict the comparison count for each before you play it.
> - [Merge sort against quick sort](strux:compare/merge-sort,quick-sort) runs both on the same values; type 5 12 19 26 33 40 47 54 and compare the comparison counters.

<Quiz id="q2" />

## Hoare's partition {#hoare}

C. A. R. Hoare's original partition, published in 1961, scans from both ends at once. Index `i` moves right past values smaller than the pivot, index `j` moves left past values larger than the pivot, and when both have stopped, `a[i]` belongs on the right and `a[j]` on the left, so one swap fixes both. The scans continue until they cross. Strux's version, used here, takes the middle element as the pivot.

```c id="hoare-key"
// Returns j: a[lo..j] <= pivot and a[j+1..hi] >= pivot.
int partition(int a[], int lo, int hi)
{
    int pivot = a[lo + (hi - lo) / 2];
    int i = lo - 1, j = hi + 1;
    for (;;) {
        do { i++; comparisons++; } while (a[i] < pivot);
        do { j--; comparisons++; } while (a[j] > pivot);
        if (i >= j)
            return j;
        swap(&a[i], &a[j]);
        swaps++;
    }
}

void quicksort(int a[], int lo, int hi)
{
    if (lo < hi) {
        int p = partition(a, lo, hi);
        quicksort(a, lo, p);         // p, not p - 1
        quicksort(a, p + 1, hi);
    }
}
```

Figure 3 traces 7 3 2 5 9 1 4 8, where the middle element, at index 3, is 5.

![Four rows of eight cells with the pivot 5 outlined. First swap: i stops at 7 at index 0 and j at 4 at index 6. Second swap: i stops at the pivot itself at index 3 and j at 1 at index 5. Then i stops at index 4 and j at index 3, so they have crossed and the function returns 3. The result 4 3 2 1 | 9 5 7 8 is split after index 3; the pivot 5 ended in the right part.](figures/hoare-partition.svg)

*Figure 3. Hoare's partition. Two swaps separate the values; the split comes after index 3.*

Hoare's scheme differs from Lomuto's in three ways that interviewers like to probe.

- **The split is not the pivot's place.** The function returns $j$ with every value in `a[lo..j]` at most the pivot and every value in `a[j+1..hi]` at least the pivot. The pivot itself can end up in either part, and in Figure 3 it sits at index 5 although its sorted index is 4. So the recursion covers `a[lo..p]` and `a[p+1..hi]`; leaving out `a[p]` as in Lomuto's version would lose values.
- **Fewer swaps.** A swap happens only when both values are on the wrong side, and on random input Hoare's scheme makes about a third as many swaps as Lomuto's. Here two swaps did the job.
- **Equal keys.** Both scans stop at values equal to the pivot. That causes swaps of equal values, but on an array of equal values `i` and `j` meet in the middle, so the splits stay balanced and the cost is about $n \log_2 n$ instead of Lomuto's $n(n-1)/2$.

The scans need no bounds checks. On the first round both stop at the pivot at the latest, and after each swap the swapped values stop them again, so neither index can run off the range.

On the nine values 52 27 81 9 43 70 12 60 35 the whole sort makes 42 comparisons and 7 swaps.

<StruxReplay input="verify/strux/hoare-default.json" label="Watch Hoare's partition in Strux" />

<details><summary>Full program</summary>

```c title="hoare.c"
// hoare.c: quicksort with Hoare's partition (middle element as pivot)
#include <stdio.h>

static long comparisons = 0, swaps = 0;

void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

// Returns j: a[lo..j] <= pivot and a[j+1..hi] >= pivot.
int partition(int a[], int lo, int hi)
{
    int pivot = a[lo + (hi - lo) / 2];
    int i = lo - 1, j = hi + 1;
    for (;;) {
        do { i++; comparisons++; } while (a[i] < pivot);
        do { j--; comparisons++; } while (a[j] > pivot);
        if (i >= j)
            return j;
        swap(&a[i], &a[j]);
        swaps++;
    }
}

void quicksort(int a[], int lo, int hi)
{
    if (lo < hi) {
        int p = partition(a, lo, hi);
        quicksort(a, lo, p);         // p, not p - 1
        quicksort(a, p + 1, hi);
    }
}

static void print(const char *label, const int a[], int n, int cut)
{
    printf("%s", label);
    for (int k = 0; k < n; k++)
        printf(k == cut + 1 ? " | %d" : " %d", a[k]);
    printf("\n");
}

int main(void)
{
    int b[] = {7, 3, 2, 5, 9, 1, 4, 8};
    int j = partition(b, 0, 7);
    printf("split at %d:", j);
    print("", b, 8, j);

    int a[] = {52, 27, 81, 9, 43, 70, 12, 60, 35};
    comparisons = swaps = 0;
    quicksort(a, 0, 8);
    print("sorted:", a, 9, 8);
    printf("%ld comparisons, %ld swaps\n", comparisons, swaps);
    return 0;
}
```

```text output-of="hoare.c"
split at 3: 4 3 2 1 | 9 5 7 8
sorted: 9 12 27 35 43 52 60 70 81
42 comparisons, 7 swaps
```

</details>

> [!DEEPER] Going deeper: a Hoare partition that never returns
>
> A tempting change is to take `a[hi]` as the pivot while keeping the recursion on `a[lo..p]` and `a[p+1..hi]`. On the two values 1 2 the pivot is 2, `i` stops at index 1 because $2 < 2$ is false, `j` stops at index 1 as well, and the function returns $p = 1 = $ `hi`. The call `quicksort(a, lo, p)` then works on the same range again, forever. With the middle index `lo + (hi - lo) / 2`, which is below `hi` whenever `lo < hi`, the returned $j$ is always below `hi`, so both parts are strictly shorter. The midpoint is written this way, as in [binary search](/binary-search#midpoint), so that `lo + hi` cannot overflow; for valid ranges it is the same index as `(lo + hi) / 2`.

<Quiz id="q3" />

## Choosing the pivot {#pivot-choice}

The worst case comes from pivots near the ends of the sorted order. The common rules differ in which inputs can trigger it.

- **First or last element.** Simple, but quadratic on sorted and reverse-sorted input.
- **Middle element.** Good on sorted input, but other fixed patterns still defeat it.
- **Median of three.** Take the median of the first, middle and last elements. On sorted input this is the exact median, so sorted data becomes a best case. Carefully built inputs still force quadratic time.
- **Random element.** Pick the pivot uniformly at random from the range. Then no input is bad in advance: for every input, the expected number of comparisons is the average derived in the next section, and the probability is over the random choices of the algorithm. An unlucky run of choices can still take quadratic time, but on large inputs that is extremely unlikely. Shuffling the array once before a fixed-rule quicksort gives the same guarantee.

Each rule can be written as a few lines that move the chosen pivot to `a[hi]`, so that Lomuto's partition runs unchanged.

```c id="pivot-key"
// Move the chosen pivot to a[hi]; partition then runs unchanged.
static void choose_pivot(int a[], int lo, int hi)
{
    if (rule == 1) {                 // median of first, middle, last
        int mid = lo + (hi - lo) / 2;
        if (a[mid] < a[lo]) swap(&a[mid], &a[lo]);
        if (a[hi] < a[lo])  swap(&a[hi], &a[lo]);
        if (a[mid] < a[hi]) swap(&a[mid], &a[hi]);
    } else if (rule == 2) {          // a random element
        int r = lo + (int)(next_random() % (unsigned)(hi - lo + 1));
        swap(&a[r], &a[hi]);
    }
}
```

After the first two swaps `a[lo]` holds the smallest of the three values, and the third swap leaves the smaller of the other two, the median, in `a[hi]`. The program below sorts 10,000 values, once in sorted order and once in a random order, with each rule. It counts the comparisons made by the partition loop and the deepest level of recursion.

```text output-of="pivots.c"
input   pivot    comparisons  depth
sorted  last        49995000  10000
sorted  median3       113631     14
sorted  random        153348     31
random  last          145833     31
random  median3       130356     23
random  random        158114     30
```

<details><summary>Full program</summary>

```c title="pivots.c"
// pivots.c: comparisons and recursion depth for three pivot rules
#include <stdio.h>
#include <string.h>

enum { N = 10000 };
static int a[N];
static unsigned state;
static long comparisons;
static int max_depth;
static int rule;                     // 0 last, 1 median of three, 2 random

static unsigned next_random(void)
{
    state = state * 1103515245u + 12345u;
    return state >> 16;
}

static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

// Move the chosen pivot to a[hi]; partition then runs unchanged.
static void choose_pivot(int a[], int lo, int hi)
{
    if (rule == 1) {                 // median of first, middle, last
        int mid = lo + (hi - lo) / 2;
        if (a[mid] < a[lo]) swap(&a[mid], &a[lo]);
        if (a[hi] < a[lo])  swap(&a[hi], &a[lo]);
        if (a[mid] < a[hi]) swap(&a[mid], &a[hi]);
    } else if (rule == 2) {          // a random element
        int r = lo + (int)(next_random() % (unsigned)(hi - lo + 1));
        swap(&a[r], &a[hi]);
    }
}

static int partition(int a[], int lo, int hi)
{
    choose_pivot(a, lo, hi);
    int pivot = a[hi];
    int i = lo - 1;
    for (int j = lo; j < hi; j++) {
        comparisons++;
        if (a[j] <= pivot)
            swap(&a[++i], &a[j]);
    }
    swap(&a[i + 1], &a[hi]);
    return i + 1;
}

static void quicksort(int a[], int lo, int hi, int depth)
{
    if (depth > max_depth)
        max_depth = depth;
    if (lo < hi) {
        int p = partition(a, lo, hi);
        quicksort(a, lo, p - 1, depth + 1);
        quicksort(a, p + 1, hi, depth + 1);
    }
}

static void fill(int random_order)
{
    for (int k = 0; k < N; k++)
        a[k] = k;
    state = 2026;
    if (random_order)
        for (int k = N - 1; k > 0; k--) {
            int r = (int)(next_random() % (unsigned)(k + 1));
            swap(&a[k], &a[r]);
        }
}

int main(void)
{
    const char *inputs[] = {"sorted", "random"};
    const char *rules[] = {"last", "median3", "random"};
    printf("input   pivot    comparisons  depth\n");
    for (int in = 0; in < 2; in++)
        for (rule = 0; rule < 3; rule++) {
            fill(in);
            state = 7;
            comparisons = 0;
            max_depth = 0;
            quicksort(a, 0, N - 1, 1);
            for (int k = 0; k < N; k++)
                if (a[k] != k)
                    return 1;
            printf("%-7s %-8s %11ld %6d\n", inputs[in], rules[rule],
                   comparisons, max_depth);
        }
    return 0;
}
```

</details>

On sorted input the last-element rule makes 49,995,000 comparisons, exactly $n(n-1)/2$ for $n = 10{,}000$, and recurses 10,000 levels deep. Median of three on the same input makes 113,631 comparisons, and the random pivot 153,348. On random input the three rules end up close together, and the median of three makes the fewest comparisons because its pivots tend to be closer to the middle.

## The average case: about 1.39 n log₂ n {#average-case}

How many comparisons does quicksort make on average? Assume $n$ distinct values in a random order, or a random pivot, which gives the same distribution of splits. Name the values by their rank in sorted order, $z_1 < z_2 < \dots < z_n$. Two observations give the answer.

1. **Two values are compared at most once.** A comparison always involves the pivot, and after its partition the pivot is in its final place and never takes part again.
2. **$z_i$ and $z_j$ (with $i < j$) are compared exactly when the first pivot chosen among $z_i, z_{i+1}, \dots, z_j$ is $z_i$ or $z_j$.** Until some value of this set is a pivot, they all stay in the same range. If $z_i$ or $z_j$ is chosen first, it is compared with the other. If a value strictly between them is chosen first, it sends $z_i$ to the left and $z_j$ to the right, and they never meet.

All $j - i + 1$ values of the set are equally likely to be chosen first, so the pair is compared with probability $2/(j - i + 1)$. Adding over all pairs, and grouping the pairs by the size $d = j - i + 1$ of the set $z_i, \dots, z_j$ (there are $n - d + 1$ pairs of each size), gives a sum over $d$. Writing $n - d + 1$ as $(n+1) - d$ splits each term into $\frac{2(n+1)}{d} - 2$:

$$
\begin{aligned}
\mathbb{E}[C(n)] &= \sum_{i<j} \frac{2}{j-i+1}\\
&= \sum_{d=2}^{n} \frac{2(n-d+1)}{d}\\
&= 2(n+1)\sum_{d=2}^{n} \frac{1}{d} - 2(n-1)\\
&= 2(n+1)(H_n - 1) - 2(n-1)\\
&= 2(n+1)H_n - 4n,
\end{aligned}
$$

where $H_n = 1 + \tfrac12 + \dots + \tfrac1n$ is the $n$-th harmonic number.

Check it for three values. The pivot is the median of the three with probability $1/3$, and then the sort makes 2 comparisons; otherwise one side keeps two values and the sort makes $2 + 1 = 3$. The average is

$$
\tfrac13 \cdot 2 + \tfrac23 \cdot 3 = \tfrac83,
$$

and the formula gives $2 \cdot 4 \cdot \tfrac{11}{6} - 12 = \tfrac83$ as well.

Since $H_n \approx \ln n + 0.5772$, the expectation is about $2n \ln n - 2.85\,n$. Converted to base 2, $2n \ln n = (2 \ln 2)\, n \log_2 n \approx 1.39\, n \log_2 n$, so on average quicksort makes about 39 percent more comparisons than the $n \log_2 n$ of a perfectly balanced split. For eight values the average over all 40,320 orders is 16.92, between the best case 13 and the worst case 28. For 10,000 values the formula gives 155,772, and the random-input rows of the table above are close to it.

Merge sort makes fewer comparisons than that, yet quicksort is usually faster. Each step of its inner loop is one comparison of the next value with a pivot held in a register, an index increment and sometimes a swap, all on memory read from left to right. It copies nothing: merge sort moves every value into a buffer and back at every level, which is [twice $n$ moves per level](/merge-sort#space). Quicksort also needs no buffer, so more of the array stays in the cache.

> [!DEEPER] Going deeper: the same result from the recurrence
>
> The textbook route starts from the split. With a random pivot of rank $k + 1$, the parts have $k$ and $n - 1 - k$ elements, each $k$ from $0$ to $n - 1$ equally likely, and both parts are again in random order. So, with $C(0) = 0$,
>
> $$
> \begin{aligned}
> C(n) &= (n - 1)\\
> &\quad + \frac{2}{n}\sum_{k=0}^{n-1} C(k).
> \end{aligned}
> $$
>
> Multiply by $n$, write the same equation for $n - 1$, and subtract. The sums cancel except for one term:
>
> $$
> \begin{aligned}
> nC(n) &- (n-1)C(n-1)\\
> &= 2(n-1) + 2C(n-1).
> \end{aligned}
> $$
>
> So $nC(n) = (n+1)C(n-1) + 2(n-1)$. Dividing by $n(n+1)$ gives a sum that telescopes:
>
> $$
> \begin{aligned}
> \frac{C(n)}{n+1} &= \frac{C(n-1)}{n} + \frac{2(n-1)}{n(n+1)}\\
> &= \sum_{m=1}^{n} \frac{2(m-1)}{m(m+1)}.
> \end{aligned}
> $$
>
> Since $\frac{2(m-1)}{m(m+1)} = \frac{4}{m+1} - \frac{2}{m}$, the sum is $4(H_{n+1} - 1) - 2H_n$, and multiplying by $n + 1$ gives $2(n+1)H_n - 4n$ again.
>
> Median of three changes the recurrence, because the pivot's rank is no longer uniform. Its expected count is about $\tfrac{12}{7} n \ln n$, roughly 14 percent less than $2n \ln n$, in line with the table: 130,356 against 145,833 and 158,114.

<Quiz id="q4" />

## Stack space: recurse on the smaller side {#stack-space}

Every call that is still waiting for a recursive call keeps a [frame](/recursion-in-c#frames) on the stack, so the memory quicksort needs beyond the array is proportional to the depth of the recursion. With good splits the depth is about $\log_2 n$. On sorted input with the last element as pivot it is $n$, as the 10,000 levels in the table show. A million sorted values would need a million nested frames, enough to overflow the default stack of a typical program and crash it.

The fix keeps the time the same and bounds the depth. After partitioning, make a recursive call only for the **smaller** part, and handle the larger part by looping, which reuses the current frame.

```c id="stack-key"
void quicksort(int a[], int lo, int hi, int depth)
{
    if (depth > max_depth)
        max_depth = depth;
    while (lo < hi) {
        int p = partition(a, lo, hi);
        if (p - lo < hi - p) {           // the left part is smaller
            quicksort(a, lo, p - 1, depth + 1);
            lo = p + 1;                  // loop on the right part
        } else {
            quicksort(a, p + 1, hi, depth + 1);
            hi = p - 1;                  // loop on the left part
        }
    }
}
```

The two parts have $m - 1$ elements together, so the smaller one has fewer than $m/2$. Each new frame therefore works on fewer than half the elements of the frame that called it. The top frame, at depth 1, has $n$ elements, so a frame at depth $d$ has at most $n / 2^{d-1}$. A frame makes a call only if its range has at least two elements, which needs $2 \le n / 2^{d-1}$, that is $d \le \log_2 n$. So the deepest frame is at depth at most

$$
\lfloor \log_2 n \rfloor + 1,
$$

which is 14 for $n = 10{,}000$. The program below measures it: on random input the deepest frame is at depth 11, and on sorted input only 2, because the smaller part is always the empty one. The comparison count on sorted input is still 49,995,000, since this change bounds the stack and leaves the running time alone.

<details><summary>Full program</summary>

```c title="stack.c"
// stack.c: quicksort that recurses on the smaller side and loops on the larger
#include <stdio.h>

enum { N = 10000 };
static int a[N];
static long comparisons;
static int max_depth;

static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

static int partition(int a[], int lo, int hi)
{
    int pivot = a[hi];
    int i = lo - 1;
    for (int j = lo; j < hi; j++) {
        comparisons++;
        if (a[j] <= pivot)
            swap(&a[++i], &a[j]);
    }
    swap(&a[i + 1], &a[hi]);
    return i + 1;
}

void quicksort(int a[], int lo, int hi, int depth)
{
    if (depth > max_depth)
        max_depth = depth;
    while (lo < hi) {
        int p = partition(a, lo, hi);
        if (p - lo < hi - p) {           // the left part is smaller
            quicksort(a, lo, p - 1, depth + 1);
            lo = p + 1;                  // loop on the right part
        } else {
            quicksort(a, p + 1, hi, depth + 1);
            hi = p - 1;                  // loop on the left part
        }
    }
}

int main(void)
{
    unsigned state = 2026;
    for (int round = 0; round < 2; round++) {
        for (int k = 0; k < N; k++)
            a[k] = k;
        if (round == 1)
            for (int k = N - 1; k > 0; k--) {
                state = state * 1103515245u + 12345u;
                swap(&a[k], &a[(state >> 16) % (unsigned)(k + 1)]);
            }
        comparisons = 0;
        max_depth = 0;
        quicksort(a, 0, N - 1, 1);
        printf("%s: %ld comparisons, depth %d\n",
               round ? "random" : "sorted", comparisons, max_depth);
    }
    return 0;
}
```

```text output-of="stack.c"
sorted: 49995000 comparisons, depth 2
random: 145833 comparisons, depth 11
```

</details>

The same idea works without recursion. An iterative quicksort keeps the ranges still to be sorted on an explicit stack; if it pushes the larger part and continues with the smaller one, the stack never holds more than about $\log_2 n$ ranges. Quicksort with this rule counts as an in-place sort: its only extra memory is $O(\log n)$ indices.

<Quiz id="q5" />

## Many equal keys: three-way partitioning {#three-way}

Real data often repeats keys: ages, grades, status codes. On an array of equal values, Lomuto's partition sends everything to the left and costs $n(n-1)/2$ comparisons, and Hoare's stays balanced but swaps equal values back and forth. Neither uses the obvious fact that values equal to the pivot are already in their final region. **Three-way partitioning** gathers them in the middle in one pass, so they are never touched again. This version is Dijkstra's "Dutch national flag" scheme, named after the three stripes of the flag, and it is the one Strux animates; it takes the first element as the pivot.

```c id="three-key"
// Afterwards a[lo..lt-1] < pivot, a[lt..gt] == pivot, a[gt+1..hi] > pivot.
void partition3(int a[], int lo, int hi, int *lt_out, int *gt_out)
{
    int pivot = a[lo], lt = lo, gt = hi, i = lo + 1;
    while (i <= gt) {
        comparisons++;
        if (a[i] < pivot) {
            swap(&a[lt++], &a[i++]);
            continue;
        }
        comparisons++;
        if (a[i] > pivot)
            swap(&a[i], &a[gt--]);   // a[i] is new: look at it next
        else
            i++;
    }
    *lt_out = lt;
    *gt_out = gt;
}
```

The sort itself, `quicksort3`, calls `partition3` and then recurses only on `a[lo..lt-1]` and `a[gt+1..hi]`; the run of values equal to the pivot is never touched again. The loop keeps four regions, drawn at the top of Figure 4: smaller values in `a[lo..lt-1]`, values equal to the pivot in `a[lt..i-1]`, unexamined values in `a[i..gt]` and larger values in `a[gt+1..hi]`. A smaller value is swapped to the end of the first region and both `lt` and `i` advance. A larger value is swapped with `a[gt]` and only `gt` moves, because the value that arrives at `i` has not been examined yet. An equal value just extends the middle region. Each step shrinks the unexamined region by one, so one pass over $m$ elements makes at most $2(m - 1)$ comparisons, two per element in the worst case.

![Top: a bar split into four regions, smaller than the pivot from lo, equal to the pivot from lt, not yet seen from i, and larger than the pivot up to hi, with gt at the end of the unseen region. Bottom: one pass on 4 9 4 1 9 4 1 4 7 4 with pivot 4 gives 1 1, then the five 4s at indices 2 to 6, then 7 9 9. The middle stripe is finished and only the outer stripes are sorted recursively.](figures/three-way.svg)

*Figure 4. Three-way partitioning: the regions during the pass, and the result of one pass on many equal keys.*

On 4 9 4 1 9 4 1 4 7 4 the first pass places all five 4s at once. The two recursive calls then sort just 1 1 and 7 9 9, and the whole sort makes 24 comparisons and 7 swaps. On $n$ equal values a single pass makes $2(n - 1)$ comparisons and no recursion follows, so the sort is linear.

<StruxReplay input="verify/strux/quick3-equal.json" label="Watch the three-way sort in Strux" />

<details><summary>Full program</summary>

```c title="quick3.c"
// quick3.c: three-way quicksort (Dijkstra's Dutch national flag)
#include <stdio.h>

static long comparisons = 0, swaps = 0;

void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
    swaps++;
}

// Afterwards a[lo..lt-1] < pivot, a[lt..gt] == pivot, a[gt+1..hi] > pivot.
void partition3(int a[], int lo, int hi, int *lt_out, int *gt_out)
{
    int pivot = a[lo], lt = lo, gt = hi, i = lo + 1;
    while (i <= gt) {
        comparisons++;
        if (a[i] < pivot) {
            swap(&a[lt++], &a[i++]);
            continue;
        }
        comparisons++;
        if (a[i] > pivot)
            swap(&a[i], &a[gt--]);   // a[i] is new: look at it next
        else
            i++;
    }
    *lt_out = lt;
    *gt_out = gt;
}

void quicksort3(int a[], int lo, int hi)
{
    if (lo >= hi)
        return;
    int lt, gt;
    partition3(a, lo, hi, &lt, &gt);
    quicksort3(a, lo, lt - 1);       // the equal run is never touched again
    quicksort3(a, gt + 1, hi);
}

static void print(const char *label, const int a[], int n, int lt, int gt)
{
    printf("%s", label);
    for (int k = 0; k < n; k++)
        printf(k == lt || k == gt + 1 ? " | %d" : " %d", a[k]);
    printf("\n");
}

int main(void)
{
    int a[] = {4, 9, 4, 1, 9, 4, 1, 4, 7, 4};
    int b[] = {4, 9, 4, 1, 9, 4, 1, 4, 7, 4};
    int n = sizeof a / sizeof a[0], lt, gt;
    partition3(b, 0, n - 1, &lt, &gt);
    print("one pass:", b, n, lt, gt);
    comparisons = swaps = 0;
    quicksort3(a, 0, n - 1);
    print("sorted:", a, n, -1, n);
    printf("%ld comparisons, %ld swaps\n", comparisons, swaps);
    return 0;
}
```

```text output-of="quick3.c"
one pass: 1 1 | 4 4 4 4 4 | 7 9 9
sorted: 1 1 4 4 4 4 4 7 9 9
24 comparisons, 7 swaps
```

</details>

With few distinct keys the savings are large: if the $n$ values take only $k$ different keys, every pivot finishes all copies of its key, so there are at most $k$ partitions in all, and with random pivots the cost grows in proportion to $n \log k$ instead of $n \log n$. The same pass, with the pivot fixed to 1, solves LeetCode 75, Sort Colors, in the [interview questions](#interview); [array patterns](/array-problem-patterns#dutch-flag) returns to it as a two-pointer technique.

> [!STRUX] Practice in Strux
> - [Three-way quick sort against Lomuto](strux:compare/quick-3way,quick-sort) runs both on the same values; type 4 9 4 1 9 4 1 4 and compare the comparison counters.
> - [Hoare against Lomuto](strux:compare/quick-hoare,quick-sort) shows the two partitions side by side; type 52 27 81 9 43 70 12 60 35 and compare the swap counters, remembering that Lomuto's count includes swaps of a value with itself.

<Quiz id="q6" />

## Quickselect: the k-th smallest without sorting {#quickselect}

To find the median, or the k-th smallest value, sorting first costs $\Theta(n \log n)$. Partitioning does better. After one partition the pivot sits at its final index $p$. If $p$ is the index $t$ we want, `a[p]` is the answer; if $p < t$, the answer is in the right part, and if $p > t$, it is in the left part. Unlike quicksort, **quickselect** continues into one part only, so it needs no recursion at all.

```c id="select-key"
// The value that sorting would put at index t; a is rearranged.
int quickselect(int a[], int n, int t)
{
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        int p = partition(a, lo, hi);
        if (p == t)
            return a[p];
        if (p < t)
            lo = p + 1;              // the answer is to the right
        else
            hi = p - 1;              // the answer is to the left
    }
    return a[lo];
}

int kth_largest(int a[], int n, int k)
{
    return quickselect(a, n, n - k);
}
```

The k-th largest of $n$ values is the value at index $n - k$ of the sorted array, which is how `kth_largest` answers LeetCode 215. On 3 2 1 5 6 4 with $k = 2$ the target index is 4. The first partition, with pivot 4, gives 3 2 1 4 6 5 and puts the pivot at index 3, so the search moves right to 6 5. The second partition puts 5 at index 4, which is the target, so the answer is 5 after $5 + 1 = 6$ comparisons.

<details><summary>Full program</summary>

```c title="quickselect.c"
// quickselect.c: the k-th largest value (LeetCode 215) by quickselect
#include <stdio.h>

void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

int partition(int a[], int lo, int hi)
{
    int pivot = a[hi];
    int i = lo - 1;
    for (int j = lo; j < hi; j++)
        if (a[j] <= pivot)
            swap(&a[++i], &a[j]);
    swap(&a[i + 1], &a[hi]);
    return i + 1;
}

// The value that sorting would put at index t; a is rearranged.
int quickselect(int a[], int n, int t)
{
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        int p = partition(a, lo, hi);
        if (p == t)
            return a[p];
        if (p < t)
            lo = p + 1;              // the answer is to the right
        else
            hi = p - 1;              // the answer is to the left
    }
    return a[lo];
}

int kth_largest(int a[], int n, int k)
{
    return quickselect(a, n, n - k);
}

int main(void)
{
    int a[] = {3, 2, 1, 5, 6, 4};
    int b[] = {3, 2, 3, 1, 2, 4, 5, 5, 6};
    printf("2nd largest of 3 2 1 5 6 4: %d\n", kth_largest(a, 6, 2));
    printf("4th largest of 3 2 3 1 2 4 5 5 6: %d\n", kth_largest(b, 9, 4));
    return 0;
}
```

```text output-of="quickselect.c"
2nd largest of 3 2 1 5 6 4: 5
4th largest of 3 2 3 1 2 4 5 5 6: 4
```

</details>

**Why the expected time is linear.** If every pivot halved the range, the work would be $n + n/2 + n/4 + \dots < 2n$. Random pivots do not halve exactly, but call a pivot *good* when its rank lies in the middle half of the range. Half of all possible pivots are good, so on average every second partition uses a good pivot, and a good pivot leaves at most three quarters of the range. The expected number of comparisons is therefore at most

$$
\begin{aligned}
&2\bigl(n + \tfrac34 n + (\tfrac34)^2 n + \dots\bigr)\\
&\quad= 2 \cdot 4n = 8n,
\end{aligned}
$$

which is $\Theta(n)$ expected. The bound is generous; the exact average is given in the box below. The worst case is still $\Theta(n^2)$: with the last element as pivot, asking for the smallest of $n$ sorted values peels off one element per partition. The **median of medians** rule picks a pivot that is guaranteed to be good and makes selection linear in the worst case; it is derived in [divide and conquer](/divide-and-conquer-and-recurrences#median-of-medians).

A different tool for the same question is a min-heap that keeps the $k$ largest values seen so far. It costs $O(n \log k)$, leaves the array unchanged and works on a stream that does not fit in memory; [heaps](/heaps-priority-queues-and-heapsort#top-k) builds it.

> [!DEEPER] Going deeper: the exact average of quickselect
>
> Knuth worked out the expected number of comparisons for the $k$-th smallest of $n$ distinct values in random order, with $n - 1$ comparisons per partition:
>
> $$
> \begin{aligned}
> C(n,k) = 2\bigl(&(n+1)H_n + n + 3\\
> &- (n+3-k)H_{n+1-k}\\
> &- (k+2)H_k\bigr).
> \end{aligned}
> $$
>
> For the smallest value, $k = 1$, this is $2n - 2H_n$, about $2n$. For the median it is about $2(1 + \ln 2)\,n \approx 3.39\,n$, the hardest case and well below the bound of $8n$.

> [!STRUX] Practice in Strux
> - [The k largest with a min-heap](strux:topic/heap-kth) keeps the k largest values in a heap of size k; try each preset and predict which values stay in the heap, then compare with what quickselect would do.
> - [The sorting course, from its quicksort step](strux:course/sorting/5) goes through Lomuto's, Hoare's and the three-way partition in order, with a note on what to watch at each step.

<Quiz id="q7" />

## Quicksort in practice {#in-practice}

**Quicksort is not stable.** Partitioning swaps values over long distances, past other values with equal keys. Sort the records 2a 2b 1 by their number with Lomuto's code: the pivot 1 is smaller than both 2s, so it trades places with 2a, giving 1 2b 2a, and the next partition leaves that order alone. The two records with key 2 have swapped their order. A stable quicksort needs extra space, for example by sorting (key, original index) pairs, and then [merge sort](/merge-sort#stability) is usually the better choice.

**Small ranges.** Near the bottom of the recursion most calls work on a handful of elements, where a function call costs more than the sorting. Practical versions stop partitioning ranges below a small cutoff and finish them with [insertion sort](/insertion-sort#small-n-cutoff).

**Introsort.** David Musser's introsort, from 1997, combines both ideas with a safety net. It runs quicksort with median-of-three pivots and counts the recursion depth; if the depth exceeds $2\lfloor \log_2 n \rfloor$, which happens only on unlucky or hostile input, it switches to [heapsort](/heaps-priority-queues-and-heapsort#heapsort) for that range, which is $\Theta(n \log n)$ in the worst case. Small ranges are left to insertion sort. The result has quicksort's speed on typical input and an $O(n \log n)$ worst case. GCC's `std::sort` in C++ is an introsort that leaves ranges of 16 or fewer elements for a final insertion sort.

> [!DEEPER] Going deeper: what the libraries use
>
> C's `qsort` is named after quicksort, but the C standard fixes only its interface and result: it does not say which algorithm it uses and does not promise stability, so equal elements may come out in any order. The [qsort section of the function pointers chapter](/function-pointers-are-easy#qsort) shows how to call it.
>
> In Java's library, `Arrays.sort` on an array of primitives uses a dual-pivot quicksort, which partitions around two pivots into three parts. Stability does not matter there, because two equal `int` values cannot be told apart. `Arrays.sort` on objects and `List.sort` use a stable merge sort, TimSort, because records with equal keys can be told apart; see [collections in Java](/collections-in-java#comparing).

<Quiz id="q8" />

## Interview questions {#interview}

These are the quicksort questions that come up most often, each with a short model answer.

**Kth Largest Element in an Array (LeetCode 215).** Find the k-th largest value of an unsorted array.

> [!SOLUTION] Show solution
>
> 1. The k-th largest is the value at index $n - k$ of the sorted array.
> 2. Run quickselect for that index, with a random pivot (or shuffle the array first) so that no input is slow in advance. Expected time $\Theta(n)$, extra space $O(1)$.
> 3. Mention the alternative: a min-heap of size $k$ costs $O(n \log k)$ and does not modify the input.

**Sort Colors (LeetCode 75).** An array holds only the values 0, 1 and 2. Sort it in one pass with constant extra space.

> [!SOLUTION] Show solution
>
> 1. This is one three-way partition with the pivot fixed to 1: zeros go left, twos go right, ones stay in the middle.
> 2. Start with `lt = 0`, `i = 0` and `gt = n - 1`, and loop while `i <= gt`.
> 3. If `a[i]` is 0, swap it with `a[lt]` and advance both `lt` and `i`. If it is 2, swap it with `a[gt]` and decrease `gt` only, since the value that arrives at `i` is unexamined. If it is 1, advance `i`.
> 4. Each step shrinks the unexamined region `a[i..gt]` by one, so the loop runs at most $n$ times. No recursion is needed, because the stripes of 0s and 2s are already sorted.

**Why is quicksort fast in practice, and what is its worst case?**

> [!SOLUTION] Show solution
>
> 1. On average it makes about $1.39\, n \log_2 n$ comparisons, a little more than merge sort, but each step is cheap: one comparison against a pivot in a register, sequential memory access, no copying and no second array.
> 2. The worst case is $\Theta(n^2)$, when every pivot is the smallest or largest value of its range, for example sorted input with the first or last element as pivot, or many equal keys with Lomuto's partition.
> 3. It is avoided by a random pivot or median of three, by three-way partitioning for duplicates, and, for a guaranteed bound, by introsort's switch to heapsort. Recursing on the smaller side keeps the stack at $O(\log n)$ in every case.

**Is quicksort stable?** No. The records 2a 2b 1 come out as 1 2b 2a under Lomuto's partition. If the order of equal keys matters, use merge sort or sort pairs of key and original index.

The next chapter, [divide and conquer](/divide-and-conquer-and-recurrences), solves the two recurrences of this chapter, $T(n) = T(n-1) + n$ for the path and $T(n) = 2T(n/2) + n$ for the balanced tree, with recursion trees and the master theorem, and builds the median-of-medians pivot that makes selection linear in the worst case.
