---
title: "Merge Sort"
slug: "merge-sort"
date: "2024-01-03T10:42:18.054Z"
updated: "2026-12-14"
description: "Merge sort splits an array in half, sorts each half and merges the two sorted halves in one sweep. This chapter builds the merge, counts its comparisons exactly, derives the n log n running time, and covers stability, memory, bottom-up merge sort and sorting linked lists."
tags: [data-structures, algorithms, sorting, merge-sort, divide-and-conquer, recursion, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 10
teaches: [merge-procedure, merge-sort, merge-sort-recurrence, stability-of-merge, merge-sort-auxiliary-space, bottom-up-merge-sort, merge-sort-on-linked-lists]
mentions: [base-case, call-stack, stability, in-place-sorting, adaptive-sorting, big-theta, best-worst-average-case, auxiliary-vs-total-space, recursion-stack-space, midpoint-overflow, divide-and-conquer, recursion-tree-method, master-theorem, comparison-sort-lower-bound, small-n-cutoff-in-hybrid-sorts, node-and-head, middle-node, merge-two-sorted-lists-dummy-head, k-way-merge, counting-inversions, strux-workbench]
prerequisites: [performance-of-algorithms, introduction-to-sorting, insertion-sort]
merged_from: [merge-sort]
---

Bubble sort, selection sort and [insertion sort](/insertion-sort#n-plus-inversions) can need about $n^2/2$ comparisons, which for a million values is about half a trillion. Merge sort sorts the same million values with at most about 19 million comparisons. Its idea fits in one sentence: split the array into two halves, sort each half, and merge the two sorted halves into one sorted array. Sorting a half is the same problem on a smaller array, so merge sort calls itself on each half, and all of the real work happens in the merge.

**Prerequisites:** [Sorting basics](/introduction-to-sorting) for stability and in-place sorting, [insertion sort](/insertion-sort) for the quadratic baseline, and [asymptotic analysis](/performance-of-algorithms) for $\Theta$ and auxiliary space.

## Recursion in one paragraph {#recursion}

A recursive function solves a problem by calling itself on a smaller instance of the same problem, and stops at a base case small enough to answer directly. Every call gets its own frame on the call stack with its own parameters and local variables, so the calls in progress do not disturb each other. For example, `fact(4)` computes $4 \times$ `fact(3)` and must wait for `fact(3)`, which waits for `fact(2)`, which waits for `fact(1)`, the base case. At the deepest point four frames are on the stack, and they return in reverse order until `fact(4)` returns 24. [Recursion in C](/recursion-in-c) teaches this in full, and [how functions work in C](/how-do-functions-work-in-c) shows the frames in memory.

<StruxReplay input="verify/strux/rec-fact-4.json" label="Watch fact(4) push and pop its frames in Strux" />

Merge sort uses recursion in the same way. Its base case is a range of zero or one values, which is already sorted.

## Merging two sorted arrays {#merge}

Suppose two piles of exam papers are each sorted by roll number, and you want one sorted pile. The paper with the smallest number overall lies on top of one of the two piles. So you compare the two top papers, move the smaller one to the output pile, and repeat. When one pile runs out, the papers left in the other pile are already in order and all larger than what you have moved, so you move them across without looking. This is the whole merge procedure.

In code, a read cursor `i` points at the first unread value of `a`, a read cursor `j` at the first unread value of `b`, and a write cursor `k` at the next free slot of the output `c`. The function below is the version Strux animates, with a counter for the key comparisons.

```c title="merge.c"
#include <stdio.h>

int comps;  // key comparisons

// merge sorted a[0..na-1] and b[0..nb-1] into c; returns the count
int merge(const int a[], int na, const int b[], int nb, int c[]) {
    int i = 0, j = 0, k = 0;
    while (i < na && j < nb) {
        comps++;
        if (a[i] <= b[j]) c[k++] = a[i++];
        else              c[k++] = b[j++];
    }
    while (i < na) c[k++] = a[i++];  // copy what is left of a
    while (j < nb) c[k++] = b[j++];  // or of b
    return k;
}

int main(void) {
    int a[] = {3, 9, 14, 20}, b[] = {5, 6, 15, 27, 31}, c[9];
    int n = merge(a, 4, b, 5, c);
    for (int k = 0; k < n; k++) printf("%d%s", c[k], k < n - 1 ? " " : "\n");
    printf("%d values merged, %d comparisons\n", n, comps);
}
```

```text output-of="merge.c"
3 5 6 9 14 15 20 27 31
9 values merged, 7 comparisons
```

<StruxReplay input="verify/strux/arr-merge-default.json" label="Watch this merge in Strux" />

Figure 1 follows the merge. Each of the first seven values written to `c` costs one comparison. Once 20 has been written, `a` is used up, the first loop ends, and 27 and 31 are copied without any comparison.

![Two sorted arrays, a = 3 9 14 20 in blue and b = 5 6 15 27 31 in orange, above the merged array c = 3 5 6 9 14 15 20 27 31. A line runs from each input value to its place in c, and each cell of c keeps the colour of the array it came from. Under c, the first seven cells are numbered 1 to 7, one comparison each, and the last two, 27 and 31, are marked copy.](figures/merge-trace.svg)

*Figure 1. Merging 3 9 14 20 with 5 6 15 27 31. Seven comparisons place seven values; the last two are copied because a is used up.*

On equal front values the test `a[i] <= b[j]` takes the value from `a`. For plain integers this choice is invisible, but it is what makes merge sort stable, as the section on [stability](#stability) shows.

### How many comparisons a merge makes {#merge-cost}

A merge of $m$ values with $n$ values always writes exactly $m + n$ values, one per value. The number of comparisons depends on the values.

> [!THEOREM] Comparisons in a merge
> Merging sorted arrays of sizes $m \ge 1$ and $n \ge 1$ makes at least $\min(m, n)$ and at most $m + n - 1$ key comparisons.

> [!PROOF]
> Every comparison writes exactly one value, and the comparison loop runs only while both arrays still have values. When the loop stops, one array is used up, and each of its values left through a comparison. So there were at least $m$ or at least $n$ comparisons, and hence at least $\min(m, n)$. For the upper bound, after $m + n - 1$ comparisons only one value would be left, so one array would already be empty and the loop would have stopped. Hence at most $m + n - 1$ comparisons are made.

Both bounds are reached. If every value of `a` is smaller than every value of `b`, as in 1 2 3 4 merged with 5 6 7 8 9, the loop takes all of `a` in 4 comparisons and copies `b`. More precisely, for distinct values the merge saves one comparison for every value that is copied after the loop, and those are the values of one array that are larger than everything in the other. In Figure 1, 27 and 31 are larger than all of `a`, so the merge makes $9 - 2 = 7$ comparisons. If 20 is replaced by 30, only 31 is left over, and the merge needs $9 - 1 = 8$, the maximum.

<Quiz id="q1" />

## Top-down merge sort {#top-down}

Merge sort sorts a range `a[lo..hi]` in three steps.

1. If the range holds zero or one value, return: it is already sorted.
2. Otherwise split it at `mid = lo + (hi - lo) / 2` and sort `a[lo..mid]` and `a[mid+1..hi]`, each by a recursive call.
3. Merge the two sorted halves into `tmp[lo..hi]` and copy the result back into `a[lo..hi]`.

The merge differs from `merge.c` only in where the data lives. The two runs are neighbouring parts of the same array `a`, and the merged run goes into the same positions of a spare array `tmp` before it is copied back. The program sorts the ten values 38 27 43 3 9 82 10 33 19 15 and counts both key comparisons and copies.

```c id="mergesort-key"
long comps, copies;  // key comparisons; copies into tmp and back

void merge(int a[], int tmp[], int lo, int mid, int hi) {
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        comps++;
        if (a[i] <= a[j]) tmp[k++] = a[i++];  // <= keeps equal keys in order
        else              tmp[k++] = a[j++];
    }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi)  tmp[k++] = a[j++];
    for (k = lo; k <= hi; k++) a[k] = tmp[k];
    copies += 2 * (hi - lo + 1);
}

void merge_sort(int a[], int tmp[], int lo, int hi) {
    if (lo >= hi) return;                // 0 or 1 values: already sorted
    int mid = lo + (hi - lo) / 2;
    merge_sort(a, tmp, lo, mid);
    merge_sort(a, tmp, mid + 1, hi);
    merge(a, tmp, lo, mid, hi);
}
```

<details><summary>Full program</summary>

```c title="mergesort.c"
#include <stdio.h>
#include <stdlib.h>

long comps, copies;  // key comparisons; copies into tmp and back

void merge(int a[], int tmp[], int lo, int mid, int hi) {
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        comps++;
        if (a[i] <= a[j]) tmp[k++] = a[i++];  // <= keeps equal keys in order
        else              tmp[k++] = a[j++];
    }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi)  tmp[k++] = a[j++];
    for (k = lo; k <= hi; k++) a[k] = tmp[k];
    copies += 2 * (hi - lo + 1);
}

void merge_sort(int a[], int tmp[], int lo, int hi) {
    if (lo >= hi) return;                // 0 or 1 values: already sorted
    int mid = lo + (hi - lo) / 2;
    merge_sort(a, tmp, lo, mid);
    merge_sort(a, tmp, mid + 1, hi);
    merge(a, tmp, lo, mid, hi);
}

// sorts a[0..n-1] with one buffer allocated once; false if malloc fails
int sort(int a[], int n) {
    int *tmp = malloc(n * sizeof *tmp);
    if (tmp == NULL) return 0;
    comps = copies = 0;
    merge_sort(a, tmp, 0, n - 1);
    free(tmp);
    return 1;
}

int main(void) {
    int a[] = {38, 27, 43, 3, 9, 82, 10, 33, 19, 15};
    if (!sort(a, 10)) return 1;
    for (int k = 0; k < 10; k++) printf("%d%s", a[k], k < 9 ? " " : "\n");
    printf("10 values: %ld comparisons, %ld copies\n", comps, copies);

    int up[] = {10, 20, 30, 40, 50, 60, 70, 80};
    int down[] = {80, 70, 60, 50, 40, 30, 20, 10};
    int mix[] = {1, 5, 3, 7, 2, 6, 4, 8};
    sort(up, 8);   printf("sorted:      %ld comparisons\n", comps);
    sort(down, 8); printf("reversed:    %ld comparisons\n", comps);
    sort(mix, 8);  printf("interleaved: %ld comparisons\n", comps);
}
```

</details>

```text output-of="mergesort.c"
3 9 10 15 19 27 33 38 43 82
10 values: 22 comparisons, 68 copies
sorted:      12 comparisons
reversed:    12 comparisons
interleaved: 17 comparisons
```

<StruxReplay input="verify/strux/merge-old-10.json" label="Watch these ten values sort in Strux" />

The last three lines of output belong to the section on [exact counts](#exact-counts). For every valid range, `lo + (hi - lo) / 2` gives the same index as `(lo + hi) / 2`, which Strux uses, but it cannot overflow when `lo + hi` is larger than `INT_MAX`; [binary search](/binary-search#midpoint) has the same trap.

Because `mid` rounds down, the left half gets the extra value when a range has odd length. The ten values split into 5 and 5, each 5 splits into 3 and 2, and each 3 into 2 and 1. Figure 2 shows every call. The top half follows the calls down to single values, and the bottom half shows the result of each call after its merge.

![The ten values 38 27 43 3 9 82 10 33 19 15 split by merge sort. Top half, going down: 38 27 43 3 9 and 82 10 33 19 15; then 38 27 43, 3 9, 82 10 33 and 19 15; then 38 27, 43, 3, 9, 82 10, 33, 19 and 15; then 38, 27, 82 and 10 alone. Bottom half, going up, each group sorted by a merge: 27 38 and 10 82; then 27 38 43, 3 9, 10 33 82 and 15 19; then 3 9 27 38 43 and 10 15 19 33 82; and finally all ten values in order.](figures/split-merge-tree.svg)

*Figure 2. Merge sort on ten values. Splitting goes down to single values; each merge on the way up turns two sorted runs into one.*

The function `merge_sort` is called 19 times: once on each of the 10 single values and once for each of the 9 merges. A sort of $n$ values always makes $n - 1$ merges, because each merge turns two sorted runs into one and the count of runs falls from $n$ to 1. That gives $2n - 1$ calls, the tree that Strux's Calls tab draws. The 68 copies are twice the 34 values that the 9 merges place, once into `tmp` and once back.

### One buffer, allocated once {#one-buffer}

The function `sort` in the full program allocates `tmp` once, with `malloc`, and every merge uses only the slice `tmp[lo..hi]` it needs. A common textbook version declares the temporary arrays inside `merge` instead, as variable-length arrays such as `int L[n1], R[n2];`. Such arrays live on the call stack, and the top-level merge of $n$ ints puts $4n$ bytes there. For a million 4-byte ints that is about half of the 8 MiB stack that Linux gives a program's main thread by default, and for ten million values the program crashes. Nothing warns before the crash, because C gives a program no way to ask whether a variable-length array fits. Since C11 such arrays are also an optional feature that a compiler need not provide. One heap buffer avoids both problems, and `malloc` reports failure by returning `NULL`, which `sort` checks. [Dynamic memory in C](/dynamic-memory-in-c) covers `malloc` and `free`, and [when the stack runs out](/recursion-in-c#stack-overflow) shows what a stack overflow looks like.

## Why merge sort is stable {#stability}

A sort is [stable](/introduction-to-sorting#stable) if records with equal keys keep their input order. To watch it, sort four records by their number, where the letters only tell the two 5s apart: 5a 3 5b 1. The first split gives 5a 3 and 5b 1, which the merges turn into 3 5a and 1 5b. The final merge takes 1, then 3, and then compares 5a with 5b. The keys are equal, so `<=` takes 5a from the left run, and the result is 1 3 5a 5b, with the two 5s in their input order.

> [!THEOREM] Merge sort is stable
> If the merge takes from the left run on equal keys, merge sort keeps every pair of equal keys in their input order.

> [!PROOF]
> By induction on the size of the range. A range of one value is trivially in order. For a larger range, the two recursive calls return the left and right halves sorted, with equal keys inside each half in input order. Every record of the left run came before every record of the right run in the input. The merge keeps the order inside each run, since it reads each run from front to back, and on equal keys it writes the record from the left run first. So equal keys from different runs also leave in input order.

With `<` in place of `<=`, the same final merge would take 5b first and produce 1 3 5b 5a. The array would still be sorted, but the sort would no longer be stable. This one character is a classic interview question.

<Quiz id="q2" />

> [!DEEPER] Going deeper
> Stability is why library sorts for objects are merge sorts. In Java's library, `Arrays.sort` on an array of objects is a stable merge sort called TimSort, adapted from Python's list sort, and `List.sort` and `Collections.sort` are stable too; `Arrays.sort` on primitives uses a dual-pivot quicksort, where stability does not matter because equal `int` values cannot be told apart. TimSort finds runs that are already sorted in the input, extends short ones with insertion sort, and merges the runs, so nearly sorted input costs close to $n$ comparisons. See [collections in Java](/collections-in-java).

## The running time {#running-time}

Merge sort does the same splitting on every input of a given size; only the outcomes of the comparisons differ. The analysis therefore counts the values placed by the merges first, and then the comparisons.

### Unrolling the recurrence {#recurrence}

Let $T(n)$ be the number of values the merges place into `tmp` when merge sort sorts $n$ values, and take $n$ to be a power of 2 so that every split is exact. Sorting one value places nothing, so $T(1) = 0$. Sorting $n$ values sorts two halves and then merges them, which places all $n$ values once:

$$
T(n) = 2\,T(n/2) + n.
$$

Substituting the formula into itself again and again, the unrolling method, gives

$$
\begin{aligned}
T(n) &= 2\,T(n/2) + n \\
&= 4\,T(n/4) + 2n \\
&= 8\,T(n/8) + 3n \\
&= 2^j\,T(n/2^j) + j\,n.
\end{aligned}
$$

At $j = \log_2 n$ the subproblems have size 1, so $T(n) = n\,T(1) + n \log_2 n = n \log_2 n$. For $n = 8$ that is $8 \times 3 = 24$ values placed, or 48 copies counting the copies back, the number Strux reports for any eight values.

Figure 3 shows the same count as a picture. Level $j$ of the call tree holds $2^j$ calls of size $n/2^j$, their merges together place all $n$ values, and $\log_2 n$ levels do merging.

![A tree of call sizes for n = 8: one call of size 8, two of size 4, four of size 2 and eight of size 1. Beside each of the top three rows, the values its merges place: 1 × 8, 2 × 4 and 4 × 2, each equal to 8. The bottom row of single values does no merging. Three levels of merging place 8 values each, 24 in all.](figures/levels.svg)

*Figure 3. Each level of merging places all n values, and there are log2 n such levels.*

Each comparison places one value, the copy back doubles the placements, and there are $2n - 1$ calls, so the running time is proportional to $n \log_2 n$ on every input. Merge sort takes $\Theta(n \log n)$ time in the best, the worst and the average case. In particular it is not adaptive: an array that is already sorted is split and merged like any other. Unrolling works well for this one recurrence; [divide and conquer](/divide-and-conquer-and-recurrences) solves recurrences in general, with the [recursion-tree method](/divide-and-conquer-and-recurrences#recursion-tree) and the [master theorem](/divide-and-conquer-and-recurrences#master).

### Levels of merging for any n {#levels}

When $n$ is not a power of 2, the halves differ by at most one. A range of $s$ values splits into $\lceil s/2 \rceil$ and $\lfloor s/2 \rfloor$, so after $j$ levels of splitting the largest range holds $\lceil n/2^j \rceil$ values. This reaches 1 first when $2^j \ge n$, that is, at $j = \lceil \log_2 n \rceil$. So merge sort has exactly $\lceil \log_2 n \rceil$ levels of merging. Each level places at most $n$ values, so the $\Theta(n \log n)$ bound holds for every $n$.

For the ten values, $2^3 = 8 < 10 \le 16 = 2^4$, so there are 4 levels of merging, the four rows of merges in Figure 2. Saying that the tree has "$\log n$ levels" is too loose for counting: $\log_2 10 \approx 3.32$ is not a number of levels.

<Quiz id="q3" />

### Exact comparison counts {#exact-counts}

Take $n = 2^k$ again. On the level where runs of length $m$ are merged in pairs, there are $n/(2m)$ merges, and by the theorem on merges each makes between $m$ and $2m - 1$ comparisons. Adding up over the $\log_2 n$ levels gives the two extremes.

- **Best case.** Each level makes at least $n/(2m) \times m = n/2$ comparisons, so the total is at least $\frac{n}{2} \log_2 n$.
- **Worst case.** Each level makes at most $n/(2m) \times (2m - 1) = n - n/(2m)$ comparisons. The subtracted terms over all levels are $n/2 + n/4 + \dots + 1 = n - 1$, so the total is at most $n \log_2 n - n + 1$.

$$
\begin{aligned}
C_{\text{best}}(n) &= \tfrac{n}{2} \log_2 n, \\
C_{\text{worst}}(n) &= n \log_2 n - n + 1.
\end{aligned}
$$

For $n = 8$ these are 12 and 17, and the full program reaches both. Sorted input reaches the best case, because every merge empties its left run first. Reversed input reaches it too, which surprises many people: every value of the right run is smaller than every value of the left run, so each merge empties its right run in $m$ comparisons and copies the left run. The interleaved input 1 5 3 7 2 6 4 8 reaches the worst case, because in every merge the two largest values sit in different runs.

<StruxReplay input="verify/strux/merge-reverse-8.json" label="Watch the reversed eight values in Strux" />

For general $n$ the worst case is $n\lceil \log_2 n\rceil - 2^{\lceil \log_2 n\rceil} + 1$ comparisons. For ten values that is $10 \times 4 - 16 + 1 = 25$, and the ten example values used 22. The [comparison lower bound](/sorting-lower-bound-and-linear-sorts#lower-bound) shows that no comparison sort can do better than about $n \log_2 n - 1.44\,n$ comparisons in the worst case, so merge sort's worst case is close to the best possible.

<Quiz id="q4" />

## Memory: the buffer and the stack {#space}

Merge sort on an array uses two kinds of extra memory.

- The buffer `tmp` holds $n$ elements, so the auxiliary space is $\Theta(n)$.
- The [call stack](/performance-of-algorithms#stack-space) holds the chain of calls in progress. The longest chain runs from the whole array down to a single value, which is $\lceil \log_2 n \rceil + 1$ frames of `merge_sort`. A call to `merge` comes only from a call above that bottom level, so it never makes the chain longer. That is $\Theta(\log n)$.

For the ten values, at most 5 frames of `merge_sort` are active at once, one for each row of the top half of Figure 2. The buffer dominates, so the auxiliary space of merge sort on an array is $\Theta(n)$, and merge sort is not an in-place sort. When an interviewer asks whether merge sort is in place, this is the answer for arrays; the linked-list version below merges without any buffer.

**Problem.** A program sorts one million 4-byte ints with the merge sort of this chapter. How many bytes does `tmp` take, and how many frames of `merge_sort` can be on the stack at once?

> [!SOLUTION] Show solution
>
> 1. The buffer has one slot per value:
>
>    $$
>    10^6 \times 4 = 4\,000\,000 \text{ bytes}.
>    $$
>
> 2. The number of levels of merging is $\lceil \log_2 10^6 \rceil$. Since $2^{19} = 524\,288 < 10^6 \le 1\,048\,576 = 2^{20}$, it is 20.
> 3. The deepest chain of calls has one more frame than there are levels of merging, the call on a single value:
>
>    $$
>    20 + 1 = 21 \text{ frames}.
>    $$
>
> 4. The stack stays tiny, while the buffer grows with $n$; this is why the buffer belongs on the heap.

<Quiz id="q5" />

> [!DEEPER] Going deeper
> Three changes make a practical merge sort faster without changing the bounds. Runs below a small length are sorted by [insertion sort](/insertion-sort#small-n-cutoff), which is quicker than recursion on tiny ranges. A merge is skipped when `a[mid] <= a[mid + 1]`, because the two halves are then already in order; with this test sorted input costs only $n - 1$ comparisons and no copies, and the sort becomes adaptive. And the roles of `a` and `tmp` can swap from one level to the next, so that each merge writes its result straight into the array the next level reads, which removes the copy back. Merging in place, with $O(1)$ extra space and still linear time per merge, is possible, but the known methods are intricate and slower in practice, so libraries pay for the buffer.

## Bottom-up merge sort {#bottom-up}

The recursion in top-down merge sort only decides which ranges to merge. Bottom-up merge sort decides directly, with two loops. The first pass merges neighbouring single values into sorted runs of length 2, the next pass merges runs of 2 into runs of 4, and the run length doubles each pass until one run covers the array. At the end of a pass, a run with no partner is left alone for the next pass.

```c id="bottomup-key"
void merge_sort_bu(int a[], int tmp[], int n) {
    // runs of length width are sorted; merge them in pairs
    for (int width = 1; width < n; width *= 2) {
        for (int lo = 0; lo < n - width; lo += 2 * width) {
            int mid = lo + width - 1;  // end of the left run
            int hi = mid + width < n - 1 ? mid + width : n - 1;
            merge(a, tmp, lo, mid, hi);
        }
        printf("width %d:", width);
        print(a, n);
    }
}
```

<details><summary>Full program</summary>

```c title="bottomup.c"
#include <stdio.h>
#include <stdlib.h>

long comps;  // key comparisons

void merge(int a[], int tmp[], int lo, int mid, int hi) {
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        comps++;
        if (a[i] <= a[j]) tmp[k++] = a[i++];
        else              tmp[k++] = a[j++];
    }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi)  tmp[k++] = a[j++];
    for (k = lo; k <= hi; k++) a[k] = tmp[k];
}

void print(const int a[], int n) {
    for (int k = 0; k < n; k++) printf("%3d", a[k]);
    printf("\n");
}

void merge_sort_bu(int a[], int tmp[], int n) {
    // runs of length width are sorted; merge them in pairs
    for (int width = 1; width < n; width *= 2) {
        for (int lo = 0; lo < n - width; lo += 2 * width) {
            int mid = lo + width - 1;  // end of the left run
            int hi = mid + width < n - 1 ? mid + width : n - 1;
            merge(a, tmp, lo, mid, hi);
        }
        printf("width %d:", width);
        print(a, n);
    }
}

int main(void) {
    int a[] = {38, 27, 43, 3, 9, 82, 10, 33, 19, 15};
    int n = 10;
    int *tmp = malloc(n * sizeof *tmp);
    if (tmp == NULL) return 1;
    merge_sort_bu(a, tmp, n);
    free(tmp);
    printf("%ld comparisons\n", comps);
}
```

</details>

```text output-of="bottomup.c"
width 1: 27 38  3 43  9 82 10 33 15 19
width 2:  3 27 38 43  9 10 33 82 15 19
width 4:  3  9 10 27 33 38 43 82 15 19
width 8:  3  9 10 15 19 27 33 38 43 82
23 comparisons
```

The inner loop runs while `lo < n - width`, that is, while a right run exists. The run 15 19 has no partner in the passes with widths 2 and 4, so it waits through both, and the last pass merges a run of 8 with a run of 2. Figure 4 shows the four passes.

![Bottom-up merge sort on 38 27 43 3 9 82 10 33 19 15. Row start: ten runs of one value. After the pass with width 1: runs 27 38, 3 43, 9 82, 10 33, 15 19. After width 2: 3 27 38 43, 9 10 33 82, and 15 19 unchanged. After width 4: 3 9 10 27 33 38 43 82, and 15 19 still waiting. After width 8: all ten values sorted.](figures/bottom-up.svg)

*Figure 4. Bottom-up merge sort on the ten values. The run length doubles every pass, and an unpaired run waits for the next pass.*

The number of passes is $\lceil \log_2 n \rceil$, 4 for ten values, because the run length after $p$ passes is $2^p$ and the sort ends when it reaches $n$. When $n$ is a power of 2, bottom-up and top-down perform exactly the same merges. For other $n$ they build different merge trees: top-down splits ten values into 5 and 5, while bottom-up ends with 8 and 2. That is why this run made 23 comparisons where top-down made 22. Both are $\Theta(n \log n)$ in every case, and both need the $\Theta(n)$ buffer, but bottom-up needs no recursion, so its stack use is $O(1)$.

<Quiz id="q6" />

> [!DEEPER] Going deeper
> Bottom-up merging is how data too large for memory is sorted. An external sort reads the file in chunks that fit in memory, sorts each chunk and writes it back as a sorted run, and then merges the runs, many at a time, in a few sequential passes over the disk. Merging $k$ runs at once needs the smallest of $k$ front values at every step, which a heap provides; [heaps and priority queues](/heaps-priority-queues-and-heapsort#k-way-merge) build that k-way merge. A natural merge sort starts from the runs that already exist in the input instead of from single values, the idea TimSort refines.

## Merge sort on a linked list {#linked-lists}

A singly linked list stores each value in its own node, a `struct node` with the value and a pointer `next` to the next node, and the program holds a pointer to the first node, the head. [Singly linked lists](/introduction-to-linked-lists) build such lists step by step.

A list has no index arithmetic, so reaching the middle takes a walk, and sorts that jump around the array, such as heapsort, do not carry over. Merge sort carries over well, because a merge only ever reads the two fronts and moves forward. On a list, the merge also needs no buffer: it relinks the existing nodes instead of copying values.

The merge below keeps a pointer `tail` to the last node of the result. It starts at a [dummy node](/dsa-linked-lists#merge) `head` declared on the stack, so that appending the first node is no special case. Each step links the smaller front node after `tail`. When one list runs out, a single assignment attaches the rest of the other. The split uses [two pointers](/dsa-linked-lists#middle): `fast` moves two nodes for every node `slow` moves, so when `fast` reaches the end, `slow` stands at the last node of the left half, and setting its `next` to `NULL` cuts the list in two. Starting `fast` one node ahead gives the left half $\lceil n/2 \rceil$ nodes, the same split as the array version.

```c id="listsort-key"
struct node { int data; struct node *next; };

struct node *merge_lists(struct node *a, struct node *b) {
    struct node head = {0, NULL};  // dummy node before the result
    struct node *tail = &head;
    while (a != NULL && b != NULL) {
        comps++;
        if (a->data <= b->data) { tail->next = a; a = a->next; }
        else                  { tail->next = b; b = b->next; }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;  // append the rest
    return head.next;
}

struct node *sort_list(struct node *h) {
    if (h == NULL || h->next == NULL) return h;
    struct node *slow = h, *fast = h->next;  // fast moves twice as fast
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    struct node *right = slow->next;  // slow ends the left half
    slow->next = NULL;
    return merge_lists(sort_list(h), sort_list(right));
}
```

<details><summary>Full program</summary>

```c title="listsort.c"
#include <stdio.h>
#include <stdlib.h>

long comps;  // key comparisons

struct node { int data; struct node *next; };

struct node *merge_lists(struct node *a, struct node *b) {
    struct node head = {0, NULL};  // dummy node before the result
    struct node *tail = &head;
    while (a != NULL && b != NULL) {
        comps++;
        if (a->data <= b->data) { tail->next = a; a = a->next; }
        else                  { tail->next = b; b = b->next; }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;  // append the rest
    return head.next;
}

struct node *sort_list(struct node *h) {
    if (h == NULL || h->next == NULL) return h;
    struct node *slow = h, *fast = h->next;  // fast moves twice as fast
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    struct node *right = slow->next;  // slow ends the left half
    slow->next = NULL;
    return merge_lists(sort_list(h), sort_list(right));
}

int main(void) {
    int v[] = {38, 27, 43, 3, 9, 82, 10, 33, 19, 15};
    struct node *h = NULL;
    for (int k = 9; k >= 0; k--) {  // build the list from the back
        struct node *p = malloc(sizeof *p);
        if (p == NULL) return 1;
        p->data = v[k];
        p->next = h;
        h = p;
    }
    h = sort_list(h);
    for (struct node *p = h; p != NULL; p = p->next)
        printf("%d%s", p->data, p->next != NULL ? " " : "\n");
    printf("%ld comparisons, no buffer\n", comps);
    while (h != NULL) {
        struct node *next = h->next;
        free(h);
        h = next;
    }
}
```

</details>

```text output-of="listsort.c"
3 9 10 15 19 27 33 38 43 82
22 comparisons, no buffer
```

The list version makes the same 22 comparisons as the array version, because it splits the same way and merges with the same `<=`, so it is stable too. Each level of recursion walks the list once to split and once to merge, so the time is $\Theta(n \log n)$. The merges need only $O(1)$ extra space, a few pointers and the dummy node; the recursion adds a $\Theta(\log n)$ stack. A bottom-up version that merges runs of 1, 2, 4, ... nodes along the list removes the recursion and sorts a linked list in $O(1)$ extra space.

This is why merge sort is the standard sort for linked lists. It reads each list strictly from front to back, it needs no buffer, it is stable, and its $\Theta(n \log n)$ bound holds on every input. Quicksort on a list cannot pick a pivot from the middle cheaply, and heapsort needs index arithmetic.

<Quiz id="q7" />

> [!STRUX] Practice in Strux
> - [Merge two sorted arrays](strux:topic/arr-merge) has an "Equal values" preset; predict which 4 is written first before playing it.
> - [Merge two sorted lists](strux:topic/sll-merge-sorted) relinks nodes instead of copying them; watch the dummy node and the tail pointer.
> - [Merge sort against quick sort](strux:compare/merge-sort,quick-sort) runs both on the same values; type 80 70 60 50 40 30 20 10 and compare the comparison counters.

## Interview questions {#interview}

The questions below come up often. The earlier sections answer two of them directly. **Is merge sort in place?** Not on arrays: it needs a $\Theta(n)$ buffer, while the list version merges in $O(1)$ extra space. **Why is merge sort preferred for linked lists?** It needs only sequential access, relinks nodes without a buffer, is stable, and is $\Theta(n \log n)$ on every input.

**Example: merging into spare room.** An array `nums1` holds $m$ sorted values followed by $n$ free slots, and `nums2` holds $n$ sorted values. Merge `nums2` into `nums1` so that `nums1` holds all $m + n$ values in order, using $O(1)$ extra space.

> [!SOLUTION] Show solution
>
> 1. Merging from the front would overwrite values of `nums1` that have not been read yet. Merge from the back instead, writing the largest remaining value into the last free slot.
> 2. Keep `i = m - 1` on the last value of `nums1`, `j = n - 1` on the last value of `nums2`, and `k = m + n - 1` on the slot to write.
> 3. While `j >= 0`: if `i >= 0` and `nums1[i] > nums2[j]`, write `nums1[i]` and decrease `i`; otherwise write `nums2[j]` and decrease `j`. Decrease `k` after each write.
> 4. When `j` drops below 0, the values of `nums1` that are left are already in their final places, so nothing remains to copy.
> 5. The write position `k` is always greater than `i`, since $k - i = j + 1 \ge 1$, so no unread value is overwritten. On equal values `nums2[j]` is written first, behind the equal `nums1[i]`, which keeps the merge stable. Time $\Theta(m + n)$, extra space $O(1)$.

**Example: sorting a list in constant extra space.** Sort a singly linked list in $O(n \log n)$ time.

> [!SOLUTION] Show solution
>
> 1. Use `sort_list` from the linked-list section: split with the slow and fast pointers, sort both halves recursively, and merge them with a dummy node.
> 2. The time is $\Theta(n \log n)$ and the merges use $O(1)$ extra space. If the whole sort must use $O(1)$ extra space, the recursion stack of $\Theta(\log n)$ frames is too much.
> 3. For constant extra space overall, merge bottom-up: walk the list merging neighbouring runs of 1 node, then of 2, 4 and so on, cutting each run off before merging and linking the merged run after the previous one. There is no recursion, so the extra space is $O(1)$.

**Example: merging many sorted lists.** Merge $k$ sorted lists holding $N$ nodes in total.

> [!SOLUTION] Show solution
>
> 1. Merging the lists into the result one after another is slow. If each list has $N/k$ nodes, the $i$-th merge walks about $iN/k$ nodes, and the total over $i = 2, \dots, k$ is about $kN/2$, which is $\Theta(kN)$.
> 2. Merge in pairs instead, as bottom-up merge sort does: merge lists 1 and 2, 3 and 4, and so on, then merge the results in pairs again. Each round walks every node once, $\Theta(N)$, and the number of lists halves each round, so there are $\lceil \log_2 k \rceil$ rounds and the time is $\Theta(N \log k)$.
> 3. A min-heap holding the front node of every list gives the same $\Theta(N \log k)$ by always taking the smallest front; [heaps and priority queues](/heaps-priority-queues-and-heapsort#k-way-merge) build it.

A related classic, counting the inversions of an array in $\Theta(n \log n)$ time, adds a counter to the merge of this chapter and is worked out in [divide and conquer](/divide-and-conquer-and-recurrences#inversions).

<Quiz id="q8" />

The next chapter, [quick sort](/quick-sort), turns the plan around. Merge sort splits without looking at the values and does its work in the merge; quicksort does its work in the split, by partitioning around a pivot, so that nothing is left to merge. It sorts in place, but a bad pivot can make it quadratic.

> [!NOTE] Practice
> - Elsewhere: [Merge into the spare room](/array-basics-problems-1#lc88); [Sort a list with merge sort](/linked-lists-problems-8#lc148); [Merge k sorted lists into one](/heaps-problems-7#lc23)
