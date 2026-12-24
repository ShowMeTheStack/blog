---
title: "Binary Search, Round 2, 9: Smallest Ship Capacity and Smallest Divisor Under a Limit"
slug: "binary-search-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two binary-search problems that search the answer itself: the smallest ship capacity that delivers every parcel in time, and the smallest divisor whose rounded-up quotients add up to at most a limit."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 186
teaches: [lc1011-capacity-to-ship-packages-within-d-days, lc1283-find-the-smallest-divisor-given-a-threshold]
mentions: [binary-search, sorted-precondition, loop-invariant, midpoint-overflow]
prerequisites: [binary-search, binary-search-problems-8]
merged_from: []
---

[Binary search on the answer](/binary-search#on-the-answer) works whenever the answer is a whole number and a yes/no test on a candidate flips exactly once, from no to yes, as the candidate grows. The [previous chapter](/binary-search-problems-8#lc875) used it to find the slowest eating speed that finishes a set of piles in time. This chapter gives two more problems of the same kind, and the main skill practised here is recognising the template: a range that surely contains the answer, a check that is a plain loop, and a test that flips once.

The first problem asks for the smallest capacity of a ship that delivers all parcels within a number of days. The second asks for the smallest divisor for which the rounded-up quotients of a list add up to at most a limit. The second one is the eating-speed problem in different clothes.

## Smallest daily capacity that ships everything in time {#lc1011}

Practise it on LeetCode: 1011. Capacity To Ship Packages Within D Days.

A conveyor belt carries $n$ parcels in a fixed order, and parcel $i$ weighs $w_i \ge 1$. A ship sails once a day and carries at most $c$ units of weight. Each day the ship takes parcels from the front of the belt, in order, for as long as the next parcel still fits, and then sails. The order cannot be changed and a parcel cannot be split. Everything has to be delivered within $d \ge 1$ days. We want the smallest capacity $c$ that makes this possible. The weights add up to less than $2 \times 10^9$, so the total fits in an `int`.

Our parcels weigh 3 2 2 4 1 4, so $n = 6$, the heaviest parcel weighs 4 and the total is 16. Let $d = 3$. With capacity 6 the days are [3 2] [2 4] [1 4], which is 3 days, so the ship is big enough. With capacity 5 the days are [3 2] [2] [4 1] [4], which is 4 days, one too many. The answer is 6. If the same parcels must be delivered in $d = 2$ days, the answer is 9, with the days [3 2 2] and [4 1 4]. Capacity 8 would need 3 days.

### Brute force {#lc1011-brute}

The simplest method tries the capacities $4, 5, 6, \dots$ in turn, starting at the heaviest parcel because a smaller ship cannot carry it at all. For each capacity it counts the days with one pass over the parcels: keep adding parcels to the current day, and when the next one does not fit, start a new day. It stops at the first capacity that needs at most $d$ days. This always ends, because with a capacity equal to the total weight one day is enough.

On our example it tries the capacities 4, 5 and 6, which is 3 tries of 6 parcels each. In general it makes up to (total minus heaviest) tries of $n$ steps each. For $n = 50{,}000$ parcels of weight up to 500 the total can reach $2.5 \times 10^7$, and the brute force then needs about $10^{12}$ steps, far too many.

<details><summary>Brute force program</summary>

```c title="ship_capacity_brute.c"
#include <stdio.h>

/* Brute force: try c = heaviest parcel, then c + 1, c + 2, ...
   and count the days each time, until d days are enough. */
int min_capacity_brute(const int w[], int n,
                       int d)
{
    int c, i, days, load;
    c = 0;
    for (i = 0; i < n; i++)
        if (w[i] > c)
            c = w[i];
    for (;; c++) {
        days = 1;
        load = 0;
        for (i = 0; i < n; i++) {
            if (w[i] > c - load) {
                days++;
                load = 0;
            }
            load += w[i];
        }
        if (days <= d)
            return c;
    }
}

int main(void)
{
    int w[] = {3, 2, 2, 4, 1, 4};
    int c;
    c = min_capacity_brute(w, 6, 3);
    printf("smallest capacity %d\n", c);
    return 0;
}
```

```text output-of="ship_capacity_brute.c"
smallest capacity 6
```

</details>

### The key observation {#lc1011-idea}

A bigger ship never needs more days, because every day can carry at least what it carried before. Along the capacities 4 to 16 of our example the number of days is

- 5 days for capacity 4,
- 4 days for capacity 5,
- 3 days for capacities 6, 7 and 8,
- 2 days for capacities 9 to 15,
- 1 day for capacity 16.

The test "at most 3 days" therefore reads no, no, yes, yes, yes, and so on, and it flips once. That is the shape binary search on the answer needs, and the answer is the first yes.

The range is easy to name. The answer is at least the heaviest parcel, since a smaller ship cannot lift it, and at most the total weight, since a ship that carries everything needs one day. So we search $c$ between $\text{lo}$ = heaviest and $\text{hi}$ = total. For our example that is 4 to 16.

The test for one capacity is the greedy pass from the brute force. Filling each day as far as the order allows never costs extra days, since a parcel that was sent earlier leaves more room for the ones behind it. So the number of days that the pass counts is the true minimum for that capacity.

### The solution in C {#lc1011-code}

The solution has two functions. `days_needed(w, n, c)` is the test: it starts with `days = 1` and `load = 0`, and for each parcel it checks whether the parcel fits on the current day. If it does not, `days` grows by one and `load` returns to 0. Then the parcel is added to `load`. The fit test is written `w[i] > c - load`, which means the same as `load + w[i] > c` but never forms the sum, so it cannot overflow. Every parcel is at most $c$, because the search never tries a capacity below the heaviest parcel.

`min_capacity` is the search, shown below. A first loop finds the heaviest parcel for `lo` and adds all weights for `hi`. The search loop is the usual first-yes loop: if `mid` is enough, then `mid` may itself be the answer, so `hi = mid`; if `mid` needs too many days, so does every smaller capacity, so `lo = mid + 1`. The loop ends when `lo` equals `hi`.

```c id="lc1011-core"
/* Smallest capacity that ships everything within d days
   (d >= 1). The weights add up to less than 2 * 10^9. */
int min_capacity(const int w[], int n, int d)
{
    int lo = 0, hi = 0, mid, i;
    for (i = 0; i < n; i++) {
        if (w[i] > lo)
            lo = w[i];      /* heaviest */
        hi += w[i];         /* the sum */
    }
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (days_needed(w, n, mid) <= d)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="ship_capacity.c"
#include <stdio.h>

/* Days needed to ship w[0..n-1] in this order with a ship that
   carries at most c a day; every w[i] <= c. A parcel that does
   not fit any more starts the next day. w[i] > c - load
   is load + w[i] > c written so that it cannot overflow. */
int days_needed(const int w[], int n, int c)
{
    int i, days = 1, load = 0;
    for (i = 0; i < n; i++) {
        if (w[i] > c - load) {
            days++;
            load = 0;
        }
        load += w[i];
    }
    return days;
}

/* Smallest capacity that ships everything within d days
   (d >= 1). The weights add up to less than 2 * 10^9. */
int min_capacity(const int w[], int n, int d)
{
    int lo = 0, hi = 0, mid, i;
    for (i = 0; i < n; i++) {
        if (w[i] > lo)
            lo = w[i];      /* heaviest */
        hi += w[i];         /* the sum */
    }
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (days_needed(w, n, mid) <= d)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int w[] = {3, 2, 2, 4, 1, 4};
    int c;
    c = min_capacity(w, 6, 3);
    printf("smallest capacity %d\n", c);
    return 0;
}
```

</details>

```text id="lc1011-out" output-of="ship_capacity.c"
smallest capacity 6
```

<SeeLink src="verify/see/ship_capacity.c" output="lc1011-out" label="Step through this in See" />

### Trace on our example {#lc1011-trace}

Each row of the trace is one round of the search for $d = 3$. In round 1 the range is 4 to 16 and `mid` is 10. Capacity 10 packs the days as [3 2 2] and [4 1 4], which is 2 days, at most 3, so the answer is at most 10 and `hi` becomes 10. In round 2 the middle of 4 to 10 is 7. The days are [3 2 2], [4 1] and [4], which is 3 days, still enough, so `hi` becomes 7. In round 3 the middle of 4 to 7 is 5, and now the parcels need 4 days, which is too many, so every capacity up to 5 fails and `lo` becomes 6. In round 4 the middle of 6 to 7 is 6, which needs 3 days, so `hi` becomes 6. Now `lo` and `hi` are both 6, and 6 is the answer.

The same search with $d = 2$ also takes 4 rounds. Capacities 10 and 9 are enough, 7 and 8 are not, so the range closes on 9, which matches the answer found by hand above.

<details><summary>Trace of the run</summary>

```text id="lc1011-trace"
min_capacity(d=3): start lo=4 (the heaviest parcel) hi=16 (the sum)
 step 1: lo=4 hi=16 mid=10, days: [3 2 2] [4 1 4] = 2 days, 2 <= 3 is yes -> hi=10
 step 2: lo=4 hi=10 mid=7, days: [3 2 2] [4 1] [4] = 3 days, 3 <= 3 is yes -> hi=7
 step 3: lo=4 hi=7 mid=5, days: [3 2] [2] [4 1] [4] = 4 days, 4 <= 3 is no -> lo=6
 step 4: lo=6 hi=7 mid=6, days: [3 2] [2 4] [1 4] = 3 days, 3 <= 3 is yes -> hi=6
 stop: lo=hi=6
min_capacity(d=2): start lo=4 (the heaviest parcel) hi=16 (the sum)
 step 1: lo=4 hi=16 mid=10, days: [3 2 2] [4 1 4] = 2 days, 2 <= 2 is yes -> hi=10
 step 2: lo=4 hi=10 mid=7, days: [3 2 2] [4 1] [4] = 3 days, 3 <= 2 is no -> lo=8
 step 3: lo=8 hi=10 mid=9, days: [3 2 2] [4 1 4] = 2 days, 2 <= 2 is yes -> hi=9
 step 4: lo=8 hi=9 mid=8, days: [3 2 2] [4 1] [4] = 3 days, 3 <= 2 is no -> lo=9
 stop: lo=hi=9
```

</details>

### Cost and edge cases {#lc1011-cost}

The range from the heaviest parcel to the total halves in every round, so the search makes about $\log_2$ of its length in rounds. Our range has 13 candidates and needed 4 rounds. Each round runs `days_needed`, which is one pass of $n$ steps, so the time is $O(n \log S)$ where $S$ is the total weight, and the extra space is $O(1)$. For $n = 50{,}000$ and a total of $2.5 \times 10^7$, which is below $2^{25}$, there are at most 25 rounds, so about $1.25 \times 10^6$ steps against $10^{12}$ for the brute force.

Edge cases, with the capacity returned:

- One parcel: a single parcel of weight 7 with $d = 1$ gives 7.
- One day: the parcels 3 2 2 4 1 4 with $d = 1$ give 16, the total.
- At least as many days as parcels: with $d = 6$ the answer is 4, and with $d = 10$ it is still 4. The search never goes below the heaviest parcel, so no special case is needed.
- All parcels equal: three parcels of 500 give 1500 for $d = 1$ and 1000 for $d = 2$. A parcel cannot be split, so 750 is not possible.
- All ones: five parcels of weight 1 with $d = 2$ give 3, which is 5 divided by 2, rounded up.
- Heavy ends: 10 1 1 1 1 10 with $d = 2$ gives 12.
- Huge weights: two parcels of $10^9$ give $2 \times 10^9$ for $d = 1$ and $10^9$ for $d = 2$. The total still fits in an `int`, as promised.

> [!NOTE] Interview corner
> **Say aloud.** "A bigger ship never needs more days, so the test 'days at most $d$' flips once along the capacity. I search the first yes between the heaviest parcel and the total weight. The test is one greedy pass that counts days. The time is $O(n \log S)$ with $O(1)$ space, and I compare `w[i] > c - load` so that nothing overflows."
>
> **Usual follow-ups.**
> - What if $d \ge n$? The answer is the heaviest parcel, and the search finds it without a special case.
> - What if the parcels may be reordered? Then the problem becomes bin packing, which is NP-hard, and the greedy pass is no longer an exact test.
> - Can the range be tighter? Yes: `lo` can start at the larger of the heaviest parcel and the total divided by $d$, rounded up. This only shortens the search.
> - Which other problem has the same test? The eating speed of the previous chapter, and the next problem below.
>
> **Classic mistakes.** Starting `lo` at 1, so that capacities below the heaviest parcel are tested and the count of days is meaningless. Starting `days` at 0. Writing `load + w[i] >= c`, which wrongly closes a day when a parcel exactly fills the ship. Writing `hi = mid - 1` in the yes branch, which can skip the answer. Adding weights in the test without regard to overflow.

<Quiz id="q1" />

<Quiz id="q2" />

## Smallest divisor that keeps the rounded-up sum under a limit {#lc1283}

Practise it on LeetCode: 1283. Find the Smallest Divisor Given a Threshold.

Given a list $a$ of $n$ positive integers and a limit $t \ge n$, choose a positive whole number $d$. Divide every $a_i$ by $d$, round each quotient up to a whole number, and add the results. We want the smallest $d$ for which this sum is at most $t$. Because $t \ge n$, an answer always exists: when $d$ is the largest value in the list, every quotient is 1 and the sum is $n$.

Our list is 7 15 4 10, so $n = 4$, with $t = 8$. For $d = 5$ the sum is $2 + 3 + 1 + 2 = 8$, which is allowed. For $d = 4$ it is $2 + 4 + 1 + 3 = 10$, which is too much. The answer is 5. For $t = 5$ the answer is 10, because $1 + 2 + 1 + 1 = 5$ at $d = 10$, while $d = 9$ gives $1 + 2 + 1 + 2 = 6$.

This is the eating-speed problem again. The divisor plays the part of the speed, the rounded-up quotients are the hours of each pile, and $t$ is the time allowed. Seeing that is half of the solution.

### Brute force {#lc1283-brute}

The brute force tries $d = 1, 2, 3, \dots$ and adds up the rounded-up quotients each time, stopping at the first sum that is at most $t$. On our example it makes 5 tries of 4 values each. For $n = 50{,}000$ values up to $10^6$ it can need $10^6$ tries of $n$ steps, which is about $5 \times 10^{10}$ steps.

<details><summary>Brute force program</summary>

```c title="min_divisor_brute.c"
#include <stdio.h>

/* Brute force: try d = 1, 2, 3, ... and add up the rounded-up
   quotients each time, until the sum fits under t. */
int min_divisor_brute(const int a[], int n,
                      int t)
{
    int d, i, s;
    for (d = 1; ; d++) {
        s = 0;
        for (i = 0; i < n; i++)
            s += (a[i] - 1) / d + 1;
        if (s <= t)
            return d;
    }
}

int main(void)
{
    int a[] = {7, 15, 4, 10};
    int d;
    d = min_divisor_brute(a, 4, 8);
    printf("smallest divisor %d\n", d);
    return 0;
}
```

```text output-of="min_divisor_brute.c"
smallest divisor 5
```

</details>

### The key observation {#lc1283-idea}

A larger divisor never makes the sum larger, since each quotient can only shrink. Along $d = 1, 2, 3, \dots$ the sums for our list are 36, 19, 14, 10, 8, 8, 7, 6, 6, 5, 5, 5, 5, 5, 4, and the test "sum at most 8" reads no, no, no, no, yes, yes, and so on. It flips once, so we look for the first yes. The range is 1 to the largest value in the list: at 15 every quotient is 1 and the sum is $n \le t$, so the range always contains an answer.

The rounded-up quotient of $a_i$ by $d$ is written `(a[i] - 1) / d + 1` in C. It is valid for $a_i \ge 1$ and avoids the sum $a_i + d - 1$, which could overflow for values near the `int` limit.

### The solution in C {#lc1283-code}

The code has the same two parts as before: a check, `ceil_sum`, and a search, `min_divisor`. `ceil_sum` adds the rounded-up quotients and stops as soon as the running sum passes the limit, which both saves time and keeps the sum from overflowing. `min_divisor` starts `lo` at 1, finds the largest value for `hi`, and runs the first-yes loop: if `ceil_sum` at `mid` is at most `t`, then `hi = mid`, otherwise `lo = mid + 1`. The comment above it records the requirement $t \ge n$. Compared with the speed search of the previous chapter only the names differ.

```c id="lc1283-core"
/* Smallest divisor d >= 1 with ceil_sum(d) <= t.
   Needs t >= n, otherwise no divisor works. */
int min_divisor(const int a[], int n, int t)
{
    int lo = 1, hi = 1, mid, i;
    for (i = 0; i < n; i++)
        if (a[i] > hi)
            hi = a[i];      /* largest */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (ceil_sum(a, n, mid, t) <= t)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}
```

<details><summary>Full program</summary>

```c title="min_divisor.c"
#include <stdio.h>

/* Sum of a[i] / d rounded up, for a[0..n-1] with every
   a[i] >= 1. Stops as soon as the sum passes limit, so it
   cannot overflow. */
int ceil_sum(const int a[], int n,
             int d, int limit)
{
    int i, s = 0;
    for (i = 0; i < n; i++) {
        /* a[i] / d, rounded up */
        s += (a[i] - 1) / d + 1;
        if (s > limit)
            return s;
    }
    return s;
}

/* Smallest divisor d >= 1 with ceil_sum(d) <= t.
   Needs t >= n, otherwise no divisor works. */
int min_divisor(const int a[], int n, int t)
{
    int lo = 1, hi = 1, mid, i;
    for (i = 0; i < n; i++)
        if (a[i] > hi)
            hi = a[i];      /* largest */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (ceil_sum(a, n, mid, t) <= t)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

int main(void)
{
    int a[] = {7, 15, 4, 10};
    int d;
    d = min_divisor(a, 4, 8);
    printf("smallest divisor %d\n", d);
    return 0;
}
```

</details>

```text id="lc1283-out" output-of="min_divisor.c"
smallest divisor 5
```

<SeeLink src="verify/see/min_divisor.c" output="lc1283-out" label="Step through this in See" />

### Trace on our example {#lc1283-trace}

The trace for $t = 8$ starts with `lo` 1 and `hi` 15, the largest value. In round 1 `mid` is 8 and the sum is $1 + 2 + 1 + 2 = 6$, which is allowed, so `hi` becomes 8. In round 2 the middle of 1 to 8 is 4, the sum is 10, which is too much, and `lo` becomes 5. In round 3 the middle of 5 to 8 is 6, with sum 8, so `hi` becomes 6. In round 4 `mid` is 5, again with sum 8, so `hi` becomes 5 and the loop stops at 5.

Round 4 is needed even though round 3 already gave a yes. The yes at 6 only says the answer is at most 6, and the search has to test 5 to learn that it is the first yes.

For $t = 5$ the search first fails at 8, where the sum is 6, so `lo` becomes 9. It then succeeds at 12 and at 10, fails at 9 with sum 6, and ends at 10, in 4 rounds as well.

<details><summary>Trace of the run</summary>

```text id="lc1283-trace"
min_divisor(t=8): start lo=1 hi=15 (the largest value)
 step 1: lo=1 hi=15 mid=8, sum = 1 + 2 + 1 + 2 = 6, 6 <= 8 is yes -> hi=8
 step 2: lo=1 hi=8 mid=4, sum = 2 + 4 + 1 + 3 = 10, 10 <= 8 is no -> lo=5
 step 3: lo=5 hi=8 mid=6, sum = 2 + 3 + 1 + 2 = 8, 8 <= 8 is yes -> hi=6
 step 4: lo=5 hi=6 mid=5, sum = 2 + 3 + 1 + 2 = 8, 8 <= 8 is yes -> hi=5
 stop: lo=hi=5
min_divisor(t=5): start lo=1 hi=15 (the largest value)
 step 1: lo=1 hi=15 mid=8, sum = 1 + 2 + 1 + 2 = 6, 6 <= 5 is no -> lo=9
 step 2: lo=9 hi=15 mid=12, sum = 1 + 2 + 1 + 1 = 5, 5 <= 5 is yes -> hi=12
 step 3: lo=9 hi=12 mid=10, sum = 1 + 2 + 1 + 1 = 5, 5 <= 5 is yes -> hi=10
 step 4: lo=9 hi=10 mid=9, sum = 1 + 2 + 1 + 2 = 6, 6 <= 5 is no -> lo=10
 stop: lo=hi=10
trace matches the real functions: yes
```

</details>

### Cost and edge cases {#lc1283-cost}

The range 1 to the largest value $M$ halves in every round, so there are about $\log_2 M$ rounds, and each round is one pass of $n$ divisions. The time is $O(n \log M)$ and the space is $O(1)$. For $n = 50{,}000$ and $M = 10^6$, which is below $2^{20}$, that is at most 20 rounds and about $10^6$ steps, against $5 \times 10^{10}$ for the brute force.

Edge cases, with the divisor returned:

- One value: the list 1 with $t = 1$ gives 1.
- All equal: 5 5 5 with $t = 3$ gives 5, and with $t = 6$ gives 3.
- All ones: 1 1 1 1 with $t = 4$ gives 1, and the loop does not run because `lo` and `hi` both start at 1.
- $t = n$: 7 15 4 10 with $t = 4$ gives 15, the largest value.
- A generous limit: the same list with $t = 36$, its plain sum, gives 1.
- Huge values: a single value of $10^9$ with $t = 1$ gives $10^9$. The list $10^9$, $10^9$, 1 with $t = 5$ gives $5 \times 10^8$. The early stop in `ceil_sum` keeps the sum small.
- $t < n$: no divisor works, because every quotient is at least 1. A careful solution returns -1 before searching.

> [!NOTE] Interview corner
> **Say aloud.** "This is the eating-speed problem: the divisor is the speed and the rounded-up quotients are the hours. A larger divisor never raises the sum, so I binary search the first $d$ with sum at most $t$ between 1 and the largest value. The time is $O(n \log M)$. I round up with `(a[i] - 1) / d + 1` and stop adding once the sum passes $t$."
>
> **Usual follow-ups.**
> - What if $t < n$? Return -1 before searching.
> - Why is 1 a safe lower end? A divisor must be positive, and at $d = 1$ the sum is the plain sum, the largest possible.
> - Why is the largest value enough as the upper end? At that divisor every quotient is 1, and a bigger divisor changes nothing.
> - What if the question asks for the largest $d$ whose sum is still at least $t$? The answer is then the last yes, so the loop rounds `mid` up and sets `lo = mid`, as in the square-root example of the theory chapter.
>
> **Classic mistakes.** Starting `lo` at 0, which divides by zero. Rounding the quotients down. Writing `(a[i] + d - 1) / d`, which can overflow. Recoding a new brute force under time pressure instead of recognising the template.

<Quiz id="q3" />

<Quiz id="q4" />

## Recognising a search on the answer {#closing}

Both problems ask for the smallest number that satisfies a condition, and in both the condition can be tested for one candidate by a short loop. The ship needs a count of days, the divisor needs a sum of quotients, and each count shrinks or stays the same as the candidate grows. This makes the test flip once from no to yes, and binary search finds the flip.

To use the template, write three things down. First, a range that surely contains the answer: the heaviest parcel to the total weight, or 1 to the largest value. Second, the check for one candidate as a plain loop, written so that it cannot overflow. Third, the update that keeps the first yes: `hi = mid` when the check passes and `lo = mid + 1` when it fails. The total time is the cost of one check multiplied by the number of rounds, and the number of rounds is about the base-2 logarithm of the length of the range.

<Quiz id="q5" />
