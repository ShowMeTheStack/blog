---
title: "Segment and Fenwick Trees 2: Counting Reverse Pairs"
slug: "segment-and-fenwick-trees-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counts the pairs i < j with a[i] more than twice a[j] by scanning left to right with a Fenwick tree over value ranks. Coordinate compression and a binary search handle query values that are not in the array."
tags: [data-structures, algorithms, interview-problems, segment-and-fenwick-trees, c]
series: "Data Structures and Algorithms"
series_order: 112
teaches: [lc493-reverse-pairs]
mentions: [range-query-problem, segment-tree, segment-tree-build-query-update, lazy-propagation]
prerequisites: [segment-trees-and-fenwick-trees, segment-and-fenwick-trees-problems-1]
merged_from: []
---

The previous chapter scanned an array from left to right and kept a Fenwick tree over the ranks of the values seen so far, so that "how many earlier values are at most v" became a prefix query. This chapter uses the same tool for a counting problem. Two signals point to it: the answer is a number of pairs, and each pair involves an earlier element that satisfies a condition on the current one. The tree of the [Fenwick section](/segment-trees-and-fenwick-trees#fenwick-tree) answers such counts in logarithmic time.

There is one problem, a hard one: counting pairs in which the left value is more than double the right value. It is a close relative of counting inversions, and the new difficulty is that the value we ask about is not one of the values stored in the tree.

## Left more than double the right {#lc493}

Practise it on LeetCode: 493. Reverse Pairs.

Given an array `a` of $n$ integers, count the pairs of positions $(i, j)$ with $i < j$ and $a[i] > 2 \cdot a[j]$. The inequality is strict, so a left value that is exactly double the right one does not count. We assume $n \le 50000$ and $|a[i]| \le 10^9$.

Take $a = [7, 2, 9, 3, 1, 4]$. Going through the possible right values in turn gives the following pairs.

| right value | earlier values above twice it | pairs |
|---|---|---|
| 2 (position 1) | 7, since $7 > 4$ | 1 |
| 9 (position 2) | none | 0 |
| 3 (position 3) | 7 and 9, since $7 > 6$ and $9 > 6$ | 2 |
| 1 (position 4) | 7, 9 and 3, since each is more than 2 | 3 |
| 4 (position 5) | 9, since $9 > 8$ | 1 |

The answer is $1 + 0 + 2 + 3 + 1 = 7$. The pair $(2, 1)$ is not counted, because $2 > 2$ is false. The constraints matter for the type of the answer. The count can be as large as $50000 \cdot 49999 / 2 = 1249975000$, and $2 \cdot a[j]$ can reach $2 \cdot 10^{9}$. Both are below the largest `int`, 2147483647, so plain `int` is enough.

### Brute force {#lc493-brute}

The direct method tests every pair with $i < j$. There are $n(n-1)/2$ pairs, so the running time is $\Theta(n^2)$. For $n = 50000$ that is about 1.25 billion comparisons. A C program still finishes that in a second or so, but the cost grows with the square of $n$: at a million elements it would be about $10^{12}$ comparisons, far too many. The program below is also the reference answer, because the faster method must agree with it on every input.

<details><summary>Brute force program</summary>

```c title="reverse_pairs_brute.c"
#include <stdio.h>

/* Same count, the slow way: test every pair i < j. */
int reverse_pairs_brute(const int a[], int n)
{
    int i, j, total = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (a[i] > 2 * a[j])
                total++;
    return total;
}

int main(void)
{
    int a[] = {7, 2, 9, 3, 1, 4};
    printf("pairs %d\n", reverse_pairs_brute(a, 6));
    return 0;
}
```

```text output-of="reverse_pairs_brute.c"
pairs 7
```

</details>

### The key observation {#lc493-idea}

Fix the right element $a[j]$ and ask how many earlier elements exceed $2a[j]$. Counting the elements that are larger is awkward, but counting the elements that are at most $2a[j]$ is a prefix question: it asks how many stored values lie at or below a threshold. The larger ones are then what remains,

$$
\begin{aligned}
\text{pairs ending at } j &= j - c, \\
c &= \#\{\, i < j : a[i] \le 2a[j] \,\}.
\end{aligned}
$$

Here $j$ is the number of earlier elements, because positions $0$ to $j-1$ come before position $j$. This suggests scanning $j$ from left to right while keeping the earlier elements in a structure that counts the values at or below a given threshold. A Fenwick tree does this in $O(\log n)$ per operation, provided the values can be used as indices.

They cannot be used directly, since values go up to $10^9$ and may be negative. The standard remedy is **coordinate compression**. Sort the distinct values of the array into a list $s$ with $m$ entries, and give each value its rank, the number of distinct values that are at most it. The tree has one slot per rank, and a slot holds how many earlier elements have that rank.

The threshold $2a[j]$ is usually not in the list $s$, so its rank cannot be looked up exactly. The function `rank_le(v)` answers the question for any $v$: it returns how many entries of $s$ are at most $v$, found by a binary search that moves right while `s[mid] <= v`. This is the upper-bound search from [binary search](/binary-search#lower-upper). For a value that is in $s$ it returns the exact rank, and for any other value it returns the rank of the largest smaller entry, which is the right place to cut the prefix.

The order of the two steps for each $j$ matters: first query, then insert $a[j]$. An element must not be compared with itself, and for a negative value $a[j] > 2a[j]$ is true, so inserting first would count a pair $(j, j)$ that does not exist.

<Quiz id="q1" />

### The solution in C {#lc493-code}

The solution below is the function that does the scan. It relies on four small helpers, shown in the full program: `compress` sorts a copy of the array, removes duplicates and empties the tree, `rank_le` is the binary search, and `add` and `prefix` are the Fenwick update and query on ranks. The line inside the loop that matters most is the first one. `rank_le(2 * a[j])` turns the threshold into a rank, `prefix` counts the earlier elements with rank up to that, and subtracting from `j` leaves the earlier elements that are larger. The second line then records $a[j]$ at its own rank. The comment on top records why `int` suffices, and the check for `n == 0` avoids compressing an empty array.

```c id="lc493-core"
/* Number of pairs i < j with a[i] > 2 * a[j].
   |a[i]| <= 10^9 and n <= 50000, so every
   2 * a[j] and the answer fit in an int. */
int reverse_pairs(const int a[], int n)
{
    int j, total = 0;
    if (n == 0)
        return 0;
    compress(a, n);
    for (j = 0; j < n; j++) {
        total += j - prefix(rank_le(2 * a[j]));
        add(rank_le(a[j]));
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="reverse_pairs.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 50000

static int s[MAXN], bit[MAXN + 1];
static int m;

static int cmp_int(const void *p, const void *q)
{
    int u = *(const int *)p, v = *(const int *)q;
    return (u > v) - (u < v);
}

/* s[0..m-1] = sorted distinct values of a,
   tree emptied */
static void compress(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        s[i] = a[i];
    qsort(s, (size_t)n, sizeof s[0], cmp_int);
    m = 0;
    for (i = 0; i < n; i++)
        if (m == 0 || s[m - 1] != s[i])
            s[m++] = s[i];
    for (i = 0; i <= m; i++)
        bit[i] = 0;
}

/* how many distinct values are <= v */
static int rank_le(int v)
{
    int lo = 0, hi = m, mid;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (s[mid] <= v)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* one more value of rank r */
static void add(int r)
{
    while (r <= m) {
        bit[r]++;
        r += r & -r;
    }
}

/* how many have rank <= r */
static int prefix(int r)
{
    int c = 0;
    while (r > 0) {
        c += bit[r];
        r -= r & -r;
    }
    return c;
}

/* Number of pairs i < j with a[i] > 2 * a[j].
   |a[i]| <= 10^9 and n <= 50000, so every
   2 * a[j] and the answer fit in an int. */
int reverse_pairs(const int a[], int n)
{
    int j, total = 0;
    if (n == 0)
        return 0;
    compress(a, n);
    for (j = 0; j < n; j++) {
        total += j - prefix(rank_le(2 * a[j]));
        add(rank_le(a[j]));
    }
    return total;
}

int main(void)
{
    int a[] = {7, 2, 9, 3, 1, 4};
    printf("pairs %d\n", reverse_pairs(a, 6));
    return 0;
}
```

</details>

```text id="lc493-out" output-of="reverse_pairs.c"
pairs 7
```

<SeeLink src="verify/see/reverse_pairs.c" output="lc493-out" label="Step through this in See" />

### Trace on our example {#lc493-trace}

The sorted distinct values of our example are 1, 2, 3, 4, 7, 9, so $m = 6$ and the ranks of 7, 2, 9, 3, 1, 4 are 5, 2, 6, 3, 1, 4. The trace prints the tree as the count of earlier elements at each rank. The steps are as follows.

- At $j = 0$ the value is 7 and the threshold is 14, whose rank is 6. The tree is empty, so the prefix is 0 and $0 - 0 = 0$ pairs end here. Then 7 is added at rank 5.
- At $j = 1$ the value is 2 and the threshold is 4, whose rank is 4. The only earlier value, 7, has rank 5, so the prefix is 0 and $1 - 0 = 1$ pair ends here, namely $(7, 2)$. Then 2 is added at rank 2.
- At $j = 2$ the value is 9 and the threshold is 18, whose rank is 6. Both earlier values have rank at most 6, so $2 - 2 = 0$. Then 9 is added at rank 6.
- At $j = 3$ the value is 3 and the threshold is 6, whose rank is 4. Of the three earlier values only the 2 has rank at most 4, so $3 - 1 = 2$, the pairs $(7, 3)$ and $(9, 3)$. Then 3 is added at rank 3.
- At $j = 4$ the value is 1 and the threshold is 2, whose rank is 2. Only the 2 is at most 2, so $4 - 1 = 3$, the pairs $(7, 1)$, $(9, 1)$ and $(3, 1)$. Then 1 is added at rank 1.
- At $j = 5$ the value is 4 and the threshold is 8, whose rank is 5. Four earlier values (2, 7, 3 and 1) have rank at most 5, so $5 - 4 = 1$, the pair $(9, 4)$. Then 4 is added at rank 4.

The running total after each element is 0, 1, 1, 3, 6, 7, and the program prints 7, as the brute force does. The tree counts at the end are 1 in every slot, one element per distinct value. The full trace is in the box below.

<details><summary>Trace of the run</summary>

```text id="lc493-trace" output-of="reverse_pairs_trace.c"
sorted distinct values: 1 2 3 4 7 9
j = 0, a[j] = 7, 2 * a[j] = 14: rank_le = 6, earlier with rank <= 6: 0, earlier bigger: 0 - 0 = 0
   add rank 5, tree counts by rank: 0 0 0 0 1 0, total = 0
j = 1, a[j] = 2, 2 * a[j] = 4: rank_le = 4, earlier with rank <= 4: 0, earlier bigger: 1 - 0 = 1
   add rank 2, tree counts by rank: 0 1 0 0 1 0, total = 1
j = 2, a[j] = 9, 2 * a[j] = 18: rank_le = 6, earlier with rank <= 6: 2, earlier bigger: 2 - 2 = 0
   add rank 6, tree counts by rank: 0 1 0 0 1 1, total = 1
j = 3, a[j] = 3, 2 * a[j] = 6: rank_le = 4, earlier with rank <= 4: 1, earlier bigger: 3 - 1 = 2
   add rank 3, tree counts by rank: 0 1 1 0 1 1, total = 3
j = 4, a[j] = 1, 2 * a[j] = 2: rank_le = 2, earlier with rank <= 2: 1, earlier bigger: 4 - 1 = 3
   add rank 1, tree counts by rank: 1 1 1 0 1 1, total = 6
j = 5, a[j] = 4, 2 * a[j] = 8: rank_le = 5, earlier with rank <= 5: 4, earlier bigger: 5 - 4 = 1
   add rank 4, tree counts by rank: 1 1 1 1 1 1, total = 7
answer 7 (reverse_pairs says 7)
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc493-cost}

**Time.** Sorting and removing duplicates costs $O(n \log n)$. Each of the $n$ elements then does two binary searches over at most $m \le n$ values, one `prefix` and one `add`. Each of these takes at most about $\log_2 m + 1$ steps, because a Fenwick index loses or gains its lowest set bit at every step and has at most that many bits. The loop therefore costs $O(n \log n)$ and the whole algorithm is $O(n \log n)$. For $n = 50000$ we have $\log_2 m$ close to 16, so the loop takes about $50000 \cdot 4 \cdot 16 = 3200000$ basic steps, against 1.25 billion for the brute force.

**Space.** The sorted copy and the tree each hold at most $n$ entries, so the extra space is $O(n)$.

**Edge cases.**

- An empty array has no pairs, and the early return avoids sorting nothing. A single element has no pair either.
- Equal positive values never count, since $x > 2x$ is false for $x > 0$. The array $[3, 3, 3, 3]$ gives 0, and so does $[0, 0, 0]$.
- Equal negative values always count, because doubling a negative number makes it smaller: $-3 > -6$. The array $[-3, -3, -3]$ has three pairs, and 50000 copies of $-1$ give $(50000/2)(50000-1) = 1249975000$ pairs, the largest answer allowed by the limits and still below 2147483647. Writing it as $n(n-1)/2$ would overflow in the intermediate product $n(n-1)$, which is why the half is taken first.
- Extreme values: $[10^9, -10^9, 10^9, -10^9]$ has four pairs, each $10^9$ before a $-10^9$. Here $2a[j]$ reaches $-2 \cdot 10^9$, which is still inside the `int` range. Values beyond $10^9$ in magnitude would need a 64-bit type for the doubling.
- Sorted ascending input such as $[1, 2, 3, 4, 5]$ has no pair, and descending input $[5, 4, 3, 2, 1]$ has four: $(5, 2)$, $(5, 1)$, $(4, 1)$ and $(3, 1)$.

> [!NOTE] Interview corner
> **What to say aloud.** State the pair condition and the strict inequality, then the brute force with its $\Theta(n^2)$ cost. Next, explain that for each $j$ the number of earlier larger elements is $j$ minus the number of earlier elements at most $2a[j]$, that a Fenwick tree over compressed ranks counts these in $O(\log n)$, that the query comes before the insert, and that the total is $O(n \log n)$. Mention the overflow of $2a[j]$ and say which bound you assume.
>
> **Usual follow-ups.** Can it be done with merge sort? Yes: while merging two sorted halves, count for each left element how many right elements are less than half of it with two pointers, then merge as usual. It also takes $O(n \log n)$ and needs no tree. How would the code change for $a[i] \ge 2a[j]$? The count of elements at most the threshold becomes the count of elements below $2a[j]$, that is $\text{rank\_le}(2a[j] - 1)$ for integers. What if the elements arrive one at a time? The ranks are not known in advance, so the structure must grow, for example a balanced search tree that stores subtree sizes. Listing the pairs instead of counting them cannot beat the number of pairs.
>
> **Classic mistakes.** Inserting $a[j]$ before the query, which counts a pair of $j$ with itself for negative values. Looking up the rank of $a[j]$ where the rank of $2a[j]$ is needed, or searching for $2a[j]$ exactly when it is not in the list. Using a non-strict comparison. Forgetting that doubling reverses the effect on negative numbers. Overflow of $2a[j]$ near $2^{30}$ or of the pair count.

<Quiz id="q3" />

## Counting pairs with a tree over ranks {#carry-forward}

The problem asks for pairs $(i, j)$ with $i < j$ and $a[i] > 2a[j]$. The scan keeps the earlier elements in a Fenwick tree indexed by the rank of their value among the sorted distinct values. For each $j$ the code takes $j$ minus the number of earlier elements at most $2a[j]$, then inserts $a[j]$. The threshold may lie between stored values, so its rank comes from a binary search that counts the entries at most $v$. Sorting plus $n$ rounds of logarithmic work give $O(n \log n)$ time and $O(n)$ space.

The same scan counts ordinary inversions if the query value is $a[j]$ itself, and a different factor or a non-strict inequality only changes the threshold given to `rank_le`. As a last exercise, change the one line in the loop so that the program counts pairs with $a[i] > a[j]$ and check that $[3, 1, 2]$ gives 2.

<Quiz id="q4" />
