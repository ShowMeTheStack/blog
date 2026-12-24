---
title: "Binary Search 1: Classic Sorted Array Search, First Position Not Smaller Than Target and More"
slug: "binary-search-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three binary search problems solved with one halving loop: finding a value in a sorted array, finding the place where a value belongs, and finding the first broken build when only a slow test is available."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 15
teaches: [lc704-binary-search, lc35-search-insert-position, lc278-first-bad-version]
mentions: [binary-search, sorted-precondition, first-last-occurrence, search-insert-position]
prerequisites: [binary-search]
merged_from: []
---

Binary search keeps a range of positions that can still hold the answer and halves it with one comparison per round. The chapter on [binary search](/binary-search) built the idea from a loop invariant, showed that the midpoint must be written as `lo + (hi - lo) / 2`, and proved that a range of $n$ positions needs at most $\lfloor \log_2 n \rfloor + 1$ probes. This chapter uses that loop on three small problems: finding a value in a sorted array, finding the place where a value belongs, and finding the first broken build in a numbered list of builds that you can only test one at a time.

## How to recognise this pattern {#recognise}

Several signs in a problem statement point to binary search.

- The data is sorted and the task is to find a value or the position where a value would go.
- The answer is the first place where a yes or no question changes from "no" to "yes". Such a question is called monotone: every answer before some point is "no", every answer from that point on is "yes". The data does not have to exist as an array; a function that answers the question is enough.
- The range of candidates is huge, or the value is hidden and you may only ask questions about a candidate.
- The expected running time is $O(\log n)$, or a bound such as a million candidates in about twenty steps.

When the data is unsorted and no monotone question can be asked, the halving argument has nothing to stand on, and another pattern is needed.

The three problems use two loop shapes. Shape A keeps both ends inside the range (`hi = n - 1`, loop while `lo <= hi`) and removes `mid` on both sides; it fits a search that can stop the moment it hits the key. Shape B keeps a half-open range (`hi = n`, loop while `lo < hi`) and either moves `lo` past `mid` or pulls `hi` down to `mid`; it fits a search for the first place where a test becomes true. Problem 1 uses shape A, and problems 2 and 3 use shape B.

## Find a value in a sorted array {#lc704}

Practise it on LeetCode: 704. Binary Search.

An array `a` holds $n$ numbers in increasing order. Given a number `key`, return an index `i` with `a[i]` equal to `key`, or $-1$ when `key` is not in the array. The search has to take $O(\log n)$ time.

Our example is the array 2, 5, 8, 12, 16, 23, 38, 56, 72, 91 with $n = 10$. The key 23 sits at index 5, and the key 40 is absent, so the answers are 5 and $-1$.

### Brute force {#lc704-brute}

The direct method scans from the left and compares every element with the key until it finds a match or reaches the end. The key 23 is found after looking at 6 elements, and the key 40 costs all 10 comparisons. In the worst case the scan makes $n$ comparisons, so an array of a million elements may need a million of them, and a thousand lookups in that array may need a billion. The scan never uses the fact that the array is sorted.

<details><summary>Brute force program</summary>

```c title="find_sorted_brute.c"
#include <stdio.h>

/* brute force: look at every element from the left */
int find_sorted_brute(const int a[], int n, int key)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] == key)
            return i;
    return -1;
}

int main(void)
{
    int a[10] = {2, 5, 8, 12, 16, 23, 38, 56, 72, 91};
    printf("key 23 at index %d\n", find_sorted_brute(a, 10, 23));
    printf("key 40 at index %d\n", find_sorted_brute(a, 10, 40));
    return 0;
}
```

```text output-of="find_sorted_brute.c"
key 23 at index 5
key 40 at index -1
```

</details>

### The key observation {#lc704-idea}

Look at the element in the middle. Because the array is sorted, a middle element smaller than the key tells us that it and everything to its left are smaller than the key, so none of them can be the answer and the whole left part can be thrown away. A middle element larger than the key rules out the right part in the same way. One comparison removes at least half of the remaining positions.

The invariant that makes this precise is: if the key is in the array, it is in `a[lo..hi]`. It holds at the start, when `lo` is 0 and `hi` is $n - 1$. Each round keeps it true while the range shrinks, and an empty range then proves that the key is absent. Each round also removes at least `mid` itself, so the loop ends.

