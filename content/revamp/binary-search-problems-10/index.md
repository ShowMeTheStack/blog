---
title: "Binary Search, Round 2, 10: Earliest Day for Bouquets and Largest Minimum Gap Between Balls"
slug: "binary-search-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary-search problems that search the answer itself: the earliest day on which a garden gives enough bouquets, where the first day that works is wanted, and the largest smallest gap between balls, where the last gap that fits is wanted."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 187
teaches: [lc1482-minimum-number-of-days-to-make-m-bouquets, lc1552-magnetic-force-between-two-balls]
mentions: [binary-search, sorted-precondition, loop-invariant, midpoint-overflow]
prerequisites: [binary-search, binary-search-problems-9]
merged_from: []
---

[Binary search](/binary-search) halves a range of candidates with one yes/no question. The theory chapter showed that the candidates need not be array positions: [binary search on the answer](/binary-search#on-the-answer) works whenever a test on a candidate value is false up to some point and true from then on, or the other way round. The two chapters before this one used the version that looks for the first value that works, for a [ship capacity](/binary-search-problems-9#lc1011) and a [divisor](/binary-search-problems-9#lc1283). A search over the answer keeps two bounds `lo` and `hi` around the values that can still be the answer, and every round tests the middle one.

This chapter has one problem of each direction. The first asks for the earliest day on which a row of flowers gives enough bouquets, so the answer is the first value for which the test is true. The second asks for the largest smallest gap between balls, so the answer is the last value for which the test is true. The two loops differ in two lines, and the second line of the second loop is where most mistakes happen.

## Earliest day for the bouquets {#lc1482}

Practise it on LeetCode: 1482. Minimum Number of Days to Make m Bouquets.

A garden has a row of $n$ flowers. Flower $i$ opens on day `bloom[i]` and stays open from then on. A bouquet needs $k$ flowers that stand next to each other in the row, all of them open, and a flower can go into only one bouquet. We want $m$ bouquets. The task is to find the first day on which all $m$ can be cut, or to report -1 when the row can never give them, which happens when there are fewer than $m \cdot k$ flowers.

Our example has eight flowers with bloom days 3 9 2 6 5 1 8 4, and we want $m = 2$ bouquets of $k = 2$ flowers. On day 5 the flowers that are open are those with bloom day at most 5, which are the flowers at positions 1, 3, 5, 6 and 8, counting from 1. Writing 1 for open and 0 for closed, the row reads 1 0 1 0 1 1 0 1. Only the flowers at positions 5 and 6 stand together, so there is one bouquet, and day 5 is too early. On day 6 the flower at position 4 opens as well, the row reads 1 0 1 1 1 1 0 1, and the four open flowers at positions 3 to 6 make two bouquets of two. The answer is day 6.

### Brute force {#lc1482-brute}

Try the days one after another, starting with the earliest bloom day, and on each day count the bouquets. To count them, walk along the row and cut every run of open flowers into pieces of $k$: a run of $r$ open flowers gives $r / k$ bouquets, rounded down. The first day with at least $m$ bouquets is the answer. In our row the days 1 to 9 are the only ones that matter, so at most 9 days are tried, each with one pass over 8 flowers.

The cost is the number of days times $n$. With $n = 10^5$ flowers and bloom days up to $10^9$, that is about $10^{14}$ steps, which is far too many. Trying only the days on which some flower opens does not help much, because there are $n$ of them and the cost is still $n \cdot n = 10^{10}$.

<details><summary>Brute force program</summary>

```c title="bouquet_day_brute.c"
#include <stdio.h>

/* bouquets on a day, counted another way:
   jump over every run of open flowers */
static int bouquets_brute(const int bloom[],
        int n, int day, int k)
{
    int i = 0, j, made = 0;
    while (i < n) {
        if (bloom[i] > day) {
            i++;
            continue;
        }
        j = i;
        while (j < n && bloom[j] <= day)
            j++;
        made += (j - i) / k;    /* a run of j - i open flowers */
        i = j;
    }
    return made;
}

/* try every day from the first bloom to the last, in order */
int bouquet_day_brute(const int bloom[], int n,
        int m, int k)
{
    int lo, hi, day, i;
    if (n == 0)
        return -1;
    lo = hi = bloom[0];
    for (i = 1; i < n; i++) {
        if (bloom[i] < lo) lo = bloom[i];
        if (bloom[i] > hi) hi = bloom[i];
    }
    for (day = lo; day <= hi; day++)
        if (bouquets_brute(bloom, n, day, k) >= m)
            return day;
    return -1;
}

int main(void)
{
    int bloom[8] = {3, 9, 2, 6, 5, 1, 8, 4};
    printf("2 bouquets of 2: day %d\n", bouquet_day_brute(bloom, 8, 2, 2));
    printf("3 bouquets of 2: day %d\n", bouquet_day_brute(bloom, 8, 3, 2));
    printf("5 bouquets of 2: day %d\n", bouquet_day_brute(bloom, 8, 5, 2));
    return 0;
}
```

```text output-of="bouquet_day_brute.c"
2 bouquets of 2: day 6
3 bouquets of 2: day 8
5 bouquets of 2: day -1
```

</details>

### The key observation {#lc1482-idea}

Flowers never close. If $m$ bouquets can be cut on day $d$, the same flowers are still open on every later day, so $m$ bouquets can be cut then too. The question "can we cut $m$ bouquets on day $d$?" therefore answers no for the early days and yes for every day from some day on. A question that changes its answer only once is exactly what binary search needs, and the answer we want is the first day with a yes.

The range of days is easy to bound. The answer is always one of the bloom days, because nothing changes between two bloom days, so `lo` can start at the smallest bloom day and `hi` at the largest. When $m \cdot k \le n$, the last bloom day is a sure yes, since by then every flower is open and the row is one long run, which gives $\lfloor n / k \rfloor \ge m$ bouquets. The test for one day is a single pass over the row that keeps the length of the current run of open flowers: an open flower adds one to the run, a closed flower resets it to 0, and whenever the run reaches $k$ a bouquet is counted and the run restarts at 0.

### The solution in C {#lc1482-code}

The program has two functions. `bouquets_by` is the test: it returns how many bouquets can be cut on a given day, using the run counter described above, and its code is in the full program below. `bouquet_day` is the search.

The first line of `bouquet_day` rejects impossible requests. The condition $m \cdot k > n$ is written as `m > n / k`, because the product of two large `int` values can overflow, while the division cannot. With $m = k = 10^6$ the product is $10^{12}$, which does not fit in an `int`, but `n / k` is 0 for any smaller $n$ and the function returns -1 at once. The loop after it finds the smallest and the largest bloom day. The search keeps the invariant that the answer lies between `lo` and `hi`. When day `mid` gives enough bouquets, `mid` itself may be the answer, so `hi = mid` keeps it. When it gives too few, `mid` is ruled out, and `lo = mid + 1` moves past it. Because `mid` is rounded down and `lo` moves past it, the range shrinks every round and the loop ends with `lo == hi`.

```c id="lc1482-core"
/* The first day on which m bouquets of k adjacent flowers can be
   cut, or -1 when the row can never give m * k flowers. */
int bouquet_day(const int bloom[], int n,
        int m, int k)
{
    int lo, hi, mid, i;
    if (m > n / k) /* m * k > n */
        return -1;
    lo = hi = bloom[0];
    for (i = 1; i < n; i++) {
        if (bloom[i] < lo) lo = bloom[i];
        if (bloom[i] > hi) hi = bloom[i];
    }
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (bouquets_by(bloom, n, mid, k) >= m)
            hi = mid; /* mid works */
        else
            lo = mid + 1; /* too few */
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="bouquet_day.c"
#include <stdio.h>

/* How many bouquets can be cut on the given day? A bouquet is
   k open flowers standing next to each other. */
static int bouquets_by(const int bloom[],
        int n, int day, int k)
{
    int i, run = 0, made = 0;
    for (i = 0; i < n; i++) {
        if (bloom[i] <= day) {
            run++;
            if (run == k) {
                made++;
                run = 0;
            }
        } else
            run = 0;
    }
    return made;
}

/* The first day on which m bouquets of k adjacent flowers can be
   cut, or -1 when the row can never give m * k flowers. */
int bouquet_day(const int bloom[], int n,
        int m, int k)
{
    int lo, hi, mid, i;
    if (m > n / k) /* m * k > n */
        return -1;
    lo = hi = bloom[0];
    for (i = 1; i < n; i++) {
        if (bloom[i] < lo) lo = bloom[i];
        if (bloom[i] > hi) hi = bloom[i];
    }
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (bouquets_by(bloom, n, mid, k) >= m)
            hi = mid; /* mid works */
        else
            lo = mid + 1; /* too few */
    }
    return lo;
}

int main(void)
{
    int bloom[8] = {3, 9, 2, 6, 5, 1, 8, 4};
    printf("2 bouquets of 2: day %d\n", bouquet_day(bloom, 8, 2, 2));
    printf("3 bouquets of 2: day %d\n", bouquet_day(bloom, 8, 3, 2));
    printf("5 bouquets of 2: day %d\n", bouquet_day(bloom, 8, 5, 2));
    return 0;
}
```

</details>

```text id="lc1482-out" output-of="bouquet_day.c"
2 bouquets of 2: day 6
3 bouquets of 2: day 8
5 bouquets of 2: day -1
```

<SeeLink src="verify/see/bouquet_day.c" output="lc1482-out" label="Step through this in See" />

### Trace on our example {#lc1482-trace}

For $m = 2$ and $k = 2$ the search starts with `lo = 1` and `hi = 9`, the first and the last bloom day. The table shows each round. The open column writes the row on day `mid` with 1 for an open flower.

| round | lo | hi | mid | open | bouquets | decision |
|---|---|---|---|---|---|---|
| 1 | 1 | 9 | 5 | 10101101 | 1 | too few, lo = 6 |
| 2 | 6 | 9 | 7 | 10111101 | 2 | enough, hi = 7 |
| 3 | 6 | 7 | 6 | 10111101 | 2 | enough, hi = 6 |

In round 1 the test scans the row on day 5. The first flower is open and the run is 1. The second is closed, so the run resets to 0. The third is open (run 1), the fourth is closed (run 0), the fifth is open (run 1) and the sixth is open as well, so the run reaches 2 and one bouquet is counted. The seventh is closed and the eighth is open, which leaves a run of 1 that never grows. One bouquet is less than the 2 required, so the answer is later than day 5 and `lo` becomes 6.

In round 2 the middle day is 7. The flower at position 4 is open now, and the scan counts a bouquet at positions 3 and 4 and another at positions 5 and 6. That is two bouquets, so day 7 works and `hi` becomes 7. Round 3 tests day 6 and finds the same row, again two bouquets, so `hi` becomes 6. Now `lo` and `hi` are both 6 and the function returns 6, three rounds for nine candidate days.

For $m = 3$ the first round is the same, and day 7 is too early because it gives only 2 bouquets, so `lo` becomes 8. Day 8 opens the seventh flower, the row is 1 0 1 1 1 1 1 1, and the runs of 1, 6 give 0 and 3 bouquets, so the search ends at day 8. For $m = 5$ the request needs 10 flowers and the row has 8, so the function returns -1 before searching. The program's own record of the three runs is in the box.

<details><summary>Trace of the run</summary>

```text id="lc1482-trace" output-of="bouquet_day_trace.c"
start: lo=1 hi=9 (first and last bloom day)
round 1: lo=1 hi=9 mid=5 open=10101101 bouquets=1 -> too few, lo = 6
round 2: lo=6 hi=9 mid=7 open=10111101 bouquets=2 -> enough, hi = 7
round 3: lo=6 hi=7 mid=6 open=10111101 bouquets=2 -> enough, hi = 6
end: lo=6 hi=6, return 6
2 bouquets of 2: day 6
start: lo=1 hi=9 (first and last bloom day)
round 1: lo=1 hi=9 mid=5 open=10101101 bouquets=1 -> too few, lo = 6
round 2: lo=6 hi=9 mid=7 open=10111101 bouquets=2 -> too few, lo = 8
round 3: lo=8 hi=9 mid=8 open=10111111 bouquets=3 -> enough, hi = 8
end: lo=8 hi=8, return 8
3 bouquets of 2: day 8
m * k > n: -1
5 bouquets of 2: day -1
```

</details>

### Cost and edge cases {#lc1482-cost}

Every round of the search costs one pass over the $n$ flowers. The range of days starts with at most $D$ values, where $D$ is the largest bloom day, and each round halves it, so the search needs about $\log_2 D$ rounds. In our example 9 days shrink to 5, then 3, then 1 candidate, which agrees with the three rounds in the trace. The total is $O(n \log D)$. For $n = 10^5$ and $D = 10^9$ that is about $30$ rounds of $10^5$ steps, which is $3 \times 10^6$ steps in place of the $10^{14}$ of the brute force. The extra space is $O(1)$.

Edge cases, with the day returned:

- One bouquet from the whole row: $m = 1$ and $k = 8$ on our row gives day 9, the last bloom day, since all eight flowers must be open.
- A bouquet size of 1: with $k = 1$ adjacency no longer matters, and the answer is the $m$-th smallest bloom day. For $m = 8$ that is day 9, and for $m = 1$ it is day 1.
- One flower: bloom day 7 with $m = k = 1$ gives day 7, and with $m = 2$ the function returns -1.
- All days equal: five flowers that all open on day 4, with $m = 2$ and $k = 2$, give day 4.
- Adjacency matters: for the row 1 500 1 500, two single flowers ($m = 2$, $k = 1$) are ready on day 1, but one pair ($m = 1$, $k = 2$) must wait for day 500, because the open flowers on day 1 are not next to each other.
- Overflow: $m = k = 10^6$ gives -1 at once, because of the division in the first line.
- An empty row: the check `m > n / k` fires first, so `bloom[0]` is never read.

> [!NOTE] Interview corner
> **Say aloud.** "Flowers never close, so 'at least $m$ bouquets on day $d$' is false for a while and then true for ever. I binary search the day between the smallest and the largest bloom day. The test is one scan that counts runs of $k$ adjacent open flowers. This is the first-true shape: `hi = mid` when the day works and `lo = mid + 1` when it does not. The time is $O(n \log D)$ and the space is $O(1)$."
>
> **Usual follow-ups.**
> - Why is the answer always a bloom day? Nothing changes between two bloom days, so an answer that is not a bloom day could be moved back to the previous bloom day.
> - Can the search run over fewer candidates? Yes. Searching the sorted distinct bloom days takes about $\log_2 n$ rounds, at the price of a sort.
> - What changes when $k = 1$? The adjacency rule disappears and the answer is the $m$-th smallest bloom day.
> - What if a flower may belong to several bouquets? The test then needs another counting rule, since runs are no longer cut into separate pieces.
>
> **Classic mistakes.** Computing `m * k > n` with a product that overflows. Forgetting to reset the run counter at a closed flower. Starting from day 0 or from a fixed $10^9$ instead of the real smallest and largest bloom day, which wastes rounds and can leave `hi` on a day that is not a sure yes. Writing `hi = mid - 1` when the day works, which skips the answer. Counting `run / k` once at the end of the row, which merges runs that a closed flower separates.

<Quiz id="q1" />

<Quiz id="q2" />

## Largest smallest gap for balls {#lc1552}

Practise it on LeetCode: 1552. Magnetic Force Between Two Balls.

$n$ baskets stand on a line at distinct whole-number positions, given in any order. We have to put $m$ balls into $m$ different baskets, with $2 \le m \le n$. The balls push each other away, so we want the two closest balls to be as far apart as possible. The task is to choose the baskets so that the smallest distance between any two balls is as large as it can be, and to return that distance.

Our example has six baskets at positions 8 1 12 4 9 2 and $m = 3$ balls. Sorted, the positions are 1 2 4 8 9 12. Putting the balls in the baskets at 1, 2 and 4 gives a smallest gap of 1, which is poor. Putting them at 1, 8 and 12 gives gaps of 7 and 4, so the smallest gap is 4. No choice of three baskets does better, so the answer is 4. With $m = 4$ balls the best choice is 1, 4, 8 and 12 with a smallest gap of 3.

### Brute force {#lc1552-brute}

Sort the positions, try every way of choosing $m$ baskets out of $n$, compute the smallest gap of each choice and keep the largest of these. The program does this with a recursive function that adds one basket at a time. There are $\binom{n}{m}$ choices, and for our example that is $\binom{6}{3} = 20$. It grows quickly: for $n = 20$ and $m = 10$ there are 184756 choices, and for $n = 40$ and $m = 20$ there are about $1.4 \times 10^{11}$. With the usual $n = 10^5$ this is hopeless.

<details><summary>Brute force program</summary>

```c title="ball_gap_brute.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int_b(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static int best_b;

/* try every choice of m baskets: taken baskets so far, the last
   one at last, the smallest gap among them is mingap */
static void choose(const int pos[], int n, int m,
        int from, int taken, int last, int mingap)
{
    int i, g;
    if (taken == m) {
        if (mingap > best_b)
            best_b = mingap;
        return;
    }
    for (i = from; i < n; i++) {
        g = taken == 0 ? mingap : pos[i] - last;
        choose(pos, n, m, i + 1, taken + 1, pos[i],
               g < mingap ? g : mingap);
    }
}

/* all C(n, m) subsets: the largest smallest gap (n small only) */
int ball_gap_brute(int pos[], int n, int m)
{
    qsort(pos, (size_t)n, sizeof pos[0], cmp_int_b);
    best_b = 0;
    choose(pos, n, m, 0, 0, 0, 2147483647);
    return best_b;
}

int main(void)
{
    int pos[6] = {8, 1, 12, 4, 9, 2};
    printf("3 balls: smallest gap at best %d\n", ball_gap_brute(pos, 6, 3));
    printf("4 balls: smallest gap at best %d\n", ball_gap_brute(pos, 6, 4));
    return 0;
}
```

```text output-of="ball_gap_brute.c"
3 balls: smallest gap at best 4
4 balls: smallest gap at best 3
```

</details>

### The key observation {#lc1552-idea}

Turn the question around. Instead of asking for the best gap, ask whether a given gap $g$ is possible: can $m$ balls be placed so that every two are at least $g$ apart? If a gap $g$ fits, every smaller gap fits as well, since the same placement has all its distances at least $g$ and so at least any smaller number. If $g$ does not fit, no larger gap fits. The test is yes for small gaps and no for large ones, so the answer is the last yes. This is the mirror image of the bouquet problem, where the answer was the first yes.

The test itself is greedy. After sorting, put the first ball in the first basket, then walk along the baskets and put the next ball in the first basket that is at least $g$ away from the last ball placed. Placing every ball as far left as the rule allows never hurts, because it leaves the most room on the right for the balls still to come. If the greedy reaches $m$ balls, the gap fits, and if it runs out of baskets first, no placement works.

The range is also easy to set. A gap of 1 always fits, because the positions are distinct whole numbers and $m \le n$, so `lo` starts at 1. No gap can exceed the distance from the first to the last basket, which is the answer for $m = 2$, so `hi` starts at that distance.

### The solution in C {#lc1552-code}

`fits` is the greedy test. It counts the balls placed so far, starting with one ball in the first basket, and stops as soon as the count reaches $m$. `ball_gap` sorts the positions with `qsort` and then searches. Sorting changes the caller's array, so a caller who needs the original order passes a copy.

The loop is the last-true shape. When gap `mid` fits, `mid` may be the answer, so `lo = mid` keeps it. When it does not fit, `mid` is too wide and `hi = mid - 1` removes it. Because `lo` moves to `mid` and not past it, the midpoint must be rounded up, which is why the code adds 1 before the division: `mid = lo + (hi - lo + 1) / 2`. With the usual rounding down, `lo = 4` and `hi = 5` give `mid = 4`, a fitting gap sets `lo = 4` again, and the loop never ends.

```c id="lc1552-core"
/* Baskets at distinct positions pos[0..n-1] (any order),
   2 <= m <= n balls: the largest possible smallest gap.
   Sorts pos. */
int ball_gap(int pos[], int n, int m)
{
    int lo = 1, hi, mid;
    qsort(pos, (size_t)n, sizeof pos[0], cmp_int);
    hi = pos[n - 1] - pos[0];
    while (lo < hi) {
        mid = lo + (hi - lo + 1) / 2; /* round up */
        if (fits(pos, n, m, mid))
            lo = mid; /* mid fits */
        else
            hi = mid - 1; /* too wide */
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="ball_gap.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* pos[] sorted: can m balls go in with every two at least gap
   apart? Greedy: the first basket, then always the first basket
   far enough from the last ball. */
static int fits(const int pos[], int n, int m,
        int gap)
{
    int i, placed = 1, last = pos[0];
    for (i = 1; i < n && placed < m; i++)
        if (pos[i] - last >= gap) {
            placed++;
            last = pos[i];
        }
    return placed >= m;
}

/* Baskets at distinct positions pos[0..n-1] (any order),
   2 <= m <= n balls: the largest possible smallest gap.
   Sorts pos. */
int ball_gap(int pos[], int n, int m)
{
    int lo = 1, hi, mid;
    qsort(pos, (size_t)n, sizeof pos[0], cmp_int);
    hi = pos[n - 1] - pos[0];
    while (lo < hi) {
        mid = lo + (hi - lo + 1) / 2; /* round up */
        if (fits(pos, n, m, mid))
            lo = mid; /* mid fits */
        else
            hi = mid - 1; /* too wide */
    }
    return lo;
}

int main(void)
{
    int pos[6] = {8, 1, 12, 4, 9, 2};
    printf("3 balls: smallest gap at best %d\n", ball_gap(pos, 6, 3));
    printf("4 balls: smallest gap at best %d\n", ball_gap(pos, 6, 4));
    return 0;
}
```

</details>

```text id="lc1552-out" output-of="ball_gap.c"
3 balls: smallest gap at best 4
4 balls: smallest gap at best 3
```

<SeeLink src="verify/see/ball_gap.c" output="lc1552-out" label="Step through this in See" />

### Trace on our example {#lc1552-trace}

For $m = 3$ the sorted positions are 1 2 4 8 9 12, and the search starts with `lo = 1` and `hi = 11`, the distance from the first to the last basket.

| round | lo | hi | mid | balls placed at | placed | decision |
|---|---|---|---|---|---|---|
| 1 | 1 | 11 | 6 | 1 8 | 2 | too wide, hi = 5 |
| 2 | 1 | 5 | 3 | 1 4 8 | 3 | fits, lo = 3 |
| 3 | 3 | 5 | 4 | 1 8 12 | 3 | fits, lo = 4 |
| 4 | 4 | 5 | 5 | 1 8 | 2 | too wide, hi = 4 |

In round 1 the gap is 6. The first ball goes to 1. The basket at 2 is 1 away and the basket at 4 is 3 away, so both are skipped. The basket at 8 is 7 away, which is at least 6, so the second ball goes there. The baskets at 9 and 12 are 1 and 4 away from 8, and both are too close. Only 2 balls were placed, 3 are wanted, so the gap 6 is too wide. In round 3 the gap is 4. The balls go to 1 and 8 as before, and now the basket at 12 is exactly 4 away from 8, which is allowed because the rule is "at least", so the third ball is placed and the loop stops. After round 4 the bounds meet at 4, and that is the answer.

For $m = 4$ the first round is identical. Round 2 with gap 3 places balls at 1, 4, 8 and 12, which is 4 balls, so `lo` becomes 3. Round 3 with gap 4 places only 1, 8 and 12, so `hi` becomes 3, and the search ends with 3. The box shows the program's record of both runs.

<details><summary>Trace of the run</summary>

```text id="lc1552-trace" output-of="ball_gap_trace.c"
sorted: 1 2 4 8 9 12
start: lo=1 hi=11 (1 .. last minus first)
round 1: lo=1 hi=11 mid=6 gap 6: balls at 1 8 (2 placed) -> too wide, hi = 5
round 2: lo=1 hi=5 mid=3 gap 3: balls at 1 4 8 (3 placed) -> fits, lo = 3
round 3: lo=3 hi=5 mid=4 gap 4: balls at 1 8 12 (3 placed) -> fits, lo = 4
round 4: lo=4 hi=5 mid=5 gap 5: balls at 1 8 (2 placed) -> too wide, hi = 4
end: lo=4 hi=4, return 4
3 balls: smallest gap at best 4
sorted: 1 2 4 8 9 12
start: lo=1 hi=11 (1 .. last minus first)
round 1: lo=1 hi=11 mid=6 gap 6: balls at 1 8 (2 placed) -> too wide, hi = 5
round 2: lo=1 hi=5 mid=3 gap 3: balls at 1 4 8 12 (4 placed) -> fits, lo = 3
round 3: lo=3 hi=5 mid=4 gap 4: balls at 1 8 12 (3 placed) -> too wide, hi = 3
end: lo=3 hi=3, return 3
4 balls: smallest gap at best 3
```

</details>

### Cost and edge cases {#lc1552-cost}

The sort costs $O(n \log n)$. The search halves a range of at most $P$ values, where $P$ is the distance from the first to the last position, so it makes about $\log_2 P$ rounds, and each round is one greedy pass of $O(n)$. In our example the range of 11 gaps shrinks to 5, 3, 2 and 1 candidates, which is the four rounds of the trace. The total is $O(n \log n + n \log P)$, which is at most about $30$ rounds of $n$ steps for positions up to $10^9$. The extra space is $O(1)$ apart from the sort.

Edge cases, with the answer returned:

- Two balls: the answer is the distance from the first to the last basket, 11 for our baskets. The search has `lo < hi` and finds it, although `hi` already holds the answer.
- A ball in every basket ($m = n$): the answer is the smallest gap between neighbouring baskets. For our six baskets that is 1.
- Two baskets: positions 5 and 20 with $m = 2$ give 15.
- Large positions: baskets at 0 and $10^9$ with $m = 2$ give $10^9$. The value fits in an `int`, and so does every difference of two positions.
- Evenly spaced baskets at 1 2 3 4 5 6: three balls give 2, at 1, 3 and 5, and four balls give 1.
- Unsorted input is handled by the `qsort` call. Skipping it makes the greedy test wrong.

> [!NOTE] Interview corner
> **Say aloud.** "This maximises a minimum, so I binary search the answer. For a candidate gap I check whether $m$ balls fit with a greedy pass over the sorted baskets, which is $O(n)$. Feasibility is yes for small gaps and no for large ones, so I want the last yes: `lo = mid` when it fits, `hi = mid - 1` when it does not, with the midpoint rounded up. The range is 1 to the last position minus the first. The time is $O(n \log n + n \log P)$."
>
> **Usual follow-ups.**
> - Why is the greedy test exact? An exchange argument: in any valid placement, moving the first ball to the first basket and each later ball to the earliest allowed basket keeps every gap at least $g$ and leaves at least as much room for the rest.
> - What is the mirror problem? Minimising a maximum, such as the smallest ship capacity, where the answer is the first yes and the loop uses `hi = mid`.
> - What if positions may repeat? The gap 0 becomes possible, so `lo` starts at 0.
> - How can the chosen baskets be returned? Run the greedy once more with the final gap and record each basket where a ball is placed.
>
> **Classic mistakes.** Rounding the midpoint down while setting `lo = mid`, which loops for ever. Forgetting to sort. Writing `hi = mid` in the too-wide case, which keeps a gap that is known to fail. Starting the greedy without a ball in the first basket. Treating a pass that ends early as a yes. Using the first-true shape, which returns the smallest gap that fails.

<Quiz id="q3" />

<Quiz id="q4" />

## Two directions of the same search {#closing}

Both problems search over answers with a test that changes its result once. In the bouquet problem the test is false for early days and true for later days, so the answer is the first true value. The loop keeps a day that works with `hi = mid`, discards a day that fails with `lo = mid + 1`, and the midpoint can round down. In the ball problem the test is true for small gaps and false for large ones, so the answer is the last true value. The loop keeps a gap that fits with `lo = mid`, discards one that does not with `hi = mid - 1`, and the midpoint must round up.

To choose the shape, ask whether the answer is the smallest value that works or the largest value that works, and write the loop so that the bound that moves to `mid` is the one that stays on the working side. In both problems the test is a single pass over the input, so the whole search costs about 30 passes for values up to $10^9$.

<Quiz id="q5" />
