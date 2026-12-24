---
title: "Binary Search 3: First and Last Position of a Value and Searching a Rotated Array"
slug: "binary-search-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary searches that keep going after a hit: finding the first and last position of a value that repeats in a sorted array, and finding a value in a sorted list that has been rotated. Both run in logarithmic time."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 17
teaches: [lc34-find-first-and-last-position-of-element-in-sorted-array, lc33-search-in-rotated-sorted-array]
mentions: [binary-search, sorted-precondition, first-last-occurrence, search-insert-position]
prerequisites: [binary-search, binary-search-problems-2]
merged_from: []
---

Binary search keeps a range of positions that must contain the answer, asks one yes or no question about the middle position, and throws away the half that cannot hold the answer. The [binary search chapter](/binary-search) built this on a sorted array, proved it correct with a loop invariant, and showed that a search among a million values needs at most 20 probes. It also introduced the variants used here: the [first and last copy of a key](/binary-search#first-last), the [lower bound](/binary-search#lower-upper) and the [rotated array](/binary-search#rotated).

Two problems follow. The first asks for the first and last position of a value that may occur many times; the idea is to keep searching after a hit, with a yes or no question chosen so that its answers flip exactly once along the array. The second asks for a value in a sorted list that has been rotated; the idea is that at every probe one side of the list is still in order, and that side tells us where the key can be.

## First and last place of a value in a sorted array {#lc34}

Practise it on LeetCode: 34. Find First and Last Position of Element in Sorted Array.

The array `a` holds $n$ values in non-decreasing order, so equal values sit next to each other. Given a key, report the index of its first copy and the index of its last copy, counting from 0. If the key does not occur, report -1 for both. Our example is

`1 3 3 5 5 5 5 8 9 9 12`

with $n = 11$ and the key 5. The 5s sit at indices 3, 4, 5 and 6, so the answer is first 3 and last 6. To check your understanding, work out the answer for the key 9 before reading on: its copies sit at indices 8 and 9.

### Brute force {#lc34-brute}

Scan from the left until the key appears; that index is the first copy. Scan from the right until the key appears; that index is the last copy. Each scan may look at all $n$ values, for instance when the key is absent, so the work is up to $2n$ looks. That is $\Theta(n)$ time with $\Theta(1)$ extra space. The program below does exactly this. It never uses the fact that `a` is sorted, and that is the hint that something faster exists.

A tempting half measure is to run an ordinary binary search and, as soon as it lands on a copy, walk left and right along the equal values. On the example this is quick. It fails when the copies are many. Take ten values that are all 5. The first probe lands on index 4, the walk to the left looks at four more cells and the walk to the right at five more, so every cell is visited. With a million equal values the walks take about a million steps, which is $\Theta(n)$ again. The search itself has to find the boundary.

<details><summary>Brute force program</summary>

```c title="first_last_brute.c"
#include <stdio.h>

/* One scan from the left for the first, one from the right for the last. */
int first_pos_brute(const int a[], int n, int key)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] == key)
            return i;
    return -1;
}

int last_pos_brute(const int a[], int n, int key)
{
    int i;
    for (i = n - 1; i >= 0; i--)
        if (a[i] == key)
            return i;
    return -1;
}

int main(void)
{
    int a[] = {1, 3, 3, 5, 5, 5, 5, 8, 9, 9, 12};
    int f, l;
    f = first_pos_brute(a, 11, 5);
    l = last_pos_brute(a, 11, 5);
    printf("first %d, last %d\n", f, l);
    return 0;
}
```

```text output-of="first_last_brute.c"
first 3, last 6
```

</details>

### The key observation {#lc34-idea}

An ordinary binary search stops at whichever copy it happens to probe. To find a boundary we do not stop at a hit. Instead we ask a yes or no question about every index $i$ and look for the place where the answers change.

For the first copy the question is "is `a[i] < key`?". Because `a` is sorted, the answers read yes, yes, and so on, then no, no, and so on: they flip exactly once, and the first no is the first copy of the key. For the key 5 on our example the answer is yes at indices 0, 1 and 2 and no from index 3 onwards, so the first no is at index 3, where the first 5 sits.

For the last copy the question is "is `a[i] <= key`?". The answers flip once again, but now the first no comes just after the last copy. For the key 5 the answer is yes at indices 0 to 6 and no from index 7 onwards. The first no is at index 7, so the last 5 is one place to its left, at index 6.

Both searches therefore do the same job: find the first no on a line of yes and no answers. This is the lower-bound shape from the [binary search chapter](/binary-search#lower-upper) with two different questions. Two details make it work.

1. The range is half open: it holds the positions from `lo` up to but not including `hi`, and `hi` starts at $n$. This is needed because every answer may be yes, for example when the key is larger than every element, and then the first no is at index $n$, one past the end. Position `hi` is never read.
2. The invariant is that every index before `lo` answers yes and every index from `hi` onwards answers no. At the start both statements say nothing, and each step keeps them true. When `lo` reaches `hi` there is no index left to decide, and `lo` is the first no.

### The solution in C {#lc34-code}

The function below finds the last copy. The full program under it also contains `first_pos`, and the two differ in only two places. The lines of `last_pos` do the following.

- `lo = 0, hi = n` starts with the whole half-open range.
- `while (lo < hi)` runs as long as at least one index is undecided. When `lo == hi` the range is empty and `lo` is the first no.
- `mid = lo + (hi - lo) / 2` is the middle index, written so that the sum cannot overflow (see the [midpoint](/binary-search#midpoint) section). When the range is not empty, `mid` is smaller than `hi`, so `a[mid]` is a valid read.
- If `a[mid] <= key`, the answer at `mid` is yes. Every index up to `mid` is then a yes too, so the first no lies to the right and `lo = mid + 1`.
- Otherwise the answer is no. The index `mid` itself could be the first no, so it must stay in the range: `hi = mid`. Writing `mid - 1` here would throw the answer away.
- After the loop, `lo` is the first index with `a[lo] > key`, or $n$ if there is none. The last copy, if the key is present at all, is the index just before it. The code therefore checks `lo > 0` and `a[lo - 1] == key`. The test `lo > 0` stops the code from reading `a[-1]` when every element is larger than the key.

`first_pos` asks `a[mid] < key` instead of `a[mid] <= key`. After its loop the candidate is `lo` itself, so it checks `lo < n` and `a[lo] == key`; the test `lo < n` stops it from reading `a[n]` when every element is smaller than the key.

```c id="lc34-core"
/* a is sorted. Index of the rightmost key, or -1. */
int last_pos(const int a[], int n, int key)
{
    int lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] <= key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0 && a[lo - 1] == key)
        return lo - 1;
    return -1;
}
```

<details><summary>Full program</summary>

```c title="first_last.c"
#include <stdio.h>

/* a is sorted. Index of the leftmost key, or -1. */
int first_pos(const int a[], int n, int key)
{
    int lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < n && a[lo] == key)
        return lo;
    return -1;
}

/* a is sorted. Index of the rightmost key, or -1. */
int last_pos(const int a[], int n, int key)
{
    int lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] <= key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0 && a[lo - 1] == key)
        return lo - 1;
    return -1;
}

int main(void)
{
    int a[] = {1, 3, 3, 5, 5, 5, 5, 8, 9, 9, 12};
    int f, l;
    f = first_pos(a, 11, 5);
    l = last_pos(a, 11, 5);
    printf("first %d, last %d\n", f, l);
    return 0;
}
```

</details>

```text id="lc34-out" output-of="first_last.c"
first 3, last 6
```

<SeeLink src="verify/see/first_last.c" output="lc34-out" label="Step through this in See" />

On the example the program prints first 3, last 6, the same pair that the two scans of the brute force give.

<Quiz id="q1" />

### Trace on our example {#lc34-trace}

We follow `first_pos` first, with the key 5. It starts with `lo = 0` and `hi = 11`.

- Step 1: `mid = 5` and `a[mid] = 5`. The test `a[mid] < key` is false, so the answer here is no and `hi = 5`.
- Step 2: with `lo = 0` and `hi = 5`, `mid = 2` and `a[mid] = 3`. The test is true, so `lo = 3`.
- Step 3: with `lo = 3` and `hi = 5`, `mid = 4` and `a[mid] = 5`. The test is false, so `hi = 4`.
- Step 4: with `lo = 3` and `hi = 4`, `mid = 3` and `a[mid] = 5`. The test is false, so `hi = 3`.

Now `lo` and `hi` are both 3, so the range is empty and 3 is the first no. Since `a[3]` is 5, which is the key, the answer is 3.

Next `last_pos` with the same key, again from `lo = 0` and `hi = 11`.

- Step 1: `mid = 5` and `a[mid] = 5`. The test `a[mid] <= key` is true, so `lo = 6`.
- Step 2: with `lo = 6` and `hi = 11`, `mid = 8` and `a[mid] = 9`. The test is false, so `hi = 8`.
- Step 3: with `lo = 6` and `hi = 8`, `mid = 7` and `a[mid] = 8`. The test is false, so `hi = 7`.
- Step 4: with `lo = 6` and `hi = 7`, `mid = 6` and `a[mid] = 5`. The test is true, so `lo = 7`.

Now `lo` and `hi` are both 7, which is the first no. The last copy is at index 6, and `a[6]` is 5, so the answer is 6.

Finally, the key 4 does not occur. Every test `a[mid] < key` comes out the same as for the key 5, so `first_pos` ends with `lo = 3` again. But `a[3]` is 5, not 4, so the function returns -1. The full trace is below.

<details><summary>Trace of the run</summary>

```text id="lc34-trace"
first_pos(key 5): start lo=0 hi=11
 step 1: lo=0 hi=11 mid=5 a[mid]=5, a[mid] < key is no -> hi=5
 step 2: lo=0 hi=5 mid=2 a[mid]=3, a[mid] < key is yes -> lo=3
 step 3: lo=3 hi=5 mid=4 a[mid]=5, a[mid] < key is no -> hi=4
 step 4: lo=3 hi=4 mid=3 a[mid]=5, a[mid] < key is no -> hi=3
 stop: lo=hi=3, a[lo]=5, answer 3
last_pos(key 5): start lo=0 hi=11
 step 1: lo=0 hi=11 mid=5 a[mid]=5, a[mid] <= key is yes -> lo=6
 step 2: lo=6 hi=11 mid=8 a[mid]=9, a[mid] <= key is no -> hi=8
 step 3: lo=6 hi=8 mid=7 a[mid]=8, a[mid] <= key is no -> hi=7
 step 4: lo=6 hi=7 mid=6 a[mid]=5, a[mid] <= key is yes -> lo=7
 stop: lo=hi=7, a[lo-1]=5, answer 6
first_pos(key 4): start lo=0 hi=11
 step 1: lo=0 hi=11 mid=5 a[mid]=5, a[mid] < key is no -> hi=5
 step 2: lo=0 hi=5 mid=2 a[mid]=3, a[mid] < key is yes -> lo=3
 step 3: lo=3 hi=5 mid=4 a[mid]=5, a[mid] < key is no -> hi=4
 step 4: lo=3 hi=4 mid=3 a[mid]=5, a[mid] < key is no -> hi=3
 stop: lo=hi=3, a[lo]=5, answer -1
```

</details>

### Cost and edge cases {#lc34-cost}

**Time.** Let $m = hi - lo$ be the number of indices still undecided; at the start $m = n$. A step either sets `lo = mid + 1`, which leaves $hi - mid - 1$ indices, or sets `hi = mid`, which leaves $mid - lo$ indices. Since `mid` is $lo + \lfloor m/2 \rfloor$, both counts are at most $\lfloor m/2 \rfloor$. Halving a whole number again and again reaches 0 after at most $\lfloor \log_2 n \rfloor + 1$ steps. On our example $m$ takes the values 11, 5, 2, 1 and 0, which is four steps, as in the trace. Both searches together make at most $2(\lfloor \log_2 n \rfloor + 1)$ probes, so the time is $\Theta(\log n)$. For a million values that is 20 probes per search and 40 in all, against up to two million looks for the two scans.

**Space.** Only `lo`, `hi` and `mid` are stored, so the extra space is $\Theta(1)$.

**Edge cases.** These all give the right answer without special handling.

- One element. For the array holding only 5, the key 5 gives first 0 and last 0, and the key 4 gives -1 for both.
- All values equal. For four 5s the key 5 gives first 0 and last 3. This is the case that defeats the search-then-walk shortcut.
- Key below everything or above everything. For the array `1 2 3` the keys 0 and 4 both give -1. Here `lo` ends at 0 or at $n$, and the guards `lo > 0` and `lo < n` keep the code from reading outside the array.
- Key in a gap. For the array `4 4 7 9 9` the key 5 gives -1, while the key 9 gives first 3 and last 4: copies at the very end are found as well.
- Extreme keys. The key may be the largest int, `INT_MAX`. The code never computes `key + 1`, which would overflow, because `last_pos` asks `a[mid] <= key` directly.
- Empty array. With $n = 0$ we get `lo = hi = 0`, the loop does not run and both guards fail, so the answer is -1.

> [!NOTE] Interview corner
> **What to say aloud.** "A plain binary search stops at some copy of the key, so I keep searching after a hit. The first copy is the first index where `a[i] >= key`. The last copy is one before the first index where `a[i] > key`. Both are the first no on a line of yes and no answers, and I use a half-open range so that the case where nobody says no gives the answer $n$. Each search is $O(\log n)$ time and $O(1)$ space."
>
> **Follow-ups.** How many times does the key occur? It is `last - first + 1`, found in $O(\log n)$ time, and 0 when the key is absent. Where would the key be inserted? Run `first_pos` and skip the equality check: that is the [lower bound](/binary-search#lower-upper). What if the length of the array is unknown? Double a bound until it passes the key and then search inside it, which is [exponential search](/binary-search#exponential). The largest value that is at most the key is `a[lo - 1]` after the loop of `last_pos`.
>
> **Classic mistakes.** Returning as soon as `a[mid] == key`, which finds an arbitrary copy. Reading `a[lo]` when `lo` equals $n$, or `a[lo - 1]` when `lo` is 0. Mixing the closed template `hi = n - 1` with `hi = n`. Writing `hi = mid - 1` in the half-open version, which skips the answer, or `lo = mid`, which can loop forever. Computing the last copy as `first_pos(key + 1) - 1`, which overflows at `INT_MAX`. Expanding linearly from a hit. Forgetting the empty array.

<Quiz id="q2" />

<Quiz id="q3" />

## Find a value in a rotated sorted list {#lc33}

Practise it on LeetCode: 33. Search in Rotated Sorted Array.

A sorted list is **rotated** when its last $r$ values are moved to the front, keeping their order, for some unknown $r$ with $0 \le r < n$. Take the sorted list

`5 9 14 19 24 28 31 36 42 47`

and move its last four values to the front. The result is

`31 36 42 47 5 9 14 19 24 28`

The list climbs from 31 to 47, drops to 5 and climbs again to 28, so it consists of two sorted runs with one drop between them. Plain binary search goes wrong on it. Looking for 36, the first probe at index 4 finds 5, which is smaller than 36, so plain binary search moves right, but 36 sits at index 1.

The problem: the $n$ values are all different, they were sorted in increasing order and then rotated by an unknown $r$. Given a key, report its index, counting from 0, or -1 if it is not in the list. The search should take $O(\log n)$ time. Our example has $n = 10$. The key 9 is at index 5 and the key 40 is not in the list. Before reading on, find the answer for the key 36.

### Brute force {#lc33-brute}

Scan from the left and return the first index whose value equals the key. If the scan ends without a hit, the key is absent. In the worst case, when the key is missing or sits at the end, all $n$ values are looked at, so the time is $\Theta(n)$ and the extra space is $\Theta(1)$. With a million values that is up to a million looks, against about 20 for a binary search.

A second idea is to find the drop with a scan, restore the sorted order in the mind, and then use a plain binary search on the right run. The scan for the drop is already $\Theta(n)$, so this is no better.

<details><summary>Brute force program</summary>

```c title="rot_search_brute.c"
#include <stdio.h>

int rot_search_brute(const int a[], int n, int key)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] == key)
            return i;
    return -1;
}

int main(void)
{
    int a[] = {31, 36, 42, 47, 5, 9, 14, 19, 24, 28};
    int r;
    r = rot_search_brute(a, 10, 9);
    printf("9 is at index %d\n", r);
    return 0;
}
```

```text output-of="rot_search_brute.c"
9 is at index 5
```

</details>

### The key observation {#lc33-idea}

Pick any middle index. The list has only one drop, and it lies on one side of the middle or the other, so at least one of the two halves is sorted. The test that tells which one is `a[lo] <= a[mid]`. If it holds, the left half from `lo` to `mid` has no drop and is sorted. If it does not, the drop is in the left half, and the right half from `mid` to `hi` is sorted.

In our example the first probe has `lo = 0`, `hi = 9` and `mid = 4`, with `a[lo] = 31` and `a[mid] = 5`. Since 31 is larger than 5, the drop is between them and the right half, from index 4 to index 9, is sorted: it runs from 5 up to 28.

The values at the two ends of a sorted half say which keys it can hold. The key 9 lies between 5 and 28, so it can only be in the right half, and the left half is discarded. A key outside that range cannot be in the sorted half, so it can only be in the other half, and we keep that one. Either way one half is kept and the other is dropped, as in a plain binary search. To say it in an interview: one half is always sorted, and its two end values tell us whether the key can be in it.

The comparison must be `<=` and not `<`. When `lo` equals `mid`, the left half is the single element `a[lo]`, and a half with one element is sorted. Take the list `9 4` with `lo = 0`, `hi = 1` and the key 4. Here `mid = 0`, so `a[lo]` and `a[mid]` are both 9. With `<` the test is false, the code believes that the right half is the sorted one, finds that 4 is not above `a[mid]`, and discards the right half. The key 4 is never found, although it sits at index 1.

### The solution in C {#lc33-code}

The search keeps a closed range from `lo` to `hi`, both included, so it starts with `hi = n - 1` and runs while `lo <= hi`. In each round it does the following.

- It computes `mid` with the overflow-safe formula and returns it at once if `a[mid] == key`. This check comes first, which is why the range tests below can leave `a[mid]` out.
- If `a[lo] <= a[mid]`, the left half is sorted. The key belongs to it when `a[lo] <= key && key < a[mid]`. The left end is included because `a[lo]` has not been compared with the key, and the right end is excluded because `a[mid]` has. In that case `hi = mid - 1`; otherwise `lo = mid + 1`.
- Otherwise the right half is sorted. The key belongs to it when `a[mid] < key && key <= a[hi]`, with `a[hi]` included and `a[mid]` excluded. In that case `lo = mid + 1`; otherwise `hi = mid - 1`.
- When `lo` passes `hi` the range is empty and the function returns -1.

```c id="lc33-core"
int rot_search(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        /* if a[lo] <= a[mid], lo..mid is sorted */
        if (a[lo] <= a[mid]) {
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {   /* mid..hi is sorted */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="rot_search.c"
#include <stdio.h>

/* a holds distinct values: a sorted array that was rotated
   (its last r values moved to the front). Returns the
   index of key, or -1. */
int rot_search(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        /* if a[lo] <= a[mid], lo..mid is sorted */
        if (a[lo] <= a[mid]) {
            if (a[lo] <= key && key < a[mid])
                hi = mid - 1;
            else
                lo = mid + 1;
        } else {   /* mid..hi is sorted */
            if (a[mid] < key && key <= a[hi])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
    }
    return -1;
}

int main(void)
{
    int a[] = {31, 36, 42, 47, 5, 9, 14, 19, 24, 28};
    int r;
    r = rot_search(a, 10, 9);
    printf("9 is at index %d\n", r);
    return 0;
}
```

</details>

```text id="lc33-out" output-of="rot_search.c"
9 is at index 5
```

<SeeLink src="verify/see/rot_search.c" output="lc33-out" label="Step through this in See" />

On the example the program prints that 9 is at index 5, the same answer as the scan in the brute force.

<Quiz id="q4" />

### Trace on our example {#lc33-trace}

We search for the key 9 in the list `31 36 42 47 5 9 14 19 24 28`, starting with `lo = 0` and `hi = 9`.

- Step 1: `mid = 4`, with `a[lo] = 31`, `a[mid] = 5` and `a[hi] = 28`. Since 31 is larger than 5, the right half is sorted, and its range is above 5 and up to 28. The key 9 is inside that range, so `lo = 5`.
- Step 2: with `lo = 5` and `hi = 9`, `mid = 7`, `a[lo] = 9` and `a[mid] = 19`. Now `a[lo] <= a[mid]`, so the left half is sorted, with the range from 9 up to but not including 19. The key 9 is inside it, so `hi = 6`.
- Step 3: with `lo = 5` and `hi = 6`, `mid = 5` and `a[mid]` is 9. This equals the key, so the function returns 5.

The ranges held 10, then 5, then 2 values, and the key was found in the third step. The key 36 is even quicker. Step 1 is the same as above, but 36 is not in the range above 5 and up to 28, so `hi = 3`. Step 2 then has `mid = 1`, and `a[1]` is 36, so the answer is 1.

Now the key 40, which is not in the list. Step 1 again discards the right half and sets `hi = 3`. In step 2, `lo = 0`, `hi = 3` and `mid = 1`, with `a[lo] = 31` and `a[mid] = 36`, so the left half is sorted, with the range from 31 up to but not including 36. The key 40 is outside it, so `lo = 2`. In step 3, `lo = 2`, `hi = 3` and `mid = 2`, and the left half is the single value 42, so its range from 42 up to but not including 42 is empty and `lo = 3`. In step 4, `lo = hi = 3`, `mid = 3`, the range holds only 47, and `lo = 4`. Now `lo` is larger than `hi`, the range is empty, and the function returns -1. Every value that was removed was removed by a range test that it failed. The full trace is below.

<details><summary>Trace of the run</summary>

```text id="lc33-trace"
rot_search(key 9): start lo=0 hi=9
 step 1: lo=0 hi=9 mid=4 a[lo]=31 a[mid]=5 a[hi]=28, mid..hi sorted, key in (5,28] is yes -> lo=5
 step 2: lo=5 hi=9 mid=7 a[lo]=9 a[mid]=19 a[hi]=28, lo..mid sorted, key in [9,19) is yes -> hi=6
 step 3: lo=5 hi=6 mid=5 a[lo]=9 a[mid]=9 a[hi]=14 -> a[mid] == key, return 5
rot_search(key 36): start lo=0 hi=9
 step 1: lo=0 hi=9 mid=4 a[lo]=31 a[mid]=5 a[hi]=28, mid..hi sorted, key in (5,28] is no -> hi=3
 step 2: lo=0 hi=3 mid=1 a[lo]=31 a[mid]=36 a[hi]=47 -> a[mid] == key, return 1
rot_search(key 40): start lo=0 hi=9
 step 1: lo=0 hi=9 mid=4 a[lo]=31 a[mid]=5 a[hi]=28, mid..hi sorted, key in (5,28] is no -> hi=3
 step 2: lo=0 hi=3 mid=1 a[lo]=31 a[mid]=36 a[hi]=47, lo..mid sorted, key in [31,36) is no -> lo=2
 step 3: lo=2 hi=3 mid=2 a[lo]=42 a[mid]=42 a[hi]=47, lo..mid sorted, key in [42,42) is no -> lo=3
 step 4: lo=3 hi=3 mid=3 a[lo]=47 a[mid]=47 a[hi]=47, lo..mid sorted, key in [47,47) is no -> lo=4
 stop: lo=4 > hi=3, return -1
trace matches the real functions: yes
```

</details>

### Cost and edge cases {#lc33-cost}

**Time.** Let $L = hi - lo + 1$ be the number of values in the range. Every round either returns or keeps one side of `mid` and drops `mid` with the other side. The left side has $\lfloor (L-1)/2 \rfloor$ values and the right side has $\lceil (L-1)/2 \rceil$, and both are at most $\lfloor L/2 \rfloor$. So the range at least halves each round and becomes empty after at most $\lfloor \log_2 n \rfloor + 1$ rounds. For $n = 10$ that is 4 rounds, and the search for the key 40 above used all four. For a million values it is 20 rounds. Each round does a few comparisons, so the time is $\Theta(\log n)$ in the worst case.

**Space.** Only `lo`, `hi` and `mid` are stored, so the extra space is $\Theta(1)$.

**Edge cases.** The code handles all of these without a special case.

- One element. For the list holding only 7, the key 7 gives index 0 and the key 3 gives -1.
- Two elements. For the list `9 4` the key 4 gives index 1 and the key 9 gives index 0. This is the case in which `lo` equals `mid`, and it is why the comparison is `<=`. For the list `4 9`, which is not rotated, the key 9 gives index 1.
- The drop near the end. For `2 3 4 5 6 7 1` the key 1 gives index 6.
- A rotation with the drop in the middle. For `5 6 7 1 2 3 4` the key 1 gives index 3, the key 4 gives index 6 and the key 5 gives index 0.
- A list that was not rotated at all. For `1 2 3 4 5` the key 5 gives index 4 and the key 6 gives -1. The code needs no change, because then `a[lo] <= a[mid]` holds in every round and the search is an ordinary binary search.
- Extreme values. The code only compares values and never adds them, so the smallest and largest int cause no overflow.
- Empty list. With $n = 0$ we get `hi = -1`, the loop does not run and the answer is -1.

> [!NOTE] Interview corner
> **What to say aloud.** "The list is two sorted runs with one drop, so at every middle one side is sorted. I test `a[lo] <= a[mid]` to see which side. If the key lies inside the range of the sorted side I go there, otherwise I go to the other side. The values are distinct, so this is $O(\log n)$ time and $O(1)$ space. Let me check a list of one element, a list of two elements and a list that is not rotated."
>
> **Follow-ups.** What if values may repeat? When `a[lo]`, `a[mid]` and `a[hi]` are all equal, the test cannot tell which side is sorted. The lists `2 2 2 3 2` and `2 3 2 2 2` show this, since the 3 is on a different side in each. The code can then only shrink the range by one value at one end, so the worst case becomes $O(n)$, as the [rotated array section](/binary-search#rotated) explains.
>
> **Classic mistakes.** Writing `a[lo] < a[mid]` instead of `<=`, which fails when `lo` equals `mid`, for example on two elements. Using the wrong ends in the range tests: the key may equal `a[lo]`, so the left test must include `a[lo]`, and it may equal `a[hi]`, so the right test must include `a[hi]`. Forgetting to test `a[mid] == key` first. Comparing the key only with `a[mid]`, as in a plain search. Skipping the tests with a list that was not rotated and with a list of two elements. Assuming distinct values when the problem does not promise them.

> [!STRUX] Practice in Strux
> - [Binary search: first occurrence](strux:topic/binary-first) has a preset with a run of copies; predict the index it returns before playing.
> - [Binary search: last occurrence](strux:topic/binary-last) works on the same data; compare where the two searches stop.
> - [Search a rotated sorted array](strux:topic/binary-rotated) has presets for a key before the drop, after the drop and absent; predict which half is kept at the first probe.

<Quiz id="q5" />

<Quiz id="q6" />

## What both searches rely on {#reliance}

Both searches work because each step asks a question whose answer lets half of the range be discarded for certain. In the first problem the question is chosen so that the answers flip once along a sorted array, which turns "find a boundary" into "find the first no". In the second problem the array is not sorted as a whole, but the question "which half is sorted, and is the key inside its range?" still removes one half whatever the rotation is.

A last exercise: use the two searches of the first problem to count how many times a key occurs, and check your function on the array that is all 5s and on a key that is absent. Then run the rotated search by hand on a list of two elements, once rotated and once not, for each of the two keys.