### The solution in C {#lc704-code}

The code follows the invariant line by line. The function starts with `lo = 0` and `hi = n - 1`, so the range is the whole array with both ends included. The condition `lo <= hi` says the range still holds at least one position; a range with `lo` equal to `hi` holds exactly one position and must still be examined, which is why the loop uses `<=`. The midpoint `lo + (hi - lo) / 2` always lies between `lo` and `hi` and cannot overflow, unlike `(lo + hi) / 2`. If `a[mid]` equals the key the function returns `mid`. If `a[mid]` is smaller, the answer can only be to the right, so `lo` becomes `mid + 1`; otherwise `hi` becomes `mid - 1`. When the range becomes empty the function returns $-1$.

```c title="find_sorted.c"
#include <stdio.h>

/* a[0..n-1] is sorted; return an index holding key, or -1 */
int find_sorted(const int a[], int n, int key)
{
    int lo = 0, hi = n - 1, mid;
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

int main(void)
{
    int a[10] = {2, 5, 8, 12, 16, 23, 38, 56, 72, 91};
    printf("key 23 at index %d\n", find_sorted(a, 10, 23));
    printf("key 40 at index %d\n", find_sorted(a, 10, 40));
    return 0;
}
```

```text id="lc704-out" output-of="find_sorted.c"
key 23 at index 5
key 40 at index -1
```

<SeeLink src="verify/see/find_sorted.c" output="lc704-out" label="Step through this in See" />

### Trace on our example {#lc704-trace}

The trace below shows every round for the keys 23 and 40, and the sentences here follow it for 23. In round 1 the range is 0 to 9 and `mid` is 4, where the array holds 16. This is smaller than 23, so positions 0 to 4 are dropped and `lo` becomes 5. In round 2 the range is 5 to 9 and `mid` is 7, where the array holds 56. This is larger than 23, so `hi` becomes 6. In round 3 the range is 5 to 6 and `mid` is 5, where the array holds 23, so the function returns 5. That took 3 probes against 6 for the scan.

The key 40 takes all four rounds. The sizes of the range are 10, 5, 2 and 1, and the last probe, at index 6, finds 38, which is smaller than 40. Then `lo` becomes 7 while `hi` is 6, the range is empty and the function returns $-1$.

<details><summary>Trace of the run</summary>

```text id="lc704-trace" output-of="find_sorted_trace.c"
round 1: lo=0 hi=9 mid=4 a[mid]=16 -> smaller than 23, lo = 5
round 2: lo=5 hi=9 mid=7 a[mid]=56 -> bigger than 23, hi = 6
round 3: lo=5 hi=6 mid=5 a[mid]=23 -> equal to 23, return 5
key 23 at index 5
round 1: lo=0 hi=9 mid=4 a[mid]=16 -> smaller than 40, lo = 5
round 2: lo=5 hi=9 mid=7 a[mid]=56 -> bigger than 40, hi = 6
round 3: lo=5 hi=6 mid=5 a[mid]=23 -> smaller than 40, lo = 6
round 4: lo=6 hi=6 mid=6 a[mid]=38 -> smaller than 40, lo = 7
end: lo=7 hi=6, the range is empty
key 40 at index -1
```

</details>

### Cost and edge cases {#lc704-cost}

Each round that does not find the key leaves at most half of the positions. A range of $m$ positions becomes a range of at most $\lfloor m/2 \rfloor$ positions, because `mid` is removed together with one side and the larger side has at most $\lfloor m/2 \rfloor$ positions. After $r$ rounds at most $\lfloor n / 2^r \rfloor$ positions remain, and the loop stops when none remain, so there are at most $\lfloor \log_2 n \rfloor + 1$ rounds. For $n = 10$ this is 4, which the key 40 reaches. For $n = 1000$ it is 10, for $n = 10^6$ it is 20, and for $n = 2^{31} - 1$ it is 31. The running time is $O(\log n)$, and the loop uses only `lo`, `hi` and `mid`, so the extra space is $O(1)$.

Edge cases follow from the same loop.

