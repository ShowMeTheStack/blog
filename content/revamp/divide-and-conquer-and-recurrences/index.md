---
title: "Divide and Conquer: Recurrences and the Master Theorem"
slug: "divide-and-conquer-and-recurrences"
date: "2026-12-14"
updated: "2026-12-14"
description: "Divide and conquer splits a problem into smaller copies of itself and combines their answers, and its running time is a recurrence. This chapter shows how to write the recurrence from the code, how to solve it by substitution, by a recursion tree and by the master theorem, and how the method counts inversions, finds the maximum subarray, multiplies large numbers and selects the median in linear time."
tags: [data-structures, algorithms, divide-and-conquer, recurrences, master-theorem, recursion, c, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 12
teaches: [divide-and-conquer, recurrence-relations, substitution-method, recursion-tree-method, master-theorem, counting-inversions, maximum-subarray-divide-and-conquer, karatsuba-multiplication, median-of-medians, closest-pair-of-points]
mentions: [merge-sort, merge-sort-recurrence, binary-search, quick-sort, lomuto-partition, three-way-partition-duplicates, worst-case-sorted-input, quickselect, fast-exponentiation, base-case, inversions, kadane-maximum-subarray, big-o, big-theta, logarithm-bases, recursion-stack-space, segment-tree, strux-workbench]
prerequisites: [performance-of-algorithms, merge-sort, quick-sort]
merged_from: []
---

Merge sort, binary search and quicksort follow one plan. Each splits its input into smaller instances of the same problem, solves them by calling itself, and builds its answer from their answers. The plan is called divide and conquer. It explains why these algorithms are fast, and it gives fast algorithms for problems that have nothing to do with sorting: counting the inversions of an array, finding the subarray with the largest sum, multiplying large numbers and finding a median without sorting.

The running time of such an algorithm is naturally written as a recurrence, an equation that gives the cost for an input of size $n$ in terms of the cost for smaller inputs. This chapter shows how to read the recurrence off the code and three ways to solve it: guessing and proving by induction, adding up a recursion tree, and applying the master theorem.

**Prerequisites:** [O, Omega and Theta](/performance-of-algorithms#notation), [merge sort](/merge-sort) and [quick sort](/quick-sort). [Recursion in C](/recursion-in-c) explains how recursive calls work.

## Divide, conquer, combine {#pattern}

A divide-and-conquer algorithm works in three steps.

1. **Divide** the problem into smaller subproblems of the same kind.
2. **Conquer** each subproblem by solving it recursively. A subproblem that is small enough is solved directly; this is the base case.
3. **Combine** the solutions of the subproblems into a solution of the whole problem.

Merge sort is the model. It divides an array into two halves by computing the middle index, conquers by sorting each half recursively, and combines by merging the two sorted halves. Dividing costs a few arithmetic operations, and all the real work happens in the combine step.

The other algorithms put their work elsewhere. Binary search divides a sorted range at its middle, compares the middle value with the key and conquers only one half, so it has nothing to combine. Quicksort does all its work in the divide step: partitioning puts the pivot in its final place with smaller values on its left and larger values on its right, so once both sides are sorted the whole array is sorted and combining costs nothing. [Fast exponentiation](/recursion-in-c#fast-power) computes $x^n$ from the single subproblem $x^{\lfloor n/2 \rfloor}$ and combines with one or two multiplications.

Two things decide how fast such an algorithm is: how many subproblems it creates and how large they are, and how much work it does outside its recursive calls. A recurrence records exactly these two things.

## Writing a recurrence from code {#writing}

Let $T(n)$ be the running time on an input of size $n$, or the number of times some basic operation runs, such as key comparisons. To write the recurrence, read the recursive function and add the cost of its recursive calls to the cost of everything else it does. Most recurrences in this chapter have the form

$$
T(n) = a\,T(n/b) + f(n),
$$

where $a$ is the number of recursive calls, $n/b$ is the size of each subproblem, and $f(n)$ is the cost of dividing and combining. The base case says that $T(n)$ is a constant for all $n$ below some fixed size.

- **[Binary search](/binary-search#probe-bound)** makes one probe and then searches one half: $T(n) = T(n/2) + 1$.
- **Merge sort** sorts two halves and merges $n$ values: $T(n) = 2T(n/2) + n$.
- **Quicksort**, counting key comparisons, compares the other $n - 1$ values with the pivot and then sorts the two sides. If the pivot always lands in the middle, $T(n) = 2T(n/2) + n - 1$, which is the best case. If it always lands at one end, as Lomuto's last-element pivot does on [sorted or reversed input](/quick-sort#worst-case), one side is empty and $T(n) = T(n - 1) + n - 1$, the worst case.
- **Fast exponentiation**, counting calls, makes one call on half the exponent: $T(n) = T(n/2) + 1$.
- **The largest element by halving**, the [exercise in Recursion in C](/recursion-in-c#exercise-halving), makes two calls on halves and compares their answers once: $T(n) = 2T(n/2) + 1$.

The same algorithm can have different recurrences on different inputs, as quicksort shows. Its worst case is also not of the form $aT(n/b) + f(n)$, because the subproblem shrinks by one element instead of by a constant factor.

Sizes are whole numbers, so an odd range splits into $\lceil n/2 \rceil$ and $\lfloor n/2 \rfloor$ values, and the exact recurrence of merge sort is $T(n) = T(\lceil n/2 \rceil) + T(\lfloor n/2 \rfloor) + n$. Dropping the floors and ceilings, and taking $n$ to be a power of $b$, does not change the $\Theta$ class of any recurrence in this chapter, so the analysis does that from here on. [Merge sort](/merge-sort#levels) shows for one case how the exact count for any $n$ follows.

<Quiz id="q1" />

## The substitution method {#substitution}

The substitution method has two steps: guess the form of the solution, then prove it by induction. Its result is a complete proof, and it is the standard way to confirm a guess that came from a recursion tree.

Take merge sort's recurrence with a floor and a base case of cost 1:

$$
\begin{aligned}
T(1) &= 1,\\
T(n) &= 2\,T(\lfloor n/2 \rfloor) + n \quad (n \ge 2).
\end{aligned}
$$

The guess is $T(n) \le c\,n \log_2 n$ for some constant $c$ and all $n \ge 2$. For the inductive step, let $n \ge 4$ and assume the bound for every $m$ with $2 \le m < n$. Since $\lfloor n/2 \rfloor \ge 2$, the assumption covers $m = \lfloor n/2 \rfloor$, and

$$
\begin{aligned}
T(n) &\le 2c \lfloor n/2 \rfloor \log_2 \lfloor n/2 \rfloor + n\\
&\le c\,n \log_2 (n/2) + n\\
&= c\,n \log_2 n - c\,n + n\\
&\le c\,n \log_2 n \quad \text{if } c \ge 1.
\end{aligned}
$$

The base cases need care. The bound cannot hold at $n = 1$, because $c \cdot 1 \cdot \log_2 1 = 0$ is less than $T(1) = 1$. That is allowed, since a big-O bound only has to hold from some $n_0$ on. The inductive step needs $\lfloor n/2 \rfloor \ge 2$, which holds for $n \ge 4$, so $n = 2$ and $n = 3$ are the base cases. From the recurrence, $T(2) = 4$ and $T(3) = 5$, and the bound needs $4 \le 2c$ and $5 \le 3c \log_2 3 \approx 4.75\,c$. The constant $c = 2$ meets all three conditions, so $T(n) \le 2n \log_2 n$ for every $n \ge 2$, and $T(n) = O(n \log n)$.

**A wrong proof.** Here is a classic mistake. Suppose someone tries to prove $T(n) = O(n)$ for the same recurrence with the guess $T(n) \le cn$:

$$
T(n) \le 2c \lfloor n/2 \rfloor + n \le cn + n = O(n).
$$

Each step is true, but the conclusion does not follow. The induction has to prove the same inequality $T(n) \le cn$ with the same constant, and $cn + n$ is larger than $cn$ for every $n \ge 1$. Writing $O(n)$ at the end hides that the constant grows from $c$ to $c + 1$ at every level of the recursion.

**Strengthening the guess.** Sometimes a correct guess fails to carry the induction. Take $T(1) = 1$ and $T(n) = 2T(n/2) + 1$ for $n$ a power of 2, the calls of the largest element by halving. The guess $T(n) \le cn$ gives

$$
T(n) \le 2c\,(n/2) + 1 = cn + 1,
$$

which misses by 1. The fix is to prove something stronger, $T(n) \le cn - 1$:

$$
T(n) \le 2\,(c\,n/2 - 1) + 1 = cn - 1.
$$

The base case $T(1) = 1 \le c - 1$ holds for $c \ge 2$, so $T(n) \le 2n - 1$. This bound is exact: the halving maximum makes $2n - 1$ calls, 1999 for 1000 values. Subtracting a lower-order term makes the claim stronger but the induction easier, because the inductive assumption is stronger too.

<Quiz id="q2" />

## The recursion-tree method {#recursion-tree}

A recursion tree draws every call as a node and labels it with the work the call does outside its own recursive calls. The children of a node are the calls it makes. The total cost is the sum of all labels, and it is easiest to add them level by level.

For $T(n) = aT(n/b) + f(n)$, the root costs $f(n)$ and has $a$ children of size $n/b$. Level $j$ holds $a^j$ calls of size $n/b^j$, which together cost $a^j f(n/b^j)$. The sizes reach 1 at level $\log_b n$, which holds $a^{\log_b n} = n^{\log_b a}$ leaves. Figure 1 shows this shape.

![A recursion tree for T(n) = a T(n/b) + f(n), drawn for a = 2. Level 0 has one node f(n). Level 1 has a nodes f(n/b). Level 2 has a^2 nodes f(n/b^2). The bottom level, at depth log_b n, has n^(log_b a) leaves of constant cost. Beside each level is its sum: f(n), a f(n/b), a^2 f(n/b^2), and Theta(n^(log_b a)) for the leaves.](figures/recursion-tree.svg)

*Figure 1. The recursion tree of a T(n/b) + f(n): add each level, then add the levels.*

For [merge sort](/merge-sort#recurrence) on 8 values, the root merges 8 values, the two calls of size 4 merge 4 each, and the four calls of size 2 merge 2 each. Every level of merging places 8 values, the calls of size 1 do no merging, and the three levels place 24 values. In general there are $\log_2 n$ levels of $n$ each, so merge sort places $n \log_2 n$ values. Strux draws this tree for the eight values 38 27 43 3 9 82 10 55 in its Calls tab: 15 calls, of which 7 merge. It counts 48 copies, two for each of the 24 placements (into the buffer and back), and 16 comparisons.

<StruxReplay input="verify/strux/dc-merge-8.json" label="Watch the balanced recursion tree in Strux" />

**Three shapes.** The level sums can shrink, stay equal or grow, and this decides the answer. Figure 2 shows the three cases for $n = 16$ with $T(1) = 1$.

- $T(n) = 2T(n/2) + n^2$. The level sums are 256, 128, 64 and 32, and the 16 leaves add 16. Each level costs half the one above, and a geometric series that shrinks is dominated by its first term: the total is less than $2n^2$, so $T(n) = \Theta(n^2)$. The root dominates.
- $T(n) = 2T(n/2) + n$. Every level costs 16, and with the leaves the total is 80. Equal levels multiply: $T(n) = n \log_2 n + n = \Theta(n \log n)$.
- $T(n) = 4T(n/2) + n$. The level sums are 16, 32, 64 and 128, and the 256 leaves add 256. A geometric series that grows is dominated by its last term, here the $4^{\log_2 n} = n^2$ leaves, so $T(n) = \Theta(n^2)$. The leaves dominate.

![Three columns of horizontal bars, one bar per level of the recursion tree for n = 16. Left, 2T(n/2) + n squared: bars of 256, 128, 64, 32 and 16, total 496. Middle, 2T(n/2) + n: five bars of 16, total 80. Right, 4T(n/2) + n: bars of 16, 32, 64, 128 and 256, total 496.](figures/three-shapes.svg)

*Figure 2. Level sums for n = 16: shrinking (the root dominates), equal (multiply by the number of levels), growing (the leaves dominate).*

The first and third recurrences both total 496 for $n = 16$, and both are $\Theta(n^2)$, but the work sits at opposite ends of the tree. In the first, the top-level combine step costs as much as everything below it; in the third, the leaves do most of the work.

**Uneven splits.** For $T(n) = T(n/3) + T(2n/3) + n$, the calls on one level work on disjoint pieces of the input, so every complete level costs $n$. The leftmost path reaches size 1 after $\log_3 n$ levels and the rightmost after $\log_{3/2} n$, so the total lies between about $n \log_3 n$ and $n \log_{3/2} n$, and $T(n) = \Theta(n \log n)$. The same argument shows that a quicksort whose pivot always puts one tenth of the values on one side and nine tenths on the other still runs in $\Theta(n \log n)$ time: an uneven split changes only the base of the logarithm.

**A path.** For quicksort's worst case, $T(n) = T(n - 1) + n - 1$, each call has one child, so the tree is a path and the level sums are $n - 1, n - 2, \ldots, 1$:

$$
T(n) = \sum_{i=1}^{n-1} i = \frac{n(n-1)}{2}.
$$

For eight values in reverse order with Lomuto's last-element pivot, that is $7 + 6 + \dots + 1 = 28$ comparisons in 7 partitions, each of which removes one value.

<StruxReplay input="verify/strux/dc-quick-reverse.json" label="Watch the recursion tree become a path in Strux" />

<Quiz id="q3" />

> [!STRUX] Practice in Strux
> - [Recursion everywhere](strux:course/recursion) is a guided course through recursive algorithms; at each call tree, predict its depth and the number of calls before playing.
> - [Merge sort against quick sort](strux:compare/merge-sort,quick-sort) runs both on the same numbers; type in 1 2 3 4 5 6 7 8 and compare the two Calls tabs.
> - [Binary search](strux:topic/binary-search) has presets for a key that is present and one that is missing; count the probes and compare them with $\lfloor \log_2 n \rfloor + 1$.

## The master theorem {#master}

Doing the recursion-tree sum once for the general recurrence gives a rule that solves most divide-and-conquer recurrences at a glance. The simplest version covers a work term that is a power of $n$.

> [!THEOREM] Master theorem, polynomial form
> Let $T(n) = a\,T(n/b) + \Theta(n^d)$ with constants $a \ge 1$, $b > 1$ and $d \ge 0$. Then
>
> $$
> T(n) =
> \begin{cases}
> \Theta(n^d) & \text{if } a < b^d,\\
> \Theta(n^d \log n) & \text{if } a = b^d,\\
> \Theta(n^{\log_b a}) & \text{if } a > b^d.
> \end{cases}
> $$

> [!PROOF]
> Level $j$ of the recursion tree holds $a^j$ calls of size $n/b^j$, so its cost is
>
> $$
> a^j \cdot c\left(\frac{n}{b^j}\right)^{d} = c\,n^d \left(\frac{a}{b^d}\right)^{j}.
> $$
>
> The level sums form a geometric series with ratio $r = a/b^d$ over the levels $j = 0, \ldots, \log_b n$. If $r < 1$, the sum is at most $c\,n^d/(1 - r)$, a constant times the first term. If $r = 1$, every one of the $\log_b n + 1$ levels costs $c\,n^d$. If $r > 1$, the sum is a constant times the last term, $c\,n^d r^{\log_b n} = c\,n^{\log_b a}$, because $(b^d)^{\log_b n} = n^d$.

The three cases are the three shapes of Figure 2: the ratio $a/b^d$ says whether the level sums shrink, stay equal or grow. The quantity $n^{\log_b a}$ is the number of leaves, and comparing the work at the root with it decides who wins.

| Recurrence | $a$ vs $b^d$ | Solution |
|---|---|---|
| $T(n/2) + 1$ (binary search) | $1 = 2^0$ | $\Theta(\log n)$ |
| $2T(n/2) + n$ (merge sort) | $2 = 2^1$ | $\Theta(n \log n)$ |
| $2T(n/2) + 1$ (halving max) | $2 > 2^0$ | $\Theta(n)$ |
| $3T(n/2) + n$ (Karatsuba) | $3 > 2^1$ | $\Theta(n^{\log_2 3})$ |
| $2T(n/2) + n^2$ | $2 < 2^2$ | $\Theta(n^2)$ |
| $T(n/2) + n$ | $1 < 2^1$ | $\Theta(n)$ |

The general form compares $f(n)$ with $n^{\log_b a}$ directly, for any work term.

> [!THEOREM] Master theorem, general form
> Let $T(n) = a\,T(n/b) + f(n)$ with constants $a \ge 1$ and $b > 1$.
> 1. If $f(n) = O(n^{\log_b a - \varepsilon})$ for some $\varepsilon > 0$, then $T(n) = \Theta(n^{\log_b a})$.
> 2. If $f(n) = \Theta(n^{\log_b a} \log^k n)$ for some $k \ge 0$, then $T(n) = \Theta(n^{\log_b a} \log^{k+1} n)$.
> 3. If $f(n) = \Omega(n^{\log_b a + \varepsilon})$ for some $\varepsilon > 0$, and $a f(n/b) \le c f(n)$ for some $c < 1$ and all large $n$, then $T(n) = \Theta(f(n))$.

Cases 1 and 3 need $f(n)$ to be smaller or larger than $n^{\log_b a}$ by a factor of at least $n^\varepsilon$, a polynomial factor. The extra condition in case 3, called the regularity condition, says that the work shrinks from one level to the next; every polynomial $f(n)$ meets it.

**When the theorem does not apply.** The master theorem is a shortcut for one family of recurrences, and interviewers like to ask about the ones outside it.

- $T(n) = 2T(n/2) + n \log n$. The work $n \log n$ is larger than $n^{\log_2 2} = n$, but only by a factor of $\log n$, which grows more slowly than $n^\varepsilon$ for every $\varepsilon > 0$. Case 3 does not apply, and the polynomial form does not apply because $n \log n$ is not a power of $n$. The general form's case 2 with $k = 1$ gives $\Theta(n \log^2 n)$, and so does the recursion tree: level $j$ costs $n \log_2(n/2^j) = n(\log_2 n - j)$, and adding these over the levels gives about $\tfrac{1}{2}\,n \log_2^2 n$.
- $T(n) = T(n - 1) + n$. The subproblem is smaller by one, so there is no $b$. Its tree is a path and $T(n) = \Theta(n^2)$.
- $T(n) = T(n/3) + T(2n/3) + n$. The subproblems have different sizes. The recursion tree handles it, as above.
- $T(n) = 2^n\,T(n/2) + n$ and $T(n) = \tfrac{1}{2}\,T(n/2) + n$. The number of subproblems must be a constant of at least 1.

<Quiz id="q4" />

> [!DEEPER] Going deeper
> - **Akra-Bazzi.** Recurrences with several sizes, $T(n) = \sum_i a_i T(b_i n) + f(n)$, are solved by the Akra-Bazzi method: find $p$ with $\sum_i a_i b_i^{\,p} = 1$; then $T(n) = \Theta\big(n^p (1 + \int_1^n f(u)/u^{p+1}\,du)\big)$. For $T(n/3) + T(2n/3) + n$, $p = 1$ and the integral gives $\log n$. It also shows that floors and ceilings do not matter.
> - **Other gaps.** $T(n) = 2T(n/2) + n/\log n$ falls between cases 1 and 2. Its level sums are $n/(\log_2 n - j)$, a harmonic series, so $T(n) = \Theta(n \log \log n)$.
> - **Changing variables.** $T(n) = 2T(\sqrt{n}) + \log n$ is not in the master form, but with $n = 2^m$ and $S(m) = T(2^m)$ it becomes $S(m) = 2S(m/2) + m$, so $T(n) = \Theta(\log n \log \log n)$.

## Counting inversions {#inversions}

An [inversion](/introduction-to-sorting#inversions) of an array is a pair of positions $i < j$ with $a[i] > a[j]$. The number of inversions measures how far an array is from sorted; it is exactly the number of slides [insertion sort](/insertion-sort#n-plus-inversions) makes. It also compares two rankings: list the items in the first person's order, write down the second person's rank of each, and every inversion is a pair of items the two people order differently. Checking all $n(n-1)/2$ pairs takes $\Theta(n^2)$ time.

Divide and conquer splits the array into halves and sorts out the inversions by where their two positions lie: both in the left half, both in the right half, or one in each, a crossing inversion. The recursive calls count the first two kinds. For the crossing ones, the order inside each half does not matter, only which values are in which half. So each call can also sort its half and return it sorted, and the merge can count the crossing inversions at no extra cost in time. When the merge takes $a[j]$ from the right run while $a[i..mid]$ are still waiting in the left run, $a[j]$ is smaller than all $mid - i + 1$ of them, and each forms a crossing inversion with it. Taking a value from the left run adds nothing.

Take the eight values 38 27 43 3 9 82 10 55. The left half 38 27 43 3 has 4 inversions and the right half 9 82 10 55 has 2. Figure 3 shows the final merge of the sorted halves.

![Two sorted runs side by side: left 3 27 38 43, right 9 10 55 82, merged below into 3 9 10 27 38 43 55 82. The merge takes 3 from the left. It then takes 9 from the right while 27, 38 and 43 wait in the left run, which adds 3, and 10 from the right, which adds 3 more. The remaining values add 0. The merge finds 6 crossing inversions.](figures/inversion-merge.svg)

*Figure 3. Each value taken from the right run jumps over every value still waiting in the left run.*

The merge finds 6 crossing inversions, so the array has $4 + 2 + 6 = 12$ inversions. The program uses the merge sort of [the merge sort chapter](/merge-sort#top-down) with one shared buffer and adds the counter.

```c id="inversions-key"
// merges a[lo..mid] and a[mid+1..hi]; returns the inversions across the halves
long long merge_count(int a[], int tmp[], int lo, int mid, int hi) {
    long long inv = 0;
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        if (a[i] <= a[j]) {
            tmp[k++] = a[i++];
        } else {                     // a[j] is smaller than all of a[i..mid]
            inv += mid - i + 1;
            tmp[k++] = a[j++];
        }
    }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi)  tmp[k++] = a[j++];
    for (k = lo; k <= hi; k++) a[k] = tmp[k];
    return inv;
}

// sorts a[lo..hi] and returns its number of inversions
long long sort_count(int a[], int tmp[], int lo, int hi) {
    if (lo >= hi) return 0;
    int mid = lo + (hi - lo) / 2;
    long long left = sort_count(a, tmp, lo, mid);
    long long right = sort_count(a, tmp, mid + 1, hi);
    return left + right + merge_count(a, tmp, lo, mid, hi);
}
```

<details><summary>Full program</summary>

```c title="inversions.c"
#include <stdio.h>
#include <stdlib.h>

// merges a[lo..mid] and a[mid+1..hi]; returns the inversions across the halves
long long merge_count(int a[], int tmp[], int lo, int mid, int hi) {
    long long inv = 0;
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) {
        if (a[i] <= a[j]) {
            tmp[k++] = a[i++];
        } else {                     // a[j] is smaller than all of a[i..mid]
            inv += mid - i + 1;
            tmp[k++] = a[j++];
        }
    }
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi)  tmp[k++] = a[j++];
    for (k = lo; k <= hi; k++) a[k] = tmp[k];
    return inv;
}

// sorts a[lo..hi] and returns its number of inversions
long long sort_count(int a[], int tmp[], int lo, int hi) {
    if (lo >= hi) return 0;
    int mid = lo + (hi - lo) / 2;
    long long left = sort_count(a, tmp, lo, mid);
    long long right = sort_count(a, tmp, mid + 1, hi);
    return left + right + merge_count(a, tmp, lo, mid, hi);
}

// pairs i < j with a[i] > a[j], checked one by one
long long brute(const int a[], int n) {
    long long inv = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (a[i] > a[j]) inv++;
    return inv;
}

// counts the inversions of a[0..n-1], which ends up sorted; -1 if malloc fails
long long inversions(int a[], int n) {
    int *tmp = malloc(n * sizeof *tmp);
    if (tmp == NULL) return -1;
    long long inv = sort_count(a, tmp, 0, n - 1);
    free(tmp);
    return inv;
}

int main(void) {
    int a[] = {38, 27, 43, 3, 9, 82, 10, 55};
    long long slow = brute(a, 8);
    printf("8 values: %lld inversions (one by one: %lld)\n", inversions(a, 8), slow);

    int n = 100000;
    int *big = malloc(n * sizeof *big);
    if (big == NULL) return 1;
    for (int i = 0; i < n; i++) big[i] = n - i;   // n, n-1, ..., 1
    printf("%d reversed values: %lld inversions\n", n, inversions(big, n));
    free(big);
    return 0;
}
```

</details>

```text output-of="inversions.c"
8 values: 12 inversions (one by one: 12)
100000 reversed values: 4999950000 inversions
```

The comparison `a[i] <= a[j]` matters twice. It keeps the merge stable, and it takes a value from the left run on a tie, so two equal values never count as an inversion, which matches the definition. With `<`, every pair of equal values in different halves would be counted.

The recurrence is merge sort's, $T(n) = 2T(n/2) + n$, so counting takes $\Theta(n \log n)$ time. The second line of output shows why the count is a `long long`: a reversed array of $n$ values has all $n(n-1)/2$ pairs inverted, which for 100000 values is 4999950000, more than twice the largest `int` on common machines, 2147483647.

<Quiz id="q5" />

## Maximum subarray {#max-subarray}

The maximum subarray problem asks for the largest sum of a non-empty run of consecutive values. In −2 1 −3 4 −1 2 1 −5 4 it is 6, the sum of 4 −1 2 1. Trying every start and extending the sum to every end takes $\Theta(n^2)$ time.

Split the range $a[lo..hi]$ at $mid$. The best subarray lies entirely in the left half, entirely in the right half, or crosses the middle, which means it contains both $a[mid]$ and $a[mid+1]$. The recursive calls find the first two. A crossing subarray is a piece ending at $a[mid]$ followed by a piece starting at $a[mid+1]$, and the two pieces can be chosen separately: scan left from $mid$ keeping the best running sum, scan right from $mid + 1$ the same way, and add the two bests. This takes linear time.

For the example, $lo = 0$, $hi = 8$ and $mid = 4$, so the halves are −2 1 −3 4 −1 and 2 1 −5 4. Going left from $a[4]$, the running sums are −1, 3, 0, 1 and −1, so the best piece ending at the middle is 4 −1 with sum 3. Going right from $a[5]$, the sums are 2, 3, −2 and 2, so the best piece is 2 1 with sum 3. The best crossing sum is $3 + 3 = 6$. The best in the left half is 4 and the best in the right half is also 4, so the answer is 6.

```c title="maxsub.c"
#include <stdio.h>

int max3(int x, int y, int z) {
    int m = x > y ? x : y;
    return m > z ? m : z;
}

// best sum of a subarray of a[lo..hi] that contains a[mid] and a[mid+1]
int crossing(const int a[], int lo, int mid, int hi) {
    int sum = 0, left = a[mid], right = a[mid + 1];
    for (int i = mid; i >= lo; i--) { sum += a[i]; if (sum > left) left = sum; }
    sum = 0;
    for (int j = mid + 1; j <= hi; j++) { sum += a[j]; if (sum > right) right = sum; }
    return left + right;
}

int max_sub(const int a[], int lo, int hi) {
    if (lo == hi) return a[lo];          // one value: the only subarray
    int mid = lo + (hi - lo) / 2;
    return max3(max_sub(a, lo, mid), max_sub(a, mid + 1, hi), crossing(a, lo, mid, hi));
}

int main(void) {
    int a[] = {-2, 1, -3, 4, -1, 2, 1, -5, 4};
    int b[] = {-3, -1, -2};
    printf("best sum: %d\n", max_sub(a, 0, 8));
    printf("all negative: %d\n", max_sub(b, 0, 2));
    return 0;
}
```

```text output-of="maxsub.c"
best sum: 6
all negative: -1
```

When every value is negative, the best subarray is the single largest value, here −1. The running bests start at `a[mid]` and `a[mid + 1]` for this reason: a version that starts them at 0 allows an empty piece and returns 0, a common bug in interviews.

The recurrence is again $T(n) = 2T(n/2) + n$, so this algorithm takes $\Theta(n \log n)$ time. A single left-to-right scan, Kadane's algorithm, solves the problem in $\Theta(n)$ time and is taught with [prefix sums](/prefix-sums-and-subarray-problems#kadane). The divide-and-conquer version still matters, because it is the idea behind answering maximum-subarray queries on any range in a [segment tree](/segment-trees-and-fenwick-trees#segment-tree).

> [!DEEPER] Going deeper
> The divide-and-conquer solution can also be made linear. Let each call return four numbers for its range: the total $t$, the best prefix sum $p$, the best suffix sum $s$ and the best subarray sum $m$. For a range made of a left part with values $t_L, p_L, s_L, m_L$ and a right part with $t_R, p_R, s_R, m_R$,
>
> $$
> \begin{aligned}
> t &= t_L + t_R,\\
> p &= \max(p_L,\ t_L + p_R),\\
> s &= \max(s_R,\ t_R + s_L),\\
> m &= \max(m_L,\ m_R,\ s_L + p_R).
> \end{aligned}
> $$
>
> The combine step is now constant time, so $T(n) = 2T(n/2) + 1 = \Theta(n)$. A segment tree stores exactly these four numbers in each node.

## Karatsuba multiplication {#karatsuba}

The school method multiplies two $n$-digit numbers with $n^2$ single-digit products. Divide and conquer splits each number into a high and a low half of $m = n/2$ digits, $x = a \cdot 10^m + b$ and $y = c \cdot 10^m + d$, so that

$$
xy = ac \cdot 10^{2m} + (ad + bc) \cdot 10^m + bd.
$$

This needs four products of half size plus additions and shifts that take linear time, so $T(n) = 4T(n/2) + n$, which is $\Theta(n^2)$ by the master theorem, no better than the school method. In 1962 Karatsuba and Ofman published the observation that three products are enough. Since $(a + b)(c + d) = ac + ad + bc + bd$,

$$
ad + bc = (a + b)(c + d) - ac - bd.
$$

Now $T(n) = 3T(n/2) + n$, and the master theorem gives $\Theta(n^{\log_2 3})$, about $n^{1.585}$.

For $1234 \times 5678$, the halves are $a = 12$, $b = 34$, $c = 56$ and $d = 78$. The three products are $ac = 672$, $bd = 2652$ and $(a + b)(c + d) = 46 \times 134 = 6164$, so $ad + bc = 6164 - 672 - 2652 = 2840$, and

$$
\begin{aligned}
xy &= 6720000 + 284000 + 2652\\
&= 7006652.
\end{aligned}
$$

The program below multiplies recursively until one factor has a single digit and counts those base-case multiplications.

```c title="karatsuba.c"
#include <stdio.h>

long mults;  // multiplications done directly by the base case

long long karatsuba(long long x, long long y) {
    if (x < 10 || y < 10) { mults++; return x * y; }
    int m = 0;                          // half the digits of the larger number
    for (long long t = x > y ? x : y; t > 0; t /= 10) m++;
    m /= 2;
    long long p = 1;                    // p = 10^m
    for (int i = 0; i < m; i++) p *= 10;
    long long a = x / p, b = x % p, c = y / p, d = y % p;
    long long ac = karatsuba(a, c);
    long long bd = karatsuba(b, d);
    long long ad_bc = karatsuba(a + b, c + d) - ac - bd;
    return ac * p * p + ad_bc * p + bd;
}

int main(void) {
    long long xs[] = {1234, 12345678}, ys[] = {5678, 87654321};
    for (int i = 0; i < 2; i++) {
        mults = 0;
        long long r = karatsuba(xs[i], ys[i]);
        printf("%lld x %lld = %lld (%s), %ld multiplications\n",
               xs[i], ys[i], r, r == xs[i] * ys[i] ? "correct" : "WRONG", mults);
    }
    return 0;
}
```

```text output-of="karatsuba.c"
1234 x 5678 = 7006652 (correct), 11 multiplications
12345678 x 87654321 = 1082152022374638 (correct), 33 multiplications
```

The school method needs 16 single-digit products for four digits and 64 for eight. Karatsuba needs 11 and 33. With exact halving the counts would be $3^2 = 9$ and $3^3 = 27$, but a sum of two halves such as $56 + 78 = 134$ can have one more digit than the halves, which adds a few calls. The saving grows with the size: for 1024 digits the recursion reaches $3^{10} = 59049$ small products instead of $1024^2 = 1048576$. Real implementations work on machine words instead of decimal digits and switch to the school method below a cutoff of some tens of words, where its simplicity wins.

> [!DEEPER] Going deeper
> Strassen applied the same idea to matrices in 1969. Multiplying two $n \times n$ matrices block by block uses 8 products of $n/2 \times n/2$ blocks; Strassen found a way with 7, at the cost of more additions. So $T(n) = 7T(n/2) + n^2$, which is $\Theta(n^{\log_2 7})$, about $n^{2.807}$, below the $n^3$ of the usual method. For very large numbers, the Toom-Cook methods split into more than two parts, and methods based on the fast Fourier transform multiply in close to $n \log n$ time.

## Selection in worst-case linear time {#median-of-medians}

Selection asks for the $k$-th smallest of $n$ values, for example the median. [Quickselect](/quick-sort#quickselect) partitions around a pivot and recurses into the one side that holds position $k$. With a random pivot it takes expected linear time, but a pivot at an end on every call gives $T(n) = T(n - 1) + n$, which is $\Theta(n^2)$. Finding the median of a sorted array this way with Lomuto's last-element pivot takes about $3n^2/8$ comparisons. The median-of-medians algorithm of Blum, Floyd, Pratt, Rivest and Tarjan (1973) chooses a pivot that is guaranteed to be near the middle.

1. Split the values into groups of 5 (the last group may be smaller) and find each group's median by sorting the group, which takes constant time per group.
2. Find the median $x$ of the $\lceil n/5 \rceil$ group medians by calling the algorithm recursively.
3. Partition into values less than $x$, equal to $x$ and greater than $x$. If position $k$ falls in the middle block, return $x$; otherwise recurse into the side that holds position $k$.

The pivot is good because of the grid in Figure 4. Arrange the groups as columns, each sorted, and order the columns by their medians. At least half of the columns have a median at most $x$, and in each of these, the median and the two smaller values of its group are at most $x$. So about $3n/10$ values are at most $x$, and by the same argument about $3n/10$ are at least $x$. Either side of the partition therefore holds at most about $7n/10$ values. With repeated values, a two-way partition can send every copy of $x$ to one side, so the $7n/10$ bound needs the values equal to $x$ kept apart in a block of their own.

![A grid of 25 values in five columns of five. Each column is sorted with its smallest value at the top, and the columns are ordered by their medians in the middle row: 27, 31, 33, 48 and 55. The median of medians is 33. The upper-left block of nine values, from the first three columns and the top three rows, is at most 33. The lower-right block of nine values, from the last three columns and the bottom three rows, is at least 33.](figures/median-of-medians.svg)

*Figure 4. Twenty-five values in groups of five: the shaded blocks are guaranteed to lie on each side of the median of medians.*

The values in Figure 4 are 38 27 43 3 9, 82 10 55 61 14, 70 5 33 91 26, 48 2 77 19 64 and 50 7 86 31 22. The group medians are 27, 55, 33, 48 and 31, and their median is 33. The groups with medians 27, 31 and 33 each hold three values that are at most 33, so at least 8 values besides 33 are smaller, and in the same way at least 8 are larger. Here 33 happens to be the true median, with 12 values on each side.

The key part of the program is below. Three short helpers are in the full program: `median5` sorts a group of at most five values by insertion and returns the index of its median, `swap` exchanges two entries, and `partition3` is the [three-way partition](/quick-sort#three-way) that quicksort uses for repeated keys. Around the value at a given index, it gathers the smaller values, then the equal ones, then the larger ones, and reports the first and last index of the equal block in `lt` and `gt`. Because `select_kth` puts into `a[k]` the value that sorting would put there, the call on the medians leaves the median of medians at `a[m]`, ready to be the pivot.

```c id="select-key"
// puts into a[k] the value that sorting a[lo..hi] would put there (lo <= k <= hi)
int select_kth(int a[], int lo, int hi, int k) {
    if (hi - lo < 5) { median5(a, lo, hi); return a[k]; }
    int g = 0;                                   // groups of 5: medians to the front
    for (int s = lo; s <= hi; s += 5) {
        int e = s + 4 <= hi ? s + 4 : hi;
        swap(a, lo + g, median5(a, s, e));
        g++;
    }
    int m = lo + (g - 1) / 2;
    select_kth(a, lo, lo + g - 1, m);            // the median of the medians
    int lt, gt;
    partition3(a, lo, hi, m, &lt, &gt);
    if (k < lt) return select_kth(a, lo, lt - 1, k);
    if (k > gt) return select_kth(a, gt + 1, hi, k);
    return a[k];
}
```

<details><summary>Full program</summary>

```c title="select.c"
#include <stdio.h>
#include <stdlib.h>

long comps;  // comparisons of two array values

void swap(int a[], int i, int j) { int t = a[i]; a[i] = a[j]; a[j] = t; }

// sorts a[lo..hi] (at most 5 values) by insertion; returns the median's index
int median5(int a[], int lo, int hi) {
    for (int i = lo + 1; i <= hi; i++)
        for (int j = i; j > lo && (comps++, a[j - 1] > a[j]); j--)
            swap(a, j - 1, j);
    return lo + (hi - lo) / 2;
}

// three-way partition of a[lo..hi] around the value at index p:
// a[lo..*lt-1] < x, a[*lt..*gt] == x, a[*gt+1..hi] > x
void partition3(int a[], int lo, int hi, int p, int *lt, int *gt) {
    int x = a[p], i = lo;
    *lt = lo; *gt = hi;
    while (i <= *gt) {
        if (comps++, a[i] < x) swap(a, (*lt)++, i++);
        else if (comps++, a[i] > x) swap(a, i, (*gt)--);
        else i++;
    }
}

// puts into a[k] the value that sorting a[lo..hi] would put there (lo <= k <= hi)
int select_kth(int a[], int lo, int hi, int k) {
    if (hi - lo < 5) { median5(a, lo, hi); return a[k]; }
    int g = 0;                                   // groups of 5: medians to the front
    for (int s = lo; s <= hi; s += 5) {
        int e = s + 4 <= hi ? s + 4 : hi;
        swap(a, lo + g, median5(a, s, e));
        g++;
    }
    int m = lo + (g - 1) / 2;
    select_kth(a, lo, lo + g - 1, m);            // the median of the medians
    int lt, gt;
    partition3(a, lo, hi, m, &lt, &gt);
    if (k < lt) return select_kth(a, lo, lt - 1, k);
    if (k > gt) return select_kth(a, gt + 1, hi, k);
    return a[k];
}

int cmp(const void *x, const void *y) {
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

// finds the median of size values, sorted or all equal, and prints the comparisons
int median_count(int size, int same) {
    int *a = malloc(size * sizeof *a);
    if (a == NULL) return 0;
    for (int i = 0; i < size; i++) a[i] = same ? 7 : i;
    comps = 0;
    int med = select_kth(a, 0, size - 1, size / 2);
    printf("n = %7d %s: median %6d, %8ld comparisons, %.1f per value\n",
           size, same ? "all 7s" : "sorted", med, comps, (double)comps / size);
    free(a);
    return 1;
}

int main(void) {
    int v[] = {38, 27, 43, 3, 9, 82, 10, 55, 61, 14, 70, 5, 33,
               91, 26, 48, 2, 77, 19, 64, 50, 7, 86, 31, 22};
    int n = 25, ok = 1, w[25], s[25];
    for (int i = 0; i < n; i++) s[i] = v[i];
    qsort(s, n, sizeof s[0], cmp);
    for (int k = 0; k < n; k++) {               // every rank, on a fresh copy
        for (int i = 0; i < n; i++) w[i] = v[i];
        if (select_kth(w, 0, n - 1, k) != s[k]) ok = 0;
    }
    for (int i = 0; i < n; i++) w[i] = v[i];
    printf("median of the 25 values: %d; all 25 ranks %s\n",
           select_kth(w, 0, n - 1, n / 2), ok ? "agree with sorting" : "DISAGREE");

    for (int size = 1000; size <= 1000000; size *= 10)
        if (!median_count(size, 0)) return 1;
    if (!median_count(1000000, 1)) return 1;
    return 0;
}
```

</details>

```text output-of="select.c"
median of the 25 values: 33; all 25 ranks agree with sorting
n =    1000 sorted: median    500,     7792 comparisons, 7.8 per value
n =   10000 sorted: median   5000,    84304 comparisons, 8.4 per value
n =  100000 sorted: median  50000,   876589 comparisons, 8.8 per value
n = 1000000 sorted: median 500000,  8906250 comparisons, 8.9 per value
n = 1000000 all 7s: median      7,  3499993 comparisons, 3.5 per value
```

On sorted input, the worst case for quickselect with a last-element pivot, the median of a million values takes about 9 comparisons per value, and the count per value levels off as $n$ grows, as a linear bound predicts. A million equal values take 3.5 comparisons per value, because the first partition puts all of them in the middle block.

The running time satisfies $T(n) \le T(n/5) + T(7n/10) + cn$: one call on the medians, one on the larger side, and linear work for the groups and the partition. The two subproblems have different sizes, so the master theorem does not apply, but the recursion tree does. The calls on one level work on at most $1/5 + 7/10 = 9/10$ of the values of the level above, so the level sums are at most $cn$, $\tfrac{9}{10}cn$, $\big(\tfrac{9}{10}\big)^2 cn$ and so on, and

$$
T(n) \le cn \sum_{j \ge 0} \left(\tfrac{9}{10}\right)^{j} = 10\,cn.
$$

So selection takes $\Theta(n)$ time in the worst case. What made this work is that the two fractions add up to less than 1. With groups of 3, only about $n/3$ values are sure to lie on each side of the pivot, the recurrence becomes $T(n/3) + T(2n/3) + cn$, the fractions add up to exactly 1, and every level costs $cn$, which gives $\Theta(n \log n)$. Groups of 7 work, with $1/7 + 5/7 = 6/7$.

The constant is large, and quickselect with a random pivot is faster in practice. Library selection routines usually run quickselect and switch to a method with a guaranteed bound only when the recursion goes too deep, the way [introsort](/quick-sort#in-practice) guards quicksort.

<Quiz id="q6" />

## The closest pair of points {#closest-pair}

Given $n$ points in the plane, the closest pair problem asks for the two points at the smallest distance. Checking every pair takes $\Theta(n^2)$ time, and divide and conquer brings it down to $\Theta(n \log n)$.

> [!DEEPER] Going deeper
> Sort the points by $x$ once. Split them by a vertical line into a left and a right half, and find the smallest distance $\delta$ within each half recursively. A closer pair must have one point on each side, both within $\delta$ of the line. Take the points of that strip in order of $y$. Each needs to be compared only with the next 7 strip points in that order, because a $\delta \times 2\delta$ rectangle on the line holds at most 4 points of each half, the points of one half being at least $\delta$ apart. The combine step is therefore linear once the strip is ordered by $y$.
>
> If each call sorts its strip by $y$, the work is $\Theta(n \log n)$ per call and $T(n) = 2T(n/2) + n \log n = \Theta(n \log^2 n)$, the recurrence outside the master theorem's basic cases. If each call instead returns its points sorted by $y$ and the combine step merges the two lists as merge sort does, the work is linear and $T(n) = 2T(n/2) + n = \Theta(n \log n)$. The same trick, returning sorted output so the parent can merge instead of sort, is what made counting inversions fast.

## Interview questions {#interview}

**Problem.** A function returns the largest of $n$ values by splitting them into halves, calling itself on both and comparing the two answers. What is its running time, and how much stack does it use?

> [!SOLUTION] Show solution
> 1. Two calls on halves and one comparison give
>
>    $$
>    T(n) = 2T(n/2) + 1.
>    $$
>
> 2. Here $a = 2$, $b = 2$ and $d = 0$, so $a > b^d$, and the master theorem gives $\Theta(n^{\log_2 2}) = \Theta(n)$. The substitution proof above gives the exact count, $2n - 1$ calls.
> 3. Only one path of the tree is on the stack at a time, so the stack depth is $\lceil \log_2 n \rceil + 1$ frames, $\Theta(\log n)$.

**Problem (LeetCode 169, Majority Element).** An array of $n$ values contains a value that occurs more than $n/2$ times. Find it by divide and conquer, and give the running time.

> [!SOLUTION] Show solution
> 1. If a value is the majority of the whole array, it is the majority of at least one half: if it filled at most half of each half, it would fill at most half of the whole.
> 2. So find the majority candidate of each half recursively. If the two candidates agree, return it. Otherwise count how often each occurs in the whole range and return the more frequent one.
> 3. Counting is linear, so
>
>    $$
>    T(n) = 2T(n/2) + n = \Theta(n \log n).
>    $$
>
> 4. The Boyer-Moore voting algorithm does better: keep a candidate and a counter, add 1 for a value equal to the candidate and subtract 1 otherwise, and take the current value as the new candidate when the counter is 0. It takes $\Theta(n)$ time and $O(1)$ extra space.

**Problem (LeetCode 50, Pow(x, n)).** Compute $x^n$ for an `int` exponent $n$, which may be negative.

> [!SOLUTION] Show solution
> 1. Use [fast exponentiation](/recursion-in-c#fast-power): compute $h = x^{\lfloor n/2 \rfloor}$ once and return $h \cdot h$, times $x$ when $n$ is odd. One call on half the exponent gives $T(n) = T(n/2) + 1 = \Theta(\log n)$.
> 2. Computing $h$ with two calls gives $T(n) = 2T(n/2) + 1 = \Theta(n)$, the classic slip.
> 3. For a negative $n$, compute $1/x^{-n}$ with the exponent in a `long long`, because $-n$ overflows an `int` when $n$ is the smallest `int`.

**Problem (LeetCode 493, Reverse Pairs).** Count the pairs $i < j$ with $a[i] > 2a[j]$.

> [!SOLUTION] Show solution
> 1. Use the inversion counter's plan: the pairs inside each half are counted by the recursive calls, and the crossing pairs are counted between two sorted halves.
> 2. Before merging, walk $j$ through the right half while a pointer $i$ moves through the left half, stopping at the first $a[i]$ with $a[i] > 2a[j]$. Every left value from $i$ on forms a pair with $a[j]$, so add $mid - i + 1$. As $a[j]$ grows, $2a[j]$ grows, so $i$ only moves forward and the count is linear.
> 3. Then merge as usual. The count and the merge are separate passes because the two conditions differ.
> 4. The time is $\Theta(n \log n)$. Compute $2a[j]$ in a `long long`, since it overflows an `int` for values above about a billion.

**Problem (LeetCode 240, Search a 2D Matrix II).** In an $n \times n$ matrix whose rows and columns are sorted, decide whether a key is present. Compare a divide-and-conquer search with the best known method.

> [!SOLUTION] Show solution
> 1. Divide and conquer compares the key with the centre value. If the key is larger, the upper-left quarter, whose values are all at most the centre, can be skipped; if it is smaller, the lower-right quarter can. Three quarters remain:
>
>    $$
>    \begin{aligned}
>    T(n) &= 3T(n/2) + 1\\
>    &= \Theta(n^{\log_2 3}) \approx \Theta(n^{1.585}).
>    \end{aligned}
>    $$
>
> 2. Starting at the top-right corner does better. If the value there is larger than the key, its whole column can be dropped; if smaller, its whole row. Each comparison removes a row or a column, so at most $2n - 1$ comparisons are needed, $\Theta(n)$.
> 3. The lesson for interviews: write the recurrence before trusting a divide-and-conquer idea, because splitting does not always help.

Other classics in this chapter's territory are [Kth Largest Element](/quick-sort#quickselect) (LeetCode 215) by quickselect, and [Sort List and Merge k Sorted Lists](/merge-sort#interview) (LeetCode 148 and 23) by merge sort. A last exercise ties the methods together: solve $T(n) = 3T(n/4) + n \log n$ with the general master theorem and check the regularity condition.

> [!SOLUTION] Show solution
> 1. Here $n^{\log_4 3}$ is about $n^{0.79}$, and $f(n) = n \log n$ is larger by more than the factor $n^{0.2}$, so case 3 may apply.
> 2. Regularity: $3 f(n/4) = \tfrac{3}{4}\, n \log(n/4) \le \tfrac{3}{4}\, n \log n = \tfrac{3}{4} f(n)$, so the condition holds with $c = 3/4$.
> 3. Therefore $T(n) = \Theta(n \log n)$.

<Quiz id="q7" />

The next chapter, [array patterns](/array-problem-patterns), turns from recursion to single passes with two pointers and sliding windows, which solve many array problems in linear time without dividing at all.
