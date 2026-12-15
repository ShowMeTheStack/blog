---
title: "Insertion Sort and Shell Sort"
slug: "insertion-sort"
date: "2024-01-03T10:21:54.981Z"
updated: "2026-12-14"
description: "Insertion sort slides each new value left into a sorted prefix, and its running time is proportional to the number of elements plus the number of inversions. The chapter derives its exact counts, shows why fast library sorts finish with it, and builds Shell sort on top of it."
tags: [data-structures, algorithms, sorting, insertion-sort, shell-sort, inversions, c]
series: "Data Structures and Algorithms"
series_order: 9
teaches: [insertion-sort, shifting-vs-swapping, running-time-n-plus-inversions, best-worst-average-counts, binary-insertion-sort, small-n-cutoff-in-hybrid-sorts, shell-sort, gap-sequences]
mentions: [inversions, stability, in-place-sorting, adaptive-sorting, online-sorting, sorted-prefix-invariant, loop-invariant, big-theta, best-worst-average-case, binary-search, lower-bound-upper-bound, comparison-sort-lower-bound, bubble-sort, selection-sort, introsort, merge-sort, heapsort, top-k-with-min-heap, node-and-head, strux-workbench]
prerequisites: [introduction-to-sorting, performance-of-algorithms, binary-search]
merged_from: [insertion-sort]
---

Insertion sort is how most people sort a hand of playing cards. The cards already in your hand are in order; you pick up the next card and slide it in where it belongs. On an array the same idea gives a loop of a few lines that is the fastest of the simple sorts in practice, the usual choice for small or nearly sorted arrays, and a part of the fast sorts in the C++, Java and Python libraries. Its running time also has an exact description: one step per element plus one step per inversion, which gives "nearly sorted" a precise meaning.

The second half of the chapter builds on that description. Insertion sort moves each value one place at a time, so a value that starts far from its place is expensive. Shell sort first sorts values that stand far apart, which carries such values most of the way in a few long moves, and then finishes with an ordinary insertion sort that has little left to do.

**Prerequisites:** [Sorting basics](/introduction-to-sorting) for inversions, stability, and adaptive and online sorts, and [measuring algorithms](/performance-of-algorithms) for $\Theta$ and the best, worst and average cases. The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## Sorting a hand of cards {#cards}

Think of the array as two parts. The left part, the **sorted prefix**, holds the elements handled so far, in sorted order. The right part holds the elements not yet looked at. At the start the prefix is `a[0]` alone, which is sorted because a single element is always in order. Each pass takes the first element of the right part, called the **key**, and inserts it into the prefix in three steps.

1. Copy the key out of the array. Its slot is now free; call it the hole.
2. Walk left through the prefix. While the element just left of the hole is larger than the key, slide that element one place right into the hole, so that the hole moves one place left.
3. When the element left of the hole is not larger than the key, or the walk has reached the front, write the key into the hole.

After the pass the prefix is one element longer. An array of $n$ elements needs $n - 1$ passes, one for each index from 1 to $n - 1$.

Here is the whole sort of 5 3 4 1 2, with the sorted prefix in brackets after each pass.

- Key 3: 5 is larger and slides right, the walk reaches the front, and 3 drops into index 0, giving [3 5] 4 1 2.
- Key 4: 5 slides right, 3 is not larger, and 4 drops in after it, giving [3 4 5] 1 2.
- Key 1: 5, 4 and 3 slide right one after another, and 1 drops in at the front, giving [1 3 4 5] 2.
- Key 2: 5, 4 and 3 slide right, 1 is not larger, and 2 drops in after it, giving [1 2 3 4 5].

The four keys slid past 1, 1, 3 and 3 larger elements, so the sort made 8 slides.

![Five rows of five boxes show insertion sort on 5 3 4 1 2. The first row is the input with the prefix 5 shaded. Each later row is the array after one pass, with the grown prefix shaded and the inserted key outlined, and a label on the right: i = 1, key 3, 1 slide, giving 3 5 4 1 2; i = 2, key 4, 1 slide, giving 3 4 5 1 2; i = 3, key 1, 3 slides, giving 1 3 4 5 2; i = 4, key 2, 3 slides, giving 1 2 3 4 5.](figures/insertion-passes.svg)

*Figure 1. Insertion sort on 5 3 4 1 2. The shaded prefix grows by one element per pass.*

The sort works inside the one array. The hole travels left through the prefix and the elements it passes move right into it, so no second array is needed to hold the result: insertion sort is in place, with $O(1)$ auxiliary space for the key and two indexes.

## Insertion sort in C {#insertion-code}

