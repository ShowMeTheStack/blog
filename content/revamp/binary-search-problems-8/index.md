---
title: "Binary Search, Round 2, 8: Smallest Heater Radius and Smallest Eating Speed"
slug: "binary-search-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary-search problems: the smallest heater radius that warms every house, found with a lower-bound search among sorted heaters, and the slowest eating speed that finishes in time, found by searching the answer itself."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 185
teaches: [lc475-heaters, lc875-koko-eating-bananas]
mentions: [binary-search, sorted-precondition, loop-invariant, midpoint-overflow]
prerequisites: [binary-search, binary-search-problems-7]
merged_from: []
---

[Binary search](/binary-search) halves a sorted range with one comparison. The theory chapter built two tools from it that this chapter uses. The [lower bound](/binary-search#lower-upper) is the first position whose value is not smaller than a given value. [Binary search on the answer](/binary-search#on-the-answer) applies the same halving to the set of possible answers, whenever a yes/no test on a candidate answer changes from no to yes exactly once. The previous chapter searched a sorted grid and a window of values.

The first problem below asks for the smallest radius with which a set of heaters warms every house along a road; a lower bound finds the nearest heater of each house. The second asks for the slowest eating speed that finishes a set of piles in time; there the search runs over the speeds, and no sorted array exists at all.

## Smallest radius so every house is warm {#lc475}

Practise it on LeetCode: 475. Heaters.

On a straight road there are $n$ houses and $m \ge 1$ heaters. Every position is a whole number between 0 and $10^9$, the positions are given in any order, and several houses or heaters may share a position. Every heater warms all points within the same distance $r$ to its left and to its right. We want the smallest $r$ for which every house is within distance $r$ of at least one heater.

Our example has houses at 5 1 14 9 20 29 and heaters at 17 3 25 10. The nearest heater of the house at 5 is the one at 3, at distance 2. The house at 1 also has 3 as its nearest heater, at distance 2. The house at 14 is nearest to the heater at 17, at distance 3, because the heater at 10 is 4 away. The house at 9 has the heater at 10 at distance 1, the house at 20 has the heater at 17 at distance 3, and the house at 29 has the heater at 25 at distance 4. A radius of 3 would leave the house at 29 cold, so the answer is 4.

The answer is therefore the largest, over all houses, of the distance to the nearest heater. Two jobs are hidden in that sentence: finding the nearest heater of one house, which is the search, and taking the largest of the results, which is one pass over the houses. If the heater at 25 is removed, the house at 29 is 12 away from the heater at 17 and the answer becomes 12.

### Brute force {#lc475-brute}

For every house, look at every heater, keep the smallest distance, and let the answer be the largest of these smallest distances. The brute force never sorts and never uses any order. It makes $n \cdot m$ distance checks, and with $n = m = 3 \times 10^4$ that is $9 \times 10^8$ checks.

<details><summary>Brute force program</summary>

```c title="min_radius_brute.c"
#include <stdio.h>

/* Brute force: for every house look at every heater and keep
   the nearest distance; the answer is the largest of those.
   n * m steps, no sorting. */
int min_radius_brute(const int h[], int n,
                     const int g[], int m)
{
    int i, j, d, near, best = 0;
    for (i = 0; i < n; i++) {
        near = -1;
        for (j = 0; j < m; j++) {
            d = g[j] - h[i];
            if (d < 0)
                d = -d;
            if (near < 0 || d < near)
                near = d;
        }
        if (near > best)
            best = near;
    }
    return best;
}

int main(void)
{
    int h[] = {5, 1, 14, 9, 20, 29};
    int g[] = {17, 3, 25, 10};
    int r;
    r = min_radius_brute(h, 6, g, 4);
    printf("smallest radius %d\n", r);
    return 0;
}
```

```text output-of="min_radius_brute.c"
smallest radius 4
```

</details>

### The key observation {#lc475-idea}

Sort the heaters once. For a house at position $x$, only two heaters can be the nearest one: the first heater at or to the right of $x$, and the heater just before it in the sorted order. Any heater further right is at least as far as the first one on that side, and any heater further left is at least as far as the one just before. The first heater at or to the right of $x$ is exactly the lower bound of $x$ in the sorted heaters, so one binary search per house finds it.

The lower bound keeps this invariant: every heater left of `lo` is smaller than $x$, and every heater from `hi` on is at least $x$. When `lo` meets `hi`, that position is the first heater not smaller than $x$. If it is the position $m$, one past the last heater, no heater lies at or to the right of the house, and only the left neighbour exists. If it is position 0, no heater lies to the left, and only the right neighbour exists.

So the plan is: sort the heaters, and for each house do one binary search and at most two subtractions, keeping the largest nearest distance.

### The solution in C {#lc475-code}

The program has two functions. `lower_bound` is the binary search from the theory chapter, and `min_radius` is the function shown here. It sorts the heaters with `qsort`, which changes the caller's array, so a caller who needs the original order should pass a copy. After `qsort`, the loop handles one house per iteration. The variable `p` is the position of the first heater at or to the right of the house, or $m$ when there is none. If `p < m`, the right heater exists and `d` starts as its distance `g[p] - h[i]`. Otherwise the code uses the last heater, `g[p - 1]`, which exists because $m \ge 1$. The next `if` takes the left heater whenever there is one (`p > 0`) and it is closer. The read of `g[p - 1]` happens only when `p > 0`, so it never goes before the start of the array, and the read of `g[p]` happens only when `p < m`, so it never goes past the end. Finally `best` keeps the largest `d` seen so far.

```c id="lc475-core"
/* Houses at h[0..n-1] and heaters at g[0..m-1] (m >= 1), in
   any order; positions lie in 0..10^9. Sorts the heaters, finds
   every house's nearest heater, and returns the largest of
   those distances: the smallest radius that warms them all.
   p is the first heater at or right of the house; the nearest
   heater is that one or the one just left of it. */
int min_radius(const int h[], int n,
               int g[], int m)
{
    int i, p, d, best = 0;
    qsort(g, (size_t)m, sizeof *g, cmp_int);
    for (i = 0; i < n; i++) {
        p = lower_bound(g, m, h[i]);
        if (p < m)
            d = g[p] - h[i];
        else
            d = h[i] - g[p - 1];
        if (p > 0 && h[i] - g[p - 1] < d)
            d = h[i] - g[p - 1];
        if (d > best)
            best = d;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="min_radius.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *p, const void *q)
{
    int a = *(const int *)p, b = *(const int *)q;
    return (a > b) - (a < b);
}

/* g[0..m-1] is sorted. Returns the first position whose
   value is >= x, or m when every value is smaller. */
int lower_bound(const int g[], int m, int x)
{
    int lo = 0, hi = m, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (g[mid] < x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* Houses at h[0..n-1] and heaters at g[0..m-1] (m >= 1), in
   any order; positions lie in 0..10^9. Sorts the heaters, finds
   every house's nearest heater, and returns the largest of
   those distances: the smallest radius that warms them all.
   p is the first heater at or right of the house; the nearest
   heater is that one or the one just left of it. */
int min_radius(const int h[], int n,
               int g[], int m)
{
    int i, p, d, best = 0;
    qsort(g, (size_t)m, sizeof *g, cmp_int);
    for (i = 0; i < n; i++) {
        p = lower_bound(g, m, h[i]);
        if (p < m)
            d = g[p] - h[i];
        else
            d = h[i] - g[p - 1];
        if (p > 0 && h[i] - g[p - 1] < d)
            d = h[i] - g[p - 1];
        if (d > best)
            best = d;
    }
    return best;
}

int main(void)
{
    int h[] = {5, 1, 14, 9, 20, 29};
    int g[] = {17, 3, 25, 10};
    int r;
    r = min_radius(h, 6, g, 4);
    printf("smallest radius %d\n", r);
    return 0;
}
```

</details>

```text id="lc475-out" output-of="min_radius.c"
smallest radius 4
```

<SeeLink src="verify/see/min_radius.c" output="lc475-out" label="Step through this in See" />

### Trace on our example {#lc475-trace}

The heaters sort to 3 10 17 25, so $m = 4$ and `hi` starts at 4. The table lists, for each house, the position `p` returned by the lower bound, the distance to the nearest heater, and the largest distance so far.

| house | p | nearest | best so far |
|---|---|---|---|
| 5 | 1 | 2 | 2 |
| 1 | 0 | 2 | 2 |
| 14 | 2 | 3 | 3 |
| 9 | 1 | 1 | 3 |
| 20 | 3 | 3 | 3 |
| 29 | 4 | 4 | 4 |

Two houses are worth following step by step. For the house at 14, the search starts with `lo = 0` and `hi = 4`. The first midpoint is 2, where the heater is 17; 17 is at least 14, so `hi` becomes 2. The next midpoint is 1, where the heater is 10; 10 is smaller than 14, so `lo` becomes 2. Now `lo` equals `hi`, so `p` is 2, after 2 probes. The right candidate is the heater at 17, at distance 3, and the left candidate is the heater at 10, at distance 4. The left one is not closer, so the nearest distance is 3.

For the house at 29, the midpoint 2 holds 17, which is smaller than 29, so `lo` becomes 3. The midpoint 3 holds 25, also smaller, so `lo` becomes 4. Now `p` equals $m$, which means no heater lies at or to the right of the house. The code takes the left heater, 25, at distance 4. This is the largest nearest distance of all houses, so the answer is 4, as the program prints. The house at 1 shows the opposite end: `p` is 0, there is no left heater, and the nearest distance is the 2 to the heater at 3.

The full trace of all six houses is in the box below.

<details><summary>Trace of the run</summary>

```text id="lc475-trace"
min_radius: heaters sorted: 3 10 17 25
 house 5: lower_bound(5): lo=0 hi=4 | mid=2 g[mid]=17 >= 5, hi=2 | mid=1 g[mid]=10 >= 5, hi=1 | mid=0 g[mid]=3 < 5, lo=1 | p=1 after 3 steps, right heater 10 at distance 5, left heater 3 at distance 2 -> nearest 2, best so far 2
 house 1: lower_bound(1): lo=0 hi=4 | mid=2 g[mid]=17 >= 1, hi=2 | mid=1 g[mid]=10 >= 1, hi=1 | mid=0 g[mid]=3 >= 1, hi=0 | p=0 after 3 steps, right heater 3 at distance 2, no heater left of the house -> nearest 2, best so far 2
 house 14: lower_bound(14): lo=0 hi=4 | mid=2 g[mid]=17 >= 14, hi=2 | mid=1 g[mid]=10 < 14, lo=2 | p=2 after 2 steps, right heater 17 at distance 3, left heater 10 at distance 4 -> nearest 3, best so far 3
 house 9: lower_bound(9): lo=0 hi=4 | mid=2 g[mid]=17 >= 9, hi=2 | mid=1 g[mid]=10 >= 9, hi=1 | mid=0 g[mid]=3 < 9, lo=1 | p=1 after 3 steps, right heater 10 at distance 1, left heater 3 at distance 6 -> nearest 1, best so far 3
 house 20: lower_bound(20): lo=0 hi=4 | mid=2 g[mid]=17 < 20, lo=3 | mid=3 g[mid]=25 >= 20, hi=3 | p=3 after 2 steps, right heater 25 at distance 5, left heater 17 at distance 3 -> nearest 3, best so far 3
 house 29: lower_bound(29): lo=0 hi=4 | mid=2 g[mid]=17 < 29, lo=3 | mid=3 g[mid]=25 < 29, lo=4 | p=4 after 2 steps, no heater at or right of the house, left heater 25 at distance 4 -> nearest 4, best so far 4
 smallest radius 4
```

</details>

### Cost and edge cases {#lc475-cost}

Sorting $m$ heaters costs $O(m \log m)$. Each house then costs one lower bound, which halves a range of $m$ positions until one is left, so about $\log_2 m$ steps, plus two subtractions. That is $O(n \log m)$ for all houses, and the total is $O((n + m) \log m)$. The extra space is $O(1)$ because the sort works in place. For $n = m = 3 \times 10^4$ the search takes about $3 \times 10^4 \times 15 = 4.5 \times 10^5$ steps, compared with $9 \times 10^8$ for the brute force.

Edge cases the code handles, with the radius it returns:

- A house on a heater: houses 1 and heaters 1 give radius 0.
- Houses sharing a position: houses 7 7 7 with one heater at 7 give radius 0.
- Repeated heaters: houses 1 5 with heaters 3 3 3 give radius 2.
- Houses beyond both ends: houses 0 and 100 with heaters 40 and 60 give radius 40, because `p` is 0 for one house and $m$ for the other.
- A house exactly between two heaters: house 6 with heaters 2 and 10 gives radius 4, whichever neighbour is taken.
- Heaters given in descending order: houses 4 12 with heaters 30 20 10 0 give radius 4. Without the sort the lower bound would be meaningless.
- Large positions: houses 1 and $10^9$ with one heater at $10^9$ give radius 999999999. Only differences are computed, and they stay between 0 and $10^9$, so an `int` holds them.

> [!NOTE] Interview corner
> **Say aloud.** "I sort the heaters. For each house I binary search the first heater at or after it; the nearest heater is that one or the one just before it. The radius is the largest of the nearest distances. It runs in $O((n + m) \log m)$ time with $O(1)$ extra space."
>
> **Usual follow-ups.**
> - Sort both lists and walk them with two pointers. This costs $O(n \log n + m \log m)$ and gives the same answer.
> - Binary search on the radius itself, with a test "does radius $r$ cover every house?". This is the idea of the second problem in this chapter, and it works here with one extra logarithmic factor.
> - Only one heater: `p` is then 0 or $m$, and only one candidate exists.
> - Lower bound or upper bound: either works, because the two neighbours of the house are the same pair, and a heater standing on the house gives distance 0 both ways.
>
> **Classic mistakes.** Forgetting to sort, which makes the lower bound meaningless. Reading `g[p]` when `p` equals $m$, or `g[p - 1]` when `p` is 0. Using only the right heater, which fails for a house just right of a heater, such as house 14 with heaters 10 and 30. Returning the sum or the smallest of the nearest distances instead of the largest.

<Quiz id="q1" />

<Quiz id="q2" />

## Slowest speed that finishes in time {#lc875}

Practise it on LeetCode: 875. Koko Eating Bananas.

A clerk must clear $n$ stacks of files. Stack $i$ holds $p_i \ge 1$ files. At speed $k$ the clerk handles $k$ files per hour, from one stack only: a stack with fewer than $k$ files left is finished and the rest of that hour is lost. The clerk has $h \ge n$ hours. Find the smallest whole speed $k$ that clears all stacks within $h$ hours.

Our stacks hold 4 10 3 7 9 files and $h = 8$. At speed 5 the stacks take 1, 2, 1, 2 and 2 hours, which is $1 + 2 + 1 + 2 + 2 = 8$ hours, so the clerk finishes in time. At speed 4 they take $1 + 3 + 1 + 2 + 3 = 10$ hours, which is too slow. The answer is 5. With the same stacks and only $h = 6$ hours, the answer is 9.

A stack of $p$ files at speed $k$ takes $\lceil p / k \rceil$ hours, the division rounded up.

### Brute force {#lc875-brute}

Try $k = 1, 2, 3, \dots$ in turn. For each speed, add up the hours of all stacks, and stop at the first speed whose total is at most $h$. Each speed costs $n$ divisions and the speed can be as large as the largest stack, so the cost is $O(n \cdot \max p)$. With $n = 10^4$ stacks and piles up to $10^9$ files, that is about $10^{13}$ steps.

<details><summary>Brute force program</summary>

```c title="min_speed_brute.c"
#include <stdio.h>

/* Tries k = 1, 2, 3, ... and adds up the hours each time. */
int min_speed_brute(const int p[], int n, int h)
{
    int k, i, hrs;
    for (k = 1; ; k++) {
        hrs = 0;
        for (i = 0; i < n; i++)
            hrs += (p[i] - 1) / k + 1;
        if (hrs <= h)
            return k;
    }
}

int main(void)
{
    int p[] = {4, 10, 3, 7, 9};
    int k;
    k = min_speed_brute(p, 5, 8);
    printf("slowest speed %d\n", k);
    return 0;
}
```

```text output-of="min_speed_brute.c"
slowest speed 5
```

</details>

### The key observation {#lc875-idea}

A faster clerk never needs more hours: raising $k$ cannot raise any $\lceil p_i / k \rceil$. Along the speeds $1, 2, 3, \dots$ the test "hours at most $h$" therefore reads no, no, ..., no, yes, yes, ..., yes. A question that flips once from no to yes is what binary search needs, and the answer is the first yes.

The search range is 1 to the largest stack. At that speed every stack takes exactly one hour, so the total is $n$, which is at most $h$, so the largest stack is always a yes and the range always contains the answer. A speed above the largest stack never helps, because every stack already takes one hour.

The test itself is one loop over the stacks. The rounded-up division $\lceil p / k \rceil$ is written `(p - 1) / k + 1` in C, which is valid for $p \ge 1$: if $p = qk + r$ with $1 \le r \le k$, then $p - 1 = qk + (r - 1)$ and the integer division gives $q$, so the expression gives $q + 1$, which is the rounded-up value. The loop stops as soon as the running total passes $h$, because from then on the answer is already no, and this also keeps the total from overflowing an `int`.

### The solution in C {#lc875-code}

The solution has two functions. `hours_needed` is the yes/no test, and `min_speed`, shown here, is the binary search over the speeds. It first finds the largest stack, which becomes `hi`; `lo` starts at 1. The loop keeps the answer inside `lo..hi`. At the midpoint `mid`, if the hours at that speed are at most $h$, then `mid` itself might be the answer, so `hi = mid`. Otherwise `mid` is too slow, and so is everything below it, so `lo = mid + 1`. The loop ends when `lo` equals `hi`, which is the smallest speed that passes. The midpoint is written `lo + (hi - lo) / 2` to avoid overflow, as in the theory chapter. The comment above the function states the requirement $n \le h$, because with fewer hours than stacks no speed works.

```c id="lc875-core"
/* Smallest speed k >= 1 with hours_needed(k) <= h.
   Needs n <= h, otherwise no speed works. */
int min_speed(const int p[], int n, int h)
{
    int lo = 1, hi = 1, mid, i;
    for (i = 0; i < n; i++)
        if (p[i] > hi)
            hi = p[i];
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (hours_needed(p, n, mid, h) <= h)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="min_speed.c"
#include <stdio.h>

/* Hours needed at speed k. Every p[i] >= 1. Stops as soon
   as the total passes limit, so the sum cannot overflow. */
int hours_needed(const int p[], int n,
                 int k, int limit)
{
    int i, hrs = 0;
    for (i = 0; i < n; i++) {
        /* p[i] / k, rounded up */
        hrs += (p[i] - 1) / k + 1;
        if (hrs > limit)
            return hrs;
    }
    return hrs;
}

/* Smallest speed k >= 1 with hours_needed(k) <= h.
   Needs n <= h, otherwise no speed works. */
int min_speed(const int p[], int n, int h)
{
    int lo = 1, hi = 1, mid, i;
    for (i = 0; i < n; i++)
        if (p[i] > hi)
            hi = p[i];
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (hours_needed(p, n, mid, h) <= h)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int p[] = {4, 10, 3, 7, 9};
    int k;
    k = min_speed(p, 5, 8);
    printf("slowest speed %d\n", k);
    return 0;
}
```

</details>

```text id="lc875-out" output-of="min_speed.c"
slowest speed 5
```

<SeeLink src="verify/see/min_speed.c" output="lc875-out" label="Step through this in See" />

### Trace on our example {#lc875-trace}

Each row below is one round of the search for $h = 8$. The hours column lists the hours of each stack in order, and the search stops adding once the total passes 8.

| step | lo | hi | mid | hours | at most 8? |
|---|---|---|---|---|---|
| 1 | 1 | 10 | 5 | 1 + 2 + 1 + 2 + 2 = 8 | yes, hi = 5 |
| 2 | 1 | 5 | 3 | 2 + 4 + 1 + 3 = 10 | no, lo = 4 |
| 3 | 4 | 5 | 4 | 1 + 3 + 1 + 2 + 3 = 10 | no, lo = 5 |

Now `lo` and `hi` are both 5, so the answer is 5. In step 2 the total passes the limit after four stacks, so the fifth is never added. Three tests were enough for a range of 10 speeds.

For $h = 6$ the same stacks give a different search.

| step | lo | hi | mid | hours | at most 6? |
|---|---|---|---|---|---|
| 1 | 1 | 10 | 5 | 1 + 2 + 1 + 2 + 2 = 8 | no, lo = 6 |
| 2 | 6 | 10 | 8 | 1 + 2 + 1 + 1 + 2 = 7 | no, lo = 9 |
| 3 | 9 | 10 | 9 | 1 + 2 + 1 + 1 + 1 = 6 | yes, hi = 9 |

The search ends with `lo` and `hi` both 9. The program's own trace is in the box below.

<details><summary>Trace of the run</summary>

```text id="lc875-trace"
min_speed(h=8): start lo=1 hi=10 (the largest pile)
 step 1: lo=1 hi=10 mid=5, hours = 1 + 2 + 1 + 2 + 2 = 8, 8 <= 8 is yes -> hi=5
 step 2: lo=1 hi=5 mid=3, hours = 2 + 4 + 1 + 3 = 10 (past the limit, stop), 10 <= 8 is no -> lo=4
 step 3: lo=4 hi=5 mid=4, hours = 1 + 3 + 1 + 2 + 3 = 10, 10 <= 8 is no -> lo=5
 stop: lo=hi=5
min_speed(h=6): start lo=1 hi=10 (the largest pile)
 step 1: lo=1 hi=10 mid=5, hours = 1 + 2 + 1 + 2 + 2 = 8, 8 <= 6 is no -> lo=6
 step 2: lo=6 hi=10 mid=8, hours = 1 + 2 + 1 + 1 + 2 = 7, 7 <= 6 is no -> lo=9
 step 3: lo=9 hi=10 mid=9, hours = 1 + 2 + 1 + 1 + 1 = 6, 6 <= 6 is yes -> hi=9
 stop: lo=hi=9
trace matches the real functions: yes
```

</details>

### Cost and edge cases {#lc875-cost}

The search over the range 1 to $\max p$ halves it each round, so it makes about $\log_2(\max p)$ rounds, and every round costs one pass of $n$ divisions. The total is $O(n \log \max p)$ with $O(1)$ extra space. For $n = 10^4$ and piles of $10^9$ files, $\log_2 10^9$ is about 30, so the search takes about $10^4 \times 30 = 3 \times 10^5$ steps, against $10^{13}$ for the brute force.

Edge cases, with the speed returned:

- One stack with one file: stacks 1 and $h = 1$ give speed 1, and with $h = 5$ the speed is still 1.
- All stacks equal: stacks 5 5 5 with $h = 3$ give speed 5, and with $h = 6$ they give speed 3, since each stack then takes 2 hours.
- $h$ equal to $n$: every stack must take one hour, so the speed is the largest stack. Stacks 30 11 23 4 20 with $h = 5$ give speed 30.
- A little slack: the same stacks with $h = 6$ give speed 23. At speed 23 the hours are $2 + 1 + 1 + 1 + 1 = 6$, and at speed 22 they are $2 + 1 + 2 + 1 + 1 = 7$.
- Huge stacks: one stack of $10^9$ files with $h = 1$ gives speed $10^9$. Three stacks of $10^9$ at speed 1 would need $3 \times 10^9$ hours, more than the largest `int`, 2147483647, which is why `hours_needed` stops adding once the limit is passed.

> [!NOTE] Interview corner
> **Say aloud.** "Raising the speed never increases the hours, so the test 'hours at most $h$' flips once from no to yes. I binary search the first yes between 1 and the largest stack. The test sums $\lceil p / k \rceil$ with an early stop. The time is $O(n \log \max p)$ and the space is $O(1)$."
>
> **Usual follow-ups.**
> - What if $h < n$? No speed works, so the function should check this first and report that no speed exists.
> - What if files from one stack could be split across hours? Then no search is needed: the answer is the total number of files divided by $h$, rounded up.
> - Why is the upper end the largest stack? A speed above the largest stack changes nothing, so a larger range only adds rounds.
> - Why write the rounded-up division as `(p - 1) / k + 1` in integers? The integer form is exact for every value, while a floating-point division can round a large quotient the wrong way.
>
> **Classic mistakes.** Starting `lo` at 0, which divides by zero. Writing `hi = mid - 1` in the yes branch and losing a possible answer. Testing `hours < h` when equality is allowed. Adding all hours without an early stop, which can overflow. Rounding the division down.

<Quiz id="q3" />

<Quiz id="q4" />

## Searching for a neighbour and searching for an answer {#closing}

Both problems use a question that changes its answer once along a sorted order. In the heater problem the order is the sorted heaters, and the question "is this heater smaller than the house?" is yes up to some position and no after it. The lower bound finds that position, and the two heaters around it are the only candidates. In the eating-speed problem the order is the speeds from 1 to the largest stack, and the question "do the stacks finish in time?" is no up to some speed and yes after it. The first yes is the answer.

When a problem asks for a smallest or largest value that satisfies a condition, the useful question is whether the condition becomes true and stays true as the value grows. If it does, a test for one value, written as a loop, plus a binary search gives an answer in a logarithmic number of tests.

<Quiz id="q5" />
