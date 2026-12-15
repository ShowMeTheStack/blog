---
title: "Searching: Linear, Sentinel, Jump and Interpolation Search"
slug: "introduction-to-searching"
date: "2024-09-26T06:17:02.238Z"
updated: "2026-12-14"
description: "How to find a key in an array or a linked list when the data is unsorted, and two ways to use sorted order without halving. The chapter counts the elements each search examines: linear search, the sentinel trick, jump search with blocks of the square root of n, and interpolation search with its fast average and slow worst case."
tags: [data-structures, algorithms, searching, linear-search, sentinel, jump-search, interpolation-search, c]
series: "Data Structures and Algorithms"
series_order: 6
teaches: [search-problem, linear-search, sentinel-linear-search, successful-vs-unsuccessful-search, linear-search-average-case, search-on-unsorted-data, search-in-linked-structures, jump-search, interpolation-search, when-to-sort-first]
mentions: [big-theta, best-worst-average-case, auxiliary-vs-total-space, binary-search, comparison-bound-floor-log2n-plus-1, hash-set-hash-map-applications, bst-search, skip-list, self-referential-struct, header-sentinel-node, strchr-strstr, bsearch, merge-sort, insert-delete-shifting, strux-workbench]
prerequisites: [performance-of-algorithms, dsa-arrays]
merged_from: [introduction-to-searching, linear-search]
---

Looking things up is one of the most frequent jobs a program does. A login checks whether a user name exists, a compiler looks up every identifier it meets, and a shop finds a product by its code. This chapter studies the searches that need no preparation at all, or only a sorted array: linear search and its sentinel variant, search in a linked list, and two searches that use sorted order without halving the range, jump search and interpolation search. For each one it counts exactly how many elements are examined, because those counts decide which search to use. [Binary search](/binary-search), the standard method for sorted arrays, has the next chapter to itself.

**Prerequisites:** [Measuring algorithms](/performance-of-algorithms) for Θ and for best, worst and average cases, and [arrays](/dsa-arrays).

## The search problem {#search-problem}

The input is a collection of $n$ elements $a[0], \dots, a[n-1]$ and a value called the **key**. A search returns a position $i$ with $a[i] = \text{key}$, or reports that no element equals the key. The two outcomes have names. A **successful** search finds the key, and an **unsuccessful** search proves that it is absent. They usually cost different amounts, so the analysis treats them separately.

In real programs the elements are records and the key is one field of them: a student record is found by its roll number, a product by its code. The programs in this chapter search plain `int` arrays, and the same code works on records by comparing the key field.

When the key occurs more than once, the specification has to say which position is wanted: the first, the last, any one, or all of them. All the searches here return the first match they meet.

The functions return an index, or -1 when the key is absent. A valid index is never negative, so -1 cannot be mistaken for a real answer. Returning the matching value instead would be a different matter, because -1 might be a value stored in the array; the series therefore uses -1 only for indices. Searches in a linked list return a pointer to the node, or `NULL`, as the C library's `strchr` and `bsearch` do.

To compare searches we count **probes**, the elements a search examines. For linear search every probe is one comparison of an element with the key, so the two words mean the same thing there.

## Linear search {#linear-search}

Linear search, also called sequential search, looks at $a[0]$, $a[1]$, $a[2]$ and so on, and stops at the first element equal to the key or at the end of the array. It needs nothing from the data except that two elements can be tested for equality, so it works on any order and on any structure that can be walked from one element to the next.