The C function follows the three steps. It is the version Strux animates, with two counters added. The helper `greater` compares two keys and counts the comparison. Because `&&` evaluates its right operand only when the left one is true, `greater` is not called once `j` has run off the front, so `comps` counts only comparisons of two keys.

```c title="insertion.c"
#include <stdio.h>

int comps, slides;  // key comparisons, slides (one write each)

int greater(int x, int y) { comps++; return x > y; }

void insertion_sort(int a[], int n) {
    for (int i = 1; i < n; i++) {
        int key = a[i];
        int j = i - 1;
        while (j >= 0 && greater(a[j], key)) {
            a[j + 1] = a[j];  // slide one place right, into the hole
            slides++;
            j--;
        }
        a[j + 1] = key;       // drop the key into the hole
    }
}

int main(void) {
    int a[] = {5, 3, 4, 1, 2};
    insertion_sort(a, 5);
    printf("%d %d %d %d %d\n", a[0], a[1], a[2], a[3], a[4]);
    printf("%d comparisons, %d slides\n", comps, slides);
}
```

```text output-of="insertion.c"
1 2 3 4 5
10 comparisons, 8 slides
```

<StruxReplay input="verify/strux/ins-old.json" label="Watch this sort in Strux" />

Strux's comparison counter counts every test of the loop condition, including the two tests that stop at `j = -1`, so it ends at 12; its closing sentence reports the 10 comparisons of two keys.

Four details of the code matter.

- The outer loop runs for `i` from 1 while `i < n`, so the last key is `a[n - 1]`. A loop that went up to `n` inclusive would read one element past the end of the array.
- The key is copied before the inner loop starts. The first slide writes `a[i - 1]` into `a[i]`, which would destroy the key if it had not been saved.
- The hole is always at index `j + 1`. When the loop stops, either `a[j]` is not larger than the key or `j` is -1, and in both cases `j + 1` is where the key belongs.
- The test `j >= 0` comes before `a[j] > key`. In the other order, a key that belongs at the front would make the loop read `a[-1]`, which is undefined behaviour in C.

Each pass makes one comparison per slide, plus one more comparison that finds an element not larger than the key and stops the walk. A pass whose key reaches the front has no such final comparison. In the example the passes make 1, 2, 3 and 4 comparisons: the keys 3 and 1 reach the front, and the keys 4 and 2 are stopped by the 3 and the 1.

## Shifting instead of swapping {#shifting}

Insertion sort is often written, and traced by hand, with swaps: while the key is smaller than its left neighbour, swap the two. The result is the same, and so are the comparisons, but a pass that slides the key past two or more elements does more work. A swap of two elements is three assignments, `t = x`, `x = y` and `y = t`, and the key is written into every position it passes through on its way left. Shifting writes each larger element once, into the hole, and writes the key once, when it lands.

For a pass in which the key passes $s$ larger elements, the two versions cost

$$
\begin{aligned}
\text{swapping: } & 3s \text{ assignments},\\
\text{shifting: } & s + 2 \text{ assignments},
\end{aligned}
$$

where the 2 counts `key = a[i]` and the final `a[j + 1] = key`. Inserting 1 into 3 4 5 takes 3 swaps, 9 assignments, against 5 assignments with shifting. Over the whole sort of 5 3 4 1 2 the swapping version makes 24 assignments and the shifting version 16. As slides get longer the ratio approaches 3. Short passes go the other way. A pass with no slide costs shifting 2 assignments and swapping none, and with one slide both cost 3. A guard such as `if (j + 1 != i)` around the final write is a common way to avoid writing a key that did not move.

![Two stacked panels show the key 1 being inserted into the sorted prefix 3 4 5 of the array 3 4 5 1 2. Top panel, shifting: the key is copied out and index 3 becomes a dashed hole; 5 slides right into the hole, then 4, then 3, each time moving the hole one place left; finally 1 is written into the hole at index 0, giving 1 3 4 5 2 after 5 assignments. Bottom panel, swapping: 5 and 1 are swapped, then 4 and 1, then 3 and 1, giving the same 1 3 4 5 2 after 3 swaps, which is 9 assignments.](figures/shift-vs-swap.svg)

*Figure 2. The same insertion done by shifting and by swapping. Shifting writes each larger element once and the key once.*

From here on, a **slide** means one execution of `a[j + 1] = a[j]`. The number of slides is also the number of swaps the swapping version would make, so every count of slides in this chapter holds for both versions.

## The sorted prefix invariant {#invariant}

Why does inserting one key at a time sort the array? The answer is a loop invariant, a statement that is true before every pass of the outer loop.

> [!THEOREM] Sorted prefix invariant
> Before the pass for index $i$, the prefix $a[0..i-1]$ holds the elements that were originally at indexes $0$ to $i - 1$, in sorted order.

