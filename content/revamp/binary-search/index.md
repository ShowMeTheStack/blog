---
title: "Binary Search: Invariants, Variants and Analysis"
slug: "binary-search"
date: "2024-01-03T10:59:30.404Z"
updated: "2026-12-14"
description: "Binary search finds a key in a sorted array by halving the range that can still hold it. This chapter proves it correct with a loop invariant, derives its exact worst case, and builds the variants interviews ask for: first and last occurrence, lower and upper bound, searching on the answer, rotated arrays and exponential search."
tags: [data-structures, algorithms, searching, binary-search, loop-invariant, c]
series: "Data Structures and Algorithms"
series_order: 7
teaches: [binary-search, sorted-precondition, loop-invariant, midpoint-overflow, iterative-vs-recursive, comparison-bound-floor-log2n-plus-1, first-last-occurrence, lower-bound-upper-bound, search-insert-position, binary-search-on-answer, rotated-array-search, exponential-search]
mentions: [linear-search, successful-vs-unsuccessful-search, big-theta, best-worst-average-case, recursion-stack-space, signed-overflow-ub, bsearch, decision-tree-model, bst-search, divide-and-conquer, strux-workbench]
prerequisites: [introduction-to-searching, performance-of-algorithms, dsa-arrays]
merged_from: [binary-search]
---

[Linear search](/introduction-to-searching) looks at the elements one at a time, so a million elements can cost a million comparisons. When the array is sorted, a single comparison with the middle element shows which half cannot contain the key, and that half can be dropped without looking at it. Repeating this step finds any key among a million sorted values in at most 20 probes. The same idea is at work when you look up a word in a printed dictionary, when `git bisect` hunts for the commit that broke a build, and inside the C library function `bsearch`.

Binary search takes a dozen lines of code, and those lines are easy to get wrong: a bound off by one, a midpoint that overflows, or a loop that never ends. This chapter therefore starts from the loop invariant that makes the code correct, derives the exact worst case, and then builds every variant from the same kind of invariant: the first and last copy of a key, lower and upper bounds, searching for an answer instead of an element, rotated arrays and arrays of unknown length.

