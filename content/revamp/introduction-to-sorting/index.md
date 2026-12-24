---
title: "Sorting Basics: Vocabulary, Bubble Sort and Selection Sort"
slug: "introduction-to-sorting"
date: "2024-09-26T06:07:08.060Z"
updated: "2026-12-14"
description: "The words every sorting algorithm is described with (stable, in place, adaptive, online, inversions, the comparison model), and two simple sorts analysed exactly: bubble sort, whose swaps equal the inversions, and selection sort, which makes the same comparisons on every input and at most n - 1 swaps."
tags: [data-structures, algorithms, sorting, bubble-sort, selection-sort, stability, inversions, c]
series: "Data Structures and Algorithms"
series_order: 8
teaches: [sorting-problem, stability, in-place-sorting, adaptive-sorting, online-sorting, inversions, comparison-sort-model, bubble-sort, adjacent-compare-swap, pass-invariant-largest-to-end, shrinking-inner-bound, early-exit-flag, swaps-equal-inversions, bubble-sort-exact-counts, selection-sort, find-minimum-scan, sorted-prefix-invariant, selection-sort-comparison-count, at-most-n-1-swaps, instability-example, non-adaptive-behaviour]
mentions: [big-theta, best-worst-average-case, auxiliary-vs-total-space, loop-invariant, binary-search, insertion-sort, merge-sort, heapsort, counting-inversions, comparison-sort-lower-bound, qsort-comparator, strux-workbench]
prerequisites: [performance-of-algorithms, dsa-arrays, binary-search]
merged_from: [introduction-to-sorting, bubble-sort, selection-sort]
---

Many tasks become easier once the data is sorted. [Binary search](/binary-search) finds a key among a million sorted values in at most 20 probes, equal values sit next to each other so duplicates are found in one pass, the median is simply the middle element, and two sorted lists can be merged in a single sweep. This is why sorting is one of the most studied problems in computing, and why every language library ships a carefully tuned sort.

This chapter first fixes the vocabulary that all later sorting chapters use: the comparison model, stability, sorting in place, adaptive and online sorts, and inversions. It then analyses the two simplest sorts, bubble sort and selection sort, exactly. Both take quadratic time, so neither is used on large inputs, but their counts can be derived precisely, they show each property at work, and they are the subject of several classic interview questions.

**Prerequisites:** [Measuring algorithms](/performance-of-algorithms) for $\Theta$ and for best, worst and average cases, and [arrays](/dsa-arrays). The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## The sorting problem {#sorting-problem}

The input is an array of $n$ records. Each record has a **key**, the field we sort by, and it may carry other data along with it, as a student record carries a name along with the mark it is sorted by. Keys are compared by an order such as $\le$ on integers or alphabetical order on names. The output is the same records rearranged so that the keys are in **nondecreasing** order:

$$
a[0] \le a[1] \le \cdots \le a[n-1].
$$

The word is "nondecreasing" because keys may repeat. Two requirements hide in this definition. The output must be a rearrangement (a permutation) of the input, with nothing lost and nothing copied twice. And it is enough to check neighbours: if every adjacent pair is in order, then by transitivity every pair is.

In most of this chapter the records are plain `int` values, so the key is the whole record. The array 5 3 8 4 2 sorts to 2 3 4 5 8. Five distinct values can arrive in $5! = 120$ different orders, and a sorting algorithm must handle every one of them.

## The comparison model {#comparison-model}

Bubble sort, selection sort, and later insertion sort, merge sort, quicksort and heapsort learn about the keys only by comparing two of them at a time, as in `a[j] > a[j + 1]`. Algorithms that work this way are called **comparison sorts**. They sort anything that has an order (integers, strings, dates, records with a rule for comparing them), which is why C's `qsort` takes a comparison function and nothing else; [sorting with qsort](/function-pointers-are-easy#qsort) shows how to write one.

The cost of a comparison sort is described by two counts, and every count in this series says which one it means.

- **Key comparisons**: how many times two keys are compared.
- **Swaps** or **moves**: how many times records change places. A swap of two records costs three writes, `t = x`, `x = y` and `y = t`.

Loop tests such as `j < n - 1 - pass` compare indexes rather than keys, so they are not key comparisons. Their number is proportional to the key comparisons, so counting key comparisons gives the right $\Theta$ for the running time.