> [!PROOF]
> Before the pass for $i = 1$ the prefix is $a[0]$ alone, which is sorted. Suppose the invariant holds before the pass for $i$. The pass slides right exactly those prefix elements that are larger than the key; they keep their order and each moves one place. The walk stops below an element that is not larger than the key, or at the front. Because the prefix is sorted, every element left of the hole is then at most the key, and every element right of the hole is larger than the key. Writing the key into the hole therefore leaves $a[0..i]$ sorted, and it holds the original elements at indexes $0$ to $i$. When the loop ends, $i = n$ and the whole array is sorted.

Selection sort also grows a [sorted prefix](/introduction-to-sorting#sorted-prefix), but a different one. There, the prefix holds the $i$ smallest values of the whole array, and they never move again. Here, the prefix holds whatever the first $i$ elements were, and a later, smaller key can still be inserted in front of all of them. After the pass for $i = 2$ on 5 3 4 1 2 the prefix is 3 4 5, and the 1 and the 2 that come later both land in front of the 3.

### Stable and online {#stable-online}

Two more properties follow from the code.

Insertion sort is **stable**. The walk stops at the first element that is not larger than the key, so a key never passes an element equal to it, and equal keys leave in the order in which they arrived. Take 5 2 9 1 5 6, writing the two 5s as 5a and 5b to tell them apart. When 5b is the key, the prefix is 1 2 5a 9. The 9 slides right, 5a is not larger than 5b, and 5b drops in directly after 5a, giving 1 2 5a 5b 9 6. Writing the loop test as `a[j] >= key` would slide 5a to the right of 5b as well, and the sort would no longer be stable.

Insertion sort is **online**. A pass uses only the prefix and the key, never the elements to the right of the key, so the sort can receive the elements one at a time and keep everything received so far in order. A program that keeps a sorted list of scores and inserts each new score as it arrives is running insertion sort.

<Quiz id="q1" />

## Running time: n plus the inversions {#n-plus-inversions}

An [inversion](/introduction-to-sorting#inversions) is a pair of positions $i < j$ with $a[i] > a[j]$. The array 5 3 4 1 2 has 8 inversions: (5, 3), (5, 4), (5, 1), (5, 2), (3, 1), (3, 2), (4, 1) and (4, 2). The sort made 8 slides, one for each inversion, and the next theorem shows that this holds on every input.

> [!THEOREM] Slides equal inversions
> On every input, insertion sort makes exactly $I$ slides, where $I$ is the number of inversions of the input.

> [!PROOF]
> Look at the pass for index $i$. By the invariant, the prefix holds exactly the elements that stood to the left of the key in the input, and the pass slides exactly those of them that are larger than the key. So the pass makes one slide for each inversion whose right-hand element is this key. Every inversion has exactly one right-hand element, so adding the slides of all passes counts every inversion once.

A second way to see it: each slide moves one larger element from the left of the key to its right, so it removes exactly one inversion, just as a swap of neighbours does in bubble sort. The sorted output has no inversions left.

The comparisons follow. Every pass makes one comparison per slide and, unless its key reaches the front, one more comparison that stops the walk. Let $F$ be the number of passes whose key is smaller than every element before it, so that the walk reaches the front. Then the number of key comparisons is

$$
C = I + (n - 1) - F.
$$

For 5 3 4 1 2, $I = 8$ and $n - 1 = 4$, and the keys 3 and 1 reach the front, so $F = 2$ and $C = 8 + 4 - 2 = 10$, as the program printed. Since $F$ lies between 0 and $n - 1$, the comparisons lie between $I$ and $I + n - 1$. The running time is proportional to the passes plus the comparisons, so it is

$$
\Theta(n + I).
$$

This is the exact sense in which insertion sort is [adaptive](/introduction-to-sorting#adaptive-online): it pays a constant for each element and a constant for each inversion, and nothing else.

A nearly sorted array shows the formula at work. In 12 19 26 5 33 40 54 47 the 5 stands behind three larger values and the 47 behind one, so $I = 4$. Insertion sort makes 4 slides and $4 + 7 - 1 = 10$ comparisons, since only the 5 reaches the front. That is about one comparison per element.

<StruxReplay input="verify/strux/ins-nearly.json" label="Watch the nearly sorted array in Strux" />

The same formula explains why a small value near the end, the turtle that defeats [bubble sort's early exit](/introduction-to-sorting#early-exit), costs insertion sort very little. On 20 30 40 50 60 70 80 10 bubble sort makes 28 comparisons. Insertion sort makes one comparison for each of the first six keys, then slides the 10 past all 7 larger values in a single pass, which costs 7 comparisons, so it makes 13 comparisons and 7 slides in all. Bubble sort carries a small value only one place left per pass, while insertion sort carries it all the way in one pass.

### Best, worst and average case {#cases}

The three cases, in the sense of [measuring algorithms](/performance-of-algorithms#cases), follow from $C = I + (n - 1) - F$ and from what is known about inversions.

- **Best case.** A sorted array has $I = 0$ and $F = 0$: $n - 1$ comparisons and no slides, $\Theta(n)$ time. Sorted input of 8 values costs 7 comparisons.
- **Worst case.** A strictly decreasing array has every pair inverted, $I = n(n-1)/2$, and every key reaches the front, $F = n - 1$. It costs $n(n-1)/2$ comparisons and $n(n-1)/2$ slides, $\Theta(n^2)$ time. For 8 values that is 28 of each.
- **Average case.** For $n$ distinct keys in random order the expected number of inversions is $n(n-1)/4$ (pair each order with its reverse, as [sorting basics](/introduction-to-sorting#inversions) shows), so the expected number of slides is $n(n-1)/4$, and the comparisons exceed it by at most $n - 1$. The average case is $\Theta(n^2)$, about half the work of the worst case. For 8 values the average is 14 slides.

Insertion sort is therefore stable, in place, online and adaptive, with worst case $\Theta(n^2)$ and best case $\Theta(n)$. Among the quadratic sorts it makes the same number of element moves as bubble sort, one per inversion, but needs far fewer comparisons on nearly sorted input, and each move is one write instead of a three-assignment swap.

> [!DEEPER] Going deeper
> The average number of comparisons can be found exactly. The key at index $i$ reaches the front when it is the smallest of the first $i + 1$ elements, which for random distinct keys happens with probability $1/(i+1)$. So the expected value of $F$ is $\frac{1}{2} + \frac{1}{3} + \cdots + \frac{1}{n} = H_n - 1$, where $H_n$ is the $n$-th harmonic number, and the expected number of comparisons is
>
> $$
> \frac{n(n-1)}{4} + n - H_n.
> $$
>
> For $n = 5$ this is $5 + 5 - 137/60 = 463/60 \approx 7.72$, which is exactly the average of the comparison counts of insertion sort over all 120 orders of five distinct keys.

**Problem.** Insertion sort runs on 2 1 4 3 6 5. How many slides and how many comparisons does it make?

> [!SOLUTION] Show solution
>
> 1. The inversions are (2, 1), (4, 3) and (6, 5), so $I = 3$ and the sort makes 3 slides.
> 2. Only the key 1 is smaller than everything before it, so $F = 1$.
> 3. With $n = 6$ the comparisons are
>
>    $$
>    C = 3 + 5 - 1 = 7.
>    $$
>
> 4. Pass by pass: key 1 makes 1 comparison and 1 slide; key 4 makes 1 comparison; key 3 makes 2 comparisons and 1 slide; key 6 makes 1 comparison; key 5 makes 2 comparisons and 1 slide. That is $1 + 1 + 2 + 1 + 2 = 7$. Bubble sort with the early-exit flag needs 9 comparisons on the same array.

<Quiz id="q2" />

> [!STRUX] Practice in Strux
> - [Insertion sort](strux:topic/insertion-sort) has "Already sorted", "Reverse sorted" and "Nearly sorted" presets; count the inversions of each and predict the slides before pressing play.
> - [Bubble sort against insertion sort](strux:compare/bubble-sort,insertion-sort) runs both on the same values; type the turtle array 20 30 40 50 60 70 80 10 into both and compare the comparison counters.

## Binary insertion sort {#binary-insertion}

The prefix is sorted, so the place for the key can be found by [binary search](/binary-search) instead of a linear walk. To keep the sort stable, the search must find the first element that is larger than the key, the [upper bound](/binary-search#lower-upper), so that the key lands after any elements equal to it. The elements from that position up to the key's old slot are then shifted right as one block with `memmove`, which, unlike `memcpy`, is allowed to copy between overlapping regions.

```c title="binary.c"
#include <stdio.h>
#include <string.h>

int comps, moves;  // key comparisons, element moves

void binary_insertion_sort(int a[], int n) {
    for (int i = 1; i < n; i++) {
        int key = a[i], lo = 0, hi = i;
        while (lo < hi) {                 // find the first a[mid] > key
            int mid = lo + (hi - lo) / 2;
            comps++;
            if (a[mid] > key) hi = mid; else lo = mid + 1;
        }
        memmove(&a[lo + 1], &a[lo], (size_t)(i - lo) * sizeof a[0]);
        moves += i - lo;
        a[lo] = key;
    }
}

int main(void) {
    int down[] = {80, 70, 60, 50, 40, 30, 20, 10};
    int up[] = {5, 12, 19, 26, 33, 40, 47, 54};
    binary_insertion_sort(down, 8);
    printf("reverse sorted: %d comparisons, %d moves\n", comps, moves);
    comps = moves = 0;
    binary_insertion_sort(up, 8);
    printf("already sorted: %d comparisons, %d moves\n", comps, moves);
}
```

```text output-of="binary.c"
reverse sorted: 17 comparisons, 28 moves
already sorted: 13 comparisons, 0 moves
```

The key at index $i$ has $i + 1$ possible places, so binary search needs at most $\lceil \log_2 (i+1) \rceil$ comparisons to find its place. Adding over the passes, the comparisons are at most

$$
\sum_{i=1}^{n-1} \lceil \log_2 (i+1) \rceil \le (n-1) \lceil \log_2 n \rceil,
$$

which is $\Theta(n \log n)$ and close to the $\log_2(n!)$ comparisons that [any comparison sort](/introduction-to-sorting#comparison-model) needs in the worst case, a [lower bound](/sorting-lower-bound-and-linear-sorts#lower-bound) proved later in the series. For $n = 8$ the sum is $1 + 2 + 2 + 3 + 3 + 3 + 3 = 17$, and the reverse sorted input reaches it, against 28 comparisons for the linear walk.

The moves do not change. Binary search finds the place faster, but every larger element in the prefix still has to move one place right, so there are still $I$ moves, 28 on the reverse sorted input, and the worst case stays $\Theta(n^2)$ time. Binary insertion sort pays off when a comparison is expensive, such as comparing long strings or calling a comparison function, and moving is cheap, as one `memmove` of a block is.

It also gives something up. On sorted input the linear walk stops after one comparison per pass, 7 in all for 8 values, while the binary search still halves its range down to nothing, 13 comparisons for the same 8 values. Its best case is $\Theta(n \log n)$ comparisons instead of $\Theta(n)$. A common remedy is to compare the key with `a[i - 1]` first and skip the search when the key is not smaller.

<Quiz id="q3" />

## Why fast sorts finish with insertion sort {#small-n-cutoff}

[Merge sort](/merge-sort) and [quicksort](/quick-sort) make $\Theta(n \log n)$ comparisons (quicksort on average), but each of their steps costs more: a recursive call, index arithmetic, sometimes a copy into a buffer. On a short array insertion sort's loop wins. It makes no calls, works on neighbouring memory locations, and its inner loop is one comparison and one write. So library sorts stop dividing when a piece of the array becomes short and hand the short pieces to insertion sort. The cutoff is chosen by measurement on real machines.

- GCC's C++ `std::sort` is an [introsort](/quick-sort#in-practice): a quicksort that switches to heapsort if the recursion gets too deep. It stops partitioning pieces of 16 elements or fewer, leaves them unsorted, and finishes with one insertion sort over the whole array.
- Timsort, the sort behind Python's `sorted` and Java's `List.sort`, finds runs that are already in order and lengthens short ones with binary insertion sort before it starts [merging](/merge-sort#bottom-up). Python's version extends each run, except possibly the last, to a minimum length between 32 and 64 chosen from $n$, and a list of fewer than 64 elements is sorted by binary insertion sort alone.

Why is one insertion sort over the whole array cheap at the end of introsort? After partitioning, every element sits inside the block of at most 16 positions where it belongs: everything in earlier blocks is no larger, and everything in later blocks is no smaller. An element can form inversions only with elements of its own block, so at most 15 larger elements stand to its left. That gives $I \le 15n$, and the final pass takes $\Theta(n + I) = \Theta(n)$ time.

The same argument covers any **k-sorted** array, one in which every element is at most $k$ positions away from its place in the sorted order. If a larger element $x$ stands left of a smaller element $y$, then $x$ belongs to the right of $y$, and since neither is more than $k$ positions from home, $x$ stands fewer than $2k$ positions to the left of $y$. So each element has fewer than $2k$ inversions with elements to its left, $I < 2kn$, and insertion sort takes $O(nk)$ time. For a small fixed $k$ that is linear. A [min-heap](/heaps-priority-queues-and-heapsort#patterns) of $k + 1$ elements sorts a k-sorted array in $O(n \log k)$, which is better when $k$ grows with $n$.

> [!DEEPER] Going deeper
> In Java's library, `List.sort`, `Collections.sort` and `Arrays.sort` on arrays of objects use TimSort, which is stable. In the OpenJDK implementation, arrays shorter than 32 elements are not merged at all: TimSort finds the run at the start and sorts the rest with binary insertion sort. See [collections in Java](/collections-in-java).

<Quiz id="q4" />

## Shell sort {#shell-sort}

Insertion sort moves an element one position per slide. An element that starts $d$ positions to the right of its place needs at least $d$ slides, as the 10 at the end of the turtle array needed 7. Donald Shell proposed a remedy in 1959: sort elements that stand far apart first, so that elements travel long distances in few moves, and then reduce the distance.

> [!DEFINITION] h-sorted
> An array is **h-sorted** if $a[i] \le a[i + h]$ for every $i$ with $i + h < n$. Equivalently, each of the $h$ groups of elements $h$ positions apart, at indexes $r, r + h, r + 2h, \dots$ for $r = 0, \dots, h - 1$, is sorted on its own. A 1-sorted array is sorted.

To h-sort an array, run insertion sort with step $h$, which the code below calls `gap`: compare the key with the element $h$ places to its left instead of its neighbour, and move larger elements $h$ places right. Shell sort h-sorts the array for a decreasing sequence of gaps that ends with 1. Strux and this chapter use Shell's original sequence $n/2, n/4, \dots, 1$, halving with integer division. The last gap is always 1, so the last pass is an ordinary insertion sort and the result is sorted whatever the earlier passes did. The earlier passes only make the last one cheap.

```c title="shell.c"
#include <stdio.h>

int comps, moves;  // key comparisons, moves (one write each)

int greater(int x, int y) { comps++; return x > y; }

void shell_sort(int a[], int n) {
    for (int gap = n / 2; gap > 0; gap /= 2) {
        int before = moves;
        for (int i = gap; i < n; i++) {   // insertion sort with step gap
            int key = a[i], j = i;
            while (j >= gap && greater(a[j - gap], key)) {
                a[j] = a[j - gap];
                moves++;
                j -= gap;
            }
            a[j] = key;
        }
        printf("gap %d:", gap);
        for (int k = 0; k < n; k++) printf(" %d", a[k]);
        printf("  (%d moves)\n", moves - before);
    }
}

int main(void) {
    int a[] = {38, 27, 43, 3, 9, 82, 10, 55};
    shell_sort(a, 8);
    printf("%d comparisons, %d moves\n", comps, moves);
}
```

```text output-of="shell.c"
gap 4: 9 27 10 3 38 82 43 55  (2 moves)
gap 2: 9 3 10 27 38 55 43 82  (2 moves)
gap 1: 3 9 10 27 38 43 55 82  (2 moves)
19 comparisons, 6 moves
```

<StruxReplay input="verify/strux/shell-default.json" label="Watch this Shell sort in Strux" />

With 8 elements the gaps are 4, 2 and 1.

- **Gap 4.** The four groups are 38 and 9, 27 and 82, 43 and 10, and 3 and 55. Two of them are out of order: 9 jumps four places left over 38, and 10 over 43. That is 2 moves, and the array has gone from 12 inversions to 6.
- **Gap 2.** The two groups are the even positions, 9 10 38 43, already in order, and the odd positions, 27 3 82 55, where 3 jumps over 27 and 55 over 82. Again 2 moves, leaving 2 inversions.
- **Gap 1.** A plain insertion sort on 9 3 10 27 38 55 43 82 has 2 inversions to remove, so it makes 2 slides.

![Four rows of eight boxes show Shell sort on 38 27 43 3 9 82 10 55. The first row is the input, coloured by the four gap-4 groups: 38 and 9, 27 and 82, 43 and 10, 3 and 55. The second row, after gap 4, is 9 27 10 3 38 82 43 55, with the same colours and the label 2 moves. The third row, after gap 2, is 9 3 10 27 38 55 43 82, coloured by the two gap-2 groups of even and odd positions, with the label 2 moves. The last row, after gap 1, is the sorted 3 9 10 27 38 43 55 82, with the label 2 moves.](figures/shell-gaps.svg)

*Figure 3. Shell sort with gaps 4, 2 and 1. Each colour is one group that the pass sorts on its own.*

Plain insertion sort on the same input makes 12 slides, one per inversion, while Shell sort makes 6 moves. A move across a gap of $h$ carries an element past $h - 1$ others in a single write, so it can remove several inversions at once, where a slide always removes exactly one. On these 8 values Shell sort makes more comparisons than insertion sort, 19 against 17, because the early passes compare elements that turn out to be in order already. The gain appears as $n$ grows. The program below counts the comparisons on 1000 and on 10000 pseudo-random values; its last line for each $n$ uses a better gap sequence, Knuth's 1, 4, 13, 40, ..., described in the next section.

```c id="race-key"
void race(int a[], int n) {
    fill(a, n); comps = 0;
    gap_pass(a, n, 1);                       // plain insertion sort
    long plain = comps;
    fill(a, n); comps = 0;
    for (int g = n / 2; g > 0; g /= 2)       // Shell's gaps n/2, n/4, ..., 1
        gap_pass(a, n, g);
    long halving = comps;
    fill(a, n); comps = 0;
    int h = 1;
    while (h < n / 3) h = 3 * h + 1;         // Knuth's gaps ..., 40, 13, 4, 1
    for (; h > 0; h /= 3)
        gap_pass(a, n, h);
    printf("n = %d\n", n);
    printf("  insertion %8ld\n", plain);
    printf("  n/2 gaps  %8ld\n", halving);
    printf("  3h+1 gaps %8ld\n", comps);
}
```

<details><summary>Full program</summary>

```c title="race.c"
#include <stdio.h>

long comps;  // key comparisons

int greater(int x, int y) { comps++; return x > y; }

void gap_pass(int a[], int n, int gap) {     // insertion sort with step gap
    for (int i = gap; i < n; i++) {
        int key = a[i], j = i;
        while (j >= gap && greater(a[j - gap], key)) {
            a[j] = a[j - gap];
            j -= gap;
        }
        a[j] = key;
    }
}

void fill(int a[], int n) {                  // the same pseudo-random values every time
    unsigned x = 1;
    for (int i = 0; i < n; i++) {
        x = x * 1103515245u + 12345u;
        a[i] = (int)((x >> 16) & 0x7fff);
    }
}

void race(int a[], int n) {
    fill(a, n); comps = 0;
    gap_pass(a, n, 1);                       // plain insertion sort
    long plain = comps;
    fill(a, n); comps = 0;
    for (int g = n / 2; g > 0; g /= 2)       // Shell's gaps n/2, n/4, ..., 1
        gap_pass(a, n, g);
    long halving = comps;
    fill(a, n); comps = 0;
    int h = 1;
    while (h < n / 3) h = 3 * h + 1;         // Knuth's gaps ..., 40, 13, 4, 1
    for (; h > 0; h /= 3)
        gap_pass(a, n, h);
    printf("n = %d\n", n);
    printf("  insertion %8ld\n", plain);
    printf("  n/2 gaps  %8ld\n", halving);
    printf("  3h+1 gaps %8ld\n", comps);
}

int main(void) {
    static int a[10000];
    race(a, 1000);
    race(a, 10000);
}
```

</details>

```text output-of="race.c"
n = 1000
  insertion   241737
  n/2 gaps     15322
  3h+1 gaps    13985
n = 10000
  insertion 24829130
  n/2 gaps    260533
  3h+1 gaps   231724
```

Ten times more values cost insertion sort about 100 times more comparisons, as $\Theta(n^2)$ predicts, and cost Shell sort only about 17 times more.

### Gap sequences {#gap-sequences}

Any decreasing sequence of gaps that ends with 1 sorts correctly, because the last pass is an insertion sort. The choice of gaps decides only the speed, and Shell's halving sequence has a weakness. When $n$ is a power of 2, every gap except the last is even, so an element at an even index is never compared with an element at an odd index until the final pass. If the larger half of the values sits in increasing order at the even indexes and the smaller half in increasing order at the odd indexes, the early passes find every group already sorted, and the final insertion sort faces $\Theta(n^2)$ inversions. For the 16 values 9 1 10 2 11 3 12 4 13 5 14 6 15 7 16 8, the gaps 8, 4 and 2 move nothing, and gap 1 makes 36 slides. With Shell's gaps the worst case is therefore $\Theta(n^2)$.

Better sequences avoid gaps that are multiples of the gaps that follow them. In Knuth's sequence each gap is coprime to the next, so later passes compare elements that earlier passes kept apart. Knuth's sequence 1, 4, 13, 40, 121, ..., generated by $h \to 3h + 1$, is the common textbook choice. The program above starts it at the first gap of at least $n/3$, which is 364 for 1000 values, and divides by 3 down to 1.

> [!DEEPER] Going deeper
> Two facts make Shell sort work, and both are in the section on Shell sort in volume 3 of Knuth's *The Art of Computer Programming*. First, a pass never undoes the work of an earlier one: if an h-sorted array is then k-sorted, it is still h-sorted. Second, the worst case depends on the gaps. Hibbard's gaps $1, 3, 7, 15, \dots, 2^k - 1$ give a worst case of $\Theta(n^{3/2})$, and Knuth's $1, 4, 13, 40, \dots$ give $O(n^{3/2})$. Pratt's gaps, all numbers of the form $2^p 3^q$ below $n$, give $\Theta(n \log^2 n)$, the best worst-case bound known for Shell sort, but they need many passes and are slow in practice. Ciura found the sequence 1, 4, 10, 23, 57, 132, 301, 701 by experiment, and it is among the fastest sequences known in practice. For these sequences the average running time of Shell sort is still not known in closed form.

### Why Shell sort is not stable {#shell-unstable}

Each gap pass is a stable insertion sort within its own group, but the groups are interleaved, and a long move carries an element past elements of other groups that it never compares with. Take the four elements 5 4a 4b 1, where the letters tell the two 4s apart, so the gaps are 2 and 1.

- Gap 2 sorts the group at indexes 0 and 2, 5 and 4b, into 4b 5, and the group at indexes 1 and 3, 4a and 1, into 1 4a. The array is now 4b 1 5 4a, and 4b has jumped over 4a.
- Gap 1 is an insertion sort on 4b 1 5 4a. The 1 moves to the front, and when 4a is the key, 5 slides right and 4b, which is not larger, stops the walk. The result is 1 4b 4a 5.

The output is sorted by key, but the two 4s have changed order, so Shell sort is not stable. It is in place, with $O(1)$ auxiliary space, and it is not online, because the first pass needs the whole array to form its groups.

<Quiz id="q5" />

<Quiz id="q6" />

> [!STRUX] Practice in Strux
> - [Insertion sort against Shell sort](strux:compare/insertion-sort,shell-sort) runs both on the same values; type the reverse sorted 80 70 60 50 40 30 20 10 and compare the move counters.
> - [Shell sort](strux:topic/shell-sort) has a "Small values at the end" preset; predict which gap does the most moving before pressing play.

## Interview questions {#interview}

These questions about insertion sort come up often. The earlier sections answer the first three; the last two need a short argument of their own.

**Which simple sort is best for nearly sorted data, and why?** Insertion sort, because it runs in $\Theta(n + I)$ time. A sorted array costs $n - 1$ comparisons and no moves, and each inversion adds one slide. Bubble sort with the early-exit flag can still make $\Theta(n^2)$ comparisons because of one small value near the end, and selection sort always makes $n(n-1)/2$ comparisons.

**Why do library sorts switch to insertion sort for small pieces?** For short arrays its simple loop is faster than the recursion of merge sort or quicksort, and a final insertion sort over pieces that are already in their right blocks costs only linear time.

**How many shifts does insertion sort make on a given array?** Exactly the number of inversions. Counting them without running the sort takes $\Theta(n \log n)$ time with a modified merge sort, worked out in [divide and conquer](/divide-and-conquer-and-recurrences#inversions).

**Problem.** Sort a singly linked list with insertion sort (LeetCode 147, Insertion Sort List). What changes compared with the array version?

> [!SOLUTION] Show solution
>
> 1. Keep a sorted list that starts empty, headed by a dummy node so that inserting at the front needs no special case. Take the nodes of the input one at a time.
> 2. For each node, walk the sorted list from the dummy while the next node's value is at most the new value, then link the new node in after the last node passed. Using "at most" places it after equal values, which keeps the sort stable.
> 3. Linking a node in takes a constant number of pointer changes, so there are no element moves at all. The cost is in the walk.
> 4. A singly linked list cannot be walked backwards, so the walk starts at the front, and the best and worst inputs trade places with the array version. On an ascending list each new value is the largest so far and the walk passes the whole sorted list, $0 + 1 + \cdots + (n - 1) = n(n-1)/2$ comparisons, while a descending list costs one comparison per node after the first.
> 5. Keeping a pointer to the last node of the sorted list and comparing with it first restores the $n - 1$ comparisons on ascending input. The worst case stays $\Theta(n^2)$, with $O(1)$ extra space. Nodes, the dummy head and pointer updates are covered in [linked lists](/introduction-to-linked-lists#sentinel).

**Problem.** Is insertion sort or binary insertion sort better on an array of 1000 nearly sorted values with about 50 inversions?

> [!SOLUTION] Show solution
>
> 1. Plain insertion sort makes $I + (n - 1) - F$ comparisons, at most $50 + 999 = 1049$, and 50 slides.
> 2. Binary insertion sort makes the same 50 moves, but every pass runs a full binary search of the prefix, at least $\lfloor \log_2 (i+1) \rfloor$ comparisons for the key at index $i$. Over $i = 1, \dots, 999$ that adds up to 7987 comparisons at the least.
> 3. Plain insertion sort makes more than 7 times fewer comparisons. Binary search helps only when the keys travel far, which is when there are many inversions.

<Quiz id="q7" />

Insertion sort and Shell sort both improve an array by local moves. The next chapter, [merge sort](/merge-sort), takes a different route to $\Theta(n \log n)$ on every input: it splits the array in half, sorts each half, and merges the two sorted halves in a single sweep.
