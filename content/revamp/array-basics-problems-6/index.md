---
title: "Array Basics, Round 2, 6: Farthest Seat from Everyone and Shortest Stretch to Sort"
slug: "array-basics-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two array problems solved with one remembered value: the free seat farthest from every person, and the shortest stretch that must be sorted to sort the whole array. Each gets a brute force, the key observation, a traced run, complexity and edge cases."
tags: [data-structures, algorithms, interview-problems, array-basics, c]
series: "Data Structures and Algorithms"
series_order: 177
teaches: [lc849-maximize-distance-to-closest-person, lc581-shortest-unsorted-continuous-subarray]
mentions: [dynamic-array, growth-by-doubling, amortized-analysis, aggregate-method]
prerequisites: [dynamic-arrays-and-amortized-analysis, array-basics-problems-5]
merged_from: []
---

Many array problems can be answered by reading the array once from left to right while carrying a small piece of state: the index of the previous interesting cell, the largest value seen so far, or a running count. The [dynamic array](/dynamic-arrays-and-amortized-analysis#size-and-capacity) of the theory chapter is a block of cells with constant-time access by index, and the work in these problems is to decide what the one remembered value should be. The [previous chapter](/array-basics-problems-5) used the same style on digit arrangements, and the two problems below keep to it. Both functions take the array as `const int` data, so they only read it, and the answer is a position or a length.

The first problem asks where a newcomer should sit in a row of seats, and the second asks for the shortest stretch of an array that has to be sorted so that the whole array becomes sorted.

## The seat farthest from everyone {#lc849}

Practise it on LeetCode: 849. Maximize Distance to Closest Person.

A row has $n$ seats. Entry `seats[i]` is 1 when somebody sits there and 0 when the seat is free, and the row has at least one person and at least one free seat. A newcomer wants the free seat whose nearest person is as far away as possible. The function returns that distance and the seat.

Take ten seats numbered 0 to 9 with people at seats 2 and 8: `0 0 1 0 0 0 0 0 1 0`. Seat 0 is 2 away from the person at seat 2. Seat 9 is 1 away from the person at seat 8. Seat 5 is 3 away from both people, so the answer is seat 5 with distance 3.

### Brute force {#lc849-brute}

The direct method looks at every free seat and walks the whole row to find the nearest person, then keeps the seat with the largest such distance. If $f$ seats are free and $p$ are taken, the work is about $f \cdot p$ steps, and since $f + p = n$ this is at most about $n^2/4$, which is $\Theta(n^2)$. A row of 20000 seats can take about 100 million steps.

<details><summary>Brute force program</summary>

```c title="far_seat_brute.c"
#include <stdio.h>

/* brute force: for every free seat, walk the whole row to find the
   nearest person; keep the seat whose nearest person is farthest */
int far_seat_brute(const int seats[], int n, int *pos)
{
    int s, t, d, near, best = 0;
    *pos = -1;
    for (s = 0; s < n; s++) {
        if (seats[s] == 1)
            continue;
        near = n;
        for (t = 0; t < n; t++)
            if (seats[t] == 1) {
                d = t > s ? t - s : s - t;
                if (d < near)
                    near = d;
            }
        if (near > best) {
            best = near;
            *pos = s;
        }
    }
    return best;
}

int main(void)
{
    int s[10] = {0, 0, 1, 0, 0, 0, 0, 0, 1, 0};
    int pos, d;
    d = far_seat_brute(s, 10, &pos);
    printf("farthest seat: %d, distance %d\n", pos, d);
    return 0;
}
```

```text output-of="far_seat_brute.c"
farthest seat: 5, distance 3
```

</details>

### The key observation {#lc849-idea}

Single seats are the wrong unit to think about. What matters is the runs of free seats, and a row has only three kinds of run.

1. A run at the left end, in front of the first person. If the first person sits at index $i$, the seats $0, \dots, i-1$ are free, and the best seat is seat 0, at distance $i$ from that person.
2. A run between two people at indices `prev` and `i`. The free seats lie between them, the best seat is in the middle, and its distance is `(i - prev) / 2` with integer division. Two free seats between the people give distance 1, and three free seats give distance 2.
3. A run at the right end, after the last person at index `prev`. The best seat is seat $n-1$, at distance $n - 1 - \text{prev}$.

The reasoning to say aloud is that a run at an end has a person on one side only, so the newcomer should go all the way to the wall. A run between two people has a person on both sides, so the newcomer should split the gap, which halves the distance. One pass that remembers the index of the previous person sees every gap, and one extra check after the loop handles the right end.

<Quiz id="q1" />

### The solution in C {#lc849-code}

The function keeps `prev`, the index of the last person seen, which starts at -1 to mean that nobody has been seen yet, and `best`, the largest distance found so far. Each person met at index `i` closes the free run that ends just before `i`. If `prev` is still negative, that run is the left end and `d = i`. Otherwise it is a gap and `d = (i - prev) / 2`. When `d` beats `best`, the function records the seat: seat 0 for the left end, and `prev + d` for a gap. After the loop, the free run behind the last person is checked in the same way with `d = n - 1 - prev`.

```c id="lc849-core"
int far_seat(const int seats[], int n, int *pos)
{
    int i, prev = -1, best = 0, d;
    *pos = -1;
    for (i = 0; i < n; i++) {
        if (seats[i] != 1)
            continue;
        if (prev < 0)
            d = i;                     /* free run at the left end: sit at 0 */
        else
            d = (i - prev) / 2;        /* gap between two people: sit in the middle */
        if (d > best) {
            best = d;
            *pos = prev < 0 ? 0 : prev + d;
        }
        prev = i;
    }
    d = n - 1 - prev;                  /* free run at the right end: sit at n - 1 */
    if (d > best) {
        best = d;
        *pos = n - 1;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="far_seat.c"
#include <stdio.h>

/* seats[i] is 1 when taken and 0 when free; at least one of each.
   A new person picks the free seat whose nearest person is farthest.
   Returns that distance and puts the seat into *pos. */
int far_seat(const int seats[], int n, int *pos)
{
    int i, prev = -1, best = 0, d;
    *pos = -1;
    for (i = 0; i < n; i++) {
        if (seats[i] != 1)
            continue;
        if (prev < 0)
            d = i;                     /* free run at the left end: sit at 0 */
        else
            d = (i - prev) / 2;        /* gap between two people: sit in the middle */
        if (d > best) {
            best = d;
            *pos = prev < 0 ? 0 : prev + d;
        }
        prev = i;
    }
    d = n - 1 - prev;                  /* free run at the right end: sit at n - 1 */
    if (d > best) {
        best = d;
        *pos = n - 1;
    }
    return best;
}

int main(void)
{
    int s[10] = {0, 0, 1, 0, 0, 0, 0, 0, 1, 0};
    int pos, d;
    d = far_seat(s, 10, &pos);
    printf("farthest seat: %d, distance %d\n", pos, d);
    return 0;
}
```

</details>

```text id="lc849-out" output-of="far_seat.c"
farthest seat: 5, distance 3
```

<SeeLink src="verify/see/far_seat.c" output="lc849-out" label="Step through this in See" />

### Trace on our example {#lc849-trace}

With the people at seats 2 and 8, the run through the code goes as follows. At the start `prev` is -1 and `best` is 0. The loop skips the free seats 0 and 1 and stops at seat 2, the first person. Because `prev` is negative, the run in front of this person is the left end and `d` is 2. That beats 0, so `best` becomes 2 at seat 0, and `prev` becomes 2.

The loop skips seats 3 to 7 and stops at seat 8. The people are now at 2 and 8, so `d` is $(8 - 2)/2 = 3$ and the seat is $2 + 3 = 5$. That beats 2, so `best` becomes 3 at seat 5, and `prev` becomes 8. The loop ends after seat 9. The right-end check gives $10 - 1 - 8 = 1$, which does not beat 3. The function returns distance 3 and seat 5, the same answer as the brute force.

<details><summary>Trace of the run</summary>

```text id="lc849-trace" output-of="far_seat_trace.c"
start  prev = -1, best = 0
i = 2: first person, free from 0 to 1, seat 0 has distance 2
  new best = 2 at seat 0
  prev = 2
i = 8: people at 2 and 8, middle seat 5 has distance (8 - 2) / 2 = 3
  new best = 3 at seat 5
  prev = 8
right end: free after seat 8, seat 9 has distance 10 - 1 - 8 = 1
  best stays 3
farthest seat: 5, distance 3
```

</details>

### Cost and edge cases {#lc849-cost}

**Time.** The loop visits each of the $n$ seats once and does a constant amount of work per seat, and the check after the loop is constant. The total is $\Theta(n)$. For 20000 seats that is about 20000 steps, against about 100 million for the brute force. **Space.** The function uses `i`, `prev`, `best` and `d`, so the extra memory is $\Theta(1)$.

**Edge cases.** The ends and the gaps each deserve a test.

- Only the right end is free, as in `1 0 0 0`: the answer is seat 3 at distance 3.
- Only the left end is free, as in `0 0 0 1`: the answer is seat 0 at distance 3.
- One free seat between two people, as in `1 0 1`: seat 1 at distance 1.
- An even gap, as in `1 0 0 1`: the two free seats are both 1 away from a person, and integer division picks the left one, seat 1.
- An odd gap, as in `1 0 0 0 1`: seat 2 at distance 2.
- The right end can beat a middle gap: in `0 1 0 0 0 0 1 0 0 0` the gap gives 2 but the right end gives 3, so the answer is seat 9.

The statement promises at least one person and at least one free seat, and the code relies on it. With no person at all, `prev` stays at -1 and the final check returns $n$, which is meaningless. With no free seat the function returns 0 and a seat of -1.

> [!NOTE] Interview corner
> **Say aloud.** Checking every free seat against every person is quadratic. Only the runs of free seats matter: an end run gives its full length, and a gap between two people gives half its span. One pass with the index of the previous person, plus a check after the loop, gives $O(n)$ time and $O(1)$ memory.
>
> **Follow-ups.** If the seat is wanted as well, keep it together with `best`: seat 0, `prev + d`, or $n-1$. For an even gap, the left middle seat is chosen by integer division, and the right one is equally far. If people arrive one at a time and each takes the best seat at that moment, keep the gaps in a max-heap or an ordered set, which costs $O(\log n)$ per arrival.
>
> **Classic mistakes.** Halving an end run as if it were a gap. Forgetting the check for the right end after the loop. Comparing with `>=` in one place and `>` in another, which moves the reported seat between equally good ones.

<Quiz id="q2" />

## The shortest stretch that must be sorted {#lc581}

Practise it on LeetCode: 581. Shortest Unsorted Continuous Subarray.

An array of $n$ numbers is given, and repeated values and negative values are allowed. Find the shortest contiguous stretch `a[lo..hi]` such that sorting only that stretch leaves the whole array sorted in rising order. The function returns the length of the stretch, which is 0 when the array is already sorted, and its two ends.

Take `1 3 5 4 2 6 8`. Sorting the stretch `a[1..4]`, which holds `3 5 4 2`, gives `1 2 3 4 5 6 8`, so the length is 4. A shorter stretch does not work. Sorting only `a[2..4]`, which holds `5 4 2`, gives `1 3 2 4 5 6 8`, and the 2 is still below the 3.

### Brute force {#lc581-brute}

The most direct idea sorts a copy of the array and compares it with the original. The stretch starts at the first cell where the two differ and ends at the last such cell. The sort costs $\Theta(n \log n)$ time and the copy costs $\Theta(n)$ extra memory. An even more naive method tries every pair of ends and tests whether sorting that stretch sorts the array, which costs about $n^3$ steps in total, so it is only worth a sentence in an interview.

<details><summary>Brute force program</summary>

```c title="sort_stretch_brute.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* brute force: sort a copy and compare; the stretch runs from the
   first cell that differs to the last cell that differs */
int sort_stretch_brute(const int a[], int n, int *plo, int *phi)
{
    int b[100], i, lo = -1, hi = -1;
    for (i = 0; i < n; i++)
        b[i] = a[i];
    qsort(b, (size_t)n, sizeof b[0], cmp_int);
    for (i = 0; i < n; i++)
        if (a[i] != b[i]) {
            if (lo < 0)
                lo = i;
            hi = i;
        }
    *plo = lo;
    *phi = hi;
    return hi < 0 ? 0 : hi - lo + 1;
}

int main(void)
{
    int a[7] = {1, 3, 5, 4, 2, 6, 8};
    int lo, hi, len;
    len = sort_stretch_brute(a, 7, &lo, &hi);
    printf("sort a[%d..%d], length %d\n", lo, hi, len);
    return 0;
}
```

```text output-of="sort_stretch_brute.c"
sort a[1..4], length 4
```

</details>

### The key observation {#lc581-idea}

A cell is out of place in one of two ways. It is smaller than something before it, or it is larger than something after it. The two kinds can be found by two scans.

Scan from left to right and keep the largest value seen so far. Every cell that is below this maximum has a larger value before it, so it is out of place, and the last such cell is `hi`. Scan from right to left and keep the smallest value seen so far. Every cell that is above this minimum has a smaller value after it, so it is out of place, and the first such cell, the one met last in this scan, is `lo`.

Everything after `hi` is at least as large as every value before it, because otherwise it would be below the running maximum and `hi` would lie further right. So those cells already hold their final values. By the same argument the cells before `lo` already hold theirs. This leaves `a[lo..hi]`, and both of its ends are out of place, so no shorter stretch works. Equal values are not out of place, which is why the comparisons are strict.

<Quiz id="q3" />

### The solution in C {#lc581-code}

The function runs the two scans described above. The first loop starts with `mx = a[0]`. A cell below `mx` sets `hi`, and any other cell raises `mx`. The second loop starts with `mn` equal to the last cell. A cell above `mn` sets `lo`, and any other cell lowers `mn`. Since the second loop moves leftwards, `lo` ends at the leftmost cell that qualified. The `if (n > 0)` test makes the empty array return 0 with both ends at -1.

```c id="lc581-core"
int sort_stretch(const int a[], int n, int *plo, int *phi)
{
    int i, mx, mn, lo = -1, hi = -1;
    if (n > 0) {
        mx = a[0];
        for (i = 1; i < n; i++) {      /* left to right: the largest so far */
            if (a[i] < mx)
                hi = i;                /* a[i] is below something before it */
            else
                mx = a[i];
        }
        mn = a[n - 1];
        for (i = n - 2; i >= 0; i--) { /* right to left: the smallest so far */
            if (a[i] > mn)
                lo = i;                /* a[i] is above something after it */
            else
                mn = a[i];
        }
    }
    *plo = lo;
    *phi = hi;
    return hi < 0 ? 0 : hi - lo + 1;
}
```

<details><summary>Full program</summary>

```c title="sort_stretch.c"
#include <stdio.h>

/* the shortest stretch a[lo..hi] which, sorted on its own, leaves the
   whole array sorted. Returns its length (0 when a is already sorted)
   and puts the ends into *plo and *phi (-1 and -1 when sorted). */
int sort_stretch(const int a[], int n, int *plo, int *phi)
{
    int i, mx, mn, lo = -1, hi = -1;
    if (n > 0) {
        mx = a[0];
        for (i = 1; i < n; i++) {      /* left to right: the largest so far */
            if (a[i] < mx)
                hi = i;                /* a[i] is below something before it */
            else
                mx = a[i];
        }
        mn = a[n - 1];
        for (i = n - 2; i >= 0; i--) { /* right to left: the smallest so far */
            if (a[i] > mn)
                lo = i;                /* a[i] is above something after it */
            else
                mn = a[i];
        }
    }
    *plo = lo;
    *phi = hi;
    return hi < 0 ? 0 : hi - lo + 1;
}

int main(void)
{
    int a[7] = {1, 3, 5, 4, 2, 6, 8};
    int lo, hi, len;
    len = sort_stretch(a, 7, &lo, &hi);
    printf("sort a[%d..%d], length %d\n", lo, hi, len);
    return 0;
}
```

</details>

```text id="lc581-out" output-of="sort_stretch.c"
sort a[1..4], length 4
```

<SeeLink src="verify/see/sort_stretch.c" output="lc581-out" label="Step through this in See" />

### Trace on our example {#lc581-trace}

On `1 3 5 4 2 6 8` the first scan starts with `mx = 1` and `hi = -1`. The cells 3 and 5 are not below the maximum, so `mx` rises to 3 and then 5. The cell 4 is below 5, so `hi` becomes 3, and the cell 2 is below 5, so `hi` becomes 4. The cells 6 and 8 raise `mx` to 6 and 8. The first scan ends with `hi = 4`.

The second scan starts at the right end with `mn = 8` and `lo = -1`. The cell 6 is not above 8, so `mn` becomes 6, and the cell 2 is not above 6, so `mn` becomes 2. Now the cell 4 is above 2, so `lo` becomes 3, then the cell 5 is above 2 and `lo` becomes 2, and the cell 3 is above 2 and `lo` becomes 1. The cell 1 is not above 2, so `mn` becomes 1. The scan ends with `lo = 1`. The stretch is `a[1..4]`, of length $4 - 1 + 1 = 4$.

<details><summary>Trace of the run</summary>

```text id="lc581-trace" output-of="sort_stretch_trace.c"
pass 1, left to right: mx = a[0] = 1, hi = -1
  i = 1: a[1] = 3 >= mx, new mx = 3
  i = 2: a[2] = 5 >= mx, new mx = 5
  i = 3: a[3] = 4 < mx = 5, out of place, hi = 3
  i = 4: a[4] = 2 < mx = 5, out of place, hi = 4
  i = 5: a[5] = 6 >= mx, new mx = 6
  i = 6: a[6] = 8 >= mx, new mx = 8
pass 2, right to left: mn = a[6] = 8, lo = -1
  i = 5: a[5] = 6 <= mn, new mn = 6
  i = 4: a[4] = 2 <= mn, new mn = 2
  i = 3: a[3] = 4 > mn = 2, out of place, lo = 3
  i = 2: a[2] = 5 > mn = 2, out of place, lo = 2
  i = 1: a[1] = 3 > mn = 2, out of place, lo = 1
  i = 0: a[0] = 1 <= mn, new mn = 1
lo = 1, hi = 4
sort a[1..4], length 4
```

</details>

### Cost and edge cases {#lc581-cost}

**Time.** Each scan makes $n - 1$ comparisons with constant work for each, so the function takes about $2n$ steps, which is $\Theta(n)$. This beats $\Theta(n \log n)$ for the sort-and-compare method. **Space.** Only `mx`, `mn`, `lo`, `hi` and `i` are stored, so the extra memory is $\Theta(1)$, and no copy is made.

**Edge cases.**

- An already sorted array such as `1 2 3 4` leaves `hi` at -1, so the length is 0 and both ends are -1.
- A falling array such as `4 3 2 1` gives `a[0..3]`, the whole array, with length 4.
- All values equal, as in `2 2 2`: equal values are in place, so the length is 0. This is why the comparisons are strict.
- One element, or none: the loops do not run and the length is 0.
- Repeats at the ends: in `1 2 2 1` the last 1 is below both 2s, so the stretch is `a[1..3]`, of length 3.
- Repeats inside: in `1 3 2 2 2 5` the stretch is `a[1..4]`, of length 4.
- Negative values need no special care: `-3 -1 -2 0` gives `a[1..2]`.
- A swap at the end, as in `1 2 4 3`, gives `a[2..3]`, and a swap at the front, as in `2 1 3 4`, gives `a[0..1]`.

> [!NOTE] Interview corner
> **Say aloud.** Sorting a copy and comparing is $O(n \log n)$ and needs a copy. A cell is out of place when it is below the maximum before it or above the minimum after it. The left-to-right scan gives the last such cell, `hi`, and the right-to-left scan gives the first, `lo`. That is $O(n)$ time and $O(1)$ memory.
>
> **Follow-ups.** The stretch is unique because the cells outside it already equal the sorted array, and the cells at `lo` and `hi` do not. If the sorted array is wanted as well, sorting the stretch alone costs $O(k \log k)$ for $k = \text{hi} - \text{lo} + 1$. The same code works for non-decreasing order, which is the order used here.
>
> **Classic mistakes.** Using `>=` and `<=`, which pulls runs of equal values into the stretch. Taking `lo` from the left-to-right scan and `hi` from the right-to-left scan, which swaps the ends. Returning `hi - lo` instead of `hi - lo + 1`, or forgetting the sorted case where `hi` is still -1.

<Quiz id="q4" />

## Two scans and one remembered value {#little-state}

Both problems answer a question about positions with a single remembered value. The farthest seat needs the index of the previous person, so that every gap is measured when its second person appears. The shortest stretch needs the running maximum from the left and the running minimum from the right, so that each cell can be judged by what lies on one side of it. In both cases the brute force compares many pairs, and the observation that only runs of free seats, or only a maximum and a minimum, matter turns the work into one or two passes with constant extra memory.

To practise the same idea, change the seat problem so that two newcomers arrive and each takes the best seat at that moment, and change the stretch problem so that the program also prints the array after sorting only the stretch, which should come out fully sorted.

<Quiz id="q5" />