- Empty array: `hi` is $-1$, the loop never starts and the answer is $-1$.
- One element: `lo` and `hi` are both 0, so the single element is compared. With `lo < hi` as the loop condition the array 5 searched for the key 5 would return $-1$.
- A key below every element or above every element: the range shrinks to the left edge or the right edge and becomes empty.
- Repeated values: any index holding the key is a correct answer. For five copies of 7 the function returns index 2, the middle, while the scan returns 0. Asking for the first or last copy needs the loop of the [first and last occurrence](/binary-search#first-last) section.
- Negative numbers need no special handling, because only comparisons are used.
- Large indices: `lo + (hi - lo) / 2` avoids the overflow that `(lo + hi) / 2` causes when `lo + hi` passes the largest `int`.

> [!NOTE] Interview corner
> **What to say aloud.** "The array is sorted, so I binary search. My invariant is that the key, if present, lies in `a[lo..hi]`. I compute `mid` as `lo + (hi - lo) / 2` to avoid overflow. If `a[mid]` equals the key I return it; if it is smaller I set `lo = mid + 1`; otherwise `hi = mid - 1`. An empty range means the key is absent, so I return $-1$."
>
> **Usual follow-ups.** The first or last copy of a key; a recursive version, whose stack depth is about $\log_2 n$; the number of copies, which is the difference of two [bounds](/binary-search#lower-upper); a rotated array, covered in the [rotated array](/binary-search#rotated) section; and the same loop on a linked list, which stays $O(n)$ because the middle node cannot be reached directly.
>
> **Classic mistakes.** Writing `while (lo < hi)` in this shape, which skips a final one-element range; setting `lo = mid` or `hi = mid`, which can loop forever; starting with `hi = n`, which reads `a[n]`; computing `(lo + hi) / 2`; and running the search on an unsorted array.

<Quiz id="q1" />

## Where does this value belong {#lc35}

Practise it on LeetCode: 35. Search Insert Position.

An array `a` holds $n$ numbers in increasing order, and repeated values are allowed. Given `key`, return the first index at which `key` can be inserted so that the array stays sorted. This is the index of the first element that is not smaller than `key`, or $n$ when every element is smaller.

Our example is 3, 7, 7, 12, 18, 25, 31 with $n = 7$. The key 9 goes at index 3, in front of 12. The key 7 goes at index 1, in front of the first copy of 7. The key 40 is larger than everything, so it goes at index 7, at the end.

### Brute force {#lc35-brute}

Scan from the left and return the first index `i` with `a[i] >= key`, or $n$ if the scan runs off the end. It makes up to $n$ comparisons, for example 7 for the key 40, and it ignores that the array is sorted.

<details><summary>Brute force program</summary>

```c title="insert_pos_brute.c"
#include <stdio.h>

/* brute force: the first element that is not smaller than key */
int insert_pos_brute(const int a[], int n, int key)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] >= key)
            return i;
    return n;
}

int main(void)
{
    int a[7] = {3, 7, 7, 12, 18, 25, 31};
    printf("key 9 goes at index %d\n", insert_pos_brute(a, 7, 9));
    printf("key 7 goes at index %d\n", insert_pos_brute(a, 7, 7));
    printf("key 40 goes at index %d\n", insert_pos_brute(a, 7, 40));
    return 0;
}
```

```text output-of="insert_pos_brute.c"
key 9 goes at index 3
key 7 goes at index 1
key 40 goes at index 7
```

</details>

### The key observation {#lc35-idea}

Define the test "`a[i] >= key`". For a sorted array it is false for some prefix of the array and true from some index onward, as in the sequence false, false, false, true, true, true, true for the key 9. The answer is the first index where the test is true. This is the lower bound from the [lower and upper bound](/binary-search#lower-upper) section of the binary search chapter.

The answer can be $n$, when the test is false everywhere, so the range of candidates is `lo` to `hi` with `hi` starting at $n$. The invariant is that everything left of `lo` is smaller than `key` and everything from `hi` on is not smaller. If `a[mid] < key`, then `mid` and everything before it is smaller, so the answer is at `mid + 1` or later. Otherwise `mid` may itself be the answer, so `hi` becomes `mid`. When `lo` equals `hi` the two regions touch, and that index is the answer.

### The solution in C {#lc35-code}

The loop runs while `lo < hi`. With `mid` rounded down, `mid` is always less than `hi` while the range is not empty, so `a[mid]` is a valid read even though `hi` starts at $n$. Both updates shrink the range: `lo = mid + 1` raises `lo`, and `hi = mid` lowers `hi` below its old value. Each round makes one comparison, and the function returns `lo`.

```c title="insert_pos.c"
#include <stdio.h>

/* a[0..n-1] is sorted; return the first index i with
   a[i] >= key, or n if there is none: the place where key
   can be inserted to keep the array sorted */
int insert_pos(const int a[], int n, int key)
{
    int lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[7] = {3, 7, 7, 12, 18, 25, 31};
    printf("key 9 goes at index %d\n", insert_pos(a, 7, 9));
    printf("key 7 goes at index %d\n", insert_pos(a, 7, 7));
    printf("key 40 goes at index %d\n", insert_pos(a, 7, 40));
    return 0;
}
```

```text id="lc35-out" output-of="insert_pos.c"
key 9 goes at index 3
key 7 goes at index 1
key 40 goes at index 7
```

<SeeLink src="verify/see/insert_pos.c" output="lc35-out" label="Step through this in See" />

### Trace on our example {#lc35-trace}

For the key 9 the trace starts with `lo` equal to 0 and `hi` equal to 7. In round 1, `mid` is 3 and the array holds 12 there, which is not smaller than 9, so `hi` becomes 3. In round 2 the range is 0 to 3 and `mid` is 1, where the array holds 7. This is smaller than 9, so `lo` becomes 2. In round 3 the range is 2 to 3 and `mid` is 2, where the array again holds 7, so `lo` becomes 3. Now `lo` and `hi` are both 3, the loop ends and the function returns 3. The number of positions between `lo` and `hi` went 7, 3, 1, 0.

For the key 7 the test `a[mid] < key` is false whenever `a[mid]` equals 7, so `hi` keeps moving down to the first copy and the answer is 1. For the key 40 every comparison says "smaller", so `lo` keeps moving right until it reaches 7.

<details><summary>Trace of the run</summary>

```text id="lc35-trace" output-of="insert_pos_trace.c"
round 1: lo=0 hi=7 mid=3 a[mid]=12 -> not smaller than 9, hi = 3
round 2: lo=0 hi=3 mid=1 a[mid]=7 -> smaller than 9, lo = 2
round 3: lo=2 hi=3 mid=2 a[mid]=7 -> smaller than 9, lo = 3
end: lo=3 hi=3, return 3
key 9 goes at index 3
```

</details>

### Cost and edge cases {#lc35-cost}

Each round replaces a range of $m$ positions by at most $\lfloor m/2 \rfloor$ positions, since `hi = mid` leaves $\lfloor m/2 \rfloor$ and `lo = mid + 1` leaves $m - \lfloor m/2 \rfloor - 1$, which is no larger. The loop ends when the range is empty, so there are at most $\lfloor \log_2 n \rfloor + 1$ rounds. For $n = 7$ that is 3, which matches the trace. Time is $O(\log n)$ and space is $O(1)$.

Edge cases are handled by the choice of range.

- Empty array: `lo` and `hi` are both 0, the loop does not run and the answer is 0.
- Every element smaller than the key: the answer is $n$, which is why `hi` starts at $n$ and not $n - 1$.
- Key smaller than every element: the answer is 0.
- Repeated values: the answer is the first copy. For five copies of 7, the key 7 gives 0 and the key 8 gives 5.
- Negative values and large indices need nothing special; the midpoint is written as before.

> [!NOTE] Interview corner
> **What to say aloud.** "I want the first index with `a[i] >= key`, which is a lower bound. I use a half-open range with `hi = n`, since inserting at the end is allowed. If `a[mid] < key` I move past `mid`; otherwise `mid` stays as a candidate and I set `hi = mid`."
>
> **Usual follow-ups.** The upper bound, with the test `a[mid] <= key`, and the number of copies of a key as upper minus lower; the first and last position of a key; the same search on a sorted array of strings; and the cost of really inserting into an array, which is $O(n)$ because the later elements must shift.
>
> **Classic mistakes.** Starting with `hi = n - 1`, so the answer $n$ can never be returned; setting `lo = mid`, which loops forever when `mid` is rounded down; mixing `<` and `<=`, which returns the index after the copies; and returning $-1$ for a missing key, when the problem asks for a position.

<Quiz id="q2" />

<Quiz id="q3" />

## The first broken build {#lc278}

Practise it on LeetCode: 278. First Bad Version.

Builds of a program are numbered 1 to $n$. From some build on, every build is broken, because a bug got in and was never fixed, and the last build $n$ is known to be broken. You cannot look inside a build. You can only call `is_bad(v)`, which runs the whole test suite and tells you whether build `v` is broken, so every call is expensive. Find the first broken build with as few calls as possible.

In our example $n = 20$ and builds 13 and later are broken, so the answer is 13.

### Brute force {#lc278-brute}

Call `is_bad(1)`, `is_bad(2)` and so on until one call says "broken". The loop stops at the first broken build, and build $n$ needs no call because it is known to be broken. In the worst case this makes $n - 1$ calls, which is 19 for $n = 20$, and about a million for a million builds. In our example it asks about builds 1 to 13, which is 13 calls.

<details><summary>Brute force program</summary>

```c title="first_bad_brute.c"
#include <stdio.h>

int bad_from_b;    /* versions bad_from_b, bad_from_b + 1, ... are bad */

int is_bad_b(int v)
{
    return v >= bad_from_b;
}

/* brute force: ask about version 1, 2, 3, ... until one is bad */
int first_bad_brute(int n)
{
    int v;
    for (v = 1; v < n; v++)
        if (is_bad_b(v))
            return v;
    return n;
}

int main(void)
{
    bad_from_b = 13;
    printf("first bad version %d\n", first_bad_brute(20));
    return 0;
}
```

```text output-of="first_bad_brute.c"
first bad version 13
```

</details>

### The key observation {#lc278-idea}

The answers of `is_bad` are monotone: broken builds follow good builds without a gap, so the sequence reads good, good, ..., good, broken, broken, ..., broken. This is the "first place where a test becomes true" of the previous problem, but there is no array. The test itself plays the role of the array, and the build numbers are the indices.

If build `mid` is broken, then the first broken build is `mid` or an earlier one, so `hi` becomes `mid`. If `mid` is good, then every build up to `mid` is good, and `lo` becomes `mid + 1`. The loop runs while `lo < hi`, and the answer is `lo` when the range has one build left. Since build $n$ is broken, `hi = n` is always a valid candidate and the function never asks about it.

### The solution in C {#lc278-code}

The key part of the program is the function `first_bad`, together with a small `is_bad` that counts how many times it is called. The call counter lets the program report the cost. The structure is the one of the previous problem: `lo` starts at 1 and `hi` at $n$, `mid` is computed as `lo + (hi - lo) / 2`, and each round makes exactly one call to `is_bad`. A second call per round would double the cost without adding information, because the result of the first call is used in both branches of the `if`. The full program with its `main` is in the box below the key part, together with its output.

```c id="lc278-core"
int bad_from;     /* versions bad_from, bad_from + 1, ... are bad */
int calls = 0;    /* how many times we asked */

int is_bad(int v)
{
    calls++;
    return v >= bad_from;
}

/* versions 1..n, version n is bad; return the first bad one */
int first_bad(int n)
{
    int lo = 1, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (is_bad(mid))
            hi = mid;           /* mid may be the first bad one */
        else
            lo = mid + 1;       /* mid is good, so is all before it */
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="first_bad.c"
#include <stdio.h>

int bad_from;     /* versions bad_from, bad_from + 1, ... are bad */
int calls = 0;    /* how many times we asked */

int is_bad(int v)
{
    calls++;
    return v >= bad_from;
}

/* versions 1..n, version n is bad; return the first bad one */
int first_bad(int n)
{
    int lo = 1, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (is_bad(mid))
            hi = mid;           /* mid may be the first bad one */
        else
            lo = mid + 1;       /* mid is good, so is all before it */
    }
    return lo;
}

int main(void)
{
    int r;
    bad_from = 13;
    r = first_bad(20);
    printf("first bad version %d after %d calls\n", r, calls);
    return 0;
}
```

</details>

```text id="lc278-out" output-of="first_bad.c"
first bad version 13 after 4 calls
```

<SeeLink src="verify/see/first_bad.c" output="lc278-out" label="Step through this in See" />

### Trace on our example {#lc278-trace}

The trace follows the candidates for the first broken build. In round 1 the candidates are 1 to 20 and `mid` is 10, which is good, so `lo` becomes 11 and 10 candidates remain. In round 2 `mid` is 15, which is broken, so `hi` becomes 15 and 5 candidates remain. In round 3 `mid` is 13, which is broken, so `hi` becomes 13 and 3 candidates remain. In round 4 `mid` is 12, which is good, so `lo` becomes 13. Now `lo` and `hi` are both 13, so the function returns 13 after 4 calls, compared with 13 calls for the scan.

<details><summary>Trace of the run</summary>

```text id="lc278-trace" output-of="first_bad_trace.c"
round 1: lo=1 hi=20 mid=10 is_bad(mid)=0 -> lo = 11
round 2: lo=11 hi=20 mid=15 is_bad(mid)=1 -> hi = 15
round 3: lo=11 hi=15 mid=13 is_bad(mid)=1 -> hi = 13
round 4: lo=11 hi=13 mid=12 is_bad(mid)=0 -> lo = 13
end: lo=13 hi=13, return 13
first bad version 13 after 4 calls
```

</details>

### Cost and edge cases {#lc278-cost}

The number of candidates goes 20, 10, 5, 3, 1. Each round replaces $m$ candidates by at most $\lceil m/2 \rceil$, so after $r$ rounds at most $\lceil n / 2^r \rceil$ remain, and one candidate is left when $2^r \ge n$. The function therefore makes at most $\lceil \log_2 n \rceil$ calls, which is 5 for $n = 20$ and 4 in our run. For $n = 100$ the bound is 7, for $n = 10^6$ it is 20, and for $n = 2^{31} - 1$ it is 31. The time is $O(\log n)$ calls and the space is $O(1)$.

Edge cases:

- $n = 1$: the loop never starts, the answer is 1 and no call is made.
- Every build broken, so the answer is 1: `hi` keeps moving down to 1.
- Only the last build broken, so the answer is $n$: `lo` keeps moving up to $n$.
- Large $n$: when $n$ is close to the largest `int`, `lo + hi` can pass that limit, so `(lo + hi) / 2` is wrong and `lo + (hi - lo) / 2` is safe.

> [!NOTE] Interview corner
> **What to say aloud.** "Each call is expensive, so I minimise the number of calls. The test is monotone, so I binary search on the build number. If `mid` is broken the answer is `mid` or earlier and I set `hi = mid`; otherwise I set `lo = mid + 1`. I compute `mid` as `lo + (hi - lo) / 2` because $n$ can be close to the largest `int`."
>
> **Usual follow-ups.** `git bisect` does exactly this over a history of commits. If the last build is not known to be broken, test it first. If the test is flaky and not monotone, binary search can fail. If $n$ is unknown, double a probe index until it is broken and then search inside the last doubling, as in [exponential search](/binary-search#exponential).
>
> **Classic mistakes.** `(lo + hi) / 2` overflow; `hi = mid - 1` in the broken case, which skips the answer; `while (lo <= hi)` together with `hi = mid`, which never ends when `lo` equals `hi`; and calling `is_bad` more than once per round.

<Quiz id="q4" />

## One loop, three questions {#shapes}

All three problems keep a range that must contain the answer and shrink it by half with one comparison. Finding a value in a sorted array uses a closed range and stops when it hits the key; the loop ends with $-1$ when the range is empty. Finding an insertion place uses a half-open range whose upper end can be $n$, and the answer is where `lo` and `hi` meet. Finding the first broken build is the same half-open loop with a function in place of the array. In every case the work is about $\log_2 n$ steps, the extra space is constant, and the midpoint is computed as `lo + (hi - lo) / 2`.

As a last exercise, extend the insertion function so that it also returns the last place where `key` can be inserted, which is the first index with `a[i] > key`. Run it on the array 3, 7, 7, 12, 18, 25, 31 with the key 7 and check that the two answers differ by the number of copies.

<Quiz id="q5" />
