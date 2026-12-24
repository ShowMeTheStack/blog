---
title: "Binary Search, Round 2, 5: Finding a Peak by Slope and Top of a Mountain Array"
slug: "binary-search-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Binary search on lists that are not sorted: finding any peak of a list by following the slope, and finding the top of a mountain-shaped list. Both take logarithmic time."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 182
teaches: [lc162-find-peak-element, lc852-peak-index-in-a-mountain-array]
mentions: [rotated-array-search]
prerequisites: [binary-search, binary-search-problems-4]
merged_from: []
---

Binary search finds the first yes on a line of answers that flips only once. It keeps a range `lo..hi` that surely contains the answer, asks one question at the middle position `mid`, and a yes or a no throws half of the range away. The [binary search chapter](/binary-search) proved this with a loop invariant and showed in [binary search on the answer](/binary-search#on-the-answer) that the array does not have to be sorted. All that is needed is a range that surely holds the answer and a question at `mid` that discards half of it.

The Round 1 chapters ([the classic search](/binary-search-problems-1), [guessing and square roots](/binary-search-problems-2), [first and last position with the rotated array](/binary-search-problems-3) and [the smallest element and repeats in a rotated array](/binary-search-problems-4)) solved the easier cases by idea: the classic search in a sorted array, where a value belongs, the first broken build, guessing a hidden number, the whole-number square root, the k-th missing positive number, the first and last position of a value, and the rotated array with its smallest value and its repeated values. Round 2 uses the same loop on harder questions. This chapter solves two problems in which the list is not sorted, and a slope takes the place of the order.

## How to recognise this pattern {#recognise}

Round 2 problems on binary search show one or more of these signals.

1. The data is sorted, and the task is to find a value, the place where it belongs, or its first or last copy.
2. A yes or no test on an index or on a number flips only once, so that the first yes is the answer. An array may not exist at all: the first bad build and the smallest speed that works are of this kind.
3. The data is not sorted, but it carries a shape promise that tells which side of a position surely holds the answer. A slope is such a promise, and today's two problems use it.
4. The task asks for $O(\log n)$ time, or the range of possible answers is far too large to scan.

The question to ask is whether there is a test that flips only once along something that can be halved. Two warning signs show that the pattern does not apply. A test that flips back and forth along the line cannot discard half of the range. A task that needs every peak or every copy has to look at the whole input anyway.

Two problems follow. The first asks for any peak of an unsorted list, and the second asks for the top of a list that climbs and then falls.

> [!STRUX] Practice in Strux
> - [Binary search](strux:topic/binary-search) animates the classic search on a sorted list; predict which half is kept at each probe before playing.
> - [Searching](strux:course/searching) is a guided sequence through the search methods, with a note on what to watch at each step.

## Find any peak {#lc162}

Practise it on LeetCode: 162. Find Peak Element.

A list `a` holds $n \ge 1$ whole numbers, and two neighbouring numbers are never equal. An index $i$ is a **peak** when `a[i]` is larger than both of its neighbours. Positions outside the list count as minus infinity, so an index at either end has to beat only its one neighbour. The task is to return the index of any peak in $O(\log n)$ time.

Our example is

`2 5 9 6 4 7 10 8 3`

with $n = 9$. The value 9 at index 2 is larger than 5 and 6, and the value 10 at index 6 is larger than 7 and 8, so there are two peaks and either index is a correct answer. The list is not sorted, so the ordinary search of the earlier chapters has nothing to compare a key against. Before reading on, decide whether the list `5 4 3 2 1` has a peak. It does: index 0 has no left neighbour, and 5 is larger than the 4 on its right.

### Brute force {#lc162-brute}

Check every index against its neighbours and return the first one that beats both. The program below returns the leftmost peak. In the worst case every index is checked, for example on a list that only climbs, whose only peak is the last element, so the time is $\Theta(n)$ and the extra space is $\Theta(1)$. For a list of a million values that is up to a million checks.

On our example the program stops after looking at indices 0, 1 and 2, and it prints index 2. The fast solution below prints index 6. Both answers are correct, because the task allows any peak.

<details><summary>Brute force program</summary>

```c title="find_peak_brute.c"
#include <stdio.h>

/* Looks at every index and checks both neighbours.
   Returns the leftmost peak. */
int find_peak_brute(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        if ((i == 0 || a[i - 1] < a[i]) &&
            (i == n - 1 || a[i + 1] < a[i]))
            return i;
    return -1;
}

int main(void)
{
    int a[] = {2, 5, 9, 6, 4, 7, 10, 8, 3};
    int r;
    r = find_peak_brute(a, 9);
    printf("leftmost peak at index %d\n", r);
    return 0;
}
```

```text output-of="find_peak_brute.c"
leftmost peak at index 2
```

</details>

### The key observation {#lc162-idea}

Look at the middle index `mid` and compare `a[mid]` with its right neighbour `a[mid + 1]`. The two values are different by the promise, so there are two cases.

- **Uphill**, `a[mid] < a[mid + 1]`. A peak exists somewhere to the right of `mid`. Walk right from `mid + 1` while the values keep rising. Either the walk reaches a value that is larger than its right neighbour, and that value is a peak, or it reaches the last element, which is a peak because the outside counts as minus infinity. The index `mid` itself is smaller than its right neighbour, so it cannot be a peak, and we can set `lo = mid + 1`.
- **Downhill**, `a[mid] > a[mid + 1]`. A peak exists at `mid` or to its left. The same argument works in the other direction: walk left from `mid` while the values keep rising towards the left, and the walk ends at a peak or at index 0. The index `mid` may be the peak, so it has to stay in the range, and we set `hi = mid`.

A short proof makes this precise. Keep the invariant that `a[lo - 1] < a[lo]` and `a[hi] > a[hi + 1]`, where a position outside the list holds minus infinity. Then the largest value inside `a[lo..hi]` is a peak. Its neighbours inside the range are smaller because it is the largest. Its neighbour to the left of the range is smaller than `a[lo]`, which is at most the largest value, and its neighbour to the right of the range is smaller than `a[hi]`, which is at most the largest value as well. The invariant holds at the start, because `lo = 0` and `hi = n - 1` touch the outside. The uphill step sets `lo = mid + 1`, and the invariant `a[lo - 1] < a[lo]` becomes exactly the test we just made. The downhill step sets `hi = mid`, and `a[hi] > a[hi + 1]` is again the test we just made. When `lo` equals `hi`, the range is a single index whose two neighbours are both smaller, so it is a peak.

### The solution in C {#lc162-code}

The loop is the same shape as the binary searches in the earlier chapters. The lines do the following.

- `lo = 0, hi = n - 1` starts with every index as a candidate.
- `while (lo < hi)` runs while at least two candidates remain. When `lo == hi` one candidate is left and it is the answer.
- `mid = lo + (hi - lo) / 2` rounds down, so `mid < hi`. The read `a[mid + 1]` therefore stays inside the list, because `mid + 1 <= hi <= n - 1`.
- `a[mid] < a[mid + 1]` is the uphill test. The code moves to `lo = mid + 1`.
- Otherwise the list is downhill at `mid`, and `hi = mid` keeps `mid` as a candidate. Writing `hi = mid - 1` here would throw away a possible peak.
- The function returns `lo`. It never reads the left neighbour, because the invariant already carries that information.

```c title="find_peak.c"
#include <stdio.h>

/* n >= 1 and neighbouring values are different. A peak is
   an index i whose value is larger than both neighbours
   (outside the array counts as minus infinity). Returns
   the index of one peak. */
int find_peak(const int a[], int n)
{
    int lo = 0, hi = n - 1, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < a[mid + 1])
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

int main(void)
{
    int a[] = {2, 5, 9, 6, 4, 7, 10, 8, 3};
    int r;
    r = find_peak(a, 9);
    printf("a peak at index %d\n", r);
    return 0;
}
```

```text id="lc162-out" output-of="find_peak.c"
a peak at index 6
```

<SeeLink src="verify/see/find_peak.c" output="lc162-out" label="Step through this in See" />

### Trace on our example {#lc162-trace}

The trace below shows how the range shrinks on our example. The list has nine indices 0 to 8, and `lo` and `hi` start at the two ends.

1. The middle is index 4, which holds 4, and its right neighbour at index 5 holds 7. The list rises at index 4, so a peak lies to the right and `lo` becomes 5. Indices 0 to 4 are gone, and so is the peak at index 2. That is allowed, because indices 5 to 8 also hold a peak.
2. Now `lo` is 5 and `hi` is 8, so `mid` is 6. The value 10 is larger than the 8 after it, so the list falls and `hi` becomes 6. The range is indices 5 and 6.
3. The middle is index 5, the value 7 is smaller than the 10 after it, so the list rises and `lo` becomes 6.

Now `lo` and `hi` are both 6, and the function returns index 6, where the value is 10. The number of candidates went 9, 4, 2, 1 across the three steps.

<details><summary>Trace of the run</summary>

```text id="lc162-trace"
find_peak: start lo=0 hi=8
 step 1: lo=0 hi=8 mid=4 a[mid]=4 a[mid+1]=7, a[mid] < a[mid+1] is yes -> uphill, lo=5
 step 2: lo=5 hi=8 mid=6 a[mid]=10 a[mid+1]=8, a[mid] < a[mid+1] is no -> downhill, hi=6
 step 3: lo=5 hi=6 mid=5 a[mid]=7 a[mid+1]=10, a[mid] < a[mid+1] is yes -> uphill, lo=6
 stop: lo=hi=6, a[6]=10
```

</details>

### Cost and edge cases {#lc162-cost}

**Time.** Let $m = hi - lo + 1$ be the number of candidates. Since `mid` is $lo + \lfloor (m-1)/2 \rfloor$, an uphill step leaves $\lceil (m-1)/2 \rceil$ candidates and a downhill step leaves $\lceil m/2 \rceil$ of them. So a step keeps at most half of the candidates, rounded up. Starting with $n$ candidates, the count reaches 1 after at most $\lceil \log_2 n \rceil$ steps. For $n = 9$ that bound is 4, and our run needed 3. Each step makes one comparison, so the time is $\Theta(\log n)$. For a million values that is at most 20 steps, against up to a million checks for the scan.

**Space.** Only `lo`, `hi` and `mid` are stored, so the extra space is $\Theta(1)$.

**Edge cases.** These work without special code.

- One element, `7`. The loop does not run and the function returns index 0.
- Two elements. For `1 2` it returns index 1 and for `2 1` it returns index 0.
- Only climbing, `1 2 3 4 5`. Every test says uphill, and the function returns the last index, 4.
- Only falling, `5 4 3 2 1`. Every test says downhill, and the function returns index 0.
- Several peaks, `1 3 2 3 1`. The peaks are at indices 1 and 3. The function returns index 3 and the scan returns index 1, and both are correct.
- Extreme values. The code compares values and never adds or subtracts them, so a list holding `INT_MIN` and `INT_MAX` cannot overflow.
- Equal neighbours. The promise is needed. On `1 2 2 1` the test at the first probe finds equal values, takes the downhill branch, and the function returns index 1, which is not larger than its right neighbour.

> [!NOTE] Interview corner
> **What to say aloud.** "The list is unsorted, but I can still halve it. At `mid` I compare with the right neighbour. If it is larger, a peak must lie to the right, because the list either keeps rising to the last element or turns down somewhere, and both end in a peak. If it is smaller, a peak is at `mid` or to its left. I keep the invariant that the left of the range rises into it and the right of the range falls out of it, so the range always holds a peak. That is $O(\log n)$ time and $O(1)$ space."
>
> **Follow-ups.** Return every peak? A list can have about half its indices as peaks, so every peak needs $\Theta(n)$ time. What if the list climbs and then falls only once, a mountain? The same search finds the top, and that is the next problem. What if neighbours may be equal? Then a flat stretch hides the slope and the worst case is $O(n)$.
>
> **Classic mistakes.** Comparing with `a[mid - 1]`, which reads outside the list when `mid` is 0. Writing `hi = mid - 1` in the downhill case, which can throw the only peak away. Writing `while (lo <= hi)` together with `hi = mid`, which never ends once `lo` equals `hi`. Expecting the same index as the scan, when any peak is allowed. Assuming the list is sorted.

<Quiz id="q1" />

<Quiz id="q2" />

## The top of a mountain list {#lc852}

Practise it on LeetCode: 852. Peak Index in a Mountain Array.

A list `a` holds $n \ge 3$ whole numbers that climb strictly and then fall strictly. The list has exactly one top, and the top is never the first or the last value. The task is to return the index of the top in $O(\log n)$ time.

Our example is

`2 5 8 13 17 12 9 4`

with $n = 8$. It climbs through 2, 5, 8, 13 and 17 and then falls through 12, 9 and 4, so the top is at index 4 and its value is 17. Before reading on, find the top of `1 3 2` and of `0 10 20 30 29`. The first has its top at index 1, and the second at index 3.

This is the previous problem with a stronger promise. A mountain has only one peak, so the answer is unique and the search can be stated more tightly.

### Brute force {#lc852-brute}

Walk from the left while the values keep climbing: start at index 0 and move on while `a[i] < a[i + 1]`. The index where the climb stops is the top. When the top is near the right end the walk makes almost $n$ comparisons, so the time is $\Theta(n)$ and the space is $\Theta(1)$. Looking for the largest value with a plain scan costs the same. On our example the walk moves four times and stops at index 4, the program prints index 4 and the value 17.

<details><summary>Brute force program</summary>

```c title="mountain_top_brute.c"
#include <stdio.h>

/* Walks up from the left until the values stop climbing.
   That index is the top. */
int mountain_top_brute(const int a[], int n)
{
    int i = 0;
    while (i + 1 < n && a[i] < a[i + 1])
        i++;
    return i;
}

int main(void)
{
    int a[] = {2, 5, 8, 13, 17, 12, 9, 4};
    int r;
    r = mountain_top_brute(a, 8);
    printf("top at index %d, value %d\n", r, a[r]);
    return 0;
}
```

```text output-of="mountain_top_brute.c"
top at index 4, value 17
```

</details>

### The key observation {#lc852-idea}

Ask at every index $i$ whether the list goes downhill there, that is, whether `a[i] > a[i + 1]`. Along the climb the answer is no, and from the top onwards it is yes, because after the top the list only falls. On our example the answer is no at indices 0, 1, 2 and 3, since 2 < 5, 5 < 8, 8 < 13 and 13 < 17, and it is yes at indices 4, 5 and 6. The answers flip exactly once, and the top is the first yes. That is the first-yes shape that every binary search in this series looks for.

The loop body is the loop of the previous problem. If the list climbs at `mid`, the first yes is further right and `lo = mid + 1`. Otherwise the list is downhill at `mid`, which may be the top, so `hi = mid`. Only the range changes. The promise says that the top is never an end, so we can start with `lo = 1` and `hi = n - 2`. This also keeps the read `a[mid + 1]` inside the list, because `mid + 1 <= hi <= n - 2`. Since the top is unique, the scan and the binary search must return the same index.

### The solution in C {#lc852-code}

The code is the previous solution with the range changed to `lo = 1, hi = n - 2`. The first yes of the downhill test is the top, and the loop leaves `lo` on it. The comments in the code mark the two branches. Whenever the list climbs at `mid`, the top cannot be at `mid`, so `lo = mid + 1`. Whenever it is downhill at `mid`, the top is at `mid` or to its left, so `hi = mid`. The program prints the index and the value of the top.

```c title="mountain_top.c"
#include <stdio.h>

/* a[0..n-1] climbs strictly, then falls strictly (n >= 3),
   so it has exactly one top, and the top is never an end.
   Returns the index of the top: the first i where
   a[i] > a[i + 1]. */
int mountain_top(const int a[], int n)
{
    int lo = 1, hi = n - 2, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (a[mid] < a[mid + 1])
            lo = mid + 1;  /* climbing */
        else
            hi = mid;      /* downhill */
    }
    return lo;
}

int main(void)
{
    int a[] = {2, 5, 8, 13, 17, 12, 9, 4};
    int r;
    r = mountain_top(a, 8);
    printf("top at index %d, value %d\n", r, a[r]);
    return 0;
}
```

```text id="lc852-out" output-of="mountain_top.c"
top at index 4, value 17
```

<SeeLink src="verify/see/mountain_top.c" output="lc852-out" label="Step through this in See" />

### Trace on our example {#lc852-trace}

The range starts at indices 1 to 6, which are the six places where the top can be.

1. The middle is index 3, the value 13 is smaller than the 17 after it, so the list is still climbing and `lo` becomes 4. Indices 1 to 3 are gone.
2. Now `lo` is 4 and `hi` is 6, so `mid` is 5. The value 12 is larger than the 9 after it, so the list is downhill and `hi` becomes 5.
3. The middle is index 4. The value 17 is larger than the 12 after it, so the list is downhill and `hi` becomes 4.

Now `lo` and `hi` are both 4, and the function returns index 4, where the value is 17. The number of candidates went 6, 3, 2, 1.

<details><summary>Trace of the run</summary>

```text id="lc852-trace"
mountain_top: start lo=1 hi=6 (the ends can never be the top)
 step 1: lo=1 hi=6 mid=3 a[mid]=13 a[mid+1]=17, a[mid] < a[mid+1] is yes -> still climbing, lo=4
 step 2: lo=4 hi=6 mid=5 a[mid]=12 a[mid+1]=9, a[mid] < a[mid+1] is no -> downhill, hi=5
 step 3: lo=4 hi=5 mid=4 a[mid]=17 a[mid+1]=12, a[mid] < a[mid+1] is no -> downhill, hi=4
 stop: lo=hi=4, top a[4]=17
trace matches the real functions: yes
```

</details>

### Cost and edge cases {#lc852-cost}

**Time.** The range starts with $n - 2$ places and each step keeps at most half of them, rounded up. On our example that is 6, 3, 2 and 1, so three steps for $n = 8$. In general about $\log_2 n$ steps are needed, each with one comparison, so the time is $\Theta(\log n)$. For a list of a million values that is about 20 steps, against up to a million comparisons for the walk from the left.

**Space.** The three variables `lo`, `hi` and `mid` give $\Theta(1)$ extra space.

**Edge cases.**

- The smallest mountain, `1 3 2`. Here `lo` and `hi` are both 1, the loop does not run, and the function returns index 1.
- The top right after the start, `1 5 4 3 2`. It returns index 1.
- The top right before the end, `1 2 3 4 5 0`. It returns index 4.
- Negative values, `-9 -3 0 7 -5 -8`. It returns index 3. Only comparisons are made.
- Extreme values, such as a list holding `INT_MIN`, `INT_MAX` and `INT_MIN`. Nothing is added or subtracted, so nothing overflows, and the function returns index 1.
- A broken promise. If the top may be an end, or neighbours may be equal, the range `lo = 1, hi = n - 2` can miss the answer. Use the range of the previous problem, `lo = 0` and `hi = n - 1`, when the top may be an end. When neighbours may be equal, a flat stretch hides the slope and the worst case becomes $O(n)$.

> [!NOTE] Interview corner
> **What to say aloud.** "A mountain has exactly one top, so the test 'the list goes downhill at i' is false and then true, and it flips once. I search for the first downhill index. If the list climbs at `mid`, the top is to the right and `lo = mid + 1`. If it is downhill at `mid`, the top is `mid` or to its left and `hi = mid`. The top is never an end, so I start with `lo = 1` and `hi = n - 2`. That is $O(\log n)$ time and $O(1)$ space."
>
> **Follow-ups.** Find a given value in a mountain list? Find the top first, then run one ordinary binary search on the climbing part and one search on the falling part, which runs the same way with the comparison reversed. Three searches in all, still $O(\log n)$. What if the top may be an end, or neighbours may be equal? Use the range of the previous problem, and expect $O(n)$ in the worst case with flat stretches. Return the value instead of the index? Return `a[lo]`. Is the list really a mountain? One $O(n)$ scan checks it.
>
> **Classic mistakes.** Comparing with `a[mid - 1]`, which reads outside the list when `mid` is 0 in the wider range. Writing `hi = mid - 1` in the downhill case, which throws the top away. Writing `while (lo <= hi)` together with `hi = mid`, which never ends once `lo` equals `hi`. Forgetting that here the scan and the search must agree, because the top is unique. Returning `a[lo]` when the task asks for the index.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## What a slope can decide {#slope-decides}

Both problems rest on one fact: at a probe, the sign of the slope tells which side surely holds the answer. For any peak, the two sides of the range are guaranteed to hold a peak by the invariant, and a step towards the rising side keeps one. For the mountain, the slope test flips once, so the search is the usual first-yes search with the range cut down by the promise. The list is never sorted, and the loop is still the loop of the sorted array.

A last exercise: write a function that finds a given value in a mountain list. Find the top first, then search the climbing part in the usual way and the falling part with the comparison reversed, and check it on `2 5 8 13 17 12 9 4` for the keys 13, 9 and 10.