The program below runs it on the eight unsorted values that [measuring algorithms](/performance-of-algorithms#linear-search-cases) used to separate the best, worst and average case. It first searches for each of the eight elements in turn and adds up the comparisons, then searches for 50, which is not in the array.

```c title="linear.c"
#include <stdio.h>

int comparisons = 0;   // key comparisons made so far

int linear_search(const int a[], int n, int key)
{
    for (int i = 0; i < n; i++) {
        comparisons++;
        if (a[i] == key)
            return i;
    }
    return -1;
}

int main(void)
{
    int a[] = {42, 17, 8, 23, 91, 4, 56, 30};
    int n = 8;
    for (int k = 0; k < n; k++)        // find every element once
        linear_search(a, n, a[k]);
    printf("all %d keys: %d comparisons, %.2f each\n",
           n, comparisons, (double) comparisons / n);
    comparisons = 0;
    int pos = linear_search(a, n, 50);
    printf("key 50: returned %d after %d comparisons\n", pos, comparisons);
    return 0;
}
```

```text output-of="linear.c"
all 8 keys: 36 comparisons, 4.50 each
key 50: returned -1 after 8 comparisons
```

<StruxReplay input="verify/strux/lin-missing.json" label="Watch the search for 50 in Strux" />

The best case is a key in $a[0]$, found with 1 comparison. The worst case is a key in the last slot or a key that is absent, and both take $n$ comparisons. So linear search runs in best case $\Theta(1)$ and worst case $\Theta(n)$ time. Its auxiliary space is $\Theta(1)$: one index variable, whatever the size of the array. The function never writes to the array, which is why its parameter can be `const int a[]`.

### Successful and unsuccessful searches {#counts}

An unsuccessful search always makes exactly $n$ comparisons, because the only way to know that the key is absent is to rule out every element. There is nothing to average.

A successful search costs $i + 1$ comparisons when the key is at index $i$. If the key is equally likely to be at each of the $n$ positions, the average is

$$
\begin{aligned}
\frac{1 + 2 + \dots + n}{n}
&= \frac{n(n+1)/2}{n}\\
&= \frac{n+1}{2}.
\end{aligned}
$$

For the eight values above this is $9/2 = 4.5$, which is what the program measured: 36 comparisons for 8 searches.

![Eight array cells holding 42, 17, 8, 23, 91, 4, 56 and 30, with index 0 to 7 below. Above each cell a bar shows the comparisons needed to find that element: 1, 2, 3, 4, 5, 6, 7 and 8. A dashed line at height 4.5 marks the average of a successful search. A ninth bar on the right, labelled "absent", has height 8.](figures/linear-costs.svg)

*Figure 1. The cost of finding each element of the array. A successful search averages 4.5 comparisons; an unsuccessful one always takes 8.*

The two averages combine. If the key is present with probability $p$, and then equally likely to be anywhere, the expected number of comparisons is

$$
p\cdot\frac{n+1}{2} + (1-p)\cdot n .
$$

With $n = 8$ and $p = 1/2$ that is $2.25 + 4 = 6.25$. The often repeated statement that linear search "looks at about half the elements on average" is therefore true only for successful searches with every position equally likely. All three averages grow linearly with $n$; only the best case is constant.

> [!DEEPER] Going deeper: popular keys, duplicates and self-organizing lists
>
> **Unequal probabilities.** If the element at index $i$ is requested with probability $p_i$, a successful search costs $\sum_i (i+1)\,p_i$ comparisons on average. Putting the most requested elements first minimises this sum: if $p_i < p_j$ for some $i < j$, swapping the two elements lowers the cost by $(j-i)(p_j - p_i)$. For four keys requested with probabilities $1/2, 1/4, 1/8, 1/8$ the best order costs $1.875$ comparisons on average and the reverse order $3.125$.
>
> **Self-organizing lists.** When the probabilities are unknown, the list can adapt as it is used. Move-to-front moves each found element to position 0; transpose swaps it with its left neighbour. Sleator and Tarjan proved that move-to-front never costs more than twice as much as the best fixed order chosen with hindsight, up to an additive term.
>
> **Duplicates.** Scanning from the left returns the first occurrence. Scanning from $i = n - 1$ down to 0 returns the last occurrence with the same costs mirrored. Counting all occurrences always takes $n$ comparisons, because every element has to be checked whether or not a match has been seen.

<Quiz id="q1" />

### Unsorted data allows no shortcut {#unsorted}

A common interview question asks for a way to find an element in an unsorted array in fewer than $n$ steps. Without preparing the data first, no such way exists, and a short argument shows why.

Take any algorithm that learns about the array only by examining elements, and suppose that on some array without the key it answers "absent" without ever examining position $j$. Now change $a[j]$ to the key and run it again. Every element it examines is unchanged, so it makes the same decisions and again answers "absent", which is now wrong. A correct algorithm must therefore examine all $n$ positions before it may report an unsuccessful search, so its worst case is at least $n$ probes and linear search is optimal. The order of examination does not help either: scanning from the right, from the middle or in random order leaves the worst case at $n$.

Faster lookups need preparation that costs at least one full pass over the data: sorting it, or building a hash table from it. The section on [when sorting first pays off](#sort-first) weighs that cost.

Sorted data helps even linear search a little. On a sorted array the scan can stop as soon as it meets an element larger than the key, since everything further right is larger still. An unsuccessful search then costs about $n/2$ probes on average instead of $n$, but the worst case, a key larger than every element, still takes $n$.

> [!DEEPER] Going deeper: the average of the early-stopping scan
>
> Suppose an absent key is equally likely to fall into each of the $n + 1$ gaps of a sorted array: before $a[0]$, between two neighbours, or after $a[n-1]$. A key in the gap just before $a[i]$ is rejected when the scan reaches $a[i]$, after $i + 1$ probes, and a key after the last element needs all $n$. The average is
>
> $$
> \begin{aligned}
> &\frac{(1 + 2 + \dots + n) + n}{n+1}\\
> &\quad= \frac{n}{2} + \frac{n}{n+1}.
> \end{aligned}
> $$
>
> For $n = 8$ this is $4 + 8/9 \approx 4.89$ probes, against 8 for the scan that ignores the order.

<Quiz id="q2" />

## Sentinel search {#sentinel}

The loop of linear search makes two tests for every element: `i < n` to stay inside the array, and `a[i] == key` to look for the key. The first test exists only for the case where the key is missing. The **sentinel** trick removes it. Copy the key into the last slot of the array, and the loop is certain to stop there at the latest, so it no longer needs to check the index.

The function has to undo its change and interpret the result.

1. Save the last element, $a[n-1]$, in a variable `last`.
2. Plant the key in $a[n-1]$.
3. Advance `i` while $a[i]$ differs from the key. This loop makes one test per element.
4. Put `last` back into $a[n-1]$.
5. Decide. If the loop stopped before the last slot, a real element matched. If it stopped at the last slot, it found either the sentinel or a real key that happened to be stored there, and comparing `last` with the key tells which.

![The array 42, 17, 8, 23, 91, 4, 56, 30 in three rows. In the first row the 30 in the last slot is copied into a box labelled "last". In the second row the last slot holds the planted key 4, marked as the sentinel; the marks ≠ under indices 0 to 4 and = under index 5 show the real 4 stopping the loop after 6 tests. In the third row the 30 is back in the last slot and the function returns 5.](figures/sentinel-steps.svg)

*Figure 2. Sentinel search for 4. The planted copy guarantees that the loop stops; here the real 4 at index 5 stops it first.*

To compare the two loops, the program below sends every test of a condition through a small function `test` that counts it.

```c id="sentinel-core"
int test(int condition)
{
    tests++;
    return condition;
}

int linear_search(const int a[], int n, int key)
{
    for (int i = 0; test(i < n); i++)
        if (test(a[i] == key))
            return i;
    return -1;
}

int sentinel_search(int a[], int n, int key)
{
    int last = a[n - 1];             // save the last element
    a[n - 1] = key;                  // plant the key there
    int i = 0;
    while (test(a[i] != key))        // one test per element
        i++;
    a[n - 1] = last;                 // give the slot back
    if (test(i < n - 1) || test(last == key))
        return i;
    return -1;
}
```

<details><summary>Full program</summary>

```c title="sentinel.c"
#include <stdio.h>

int tests = 0;                       // every test of a condition

int test(int condition)
{
    tests++;
    return condition;
}

int linear_search(const int a[], int n, int key)
{
    for (int i = 0; test(i < n); i++)
        if (test(a[i] == key))
            return i;
    return -1;
}

int sentinel_search(int a[], int n, int key)
{
    int last = a[n - 1];             // save the last element
    a[n - 1] = key;                  // plant the key there
    int i = 0;
    while (test(a[i] != key))        // one test per element
        i++;
    a[n - 1] = last;                 // give the slot back
    if (test(i < n - 1) || test(last == key))
        return i;
    return -1;
}

void run(int a[], int n, int key)
{
    tests = 0;
    int p = linear_search(a, n, key);
    int ordinary = tests;
    tests = 0;
    int q = sentinel_search(a, n, key);
    printf("key %d: ordinary %d after %d tests, sentinel %d after %d tests\n",
           key, p, ordinary, q, tests);
}

int main(void)
{
    int a[] = {42, 17, 8, 23, 91, 4, 56, 30};
    run(a, 8, 4);      // found at index 5
    run(a, 8, 60);     // not there
    run(a, 8, 30);     // the last element itself
    printf("array after: %d %d %d %d %d %d %d %d\n",
           a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    return 0;
}
```

```text output-of="sentinel"
key 4: ordinary 5 after 12 tests, sentinel 5 after 7 tests
key 60: ordinary -1 after 17 tests, sentinel -1 after 10 tests
key 30: ordinary 7 after 16 tests, sentinel 7 after 10 tests
array after: 42 17 8 23 91 4 56 30
```

</details>

For the key 4 at index 5, the ordinary loop makes 12 tests, two for each of the six elements it examines, while the sentinel loop makes 6 tests and the decision adds 1, so 7 in all. For a missing key the ordinary loop makes $2n + 1$ tests: $n + 1$ index tests, the last of which fails, and $n$ comparisons with the key. The sentinel version makes $n$ tests in the loop and 2 in the decision, $n + 2$ in all, which for $n = 8$ is 10 against 17. The key 30 sits in the last slot, so the loop stops at the planted copy and the decision has to look at `last`.

<StruxReplay input="verify/strux/sentinel-found.json" label="Watch the sentinel search for 4 in Strux" />

The sentinel does not change the number of elements examined, which is still $n$ in the worst case; it lowers only the cost of each step. It also comes with conditions.

- The array must be writable, which is why `sentinel_search` takes `int a[]` where `linear_search` takes `const int a[]`. A constant table, or one placed in read-only memory, cannot hold a sentinel.
- The array must have at least one element, or $a[n-1]$ does not exist.
- No other thread may read the array during the search, since for a moment the last slot holds the wrong value.
- The saved element must be restored, and the decision must allow for a real key in the last slot.

A common variant keeps one spare slot $a[n]$ at the end of the array for the sentinel. The data is then never disturbed, nothing has to be restored, and the decision is simply whether $i < n$. C strings use the same idea: the terminating `'\0'` stops every scan, so `strlen` needs no length test, and [`strchr`](/string-functions-and-text-processing#searching) is a linear search over the characters.

> [!DEEPER] Going deeper: is the sentinel loop faster?
>
> Fewer tests do not always mean less time. On a modern processor the test `i < n` is a cheap register comparison whose branch is predicted correctly on every step but the last, and compilers can unroll or vectorise the ordinary loop. The trick matters most where every instruction in the inner loop counts and the loop body is tiny. Knuth presents it as a standard speed-up of sequential search, and it reappears as the header and sentinel nodes of [linked lists](/introduction-to-linked-lists#sentinel). Whether it pays on a particular machine is something to measure.

> [!STRUX] Practice in Strux
> - [Linear search](strux:topic/linear-search) has a "Twice in the array" preset; predict which index it returns before pressing play.
> - [Sentinel linear search](strux:topic/sentinel-search) has a "The key is the last element" preset, where the decision has to look at the saved value; predict the result first.
> - [Sentinel linear search against linear search](strux:compare/sentinel-search,linear-search) runs both on the same values; type 42 17 8 23 91 4 56 30 with the key 60 and compare the step counts.

<Quiz id="q3" />

<Quiz id="q4" />

## Searching a linked list {#linked-list}

In a singly linked list each element sits in a node that holds a value and a pointer to the next node, and the list is reached through a pointer to its first node, the head. The last node's pointer is `NULL`. Structures and pointers come from the C series ([structures](/you-need-structures)), and [linked lists](/introduction-to-linked-lists) get a full chapter later. Searching needs only a walk from the head along the pointers.

```c title="list.c"
#include <stdio.h>

struct node {
    int value;
    struct node *next;
};

struct node *list_search(struct node *head, int key, int *visited)
{
    for (struct node *p = head; p != NULL; p = p->next) {
        ++*visited;
        if (p->value == key)
            return p;
    }
    return NULL;
}

int main(void)
{
    struct node d = {30, NULL}, c = {91, &d}, b = {17, &c}, a = {42, &b};
    int keys[] = {91, 50};
    for (int k = 0; k < 2; k++) {
        int visited = 0;
        struct node *hit = list_search(&a, keys[k], &visited);
        printf("key %d: %s after %d nodes\n", keys[k], hit ? "found" : "not found", visited);
    }
    return 0;
}
```

```text output-of="list.c"
key 91: found after 3 nodes
key 50: not found after 4 nodes
```

The four nodes here are local variables linked by hand to keep the program short; a real list allocates each node with `malloc`. The function returns a pointer to the node, so the caller can read or change the record it found.

The counts are those of an array: $(n+1)/2$ nodes on average for a successful search with every position equally likely, and $n$ for an unsuccessful one. What a list lacks is **random access** ([arrays](/dsa-arrays#random-access)). Reaching node $i$ takes $i$ pointer steps, where an array computes the address of $a[i]$ in one step. This changes which searches are worth running.

- Binary search on a sorted linked list makes only about $\log_2 n$ comparisons, but reaching the middle of the list takes about $n/2$ steps, the middle of the remaining half about $n/4$, and so on. The steps add up to about $n$, so the search is $\Theta(n)$ and gains nothing over a linear scan.
- Jump search, the next section, has the same problem: skipping a block of $m$ nodes still means following $m$ pointers.
- Sorting a linked list therefore helps only a little: the scan can stop early, as on a sorted array, but the worst case stays $\Theta(n)$. Linked structures that search quickly carry more pointers per node: a [binary search tree](/binary-search-trees) follows one path down from its root, and a [skip list](/splay-trees-and-treaps#skip-lists) adds express links that jump over many nodes.

The sentinel trick works on lists too: keep a [dummy node](/introduction-to-linked-lists#sentinel) at the end, store the key in it before the walk, and the loop needs no `NULL` test.

<Quiz id="q5" />

## Jump search {#jump-search}

When the array is sorted, one element can rule out many others. If $a[5] = 23$ is smaller than the key 45, then $a[0]$ to $a[4]$ are smaller too. Jump search uses this with blocks of $m$ elements. It examines only the last element of each block and skips the whole block while that element is smaller than the key. The first block whose last element is not smaller is the only block that can contain the key, and a linear walk through it finishes the search.

The usual block size is $m = \lfloor \sqrt{n} \rfloor$. For the twelve sorted values in Figure 3, $\sqrt{12} \approx 3.46$, so $m = 3$. To find 45 the search examines 8, 23 and 56, the last elements of the first three blocks. Since $56 \ge 45$, the key can only be in the third block, $a[6..8]$, and the walk examines 38 and then 45. That is 5 elements examined, where a linear search would examine 8.

![Twelve sorted values 2, 5, 8, 12, 16, 23, 38, 45, 56, 62, 71, 77 drawn as cells grouped into four blocks of three. Numbered circles above the cells give the order in which elements are examined: 1, 2 and 3 over 8, 23 and 56, the last cells of the first three blocks, then 4 and 5 over 38 and 45 inside the outlined third block. Text below says 3 block checks, 2 steps in the block, and found at index 7.](figures/jump-blocks.svg)

*Figure 3. Jump search for 45 with blocks of 3. Three block checks find the block, and two steps inside it find the key.*

The code follows Strux's version. Every element it reads goes through a helper `at`, which counts the read.

```c id="jump-core"
int at(const int a[], int i)         // read a[i] and count it
{
    looked++;
    return a[i];
}

int jump_search(const int a[], int n, int key)
{
    int step = (int) sqrt((double) n);
    int lo = 0, hi = step;
    while (hi < n && at(a, hi - 1) < key) {    // last element of the block
        lo = hi;
        hi = hi + step;
    }
    if (hi > n)
        hi = n;
    while (lo < hi && at(a, lo) < key)         // walk through one block
        lo++;
    if (lo < hi && a[lo] == key)               // a[lo] was already examined
        return lo;
    return -1;
}
```

The current block is $a[lo..hi-1]$, so its last element is $a[hi-1]$. The jump loop stops when that element is not smaller than the key, or when the block reaches the end of the array; the last block may be shorter than $m$, which is why `hi` is clipped to `n`. The walk stops at the first element that is not smaller than the key, and the final test decides whether it is the key.

<details><summary>Full program</summary>

```c title="jump.c"
#include <stdio.h>
#include <math.h>

int looked = 0;                      // elements examined

int at(const int a[], int i)         // read a[i] and count it
{
    looked++;
    return a[i];
}

int jump_search(const int a[], int n, int key)
{
    int step = (int) sqrt((double) n);
    int lo = 0, hi = step;
    while (hi < n && at(a, hi - 1) < key) {    // last element of the block
        lo = hi;
        hi = hi + step;
    }
    if (hi > n)
        hi = n;
    while (lo < hi && at(a, lo) < key)         // walk through one block
        lo++;
    if (lo < hi && a[lo] == key)               // a[lo] was already examined
        return lo;
    return -1;
}

int main(void)
{
    int a[] = {2, 5, 8, 12, 16, 23, 38, 45, 56, 62, 71, 77};
    int keys[] = {45, 60, 77};
    for (int k = 0; k < 3; k++) {
        looked = 0;
        int pos = jump_search(a, 12, keys[k]);
        printf("key %d: returned %d after examining %d elements\n", keys[k], pos, looked);
    }
    int b[16], worst = 0;
    for (int i = 0; i < 16; i++)
        b[i] = 10 * (i + 1);                   // 10, 20, ..., 160
    for (int key = 5; key <= 165; key += 5) {  // every element and every gap
        looked = 0;
        jump_search(b, 16, key);
        if (looked > worst)
            worst = looked;
    }
    printf("n = 16: at most %d elements examined\n", worst);
    return 0;
}
```

```text output-of="jump"
key 45: returned 7 after examining 5 elements
key 60: returned -1 after examining 4 elements
key 77: returned 11 after examining 6 elements
n = 16: at most 7 elements examined
```

</details>

The full program searches the twelve values for 45, for 60 (absent: the walk stops at 62) and for 77, the last element, and then tries every key on sixteen values to find the worst case.

<StruxReplay input="verify/strux/jump-45.json" label="Watch the jump search for 45 in Strux" />

**Choosing the block size.** In the worst case the search checks the end of almost every block, about $n/m$ elements, and then walks almost a whole block, up to $m$ elements. The total $n/m + m$ is large when $m$ is small, because there are many blocks, and large when $m$ is big, because the walk is long. Setting the derivative $1 - n/m^2$ to zero gives the balance point

$$
\begin{aligned}
m &= \sqrt{n},\\
\frac{n}{m} + m &= 2\sqrt{n}.
\end{aligned}
$$

So jump search makes about $2\sqrt{n}$ probes in the worst case, a running time of worst case $\Theta(\sqrt{n})$, with $\Theta(1)$ auxiliary space. In this version the end of the last block is never checked, so the exact worst case is $\lceil n/m \rceil - 1 + m$ elements. For $n = 16$ and $m = 4$ that is $3 + 4 = 7$, the value the program found. For a million elements, $m = 1000$ and the worst case is about 2000 probes, far below the million of a linear search and far above the 20 of binary search.

**Problem.** A sorted array has 100 elements. Find the worst-case number of elements jump search examines with blocks of 5, 10 and 20.

> [!SOLUTION] Show solution
>
> 1. Use the exact count for this version, $\lceil n/m \rceil - 1 + m$.
> 2. For $m = 5$ there are 20 blocks: $20 - 1 + 5 = 24$.
> 3. For $m = 10$ there are 10 blocks: $10 - 1 + 10 = 19$.
> 4. For $m = 20$ there are 5 blocks: $5 - 1 + 20 = 24$.
> 5. The block size $m = \sqrt{100} = 10$ gives the smallest worst case, as the derivation predicts.

**When jump search beats binary search.** Binary search makes far fewer probes, $\Theta(\log n)$ against $\Theta(\sqrt{n})$, so on an array in memory it is the better choice. Jump search has one property binary search lacks: it moves forward only, apart from a single step back to the start of the final block. Where moving backwards is expensive, for example on data read from a tape or from a stream that is cheap to skip forward in, that can matter more than the number of probes.

<Quiz id="q6" />

## Interpolation search {#interpolation-search}

To find "Williams" in a printed phone book, nobody opens it in the middle; the name is near the end, so that is where one looks. Interpolation search does the same with numbers. If the values rose in a straight line from $a[lo]$ to $a[hi]$, the key would sit at

$$
\begin{aligned}
pos = lo &+ \frac{(\text{key} - a[lo])\,(hi - lo)}{a[hi] - a[lo]},
\end{aligned}
$$

with the division rounded down. The search probes $a[pos]$. If it is the key, the search is over; if it is smaller, the key lies to the right and $lo$ becomes $pos + 1$; if it is larger, $hi$ becomes $pos - 1$. The loop runs while the key lies between $a[lo]$ and $a[hi]$.

**Evenly spread values.** In the eleven values $9, 18, 27, \dots, 99$, which rise by 9 each time, the first estimate for the key 63 is

$$
0 + \frac{(63 - 9)\cdot 10}{99 - 9} = \frac{540}{90} = 6,
$$

and $a[6] = 63$, found with one probe. Binary search needs 3 probes for the same key.

**Bunched values.** In $1, 2, \dots, 9, 99$ the last value is far from the others, so the straight line from 1 to 99 is a poor guide. For the key 9 the first estimate is $\lfloor 72/98 \rfloor = 0$, and every later estimate lands just one place to the right of the previous one. The search examines $a[0], a[1], \dots, a[8]$, nine probes, where binary search needs at most 4.

![Two panels, each plotting array values as bars against their index with a straight line from the first bar to the last. Top panel: the values 9, 18, ..., 99 lie on the line, and the first estimate for 63 lands on index 6, which holds 63. Bottom panel: the values 1 to 9 are short bars and the last bar, 99, is tall, so the line runs far above the short bars; the estimates for the key 9 land on index 0, then 1, then 2, up to 8, nine probes in all.](figures/interpolation.svg)

*Figure 4. Interpolation search guesses from a straight line through the end values. On even data the first guess hits; on bunched data each guess moves only one place.*

<StruxReplay input="verify/strux/interp-bunched.json" label="Watch the bunched case in Strux" />

The code follows Strux's version, with the estimate computed in 64-bit arithmetic.

```c id="interp-core"
int interpolation_search(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi && key >= a[lo] && key <= a[hi]) {
        if (a[hi] == a[lo])                      // all equal: no slope
            return a[lo] == key ? lo : -1;
        // where key would sit if the values rose in a straight line
        long long rise = (long long) a[hi] - a[lo];
        int pos = lo + (int) (((long long) key - a[lo]) * (hi - lo) / rise);
        probes++;
        if (a[pos] == key)
            return pos;
        if (a[pos] < key)
            lo = pos + 1;
        else
            hi = pos - 1;
    }
    return -1;
}
```

Three details keep the estimate safe. The loop condition $a[lo] \le \text{key} \le a[hi]$ makes the fraction lie between 0 and 1, so $pos$ always falls inside $lo..hi$. The test for $a[hi] = a[lo]$ avoids dividing by zero when all remaining values are equal. The product $(\text{key} - a[lo])(hi - lo)$ overflows an `int` easily, for example with values near a million and ten thousand elements, so it is computed as a `long long`, which is wide enough for any `int` keys. Strux computes it in `int`, which is safe for its small values.

<details><summary>Full program</summary>

```c title="interp.c"
#include <stdio.h>

int probes = 0;                      // elements examined

int interpolation_search(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi && key >= a[lo] && key <= a[hi]) {
        if (a[hi] == a[lo])                      // all equal: no slope
            return a[lo] == key ? lo : -1;
        // where key would sit if the values rose in a straight line
        long long rise = (long long) a[hi] - a[lo];
        int pos = lo + (int) (((long long) key - a[lo]) * (hi - lo) / rise);
        probes++;
        if (a[pos] == key)
            return pos;
        if (a[pos] < key)
            lo = pos + 1;
        else
            hi = pos - 1;
    }
    return -1;
}

void run(const char *name, const int a[], int n, int key)
{
    probes = 0;
    int pos = interpolation_search(a, n, key);
    printf("%s, key %d: returned %d, probes: %d\n", name, key, pos, probes);
}

static int big[1000000];

int main(void)
{
    int even[] = {9, 18, 27, 36, 45, 54, 63, 72, 81, 90, 99};
    int rough[] = {10, 19, 31, 40, 52, 61, 69, 80, 92, 99};
    int bunched[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 99};
    run("even", even, 11, 63);
    run("rough", rough, 10, 69);
    run("bunched", bunched, 10, 9);

    // a million sorted values with random gaps of 1 to 100
    unsigned x = 12345;
    int n = 1000000, v = 0;
    for (int i = 0; i < n; i++) {
        x = x * 1103515245u + 12345u;
        v += 1 + (int) ((x >> 16) % 100);
        big[i] = v;
    }
    long long total = 0;
    int worst = 0;
    for (int i = 0; i < n; i++) {
        probes = 0;
        interpolation_search(big, n, big[i]);
        total += probes;
        if (probes > worst)
            worst = probes;
    }
    printf("a million values: %.2f probes on average, %d at most\n",
           (double) total / n, worst);
    return 0;
}
```

```text output-of="interp"
even, key 63: returned 6, probes: 1
rough, key 69: returned 6, probes: 2
bunched, key 9: returned 8, probes: 9
a million values: 3.65 probes on average, 11 at most
```

</details>

**How fast it is.** When the values are spread evenly at random, interpolation search needs about $\log_2 \log_2 n$ probes on average, a result proved by Yao and Yao and by Perl, Itai and Avni. For a million values that is about 4.3. The full program builds a million sorted values with random gaps between 1 and 100 and searches for each of them: it needs 3.65 probes on average and never more than 11, where binary search needs up to 20.

The worst case is the bunched one: each probe can gain a single position, so interpolation search takes worst case $\Theta(n)$ probes. Values that grow very unevenly, such as powers of two, trigger it as reliably as a single outlier does. Each probe also costs a multiplication and a division, more than the halving step of binary search. Interpolation search therefore pays off when the keys are known to be spread fairly evenly and each probe is expensive, as when every probe reads a block from disk. On data with an unknown distribution, binary search's guarantee is usually worth more.

> [!DEEPER] Going deeper: guarding the worst case
>
> The two searches can be combined so that neither weakness survives. One method alternates the steps: an interpolation probe, then a binary-search probe on what remains. The range then at least halves every two probes, so the worst case is $\Theta(\log n)$, while on evenly spread data the interpolation probes still do most of the work. Another method probes at the estimate and then steps outward from it in jumps of $\sqrt{n}$ to bracket the key before estimating again; Perl and Reingold introduced this form in 1977 because its $\log \log n$ average has a short proof.
>
> Interpolation is also not limited to numbers. Strings can be mapped to numbers by their first few characters, which is what a person does with a phone book.

> [!STRUX] Practice in Strux
> - [Jump search against linear search](strux:compare/jump-search,linear-search) runs both on the same values; type 2 5 8 12 16 23 38 45 56 62 71 77 with the key 77 and count the elements each one examines.
> - [Interpolation search](strux:topic/interpolation-search) has the presets "Perfectly even" and "Bunched up (worst case)"; predict the number of probes for each before pressing play.
> - [Searching](strux:course/searching) goes through every search of this chapter and the next, with a note on what to watch in each.

<Quiz id="q7" />

## When sorting first pays off {#sort-first}

The searches of this chapter differ in what they ask of the data and in what they cost.

| Search | Needs | Worst case | Typical case |
|:--|:--|:--|:--|
| Linear | nothing | $\Theta(n)$ | $(n+1)/2$ probes if found |
| Sentinel | a writable array | $\Theta(n)$ | about half the tests of linear |
| Linked list | a walk from the head | $\Theta(n)$ | same as linear |
| Jump | sorted array | $\Theta(\sqrt{n})$ | about $2\sqrt{n}$ probes at most |
| Interpolation | sorted numeric keys (fast if evenly spread) | $\Theta(n)$ | about $\log_2 \log_2 n$ probes |
| Binary | sorted array | $\Theta(\log n)$ | $\lfloor \log_2 n \rfloor + 1$ probes at most |

Sorting costs something, so whether to sort an unsorted array depends on how often it will be searched; [the first chapter](/why-and-what-of-dsa#twelve-values) worked one such case. Suppose $q$ searches are made on $n$ elements. Linear search costs up to $qn$ probes. Sorting first costs about $n \log_2 n$ comparisons with a good sort such as [merge sort](/merge-sort), and then each [binary search](/binary-search#probe-bound) costs at most $\lfloor \log_2 n \rfloor + 1$ probes. Sorting therefore pays off once

$$
qn \;>\; n\log_2 n + q\,(\lfloor \log_2 n \rfloor + 1),
$$

which, for large $n$, means once $q$ exceeds about $\log_2 n$. For $n = 2^{20}$, about a million, sorting costs as much as 20 unsuccessful linear searches, and after that every search costs at most 21 probes instead of 1,048,576.

Three further points decide real cases.

- **One search, or very few:** linear search wins, since sorting alone costs more than the scans.
- **Data that changes:** inserting into a sorted array means shifting the elements after the new one, $\Theta(n)$ per insertion ([arrays](/dsa-arrays#insert-delete)). If insertions and deletions mix with searches, a balanced search tree such as an [AVL tree](/avl-trees) keeps every operation at $\Theta(\log n)$.
- **Lookups by exact key only:** a [hash table](/hashing) is built in expected $\Theta(n)$ time and answers each search in expected $\Theta(1)$. It keeps no order, so it cannot answer "the smallest key at least 40", list a range of keys, or produce them sorted. A sorted array answers all of these with binary search.

<Quiz id="q8" />

## Interview questions {#interview}

Three classic questions appear in the quiz: whether an unsorted array can be searched in fewer than $n$ steps (it cannot, without preparation), what searching a linked list costs, and when jump search is preferable to binary search. Two more follow as problems.

**Problem 1 (LeetCode 217, Contains Duplicate).** Given an array of $n$ integers, decide whether any value occurs twice. Compare three approaches.

> [!SOLUTION] Show solution
>
> 1. **Linear search for each element.** For each $i$, search $a[i+1..n-1]$ for $a[i]$. With no duplicate every search is unsuccessful, so the comparisons add up to
>
>    $$
>    \begin{aligned}
>    &(n-1) + (n-2) + \dots + 1\\
>    &\quad= \frac{n(n-1)}{2},
>    \end{aligned}
>    $$
>
>    worst case $\Theta(n^2)$ time and $\Theta(1)$ auxiliary space. For $n = 8$ that is 28 comparisons.
> 2. **Sort first.** After sorting, equal values are neighbours, so one pass comparing $a[i]$ with $a[i+1]$ finishes the job: $\Theta(n \log n)$ time for the sort plus $n - 1$ comparisons. Sorting in place changes the caller's array, which an interviewer may ask about.
> 3. **Hash set.** Insert the elements one by one into a [hash set](/hashing#in-practice) and stop when an element is already there: expected $\Theta(n)$ time, but $\Theta(n)$ extra space.
> 4. This is the trade-off of the previous section in miniature: $n$ searches on $n$ elements is far more than $\log_2 n$ searches, so preparing the data pays off.

**Problem 2 (neighbours differ by at most 1).** In an array whose adjacent elements differ by at most 1, such as 8, 7, 6, 7, 6, 5, 4, 3, 2, 3, 4, 3, find the first occurrence of the key 3 with fewer probes than a linear search.

> [!SOLUTION] Show solution
>
> 1. If $a[i]$ differs from the key by $d$, each step to the right changes the value by at most 1, so the next $d - 1$ elements cannot equal the key. The search may jump to $i + d$.
> 2. Start at $i = 0$: $a[0] = 8$ and $d = |8 - 3| = 5$, so jump to $i = 5$.
> 3. $a[5] = 5$ and $d = 2$, so jump to $i = 7$.
> 4. $a[7] = 3$ is the key, found after 3 probes. A linear search examines 8 elements to reach index 7.
> 5. The jump never skips the first occurrence, because every skipped element provably differs from the key. The worst case is still $\Theta(n)$: when the values stay within 1 of the key, every jump has length 1.

All of these searches leave the sorted case without a guarantee better than $\Theta(\sqrt{n})$. The [next chapter](/binary-search) closes that gap: binary search halves the range at every probe and needs at most $\lfloor \log_2 n \rfloor + 1$ probes, 4 for an array of 8 elements, and it is the base of a whole family of searches on sorted data.

## Sources {#sources}

- Sequential search, the sentinel version and self-organizing files are treated in D. E. Knuth, The Art of Computer Programming, Volume 3: Sorting and Searching, 2nd edition (1998), in the section on sequential searching.
- The bound for move-to-front is from D. D. Sleator and R. E. Tarjan, "Amortized efficiency of list update and paging rules", Communications of the ACM 28(2), 1985.
- Jump search is analysed in B. Shneiderman, "Jump searching: a fast sequential search technique", Communications of the ACM 21(10), 1978.
- The $\log_2 \log_2 n$ average of interpolation search is from A. C. Yao and F. F. Yao, "The complexity of searching an ordered random table", 17th Symposium on Foundations of Computer Science, 1976, and Y. Perl, A. Itai and H. Avni, "Interpolation search: a log log N search", Communications of the ACM 21(7), 1978.
- The $\sqrt{n}$-jump variant is from Y. Perl and E. M. Reingold, "Understanding the complexity of interpolation search", Information Processing Letters 6(6), 1977.