**Prerequisites:** [Searching](/introduction-to-searching#search-problem) for linear search and for counting probes, [measuring algorithms](/performance-of-algorithms) for $\Theta$ and best and worst cases, and [arrays](/dsa-arrays) for constant-time indexing. The animations come from [Strux](/strux-the-dsa-workbench), which runs the same C code as this chapter.

## Why the array must be sorted {#sorted-precondition}

Binary search needs one property of its input: the array is sorted in non-decreasing order, $a[0] \le a[1] \le \dots \le a[n-1]$. Take the ten values

1 3 4 7 9 11 12 14 17 19

and look for 11. The middle element, at index 4, is 9. Because the array is sorted, every element at index 4 or lower is at most 9, so none of them can be 11. One comparison has ruled out five elements, and the search continues among indices 5 to 9.

The argument uses the order at every step. On an unsorted array the same steps can throw away the half that holds the key. In 9 2 7 4 1, a search for 4 first looks at the 7 in the middle and concludes that 4 must lie to its left. It then looks at 9, moves left again and runs out of elements, so it reports that 4 is missing, although 4 sits at index 3. The function gives no warning; it simply returns a wrong answer.

Checking the order before every search would cost $\Theta(n)$, more than the search itself, so sortedness is a **precondition**: the caller must guarantee it. An array that is searched many times is worth sorting once, and an array searched only once is better served by a linear scan; [searching](/introduction-to-searching#sort-first) works out where the break-even point lies.

## The algorithm, traced {#algorithm}

The search keeps two indices, `lo` and `hi`, that bound the part of the array where the key can still be. Each round probes the middle index `mid`, compares `a[mid]` with the key, and either stops or moves one bound past `mid`. The program searches the ten values above for 11, which is present, and for 13, which is not, and prints every probe.

```c title="bsearch.c"
#include <stdio.h>

/* a[0..n-1] is sorted; return an index of key, or -1 */
int binary_search(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        printf("lo=%d hi=%d mid=%d a[mid]=%d\n", lo, hi, mid, a[mid]);
        if (a[mid] == key)
            return mid;
        else if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

int main(void)
{
    int a[] = {1, 3, 4, 7, 9, 11, 12, 14, 17, 19};
    printf("returns %d\n", binary_search(a, 10, 11));
    printf("returns %d\n", binary_search(a, 10, 13));
    return 0;
}
```

```text output-of="bsearch.c"
lo=0 hi=9 mid=4 a[mid]=9
lo=5 hi=9 mid=7 a[mid]=14
lo=5 hi=6 mid=5 a[mid]=11
returns 5
lo=0 hi=9 mid=4 a[mid]=9
lo=5 hi=9 mid=7 a[mid]=14
lo=5 hi=6 mid=5 a[mid]=11
lo=6 hi=6 mid=6 a[mid]=12
returns -1
```

Figure 1 draws the search for 11. The first probe, at index 4, finds 9, which is too small, so `lo` becomes 5. The second probe, at index $5 + \lfloor (9 - 5)/2 \rfloor = 7$, finds 14, which is too large, so `hi` becomes 6. Two elements are still in play, 11 and 12 at indices 5 and 6, and the third probe, at index 5, finds the key. When tracing by hand it is tempting to think that only 11 is left after the comparison with 14, but the range is $[5, 6]$, and the midpoint rounds down to 5.

![The sorted array 1 3 4 7 9 11 12 14 17 19 drawn three times, once per probe of a search for 11. Probe 1: lo 0, hi 9, mid 4 holds 9, which is smaller than 11, so lo becomes 5. Probe 2: lo 5, hi 9, mid 7 holds 14, which is larger, so hi becomes 6. Probe 3: lo 5, hi 6, the range holds 11 and 12, and mid 5 holds 11. Cells outside lo to hi are greyed out.](figures/trace-11.svg)

*Figure 1. The search for 11. Grey cells can no longer hold the key; the outlined cell is the probe.*

<StruxReplay input="verify/strux/bs-old-11.json" label="Watch the search for 11 in Strux" />

The search for 13 makes the same first three probes and then one more: index 5 holds 11 and index 6 holds 12, both smaller than 13. After the fourth probe `lo` is 7 and `hi` is 6, the range is empty, and the function returns -1, a value that can never be a valid index. Notice where `lo` stopped: at index 7, exactly where 13 would have to be inserted to keep the array sorted. This fact returns in the section on [lower and upper bounds](#lower-upper).

This chapter counts **probes**, the number of times the loop looks at an element. Each probe of `binary_search` makes one or two key comparisons, `==` and then `<`, so a probe that misses costs two. Strux counts both tests, which is why its counter shows 5 comparisons for the 3 probes of the search for 11.

## Why it is correct: the loop invariant {#invariant}

A **loop invariant** is a statement that holds before a loop starts and still holds after every iteration. [Loops in C](/loops-in-c) introduced the idea, and binary search is the classic algorithm whose correctness depends on it.

> [!DEFINITION] Invariant of binary search
> If the key occurs in the array, then it occurs in $a[lo..hi]$, the elements from index lo to index hi. When lo > hi this range is empty.

The proof that `binary_search` is correct has three parts.

1. **Initialisation.** Before the first iteration lo = 0 and hi = n − 1, so $a[lo..hi]$ is the whole array and the invariant holds.
2. **Maintenance.** Suppose the invariant holds at the start of an iteration and $a[mid] \ne key$. If $a[mid] < key$, then every $a[i]$ with $i \le mid$ satisfies $a[i] \le a[mid] < key$, because the array is sorted. So the key is not at any index up to mid, and if it is present it is in $a[mid+1..hi]$. Setting lo = mid + 1 keeps the invariant. The case $a[mid] > key$ is the mirror image and sets hi = mid − 1.
3. **Termination.** Since lo ≤ mid ≤ hi, both updates shrink the range by at least one element, so the loop ends. It ends either by returning mid with $a[mid] = key$, which is correct, or with lo > hi. In that case $a[lo..hi]$ is empty, the invariant says the key is nowhere in the array, and returning -1 is correct.

Every line of the code carries part of this proof, and the classic bugs each break one part.

- Writing `while (lo < hi)` stops while one element, $a[lo]$, is still unexamined. A one-element array holding 5, searched for 5, then returns -1. Termination needs the loop to run until the range is empty.
- Writing `lo = mid` or `hi = mid` keeps mid inside the range. When lo = hi, mid equals both, the range never shrinks, and a search for a missing key loops forever. Maintenance may exclude mid only because $a[mid]$ has just been compared.
- A midpoint outside $[lo, hi]$ breaks maintenance. The next section shows how the obvious formula produces one.

The habit to take from this section is to write down, for every variant, what is known about the elements left of lo and right of hi, and to check that each update keeps it true.

> [!DEEPER] Going deeper
> Jon Bentley, citing Knuth, notes in *Programming Pearls* that the first binary search was published in 1946, while the first one without bugs appeared only in 1962. In his own courses, most professional programmers who were given a couple of hours to write binary search handed in a program with a bug. The difficulty lies in the boundaries, and writing the invariant down before the code is the most reliable way to get them right.

<Quiz id="q1" />

## The midpoint and integer overflow {#midpoint}

Any index between lo and hi would keep the invariant. The middle is chosen because it makes the larger of the two leftover parts as small as possible. The textbook formula for it is $(lo + hi)/2$, and in C with `int` indices it has a flaw: the sum $lo + hi$ can exceed `INT_MAX`, which is 2,147,483,647 when `int` has 32 bits.

Take lo = 1,600,000,000 and hi = 1,800,000,000, both valid indices of an array of two billion bytes. Their sum is 3,400,000,000. [Signed overflow](/type-promotion-in-c) is undefined behaviour in C, so from that moment the program has no defined meaning at all. On a typical machine the addition wraps around to $3{,}400{,}000{,}000 - 2^{32} = -894{,}967{,}296$, and mid becomes −447,483,648, an index far outside the array. The fix computes the distance first:

$$
\text{mid} = lo + \left\lfloor \frac{hi - lo}{2} \right\rfloor .
$$

Since $0 \le lo \le hi$, the difference $hi - lo$ lies between 0 and hi, so it fits in an `int`, and the result lies between lo and hi. For non-negative lo and hi both formulas give the same index whenever the sum does not overflow; with lo = 5 and hi = 6 both give 5. The sum can overflow only when $lo + hi > 2^{31} - 1$, which needs more than $2^{30}$ elements, about 1.07 billion. That is why the bug went unnoticed for decades in textbooks and libraries: test arrays were never that large.

> [!DEEPER] Going deeper
> Joshua Bloch reported in 2006 that `java.util.Arrays.binarySearch` computed `(low + high) / 2` and failed on arrays of more than about a billion elements; the fixed version uses the unsigned shift `(low + high) >>> 1`. In C the same trick reads `(int)(((unsigned)lo + (unsigned)hi) / 2)`: unsigned arithmetic is defined to wrap, and the sum of two values up to `INT_MAX` always fits in an `unsigned int`. Another formula sometimes proposed, `lo / 2 + hi / 2`, avoids the overflow but rounds badly: with lo = hi = 1 it gives 0, which lies outside the range. Java's `Arrays.binarySearch` also shows a convention worth knowing: when the key is missing it returns −(insertion point) − 1, a negative number from which the caller can recover the place where the key belongs ([collections in Java](/collections-in-java)).

<Quiz id="q2" />

## The worst case: counting the probes {#probe-bound}

Each probe that misses leaves at most half of the elements. If the range holds m elements, the probe at mid leaves $mid - lo = \lfloor (m-1)/2 \rfloor$ elements on the left and $hi - mid = \lfloor m/2 \rfloor$ on the right. The worst case always keeps the larger part, the right one, so the sizes of the range are

$$
n,\ \lfloor n/2 \rfloor,\ \lfloor n/4 \rfloor,\ \dots,\ 1,\ 0 ,
$$

with one probe for every size above 0. For n = 10 the sizes are 10, 5, 2, 1, so the worst case is 4 probes, which is exactly what the search for 13 used.

Halving and rounding down is a right shift in binary: 10 is 1010 in binary, 5 is 101, 2 is 10 and 1 is 1. The number of non-zero sizes is therefore the number of binary digits of n, which is $\lfloor \log_2 n \rfloor + 1$.

> [!THEOREM] Probe bound
> On a sorted array of $n \ge 1$ elements, binary search makes at most $\lfloor \log_2 n \rfloor + 1$ probes. A key larger than every element needs exactly that many.

| n | worst-case probes |
|---|---|
| 10 | 4 |
| 1,000 | 10 |
| 1,000,000 | 20 |
| $2^{31} - 1$ | 31 |

The worst case is $\Theta(\log n)$, and the best case, a key found by the first probe, is $\Theta(1)$. Doubling n adds a single probe. The floor matters for exact counts: $\log_2 n + 1$ without it would promise 4.32 probes for n = 10, and $\log_2 n$ alone would promise 3 for n = 8, where a missing key larger than every element takes 4 (the sizes are 8, 4, 2, 1). Successful searches can need the full count too: 19, the last of the ten values, is found by the fourth probe.

Figure 2 draws every possible run on ten elements at once. The root is the first probe, index 4; its left child is the probe made when the key is smaller, its right child the probe made when it is larger, and so on. A successful search ends at a node, and an unsuccessful one falls off below a node. The tree has 4 levels, so no search makes more than 4 probes, and a search for a missing key ends after 3 or 4.

![The probes binary search can make on ten sorted values, drawn as a tree of indices. The root is index 4. Its children are 1 and 7. The third level holds 0, 2, 5 and 8, and the fourth level holds 3 under 2, 6 under 5 and 9 under 8. Each node sits above its cell of the array 1 3 4 7 9 11 12 14 17 19. The tree has four levels.](figures/decision-tree-10.svg)

*Figure 2. Every binary search on ten values. A search follows one path from the root, one probe per level.*

> [!DEEPER] Going deeper
> The tree also shows that no search by comparisons can beat binary search in the worst case. To find a key that may sit at any of n positions, a method must be able to probe every position, so its tree of possible probes has at least n nodes. A binary tree with k levels has at most $2^k - 1$ nodes, so $2^k - 1 \ge n$ and $k \ge \lceil \log_2 (n+1) \rceil$, which equals $\lfloor \log_2 n \rfloor + 1$ for every $n \ge 1$. The same counting gives the average: if the key is equally likely to be any of the ten values in Figure 2, a successful search makes $(1 \cdot 1 + 2 \cdot 2 + 3 \cdot 4 + 4 \cdot 3)/10 = 2.9$ probes on average, and for large n the average is about $\log_2 n - 1$. The [sorting lower bound](/sorting-lower-bound-and-linear-sorts#decision-tree) uses the same kind of tree.

<Quiz id="q3" />

## Iterative or recursive {#recursive}

Binary search is naturally recursive: probe the middle, then search one half in the same way. Each call receives the bounds of its range.

```c id="bs-rec"
int bs_rec(const int a[], int lo, int hi, int key)
{
    if (lo > hi)
        return -1;
    int mid = lo + (hi - lo) / 2;
    if (a[mid] == key)
        return mid;
    if (a[mid] < key)
        return bs_rec(a, mid + 1, hi, key);
    return bs_rec(a, lo, mid - 1, key);
}
```

<details><summary>Full program</summary>

```c title="recursive.c"
#include <stdio.h>

int bs_rec(const int a[], int lo, int hi, int key)
{
    if (lo > hi)
        return -1;
    int mid = lo + (hi - lo) / 2;
    if (a[mid] == key)
        return mid;
    if (a[mid] < key)
        return bs_rec(a, mid + 1, hi, key);
    return bs_rec(a, lo, mid - 1, key);
}

int main(void)
{
    int a[] = {1, 3, 4, 7, 9, 11, 12, 14, 17, 19};
    printf("returns %d\n", bs_rec(a, 0, 9, 11));
    printf("returns %d\n", bs_rec(a, 0, 9, 13));
    return 0;
}
```

```text output-of="recursive.c"
returns 5
returns -1
```

</details>

Both versions make the same probes, so both take $\Theta(\log n)$ time in the worst case. They differ in space, as [measuring algorithms](/performance-of-algorithms#stack-space) found for this very search. The loop uses a fixed number of variables, $\Theta(1)$ auxiliary space. The [recursive version](/recursion-in-c) keeps one stack frame for every call that has not yet returned, and the calls nest: the search for 13 goes 5 calls deep, one per probe plus the final call that finds the empty range. In general the depth is at most $\lfloor \log_2 n \rfloor + 2$, so the auxiliary space is $\Theta(\log n)$. For a billion elements that is at most 31 frames, which is harmless, but the loop is simpler and is what libraries use.

Each recursive call here is the last thing its caller does, a **tail call**, so an optimising compiler may turn the recursion into a loop that runs in constant space. The C standard does not require this, and an unoptimised build keeps every frame.

## First and last occurrence {#first-last}

When the key occurs several times, `binary_search` returns whichever copy a probe happens to hit. In the eleven values

2 4 7 7 7 7 7 9 12 15 20

a search for 7 probes index 5 first, finds a 7 and stops, although the first 7 is at index 2. Many questions need a particular copy: the first, the last, or the number of copies. The function `first_of` changes one thing: on a match it records the index in `ans` and keeps searching to the left, because an earlier copy can only be there.

```c id="first-of"
/* a is sorted; return the index of the FIRST key, or -1 */
int first_of(int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    int ans = -1;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key) {
            ans = mid;
            hi = mid - 1;
        } else if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return ans;
}
```

<StruxReplay input="verify/strux/bs-first-7.json" label="Watch first_of find the first 7 in Strux" />

The invariant now has three parts: every element left of lo is smaller than the key, every element right of hi is at least the key, and `ans` is either -1 or hi + 1, an index holding the key. So the first copy, if there is one, lies in $a[lo..hi]$ or at `ans`, and when the range is empty the answer is `ans`. On the example the probes are at indices 5, 2, 0 and 1. The first two find copies of 7 and move `ans` to 5 and then to 2; the last two find 2 and 4, which are smaller, and move lo right until the range is empty. The function returns 2. Unlike `binary_search` it never stops early, so it always runs until the range is empty, and it still makes at most $\lfloor \log_2 n \rfloor + 1$ probes, 4 for these eleven values.

`last_of` is the mirror image: on a match it records mid and sets `lo = mid + 1`. On the example it returns 6, and the number of copies is $6 - 2 + 1 = 5$. Two searches give the count in $\Theta(\log n)$ time, while scanning outwards from one copy costs time proportional to the number of copies, $\Theta(n)$ when every element is the key. When the key is missing, both functions return -1 and the count is 0. This pair is the whole job of [finding the first and last place of a value](/binary-search-problems-3#lc34).

<details><summary>Full program</summary>

```c title="first_last.c"
#include <stdio.h>

/* a is sorted; return the index of the FIRST key, or -1 */
int first_of(int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    int ans = -1;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key) {
            ans = mid;
            hi = mid - 1;
        } else if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return ans;
}

/* a is sorted; return the index of the LAST key, or -1 */
int last_of(int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    int ans = -1;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key) {
            ans = mid;
            lo = mid + 1;
        } else if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return ans;
}

int main(void)
{
    int a[] = {2, 4, 7, 7, 7, 7, 7, 9, 12, 15, 20};
    int keys[] = {7, 8};
    for (int k = 0; k < 2; k++) {
        int f = first_of(a, 11, keys[k]);
        int l = last_of(a, 11, keys[k]);
        int count = f < 0 ? 0 : l - f + 1;
        printf("key %d: first %d, last %d, count %d\n", keys[k], f, l, count);
    }
    return 0;
}
```

```text output-of="first_last.c"
key 7: first 2, last 6, count 5
key 8: first -1, last -1, count 0
```

</details>

<Quiz id="q4" />

## Lower bound, upper bound and the insertion point {#lower-upper}

`first_of` answers a yes-or-no question about the key. A more general question has a useful answer even when the key is missing: where does the key belong? For a sorted array of n elements and a key x, define

- the **lower bound**, the first index i with $a[i] \ge x$, or n if there is none, and
- the **upper bound**, the first index i with $a[i] > x$, or n if there is none.

The copies of x occupy exactly the indices from the lower bound to the upper bound minus one, so their number is upper minus lower. The lower bound is also the **insertion point**: inserting x there keeps the array sorted, in front of any equal copies. [Finding where a value belongs](/binary-search-problems-1#lc35) asks for exactly this index. Figure 3 shows both bounds for x = 7 as the first true entry of a row of tests.

![The sorted array 2 4 7 7 7 7 7 9 12 15 20 with indices 0 to 10. The test a[i] at least 7 reads F, F and then T for every later index; the first T, at index 2, is the lower bound. The test a[i] greater than 7 reads F for indices 0 to 6 and T from index 7; the first T is the upper bound, 7. The copies of 7 are at indices 2 to 6, and their count is 7 minus 2, which is 5.](figures/bounds-7.svg)

*Figure 3. Each bound is the first index where a test turns true. The count of copies is their difference.*

Both functions work on a half-open range: the elements still to be examined are $a[lo..hi-1]$, and hi itself is never probed. The answer is one of the indices from lo to hi inclusive, which is why hi starts at n: n itself is a possible answer.

```c id="bounds"
/* first index i with a[i] >= key, or n if there is none */
int lower_bound(const int a[], int n, int key)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int upper_bound(const int a[], int n, int key)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] <= key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
```

The invariant of `lower_bound` is that every element left of lo is smaller than x and every element from hi onwards is at least x. If $a[mid] < x$, then mid and everything before it are smaller than x, so lo = mid + 1. Otherwise $a[mid] \ge x$, and hi = mid keeps mid as a candidate. When lo and hi meet, the two parts touch and lo is the answer. `upper_bound` differs only in its test. On the eleven values above, the full program below finds lower bound 2 and upper bound 7 for the key 7, a count of 5; for the missing key 8 both bounds are 7, the position of the 9, which is where 8 would be inserted.

Here `hi = mid` is correct, unlike in `binary_search`, because the loop runs only while lo < hi and mid rounds down, so mid < hi and the range still shrinks. Pairing a rounded-down midpoint with the update `lo = mid` gives the classic infinite loop: with lo = 4 and hi = 5 the midpoint is 4 again and again. A search that moves lo to mid must round the midpoint up, as the [square root example](#on-the-answer) does.

These functions make one key comparison per probe, against up to two in `binary_search`, and they still make at most $\lfloor \log_2 n \rfloor + 1$ probes. The C++ library functions `std::lower_bound` and `std::upper_bound` and Python's `bisect_left` and `bisect_right` compute the same two indices. The C library's [`bsearch`](/function-pointers-are-easy) returns a pointer to some matching element, and when several elements match, which one it returns is unspecified.

<details><summary>Full program</summary>

```c title="bounds.c"
#include <stdio.h>

/* first index i with a[i] >= key, or n if there is none */
int lower_bound(const int a[], int n, int key)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int upper_bound(const int a[], int n, int key)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] <= key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {2, 4, 7, 7, 7, 7, 7, 9, 12, 15, 20};
    int keys[] = {7, 8, 1, 25};
    for (int k = 0; k < 4; k++) {
        int lb = lower_bound(a, 11, keys[k]);
        int ub = upper_bound(a, 11, keys[k]);
        printf("key %d: lower %d, upper %d, count %d\n", keys[k], lb, ub, ub - lb);
    }
    return 0;
}
```

```text output-of="bounds.c"
key 7: lower 2, upper 7, count 5
key 8: lower 7, upper 7, count 0
key 1: lower 0, upper 0, count 0
key 25: lower 11, upper 11, count 0
```

</details>

<Quiz id="q5" />

> [!STRUX] Practice in Strux
> - [Binary search: last occurrence](strux:topic/binary-last) mirrors `first_of`; try the preset "Copies at the end" and predict the answer before playing.
> - [Binary search: first occurrence](strux:topic/binary-first) has a preset "All the same"; count the probes and compare them with the bound of this chapter.
> - [Binary search](strux:topic/binary-search) runs `binary_search`; the preset "Not there" ends with lo at the insertion point.

## Binary search on the answer {#on-the-answer}

Lower bound looks for the first index where the test $a[i] \ge x$ becomes true. The array is only a way of evaluating that test. Any **monotone predicate** on integers, a yes-or-no test that is false up to some point and true from then on (or the reverse), can be searched the same way, even when no array exists. This pattern is called binary search on the answer.

**Integer square root.** The floor of $\sqrt{x}$ is the largest r with $r^2 \le x$. The test $r^2 \le x$ is true for $r = 0, 1, \dots, \lfloor \sqrt{x} \rfloor$ and false for every larger r, so the answer is the last value for which the test is true.

```c id="isqrt"
/* largest r with r * r <= x, for x >= 0 */
int isqrt(int x)
{
    int lo = 0, hi = x / 2 + 1;
    while (lo < hi) {
        int mid = lo + (hi - lo + 1) / 2;    /* rounds up */
        if ((long long)mid * mid <= x)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}
```

The invariant is $lo^2 \le x < (hi + 1)^2$, and it holds at the start because $\lfloor \sqrt{x} \rfloor \le \lfloor x/2 \rfloor + 1$ for every $x \ge 0$. Two details matter. A true test moves lo up to mid, so mid must round up, or lo = 4 and hi = 5 would probe 4 forever. And the square is computed in `long long`, because for an `int` r above 46,340 the product r * r exceeds `INT_MAX`. For x = 8 the function returns 2, and for x = 2,147,483,647 it returns 46,340.

**The first bad build.** Builds 1 to n of a program were released in order, and from some build on every build is bad. The test "build v is bad" is monotone, so a lower-bound search over 1 to n finds the first bad build with at most $\lceil \log_2 n \rceil$ calls to the test.

**The smallest speed that works.** The same pattern finds the smallest value that makes a plan feasible, as long as a larger value never makes it worse. Koko has piles of bananas and h hours. Each hour she picks one pile and eats up to k bananas from it, finishing a smaller pile without moving on. At speed k a pile of p bananas takes $\lceil p/k \rceil$ hours, so the total is

$$
H(k) = \sum_{\text{piles } p} \left\lceil \frac{p}{k} \right\rceil ,
$$

and H never grows when k grows. The answer is the first k with $H(k) \le h$, found by a lower-bound search over $1 \le k \le \max p$. The search costs $O(n \log M)$ for n piles and largest pile M, since each probe evaluates H in $\Theta(n)$ time.

**Problem.** The piles are 3, 6, 7 and 11, and Koko has 8 hours. Find the smallest speed with the search.

> [!SOLUTION] Show solution
>
> 1. The answer lies between 1 and the largest pile, 11, so lo = 1 and hi = 11.
> 2. mid = 6: $H(6) = 1 + 1 + 2 + 2 = 6 \le 8$, feasible, so hi = 6.
> 3. mid = 3: $H(3) = 1 + 2 + 3 + 4 = 10 > 8$, too slow, so lo = 4.
> 4. mid = 5: $H(5) = 1 + 2 + 2 + 3 = 8 \le 8$, so hi = 5.
> 5. mid = 4: $H(4) = 1 + 2 + 2 + 3 = 8 \le 8$, so hi = 4.
> 6. Now lo = hi = 4. The smallest speed is 4, and speed 3 fails because it needs 10 hours.

The full program also checks two more cases: the piles 30, 11, 23, 4 and 20 need speed 30 in 5 hours and speed 23 in 6 hours. The smallest ship capacity that delivers packages within a number of days is [solved by the same search](/binary-search-problems-9#lc1011).

<details><summary>Full program</summary>

```c title="answer.c"
#include <stdio.h>

/* largest r with r * r <= x, for x >= 0 */
int isqrt(int x)
{
    int lo = 0, hi = x / 2 + 1;
    while (lo < hi) {
        int mid = lo + (hi - lo + 1) / 2;    /* rounds up */
        if ((long long)mid * mid <= x)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

/* hours to eat every pile at k bananas per hour */
long long hours(const int p[], int n, int k)
{
    long long h = 0;
    for (int i = 0; i < n; i++)
        h += p[i] / k + (p[i] % k != 0);
    return h;
}

/* smallest k in 1..maxp with hours(k) <= h (needs h >= n) */
int min_speed(const int p[], int n, int h, int maxp)
{
    int lo = 1, hi = maxp;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (hours(p, n, mid) <= h)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int xs[] = {0, 1, 8, 9, 2147483647};
    for (int i = 0; i < 5; i++)
        printf("isqrt(%d) = %d\n", xs[i], isqrt(xs[i]));
    int p[] = {3, 6, 7, 11};
    int q[] = {30, 11, 23, 4, 20};
    printf("speed for 3 6 7 11 in 8 hours: %d\n", min_speed(p, 4, 8, 11));
    printf("speed for 30 11 23 4 20 in 5 hours: %d\n", min_speed(q, 5, 5, 30));
    printf("speed for 30 11 23 4 20 in 6 hours: %d\n", min_speed(q, 5, 6, 30));
    return 0;
}
```

```text output-of="answer.c"
isqrt(0) = 0
isqrt(1) = 1
isqrt(8) = 2
isqrt(9) = 3
isqrt(2147483647) = 46340
speed for 3 6 7 11 in 8 hours: 4
speed for 30 11 23 4 20 in 5 hours: 30
speed for 30 11 23 4 20 in 6 hours: 23
```

</details>

<Quiz id="q6" />

## Searching a rotated sorted array {#rotated}

A rotated sorted array is a sorted array cut in two with the pieces swapped. Rotating 6 14 21 33 40 52 63 77 88 95 gives

40 52 63 77 88 95 6 14 21 33

which is no longer sorted, so plain binary search can fail on it. It does consist of two sorted runs, though, and that is enough for a logarithmic search. The values are assumed distinct.

The key observation: for any lo ≤ mid ≤ hi, at least one of $a[lo..mid]$ and $a[mid..hi]$ is in order, because the single drop, from 95 to 6, can lie in only one of them. The test $a[lo] \le a[mid]$ tells which: if it holds, the left part contains no drop. The search then checks whether the key lies within the values of the sorted part and keeps that part or the other one.

![Bars for the rotated array 40 52 63 77 88 95 6 14 21 33 at indices 0 to 9. The bars rise from 40 to 95 over indices 0 to 5, drop to 6 and rise again through 14, 21 and 33. The bar at index 4, value 88, is highlighted as the first midpoint. Because a[0] = 40 is at most 88, the part from index 0 to 4 contains no drop and is in order.](figures/rotated.svg)

*Figure 4. A rotated array is two sorted runs. At any midpoint, at least one side contains no drop.*

```c id="search-rotated"
int search_rotated(int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        if (a[lo] <= a[mid]) {
            /* a[lo..mid] is in order */
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {
            /* a[mid..hi] is in order */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return -1;
}
```

<StruxReplay input="verify/strux/bs-rotated-14.json" label="Watch the rotated search for 14 in Strux" />

A search for 14 starts with lo = 0 and hi = 9 and probes index 4, which holds 88. Since $a[0] = 40 \le 88$, the left part is in order, and 14 does not lie between 40 and 88, so the key can only be on the right: lo = 5. The second probe, at index $5 + \lfloor (9-5)/2 \rfloor = 7$, finds 14. The invariant is the one of `binary_search`, the key if present lies in $a[lo..hi]$, and each probe still halves the range, so the search takes $\Theta(\log n)$ time.

With repeated values the test breaks down. In 2 2 2 3 2 and in 2 3 2 2 2 the first, middle and last elements are all 2, yet the 3 lies on different sides, so no comparison with those three elements can decide which half to drop. The variant with duplicates can then only shrink the range by one element, and its worst case is $\Theta(n)$.

<details><summary>Full program</summary>

```c title="rotated.c"
#include <stdio.h>

int search_rotated(int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        if (a[lo] <= a[mid]) {
            /* a[lo..mid] is in order */
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {
            /* a[mid..hi] is in order */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return -1;
}

/* index of the smallest element of a rotated array of distinct values */
int find_min(const int a[], int n)
{
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] > a[hi])
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {40, 52, 63, 77, 88, 95, 6, 14, 21, 33};
    printf("search 14: %d\n", search_rotated(a, 10, 14));
    printf("search 52: %d\n", search_rotated(a, 10, 52));
    printf("search 50: %d\n", search_rotated(a, 10, 50));
    printf("minimum at index %d\n", find_min(a, 10));
    return 0;
}
```

```text output-of="rotated.c"
search 14: 7
search 52: 1
search 50: -1
minimum at index 6
```

</details>

**Problem.** Find the index of the smallest element of a rotated sorted array of distinct values in $O(\log n)$ time, and trace your method on the array above.

> [!SOLUTION] Show solution
>
> 1. Compare $a[mid]$ with $a[hi]$. If $a[mid] > a[hi]$, the drop lies between mid and hi, so the minimum is in $a[mid+1..hi]$: set lo = mid + 1.
> 2. Otherwise $a[mid..hi]$ is in order and $a[mid]$ is the smallest element in it, so the minimum is in $a[lo..mid]$: set hi = mid, keeping mid as a candidate.
> 3. The invariant is that the minimum lies in $a[lo..hi]$. The loop runs while lo < hi and mid rounds down, so the range shrinks every time, and when lo = hi that index is the minimum.
> 4. Trace: lo = 0, hi = 9, mid = 4, and $88 > 33$ gives lo = 5. Then mid = 7, and $14 \le 33$ gives hi = 7. Then mid = 6, and $6 \le 14$ gives hi = 6. Then mid = 5, and $95 > 6$ gives lo = 6.
> 5. Now lo = hi = 6: the minimum, 6, is at index 6. That index is also the number of positions by which the sorted array was rotated to the right.

<Quiz id="q7" />

## Exponential search {#exponential}

Binary search needs n to set hi. Sometimes the length is unknown or effectively unlimited: a sorted sequence that can only be asked for the element at position i, or a huge sorted file in which the key is probably near the front. **Exponential search**, also called doubling or galloping search, first finds a range that must hold the key by testing positions 1, 2, 4, 8 and so on until it meets an element at least as large as the key, and then runs binary search inside the last gap.

```c id="exp-search"
/* a is sorted; find a range that holds key by doubling */
int exponential_search(int a[], int n, int key)
{
    int bound = 1, hi;
    while (bound < n && a[bound] < key)
        bound = bound * 2;
    hi = bound < n ? bound : n - 1;
    return binary_range(a, bound / 2, hi, key);
}
```

`binary_range` is `binary_search` on $a[lo..hi]$ only; the full program shows it. With the twelve values

3 6 9 14 19 25 31 38 44 52 60 67

and the key 31, the doubling tests $a[1] = 6$, $a[2] = 9$ and $a[4] = 19$, all smaller than 31, and then $a[8] = 44$, which is not. So the key, if present, lies between indices 4 and 8, and the binary search over $a[4..8]$ finds it at index 6 with its first probe.

<StruxReplay input="verify/strux/exp-31.json" label="Watch the doubling and the search in Strux" />

If the key belongs at index $i \ge 1$, the doubling stops at the first power of two that is at least i, after about $\log_2 i$ tests, and the final range holds at most $i + 1$ elements, so the binary search adds about $\log_2 i$ probes more. The cost is $\Theta(\log i)$, which depends on where the key is and not on n. For a key at index 100 of a billion sorted values, exponential search makes 8 doubling tests and at most 7 probes, 15 in all, while plain binary search may need 30. With `int` indices, `bound * 2` itself overflows once bound passes $2^{30}$, so a version for arrays that large stops doubling at n, for example with `bound = bound > n / 2 ? n : bound * 2`.

<details><summary>Full program</summary>

```c title="exponential.c"
#include <stdio.h>

/* binary search on a[lo..hi] only */
int binary_range(int a[], int lo, int hi, int key)
{
    int mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

/* a is sorted; find a range that holds key by doubling */
int exponential_search(int a[], int n, int key)
{
    int bound = 1, hi;
    while (bound < n && a[bound] < key)
        bound = bound * 2;
    hi = bound < n ? bound : n - 1;
    return binary_range(a, bound / 2, hi, key);
}

int main(void)
{
    int a[] = {3, 6, 9, 14, 19, 25, 31, 38, 44, 52, 60, 67};
    int keys[] = {31, 3, 67, 40};
    for (int k = 0; k < 4; k++)
        printf("search %d: %d\n", keys[k], exponential_search(a, 12, keys[k]));
    return 0;
}
```

```text output-of="exponential.c"
search 31: 6
search 3: 0
search 67: 11
search 40: -1
```

</details>

<Quiz id="q8" />

> [!STRUX] Practice in Strux
> - [Exponential search against binary search](strux:compare/exponential-search,binary-search) runs both on the same data; type the twelve values above with the key 6 and compare the probes.
> - [Search a rotated sorted array](strux:topic/binary-rotated) has presets with the key before the drop, after it and missing; predict which half each probe keeps.
> - [Searching](strux:course/searching) is a guided course through every search of this chapter and the previous one.

## Interview questions {#interview}

The classic binary search questions use the patterns of this chapter, and one more that works on an array that is not sorted, solved below.

Two questions come up in almost every interview. "Why lo + (hi − lo)/2?" is answered by the [overflow](#midpoint) of the sum. "What invariant does your loop keep?" is answered by stating what is known about the elements left of lo and right of hi, as in [the proof](#invariant).

**Problem.** In an array with $a[i] \ne a[i+1]$ for every i, imagine $a[-1] = a[n] = -\infty$. Find an index whose element is larger than both neighbours, a peak, in $O(\log n)$ time. Trace the method on 1 2 1 3 5 6 4.

> [!SOLUTION] Show solution
>
> 1. If $a[mid] < a[mid+1]$, the values rise at mid. Walking right from mid + 1, the values must fall no later than between hi and hi + 1, because $a[hi] > a[hi+1]$ (step 3), and the last element before the first fall is a peak. So a peak exists in $a[mid+1..hi]$: set lo = mid + 1.
> 2. Otherwise $a[mid] > a[mid+1]$. Walking left from mid, the values must fall no later than between lo and lo − 1, because $a[lo-1] < a[lo]$, so a peak exists in $a[lo..mid]$: set hi = mid.
> 3. The invariant is $a[lo-1] < a[lo]$ and $a[hi] > a[hi+1]$, with $a[-1] = a[n] = -\infty$, so $a[lo..hi]$ contains a peak. It holds at the start, and each update keeps it: lo = mid + 1 is set only when $a[mid] < a[mid+1]$, and hi = mid only when $a[mid] > a[mid+1]$. The loop runs while lo < hi, and when lo = hi that index is a peak.
> 4. Trace: lo = 0, hi = 6, mid = 3, and $3 < 5$ gives lo = 4. Then mid = 5, and $6 > 4$ gives hi = 5. Then mid = 4, and $5 < 6$ gives lo = 5. Now lo = hi = 5, and $a[5] = 6$ is a peak.
> 5. Index 1, holding 2, is another peak, and either answer is accepted. The array is not sorted; binary search only needs a test that tells which half certainly contains an answer.

## Practice {#practice}

> [!NOTE] Practice
> - [Find a value in a sorted array](/binary-search-problems-1#lc704); [Where does this value belong](/binary-search-problems-1#lc35); [The first broken build](/binary-search-problems-1#lc278)
> - [Guess the hidden number](/binary-search-problems-2#lc374); [Whole-number square root](/binary-search-problems-2#lc69); [The k-th missing number](/binary-search-problems-2#lc1539)
> - [First and last place of a value in a sorted array](/binary-search-problems-3#lc34); [Find a value in a rotated sorted list](/binary-search-problems-3#lc33)
> - [Smallest value in a rotated sorted list](/binary-search-problems-4#lc153); [Find a value in a rotated list that has repeats](/binary-search-problems-4#lc81)
> - Harder: [Find any peak](/binary-search-problems-5#lc162); [Slowest speed that finishes in time](/binary-search-problems-8#lc875); [Smallest daily capacity that ships everything in time](/binary-search-problems-9#lc1011), and all [9 Round 2 chapters](/binary-search-problems-5) of this pattern.

Binary search needs sorted data, and the [next chapter](/introduction-to-sorting) starts the study of how to produce it. A sorted array is fast to search but slow to change, because inserting a value shifts every element after it. [Binary search trees](/binary-search-trees) keep their keys in order under insertions and deletions and search them by the same halving, as long as the tree stays balanced.