The model also limits what any comparison sort can achieve. Each comparison has two outcomes, and the algorithm must end up distinguishing all $n!$ orders of $n$ distinct keys, so in its worst case it needs at least $\log_2(n!)$ comparisons, a quantity that grows like $n \log_2 n$. For five keys that is at least $\lceil \log_2 120 \rceil = 7$ comparisons. The chapter on [the sorting lower bound](/sorting-lower-bound-and-linear-sorts) proves this and then shows counting sort and radix sort, which go below the bound by reading the digits of keys instead of comparing whole keys.

> [!DEEPER] Going deeper
> A comparison sort trusts its comparison function completely, so the function must describe a consistent order: if $x < y$ and $y < z$ then $x < z$, and $x < y$ and $y < x$ are never both true. A comparator that breaks these rules can make a library sort return unsorted output, loop for a long time or read outside the array. The most common way to break them in C is `return a - b;`, which overflows when the two `int` values are far apart, for example when `a` is large and positive and `b` is large and negative. [Comparators that cannot overflow](/function-pointers-are-easy#safe-comparator) shows the safe form `(a > b) - (a < b)`, and [what qsort requires of a comparator](/function-pointers-are-easy#comparator-contract) states the rules in full.

## Four properties of a sort {#properties}

Sorting algorithms are compared on four properties besides their running time. Each one answers a practical question: what happens to ties, how much extra memory is needed, whether nearly sorted input is cheaper, and whether the input must be complete before sorting starts.

### Stable {#stable}

A sort is **stable** if records with equal keys leave in the same relative order in which they arrived. Write the three records with keys 4, 4 and 1 as 4a 4b 1, where the letter only tells the two 4s apart. A stable sort must produce 1 4a 4b. An unstable sort may produce 1 4a 4b or 1 4b 4a. Both outputs are sorted by key, so stability is a promise about ties only.

With plain integers stability is invisible, because two equal `int` values cannot be told apart. It matters when records carry other data. Suppose a class list is already sorted by name, and you sort it by mark with a stable sort. Students with equal marks then stay in alphabetical order. Sorting by the secondary key first and then stably by the primary key is the standard way to sort by several keys; a sortable table that uses a stable sort behaves this way when you click one column header and then another, and GNU `sort -s` gives the same guarantee on the command line ([pipes and text processing](/linux-pipes-and-text-processing), [stable sorting in Java](/comparators-the-functional-way#stable)).

Any sort can be made stable by attaching each record's original position and comparing positions when two keys tie, at the cost of $\Theta(n)$ extra space. C's `qsort` makes no stability promise: the C standard leaves the order of elements that compare equal unspecified.

> [!DEEPER] Going deeper
> In Java's library, `Arrays.sort` on an array of objects is guaranteed to be stable (it is a merge sort, TimSort), while `Arrays.sort` on an array of primitives uses a dual-pivot quicksort, which is not stable. For primitives this costs nothing, because equal `int` values are indistinguishable. `List.sort` and `Collections.sort` are stable as well. See [collections in Java](/collections-in-java).

### In place {#in-place}

A sort is **in place** if it needs only $O(1)$ [auxiliary space](/performance-of-algorithms), meaning a constant number of variables beyond the input array. Bubble sort and selection sort are in place: they need a few indexes and one temporary for swapping. [Merge sort](/merge-sort) is the standard example of a sort that is not in place, because merging needs a buffer of $\Theta(n)$ records. Some books also call a sort in place when it uses $O(\log n)$ space for a recursion stack, as quicksort does when it recurses into the smaller part first (plain quicksort can recurse $n$ levels deep); when the difference matters, state the space bound itself.

### Adaptive and online {#adaptive-online}

A sort is **adaptive** if it runs faster on input that is already nearly sorted. "Nearly sorted" needs a measure, and the usual one is the number of inversions, defined in the next section. [Insertion sort](/insertion-sort) is the model adaptive sort. Bubble sort with an early-exit test is adaptive in a weaker sense, as this chapter shows, and selection sort is not adaptive at all.

A sort is **online** if it can take the records one at a time, keeping everything received so far sorted, without knowing what will arrive next. Insertion sort is online, since it inserts each new record into the sorted part. Selection sort is not, because its first step picks the smallest record of the whole input, which is unknown until the last record has arrived. Bubble sort is not online either, because its first pass runs over the whole array.

<Quiz id="q1" />

## Inversions {#inversions}

An **inversion** is a pair of positions $i < j$ with $a[i] > a[j]$: two records that are in the wrong order relative to each other, wherever they stand. The array 5 3 8 4 2 has 7 inversions, the pairs (5, 3), (5, 4), (5, 2), (3, 2), (8, 4), (8, 2) and (4, 2).

![The array 5 3 8 4 2 drawn as five boxes. Seven arcs above the boxes join the pairs that are out of order: 5 with 3, 5 with 4, 5 with 2, 3 with 2, 8 with 4, 8 with 2, and 4 with 2. The pairs 5 and 8, 3 and 8, and 3 and 4 have no arc because they are in order.](figures/inversions.svg)

*Figure 1. The seven inversions of 5 3 8 4 2. Three of the ten pairs are in order.*

The number of inversions measures how far an array is from sorted.

- A sorted array has 0 inversions.
- A strictly decreasing array has every pair inverted, $\binom{n}{2} = n(n-1)/2$ inversions; for $n = 5$ that is 10.
- Equal keys never form an inversion, because the definition asks for $a[i] > a[j]$ strictly.
- Over all $n!$ orders of $n$ distinct keys, the average is $n(n-1)/4$. To see why, pair each order with its reverse. Every pair of values is inverted in exactly one of the two, so the two inversion counts add up to $n(n-1)/2$, and the average is half of that. For $n = 5$ the average is 5.

One fact about inversions drives the analysis of every sort that swaps neighbours.

> [!THEOREM] Swapping neighbours
> If $a[j] > a[j+1]$, swapping $a[j]$ and $a[j+1]$ reduces the number of inversions by exactly one.

> [!PROOF]
> The pair formed by the two swapped records was inverted and is now in order. Every other pair keeps its status. A pair that involves neither position is untouched. A record at any other position $k$ is to the left of both swapped records or to the right of both, before and after the swap, so its order relative to each of them is unchanged.

Counting inversions directly takes two nested loops and $n(n-1)/2$ comparisons:

```c title="inversions.c"
#include <stdio.h>

// Count the pairs i < j with a[i] > a[j].
int inversions(const int a[], int n) {
    int count = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (a[i] > a[j])
                count++;
    return count;
}

int main(void) {
    int mixed[] = {5, 3, 8, 4, 2};
    int sorted[] = {2, 3, 4, 5, 8};
    int reversed[] = {8, 5, 4, 3, 2};
    printf("mixed %d, sorted %d, reversed %d\n", inversions(mixed, 5),
           inversions(sorted, 5), inversions(reversed, 5));
}
```

```text output-of="inversions.c"
mixed 7, sorted 0, reversed 10
```

Counting inversions in $\Theta(n \log n)$ time with a modified merge sort is a classic interview problem, solved in [divide and conquer](/divide-and-conquer-and-recurrences).

<Quiz id="q2" />

## Bubble sort {#bubble-sort}

Bubble sort walks along the array comparing neighbours, and swaps any pair that is out of order. On the first pass, the largest value is picked up when the walk reaches it and is carried one position at a time to the last place, the way a bubble rises to the surface. The second pass does the same for the rest of the array, and so on. The code below is the version Strux animates, with a counter for each quantity we want to know.

```c title="bubble.c"
#include <stdio.h>
int comps, swaps, passes;  // key comparisons, swaps, passes run

void bubble_sort(int a[], int n) {
    for (int pass = 0; pass < n - 1; pass++) {
        int swapped = 0;
        passes++;
        for (int j = 0; j < n - 1 - pass; j++) {
            comps++;
            if (a[j] > a[j + 1]) {
                int t = a[j]; a[j] = a[j + 1]; a[j + 1] = t;
                swaps++;
                swapped = 1;
            }
        }
        if (!swapped) break;
    }
}

int main(void) {
    int a[] = {5, 3, 8, 4, 2};
    bubble_sort(a, 5);
    printf("%d %d %d %d %d\n", a[0], a[1], a[2], a[3], a[4]);
    printf("%d passes, %d comparisons, %d swaps\n", passes, comps, swaps);
}
```

```text output-of="bubble.c"
2 3 4 5 8
4 passes, 10 comparisons, 7 swaps
```

<StruxReplay input="verify/strux/bubble-old.json" label="Watch this sort in Strux" />

Here are the four passes on 5 3 8 4 2.

- Pass 1 compares 4 pairs. It swaps 5 and 3, keeps 5 and 8, then carries 8 past 4 and 2, leaving 3 5 4 2 8 after 3 swaps.
- Pass 2 compares 3 pairs. It keeps 3 and 5, then carries 5 past 4 and 2, leaving 3 4 2 5 8 after 2 swaps.
- Pass 3 compares 2 pairs and swaps 4 and 2, leaving 3 2 4 5 8.
- Pass 4 compares the 1 remaining pair and swaps 3 and 2, leaving 2 3 4 5 8.

That makes $4 + 3 + 2 + 1 = 10$ comparisons and $3 + 2 + 1 + 1 = 7$ swaps. The swaps equal the 7 inversions of Figure 1, and the section on exact counts proves that this holds on every input.

![Five rows show the array before bubble sort and after each of its four passes: 5 3 8 4 2, then 3 5 4 2 8, 3 4 2 5 8, 3 2 4 5 8 and 2 3 4 5 8. In each row after a pass, the settled values at the right end are shaded: 8 after pass 1, 5 and 8 after pass 2, and so on. Beside each pass its counts: pass 1, 4 comparisons and 3 swaps; pass 2, 3 comparisons and 2 swaps; pass 3, 2 comparisons and 1 swap; pass 4, 1 comparison and 1 swap.](figures/bubble-passes.svg)

*Figure 2. Bubble sort on 5 3 8 4 2. Each pass settles one more value at the right end, and the next pass stops before it.*

### Why the bound shrinks: the pass invariant {#pass-invariant}

The inner loop runs only while `j < n - 1 - pass`, so each pass is one comparison shorter than the one before. This is safe because of the following invariant. Passes are numbered from 1 in the text, while the code's `pass` counts from 0.

> [!THEOREM] Pass invariant
> After pass $p$, the last $p$ positions hold the $p$ largest values in sorted order.

> [!PROOF]
> Look at one pass over the unsettled part $a[0..m]$. After the comparison at index $j$, the position $j + 1$ holds the largest value of $a[0..j+1]$. This is true after the first comparison, which leaves the larger of $a[0]$ and $a[1]$ at index 1. If it is true after index $j - 1$, then $a[j]$ is the largest of $a[0..j]$, and comparing it with $a[j+1]$, swapping if it is larger, leaves the largest of $a[0..j+1]$ at $j + 1$. So the pass ends with the largest unsettled value at position $m$. By the invariant for the earlier passes, every value after position $m$ is at least as large, so position $m$ is its final place, and the invariant holds for one more position.

Comparisons with the settled tail could never cause a swap, so the inner loop skips them. After $n - 1$ passes the last $n - 1$ positions hold the $n - 1$ largest values in order, and the one value left at index 0 is the smallest. The array is sorted, which is why the outer loop needs only $n - 1$ passes.

### Stopping early {#early-exit}

If a pass makes no swap, every neighbouring pair in the unsettled part is in order, and the settled tail is in order and holds larger values, so the whole array is sorted. The flag `swapped` records whether the current pass swapped anything, and `if (!swapped) break;` stops the sort as soon as a pass finds nothing to do.

On the sorted input 5 12 19 26 33 40 47 54 the first pass makes 7 comparisons and no swap, and the sort stops. This is the best case: $n - 1$ comparisons and no swaps, $\Theta(n)$ time. Without the flag, bubble sort would make all 28 comparisons of the seven passes on this input.

<StruxReplay input="verify/strux/bubble-sorted.json" label="Watch the early exit in Strux" />

On 5 3 8 4 2 the flag saves nothing: pass 4 still swaps, and it is the last pass anyway.

The flag does not make every nearly sorted array cheap. Compare two arrays of eight values, each with 7 inversions.

- In 80 10 20 30 40 50 60 70, the large value is carried to the end in a single pass. Pass 2 finds nothing to swap, so the sort stops after $7 + 6 = 13$ comparisons.
- In 20 30 40 50 60 70 80 10, the small value moves left only one position per pass, because each pass carries a larger value past it. It needs all 7 passes, and the sort makes 28 comparisons, as many as with no flag at all.

Large values that start too far left travel fast, and small values that start too far right travel one step per pass; they are sometimes called rabbits and turtles. In general, the number of passes that swap equals the largest number of greater values standing to the left of any single value. One turtle near the end is enough to make bubble sort quadratic.

> [!DEEPER] Going deeper
> **Cocktail shaker sort** (also called bidirectional bubble sort) alternates a left-to-right pass, which carries the largest value to the right end, with a right-to-left pass, which carries the smallest value to the left end, and stops after a pass without swaps. On 20 30 40 50 60 70 80 10 its first pass swaps only 80 and 10, its second pass carries 10 to the front in 6 swaps, and its third pass finds nothing to swap. Turtles now move as fast as rabbits, but the worst case is unchanged: a reverse sorted array still needs $n(n-1)/2$ swaps, one per inversion, because every swap is still between neighbours.

### Exact counts: swaps equal inversions {#bubble-counts}

**Comparisons.** When every pass runs (without the flag, or when every pass swaps), the pass numbered `pass` in the code makes $n - 1 - \text{pass}$ comparisons, and the total is

$$
(n-1) + (n-2) + \cdots + 1 = \frac{n(n-1)}{2}.
$$

For $n = 5$ that is 10, and for $n = 8$ it is 28.

**Swaps.** On every input, bubble sort makes exactly as many swaps as the input has inversions. Each swap exchanges two neighbours that are out of order, which by the theorem on swapping neighbours removes exactly one inversion. A comparison that does not swap changes nothing. The sorted output has no inversions, so the number of swaps is the number of inversions the input started with.

Everything else follows from these two counts.

- **Worst case**: a reverse sorted array has $n(n-1)/2$ inversions, so it needs that many swaps and every pass runs. Worst case $\Theta(n^2)$.
- **Best case**: a sorted array, with the flag, takes one pass of $n - 1$ comparisons and no swaps. Best case $\Theta(n)$; without the flag the best case is $\Theta(n^2)$.
- **Average case**: for distinct keys in random order the expected number of inversions is $n(n-1)/4$, so the expected number of swaps is $n(n-1)/4$ and the average case is $\Theta(n^2)$. Each swap follows a comparison, so comparisons are at least as many.
- **Space**: $O(1)$ auxiliary, in place.
- **Stability**: bubble sort is stable. Records move only by swaps of neighbours, so two equal records could change their relative order only by being swapped with each other, and the strict test `a[j] > a[j + 1]` never swaps equal neighbours. With `>=` instead, equal neighbours are swapped and the sort becomes unstable.

**Problem.** Bubble sort with the early-exit flag runs on 2 1 4 3 6 5. How many comparisons, swaps and passes does it make?

> [!SOLUTION] Show solution
>
> 1. The inversions are (2, 1), (4, 3) and (6, 5), so the sort makes 3 swaps.
> 2. Pass 1 compares all 5 neighbouring pairs and swaps three of them, leaving 1 2 3 4 5 6.
> 3. Pass 2 compares 4 pairs and swaps nothing, so the flag stops the sort.
> 4. In total there are 2 passes, 3 swaps and
>
>    $$
>    5 + 4 = 9
>    $$
>
>    comparisons.

<Quiz id="q3" />

<Quiz id="q4" />

> [!STRUX] Practice in Strux
> - [Bubble sort](strux:topic/bubble-sort) has a "Small value last" preset; predict how many passes run before pressing play, then try "Reverse sorted" and predict the swaps.
> - [Bubble sort against insertion sort](strux:compare/bubble-sort,insertion-sort) runs both on the same values; type the turtle array 20 30 40 50 60 70 80 10 into both and compare the comparison counters.

## Selection sort {#selection-sort}

Selection sort grows a sorted part from the left. In each pass it scans the unsorted part for its smallest value, then moves that value to the front of the unsorted part with a single swap. The scan is long, and the swap is one jump, often across most of the array.

```c title="selection.c"
#include <stdio.h>

int comps, swaps;  // key comparisons and swaps

void selection_sort(int a[], int n) {
    for (int i = 0; i < n - 1; i++) {
        int min = i;
        for (int j = i + 1; j < n; j++) {
            comps++;
            if (a[j] < a[min])
                min = j;
        }
        if (min != i) {
            int t = a[i]; a[i] = a[min]; a[min] = t;
            swaps++;
        }
    }
}

int main(void) {
    int a[] = {29, 10, 14, 37, 13};
    selection_sort(a, 5);
    printf("%d %d %d %d %d\n", a[0], a[1], a[2], a[3], a[4]);
    printf("%d comparisons, %d swaps\n", comps, swaps);
}
```

```text output-of="selection.c"
10 13 14 29 37
10 comparisons, 3 swaps
```

<StruxReplay input="verify/strux/selection-old.json" label="Watch this sort in Strux" />

The inner loop is a **find-minimum scan**: `min` holds the index of the smallest value seen so far, and each comparison either keeps it or moves it to the new, smaller value. On 29 10 14 37 13 the passes are:

- Pass `i = 0` scans 4 values after 29 and finds 10, then swaps 29 and 10: 10 29 14 37 13.
- Pass `i = 1` scans 3 values after 29 and finds 13, then swaps 29 and 13: 10 13 14 37 29.
- Pass `i = 2` scans 2 values after 14 and finds nothing smaller, so `min` stays at 2 and there is no swap.
- Pass `i = 3` compares 29 with 37 and swaps them: 10 13 14 29 37.

That makes $4 + 3 + 2 + 1 = 10$ comparisons and 3 swaps. The last value needs no pass of its own: once the four smallest values are in place, the largest is the one left over.

![Five rows show selection sort on 29 10 14 37 13. Each row is the array at the start of a pass, with the sorted prefix shaded and the minimum found by the scan outlined: before pass 0 the minimum is 10, before pass 1 it is 13, before pass 2 it is 14, which is already in place, and before pass 3 it is 29. An arrow under each row joins the two positions that are swapped. The last row is the sorted array 10 13 14 29 37.](figures/selection-passes.svg)

*Figure 3. Selection sort on 29 10 14 37 13. The shaded prefix grows by one value per pass; pass 2 makes no swap.*

### The sorted prefix {#sorted-prefix}

Bubble sort settles values at the right end; selection sort settles them at the left end.

> [!THEOREM] Sorted prefix invariant
> Before pass $i$, the prefix $a[0..i-1]$ holds the $i$ smallest values of the input in sorted order.

> [!PROOF]
> Before pass 0 the prefix is empty. Suppose the invariant holds before pass $i$. The values in $a[i..n-1]$ are the input minus the $i$ smallest, so the smallest of them is the $(i+1)$-th smallest value overall and is at least as large as everything in the prefix. Pass $i$ finds it and puts it at position $i$, so the prefix $a[0..i]$ holds the $i + 1$ smallest values in sorted order. After pass $n - 2$ the prefix $a[0..n-2]$ holds the $n - 1$ smallest values, and the largest value is left at position $n - 1$.

Because every value placed is final, selection sort can stop after $k$ passes and return the $k$ smallest values in order. This partial sort costs about $kn$ comparisons, which is reasonable when $k$ is small; a [heap](/heaps-priority-queues-and-heapsort) does the same job faster.

### Counting: the comparisons never change {#selection-counts}

Pass $i$ compares $a[min]$ with every $a[j]$ for $j = i + 1, \dots, n - 1$, which is $n - 1 - i$ comparisons whatever the values are. The total is the same sum as for bubble sort:

$$
\sum_{i=0}^{n-2} (n-1-i) = \frac{n(n-1)}{2}.
$$

The count does not depend on the input at all. Sorted, reverse sorted and random arrays of 8 values all cost exactly 28 comparisons. Selection sort is therefore **not adaptive**: its best, worst and average cases are all $\Theta(n^2)$, and on a sorted array it still scans everything to confirm each minimum. What does vary is how often the line `min = j` runs, which affects the time slightly but not the comparisons.

The swaps are another matter. Each pass makes at most one swap, so selection sort makes **at most $n - 1$ swaps**, and at most $3(n-1)$ writes of records in total, $O(n)$. On the reverse sorted array 80 70 60 50 40 30 20 10 it makes 28 comparisons and only 4 swaps: the first swap exchanges 80 and 10, which puts both in their final places, the next three swaps do the same for the pairs 70 and 20, 60 and 30, and 50 and 40, and the last three passes find every minimum already in place.

<StruxReplay input="verify/strux/selection-reverse.json" label="Watch the reverse sorted case in Strux" />

So selection sort is the simple sort to choose when writing a record costs much more than comparing keys, for example when the records are large and moved by value, or when the data sits in flash memory that wears out with each write. Bubble sort, by contrast, makes one swap per inversion, $n(n-1)/4$ on average.

> [!DEEPER] Going deeper
> With distinct keys, selection sort makes exactly $n - c$ swaps, where $c$ is the number of cycles of the permutation that sorts the array, and no algorithm that sorts by swapping arbitrary pairs can do better. A swap changes the number of cycles by exactly one, and a sorted array has $n$ cycles of length one, so at least $n - c$ swaps are needed. Each swap selection sort makes moves the value that belongs at position $i$ into place, which splits position $i$ off its cycle as a new cycle of length one, so it never wastes a swap. In 80 70 60 50 40 30 20 10 the cycles are the four pairs (80, 10), (70, 20), (60, 30) and (50, 40), and $8 - 4 = 4$. "Minimum swaps to sort an array" is a common interview question with this answer.

<Quiz id="q5" />

### Why selection sort is not stable {#instability}

Take the records 4a 4b 1 once more. Pass 0 finds the minimum 1 at index 2 and swaps it with the record at index 0, so 4a jumps to the end: 1 4b 4a. Pass 1 compares 4a with 4b, finds it not smaller, and makes no swap. The output 1 4b 4a is sorted by key, but the two 4s have changed order.

![Two panels show the records 4a 4b 1 being sorted. Left, bubble sort: pass 1 keeps 4a and 4b because they are equal, then swaps 4b and 1, and pass 2 swaps 4a and 1, giving 1 4a 4b, with the two 4s in their original order. Right, selection sort: pass 0 swaps 4a with 1 across the whole array, giving 1 4b 4a, and pass 1 makes no swap, so the two 4s end in the opposite order.](figures/stability.svg)

*Figure 4. The same three records under both sorts. The long jump of selection sort carries 4a past the equal 4b.*

The long-distance swap is the cause. When the minimum is swapped into position $i$, the record that was at position $i$ jumps forward past everything in between, including records equal to it. A program with both sorts on records makes the difference visible; in it the record with key 1 carries the tag c. The key part is the selection sort, which compares only the `key` field:

```c id="stability-key"
typedef struct { int key; char tag; } Rec;

void selection(Rec a[], int n) {
    for (int i = 0; i < n - 1; i++) {
        int min = i;
        for (int j = i + 1; j < n; j++)
            if (a[j].key < a[min].key)
                min = j;
        if (min != i) {
            Rec t = a[i]; a[i] = a[min]; a[min] = t;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="stability.c"
#include <stdio.h>

typedef struct { int key; char tag; } Rec;

void selection(Rec a[], int n) {
    for (int i = 0; i < n - 1; i++) {
        int min = i;
        for (int j = i + 1; j < n; j++)
            if (a[j].key < a[min].key)
                min = j;
        if (min != i) {
            Rec t = a[i]; a[i] = a[min]; a[min] = t;
        }
    }
}

void bubble(Rec a[], int n) {
    for (int pass = 0; pass < n - 1; pass++)
        for (int j = 0; j < n - 1 - pass; j++)
            if (a[j].key > a[j + 1].key) {
                Rec t = a[j]; a[j] = a[j + 1]; a[j + 1] = t;
            }
}

void show(const char *name, const Rec a[], int n) {
    printf("%-10s", name);
    for (int i = 0; i < n; i++) printf(" %d%c", a[i].key, a[i].tag);
    printf("\n");
}

int main(void) {
    Rec x[] = {{4, 'a'}, {4, 'b'}, {1, 'c'}};
    Rec y[] = {{4, 'a'}, {4, 'b'}, {1, 'c'}};
    bubble(x, 3);
    selection(y, 3);
    show("bubble", x, 3);
    show("selection", y, 3);
}
```

</details>

```text output-of="stability.c"
bubble     1c 4a 4b
selection  1c 4b 4a
```

Changing `<` to `<=` in the scan does not help: the scan then picks the last of several equal minimums instead of the first, and on the two records 4a 4b it swaps them into the order 4b 4a. Selection sort can be made stable by taking the minimum out and shifting the records between position $i$ and the minimum one place to the right, as insertion sort does, but that costs $\Theta(n^2)$ moves in the worst case and gives up the one advantage selection sort has. On a linked list, moving the minimum node to the front of the unsorted part is a constant number of pointer changes, so a linked-list selection sort is stable at no extra cost.

<Quiz id="q6" />

## Bubble sort and selection sort side by side {#side-by-side}

The table collects what the chapter derived, with $I$ the number of inversions of the input. Bubble sort is the version with the early-exit flag.

| | Bubble sort | Selection sort |
|---|---|---|
| Key comparisons, worst case | $n(n-1)/2$ | $n(n-1)/2$ |
| Key comparisons, best case | $n - 1$ (sorted input) | $n(n-1)/2$ (every input) |
| Swaps | exactly $I$, up to $n(n-1)/2$ | at most $n - 1$ |
| Time: best, average, worst | $\Theta(n)$, $\Theta(n^2)$, $\Theta(n^2)$ | $\Theta(n^2)$ in every case |
| Auxiliary space | $O(1)$ | $O(1)$ |
| Stable | yes, with the strict `>` | no |
| Adaptive | partly: sorted input costs one pass, but a turtle defeats it | no |
| Online | no | no |

Neither sort is used on large inputs. Among the quadratic sorts, insertion sort, the subject of the next chapter, is usually the fastest on small or nearly sorted arrays, which is why library sorts switch to it for short subarrays. Bubble sort's only practical strength is that one pass detects a sorted array, and selection sort's is its small number of writes. Later chapters add rows for insertion sort, merge sort, quicksort and heapsort, and the full table appears in [the sorting lower bound chapter](/sorting-lower-bound-and-linear-sorts).

> [!STRUX] Practice in Strux
> - [Selection sort against bubble sort](strux:compare/selection-sort,bubble-sort) runs both on the same values; type 80 70 60 50 40 30 20 10 and watch the comparison counters stay level while the swap counters drift apart.
> - [Selection sort](strux:topic/selection-sort) has a "Smallest at the end" preset; predict the number of swaps before pressing play.
> - [Sorting, from simple to clever](strux:course/sorting) continues from these two sorts through every sort in this series, with a note on what to watch in each.

## Interview questions {#interview}

The questions below come up often in interviews about simple sorts. The earlier sections answer most of them; two need a short argument of their own.

**Which quadratic sort makes the fewest swaps?** Selection sort, with at most $n - 1$ swaps on any input, against one swap per inversion for bubble sort and one move per inversion for insertion sort.

**Is bubble sort stable? Is selection sort?** Bubble sort is stable as long as it swaps only when `a[j] > a[j + 1]`. Selection sort is not, and 4a 4b 1 shows it.

**What is the best case of bubble sort?** With the early-exit flag, a sorted array costs $n - 1$ comparisons and no swaps, $\Theta(n)$. Without the flag, every input costs $n(n-1)/2$ comparisons.

**Problem.** You may only swap two neighbouring elements. What is the smallest number of such swaps that sorts an array, and how do you compute it?

> [!SOLUTION] Show solution
>
> 1. A swap of two neighbours changes the number of inversions by at most one: it removes one if the pair was out of order, creates one if the left value was smaller, and changes nothing if the two are equal, since every other pair keeps its status (the proof of the theorem on swapping neighbours).
> 2. A sorted array has no inversions and each swap removes at most one inversion, so an array with $I$ inversions needs at least $I$ neighbour swaps.
> 3. Bubble sort sorts with exactly $I$ neighbour swaps, so $I$ swaps are also enough. The answer is the number of inversions.
> 4. Computing it with two loops takes $\Theta(n^2)$ time. A merge sort that counts, during each merge, how many values of the left half each right-half value jumps over takes $\Theta(n \log n)$; it is worked out in [divide and conquer](/divide-and-conquer-and-recurrences).

**Problem.** How can you tell whether an array is already sorted, and how many comparisons does it take?

> [!SOLUTION] Show solution
>
> 1. By transitivity, the array is sorted exactly when every neighbouring pair is in order, $a[j] \le a[j+1]$ for $j = 0, \dots, n - 2$.
> 2. One left-to-right pass checks this with $n - 1$ comparisons, which is exactly the first pass of bubble sort with the flag.
> 3. No algorithm can do with fewer in the worst case: if some neighbouring pair $a[j], a[j+1]$ is never compared, exchanging those two values in a sorted input of distinct values gives an unsorted input on which every other comparison has the same outcome, so the algorithm cannot tell the two apart.

<Quiz id="q7" />

## Practice {#practice}

> [!NOTE] Practice
> - Elsewhere: [Left more than double the right](/segment-and-fenwick-trees-problems-2#lc493)

The next chapter, [insertion sort](/insertion-sort), uses the inversions of this chapter once more: insertion sort makes one move per inversion, like bubble sort, but it reaches every element in a single left-to-right sweep, so a turtle near the end costs it only one long slide.
