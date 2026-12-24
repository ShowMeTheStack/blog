---
title: "DP One Dimension, Round 2, 5: Best Product Subarray and Taxi Earnings Over a Road"
slug: "dp-one-dimension-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two one-dimensional dynamic programming problems: the largest product of a block of neighbouring numbers, where negative values can flip the answer, and the most money a taxi can earn on a straight road with ride requests."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 330
teaches: [lc152-maximum-product-subarray, lc2008-maximum-earnings-from-taxi]
mentions: [overlapping-subproblems, optimal-substructure, memoization, tabulation]
prerequisites: [dynamic-programming, dp-one-dimension-problems-4]
merged_from: []
---

A one-dimensional dynamic programming problem is solved by the questions of [designing the state](/dynamic-programming#state-design): what one table entry means, how it follows from earlier entries, which entries are known at the start, in which order they are filled, and which entry is the answer. The [previous chapter](/dp-one-dimension-problems-4) did this for travel passes and for painting houses. The two problems here show two ways in which the state can be less obvious. In the first, one number per position is not enough, and the state is a pair: the largest and the smallest product of a block that ends there. In the second, the positions of the table are the points of a road, and an entry reads a cell that lies far behind it, so the whole table has to be kept.

The first problem asks for the largest product of a contiguous block of numbers, and the second asks for the most money that taxi rides along a road can earn.

## The largest product of a contiguous block {#lc152}

Practise it on LeetCode: 152. Maximum Product Subarray.

You are given a list of $n$ integers, with $n$ at least 1 and every value between $-9$ and 9. A block is one or more values that stand next to each other. Find the largest product that any block can have. It is promised that the product of every block fits in an `int`.

Our example is the list 2, -3, 4, -1, 0, 5, -2. The block 2, -3, 4, -1 has the product 24, because the two negative values cancel each other. After the 0 nothing can beat it: the value 5 alone gives 5, and 5 times -2 gives -10. So the answer is 24. The answer may also be negative: for the one-element list -4 it is -4, because a block must contain at least one value.

The problem looks like the maximum subarray sum solved by [Kadane's algorithm](/prefix-sums-and-subarray-problems#kadane), where the state is the best block that ends at the current position. A product behaves differently from a sum, because multiplying by a negative value turns a very small number into a very large one.

### Brute force {#lc152-brute}

The direct method tries every block. For each start `i` it lets the end `j` grow and keeps a running product, so each new block costs one multiplication. A list of $n$ values has $n(n+1)/2$ blocks, because the starts 0, 1, ..., $n-1$ have $n$, $n-1$, ..., 1 possible ends and $1 + 2 + \dots + n = n(n+1)/2$. For our 7 values that is 28 blocks, which the program prints. The count grows with the square of $n$: 5050 blocks for $n = 100$, 500500 for $n = 1000$ and 50005000 for $n = 10000$. With $n = 50000$ the count passes a billion multiplications, which is too slow.

<details><summary>Brute force program</summary>

```c title="best_product_brute.c"
#include <stdio.h>

static long blocks;    /* how many blocks the brute force looked at */

/* try every block a[i..j], multiply as j grows, keep the best */
int best_product_brute(const int a[], int n)
{
    int best, i, j, p;

    if (n < 1)
        return 0;
    best = a[0];
    for (i = 0; i < n; i++) {
        p = 1;
        for (j = i; j < n; j++) {
            p *= a[j];        /* a[i] * ... * a[j] */
            blocks++;
            if (p > best)
                best = p;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {2, -3, 4, -1, 0, 5, -2};
    long n;
    int got;

    got = best_product_brute(a, 7);
    printf("best_product_brute = %d, %ld blocks\n", got, blocks);
    for (n = 100; n <= 10000; n *= 10)
        printf("n = %ld: %ld blocks\n", n, n * (n + 1) / 2);
    n = 20000;
    printf("n = %ld: %ld blocks\n", n, n * (n + 1) / 2);
    return 0;
}
```

```text output-of="best_product_brute.c"
best_product_brute = 24, 28 blocks
n = 100: 5050 blocks
n = 1000: 500500 blocks
n = 10000: 50005000 blocks
n = 20000: 200010000 blocks
```

</details>

### The key observation {#lc152-idea}

Take the state of Kadane's algorithm: the value of the best block that ends at position $i$. A block that ends at $i$ is either the single value $a[i]$ or a block that ends at $i-1$ with $a[i]$ appended. For a sum we would append $a[i]$ to the best block ending at $i-1$. For a product that is not safe. If $a[i]$ is negative, the block that gives the largest product after the multiplication is the one with the smallest product before it. In our example the block 2, -3, 4 has the product -24, which is hopeless on its own. Multiplied by the next value -1 it becomes 24, the answer.

So two numbers are kept for every position: `hi`, the largest product of a block that ends here, and `lo`, the smallest one. The new `hi` is the largest of three candidates: $a[i]$ alone, $a[i]$ times the old `hi`, and $a[i]$ times the old `lo`. The new `lo` is the smallest of the same three candidates. A negative $a[i]$ swaps the roles of the two numbers, and a zero makes both of them 0, which means that the next block starts afresh. The answer is the largest `hi` over all positions. Written as a recipe for the questions of dynamic programming: the state is the pair (`hi`, `lo`) at position $i$, the base case is $a[0]$ for both, the order is left to right, and the answer is the maximum of all `hi` values.

### The solution in C {#lc152-code}

The function keeps `hi`, `lo` and `best` in three variables, and each entry reads only the previous one, so no table is needed. The names `big` and `small` are two helpers that return the larger and the smaller of two integers; they appear in the full program. Before the loop, `hi`, `lo` and `best` are all set to `a[0]`, since the only block that ends at position 0 is `a[0]` itself. In each round `ph` and `pl` hold the old `hi` and the old `lo` multiplied by `x`. They are computed first and then used for both updates, because the update of `hi` would otherwise overwrite a value that the update of `lo` still needs. Then `hi` and `lo` take the largest and the smallest of `x`, `ph` and `pl`, and `best` keeps the largest `hi` seen so far.

```c id="lc152-core"
/* the largest product of a contiguous block of a[0..n-1]
   (at least 1 value; every block's product fits in an int) */
int best_product(const int a[], int n)
{
    int hi, lo, best, i, x, ph, pl;

    if (n < 1)
        return 0;
    hi = lo = best = a[0];  /* blocks ending at 0 */
    for (i = 1; i < n; i++) {
        x = a[i];
        ph = hi * x;        /* extend the largest */
        pl = lo * x;        /* extend the smallest */
        hi = big(x, big(ph, pl));  /* largest at i */
        lo = small(x, small(ph, pl)); /* smallest */
        best = big(best, hi);
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="best_product.c"
#include <stdio.h>

static int big(int a, int b)
{
    return a > b ? a : b;
}

static int small(int a, int b)
{
    return a < b ? a : b;
}

/* the largest product of a contiguous block of a[0..n-1]
   (at least 1 value; every block's product fits in an int) */
int best_product(const int a[], int n)
{
    int hi, lo, best, i, x, ph, pl;

    if (n < 1)
        return 0;
    hi = lo = best = a[0];  /* blocks ending at 0 */
    for (i = 1; i < n; i++) {
        x = a[i];
        ph = hi * x;        /* extend the largest */
        pl = lo * x;        /* extend the smallest */
        hi = big(x, big(ph, pl));  /* largest at i */
        lo = small(x, small(ph, pl)); /* smallest */
        best = big(best, hi);
    }
    return best;
}

int main(void)
{
    int a[] = {2, -3, 4, -1, 0, 5, -2};

    printf("best_product = %d\n", best_product(a, 7));
    return 0;
}
```

</details>

```text id="lc152-out" output-of="best_product.c"
best_product = 24
```

<SeeLink src="verify/see/best_product.c" output="lc152-out" label="Step through this in See" />

### Trace on our example {#lc152-trace}

The trace shows the values after each position, and the steps below follow it. The first value is 2, so `hi`, `lo` and `best` all start at 2.

- At $i = 1$, $x = -3$. Both products are $2 \cdot (-3) = -6$. The candidates are -3, -6 and -6, so `hi` is -3 and `lo` is -6. The best stays 2.
- At $i = 2$, $x = 4$. The products are $-3 \cdot 4 = -12$ and $-6 \cdot 4 = -24$. Now `hi` is 4, the single value, and `lo` is -24. The best becomes 4.
- At $i = 3$, $x = -1$. The product of `hi` is $4 \cdot (-1) = -4$ and the product of `lo` is $-24 \cdot (-1) = 24$. The smallest number has become the largest, so `hi` is 24 and `lo` is -4. The best becomes 24. This is the position that shows why `lo` is needed.
- At $i = 4$, $x = 0$. Both products are 0, so `hi` and `lo` are 0. A zero ends every block that contains it, and the next block starts afresh. The best stays 24.
- At $i = 5$, $x = 5$. Both products are 0, and the value 5 alone is larger, so `hi` is 5 while `lo` stays 0.
- At $i = 6$, $x = -2$. The products are $5 \cdot (-2) = -10$ and $0 \cdot (-2) = 0$. The candidates are -2, -10 and 0, so `hi` is 0 and `lo` is -10. The best stays 24.

The function returns 24.

<details><summary>Trace of the run</summary>

```text id="lc152-trace" output-of="best_product_trace.c"
start: hi=2 lo=2 best=2
i=1 x=-3: ph=2*-3=-6 pl=2*-3=-6 -> hi=-3 lo=-6 best=2
i=2 x=4: ph=-3*4=-12 pl=-6*4=-24 -> hi=4 lo=-24 best=4
i=3 x=-1: ph=4*-1=-4 pl=-24*-1=24 -> hi=24 lo=-4 best=24
i=4 x=0: ph=24*0=0 pl=-4*0=0 -> hi=0 lo=0 best=24
i=5 x=5: ph=0*5=0 pl=0*5=0 -> hi=5 lo=0 best=24
i=6 x=-2: ph=5*-2=-10 pl=0*-2=0 -> hi=0 lo=-10 best=24
answer: 24
```

</details>

### Cost and edge cases {#lc152-cost}

The loop runs $n - 1$ times, and every round does a fixed number of multiplications and comparisons, so the time is $O(n)$. The variables `hi`, `lo`, `best` and a few temporaries are all that is stored, so the space is $O(1)$. For $n = 50000$ this is about fifty thousand rounds against more than a billion blocks for the brute force.

Edge cases:

- The statement promises at least one value. For an empty list the function returns 0, and an interviewer should be told that this is a choice.
- One value: the answer is the value itself, even when it is negative. Starting `best` at 0 instead of `a[0]` would return 0 for the list -4, which is wrong.
- Two negative values, such as -2, -3: the answer is 6, from the block of both.
- A zero between negative values, such as -2, 0, -3: the zero keeps them apart, so the answer is 0.
- Three negative values, such as -1, -1, -1: any two of them give 1, and that is the answer.
- All zeros: the answer is 0, and a zero is a legal block.
- Overflow: every `ph` and `pl` is the product of a block, so the promise of the statement covers them. Without that promise a wider type would be needed.

> [!NOTE] Interview corner
> **What to say aloud.** "The state at position $i$ is the largest and the smallest product of a block ending at $i$, because a negative value swaps their roles and a zero resets both. The new largest is the maximum of $a[i]$, $a[i]$ times the old largest and $a[i]$ times the old smallest, and the new smallest is the minimum of the same three. The answer is the largest value seen. It is one pass, $O(n)$ time and $O(1)$ space."
>
> **Usual follow-ups.** Why the smallest product must be kept: in our trace -24 times -1 gives 24. Another solution with two passes: the best block is a prefix or a suffix of a stretch without zeros, so multiply from the left and from the right and restart after each zero. Returning the block itself: remember where `hi` restarts at `x` and where `best` grows. The maximum sum instead of the product, which needs only the `hi` track.
>
> **Classic mistakes.** Keeping only the largest product, which gives 3 for the list -2, 3, -4 instead of 24. Updating `lo` after `hi` has already changed, instead of using the old `hi`. Leaving out $a[i]$ alone as a candidate, which breaks the restart after a zero. Starting `best` at 0. Treating a zero as a value to skip, when it is a block with the product 0.

<Quiz id="q1" />

<Quiz id="q2" />

## Taxi rides along a road for the most money {#lc2008}

Practise it on LeetCode: 2008. Maximum Earnings From Taxi.

A straight road has the points 1, 2, ..., $n$. A taxi drives from point 1 to point $n$ and only moves forward. There are $m$ ride requests, and a request $(s, e, \text{tip})$ means: pick up a passenger at point $s$, drop them at point $e$, with $s < e$, and earn $e - s + \text{tip}$ rupees. The taxi carries one passenger at a time, and it may pick up a new passenger at the very point where it dropped the previous one. Choose rides so that the total money is as large as possible.

Our example has $n = 10$ and five rides. The rides $(1, 5, 1)$, $(4, 8, 2)$, $(2, 4, 4)$, $(8, 10, 1)$ and $(5, 9, 3)$ pay 5, 6, 6, 3 and 7 rupees. The best choice is $(2, 4, 4)$, then $(4, 8, 2)$, then $(8, 10, 1)$, picking up each passenger exactly where the last one was dropped, for $6 + 6 + 3 = 15$ rupees. Taking the best-paying rides first fails: the ride $(5, 9, 3)$ pays 7 but clashes with $(4, 8, 2)$ and $(8, 10, 1)$, and the best chains through it earn only 13 and 12. The total can be larger than a 32-bit `int` holds, because 50000 rides with tips of 100000 rupees add up to more than 5 billion, so the code uses `long`.

### Brute force {#lc2008-brute}

The recursive brute force looks at the rides in the given order. For each ride it tries two things: skip it, or take it if it does not clash with a ride already taken. Two rides clash when one starts before the other ends, and sharing a point is allowed. It returns the better of the two results. This tries every subset of the rides, so $m$ rides give $2^m$ leaves, and each clash test looks at up to $m$ earlier rides. The program counts the calls: 34 for our five rides. On chains of rides in which every ride clashes with its neighbours, 10 rides need 375 calls, 15 rides need 4179 calls and 20 rides need 46366 calls. Every five extra rides multiply the work by about eleven, so a request list of $m = 50000$ is out of reach.

<details><summary>Brute force program</summary>

```c title="taxi_brute.c"
#include <stdio.h>

#ifndef RIDE_DEFINED
#define RIDE_DEFINED
struct ride {
    int s, e, tip;   /* pays e - s + tip */
};
#endif

static long calls;    /* how many times choose() was entered */

/* does ride i clash with a ride already taken? (end == start is fine) */
static int clashes(const struct ride r[], const int taken[],
                   int m, int i)
{
    int k;

    for (k = 0; k < m; k++)
        if (taken[k] && r[k].s < r[i].e && r[i].s < r[k].e)
            return 1;
    return 0;
}

/* ride i onwards: skip it, or take it when it fits; the best of both */
static long choose(const struct ride r[], int taken[],
                   int m, int i)
{
    long skip, take;

    calls++;
    if (i == m)
        return 0;
    skip = choose(r, taken, m, i + 1);
    if (clashes(r, taken, m, i))
        return skip;
    taken[i] = 1;
    take = r[i].e - r[i].s + r[i].tip;   /* its pay */
    take += choose(r, taken, m, i + 1);
    taken[i] = 0;
    return take > skip ? take : skip;
}

long taxi_brute(int n, const struct ride r[], int m)
{
    int taken[64], k;

    (void)n;                 /* the road length does not matter here */
    for (k = 0; k < m; k++)
        taken[k] = 0;
    return choose(r, taken, m, 0);
}

int main(void)
{
    struct ride r[] = {{1, 5, 1}, {4, 8, 2}, {2, 4, 4}, {8, 10, 1}, {5, 9, 3}};
    struct ride many[25];
    int m, k;
    long got;

    got = taxi_brute(10, r, 5);
    printf("taxi_brute = %ld, %ld calls\n", got, calls);
    for (m = 10; m <= 20; m += 5) {
        for (k = 0; k < m; k++) {
            many[k].s = k + 1;
            many[k].e = k + 3;    /* every ride clashes with its neighbours */
            many[k].tip = 1;
        }
        calls = 0;
        got = taxi_brute(m + 3, many, m);
        printf("%d rides: %ld calls (best %ld)\n", m, calls, got);
    }
    return 0;
}
```

```text output-of="taxi_brute.c"
taxi_brute = 15, 34 calls
10 rides: 375 calls (best 15)
15 rides: 4179 calls (best 24)
20 rides: 46366 calls (best 30)
```

</details>

### The key observation {#lc2008-idea}

A road point is a natural state, because the taxi moves forward only. Let $\text{best}[x]$ be the most money the taxi can have earned when it stands at point $x$ with no passenger on board. There are two ways to be at $x$ with no passenger. The taxi may have driven in empty from point $x-1$, which gives $\text{best}[x-1]$. Or a ride that ends at $x$ has just finished. If that ride started at $s$, the taxi stood empty at $s$ before it, so the money is $\text{best}[s]$ plus the pay $x - s + \text{tip}$ of the ride. The value $\text{best}[x]$ is the largest of these candidates. The base case is $\text{best}[0] = 0$, the table is filled for $x = 1, 2, \dots, n$ in order, and the answer is $\text{best}[n]$.

To meet exactly the rides that end at $x$, the rides are sorted by their end point once, and a second index `j` walks through them. The recurrence reads $\text{best}[s]$, a cell far behind $x$, so the whole table stays in memory.

### The solution in C {#lc2008-code}

The `struct ride` has the fields `s`, `e` and `tip`, and a comparison function `by_end` for `qsort` orders rides by their end point; both are in the full program. The function allocates a table of $n + 1$ values of type `long` and sorts the rides. Then `best[0]` is 0, and the loop visits the points $x = 1, \dots, n$. The first line of the loop body copies `best[x - 1]`, which is the empty drive. The `while` loop then looks at every ride whose end is `x`. Because the rides are sorted by end, these rides are the next ones in the array, and `j` only moves forward, so each ride is examined once. For each one the candidate is `best[r[j].s]` plus the pay, and the larger value is kept. At the end the function frees the table and returns `best[n]`.

```c id="lc2008-core"
/* a road with points 1..n, m rides (s < e); one passenger at a
   time, driving forward only; the most money for the whole road */
long taxi(int n, struct ride r[], int m)
{
    long *best = malloc((n + 1) * sizeof *best);
    long cand, ans;
    int x, j = 0;

    qsort(r, m, sizeof r[0], by_end); /* by end */
    best[0] = 0;              /* money at point 0 */
    for (x = 1; x <= n; x++) {
        best[x] = best[x - 1];  /* drive on, empty */
        while (j < m && r[j].e == x) { /* ends at x */
            cand = best[r[j].s] + (x - r[j].s + r[j].tip);
            if (cand > best[x])
                best[x] = cand;
            j++;
        }
    }
    ans = best[n];
    free(best);
    return ans;
}
```

<details><summary>Full program</summary>

```c title="taxi.c"
#include <stdio.h>
#include <stdlib.h>

#ifndef RIDE_DEFINED
#define RIDE_DEFINED
struct ride {
    int s, e, tip;   /* pays e - s + tip */
};
#endif

static int by_end(const void *p, const void *q)
{
    const struct ride *a = p, *b = q;

    return a->e - b->e;
}

/* a road with points 1..n, m rides (s < e); one passenger at a
   time, driving forward only; the most money for the whole road */
long taxi(int n, struct ride r[], int m)
{
    long *best = malloc((n + 1) * sizeof *best);
    long cand, ans;
    int x, j = 0;

    qsort(r, m, sizeof r[0], by_end); /* by end */
    best[0] = 0;              /* money at point 0 */
    for (x = 1; x <= n; x++) {
        best[x] = best[x - 1];  /* drive on, empty */
        while (j < m && r[j].e == x) { /* ends at x */
            cand = best[r[j].s] + (x - r[j].s + r[j].tip);
            if (cand > best[x])
                best[x] = cand;
            j++;
        }
    }
    ans = best[n];
    free(best);
    return ans;
}

int main(void)
{
    struct ride r[] = {{1, 5, 1}, {4, 8, 2}, {2, 4, 4}, {8, 10, 1}, {5, 9, 3}};

    printf("taxi = %ld\n", taxi(10, r, 5));
    return 0;
}
```

</details>

```text id="lc2008-out" output-of="taxi.c"
taxi = 15
```

<SeeLink src="verify/see/taxi.c" output="lc2008-out" label="Step through this in See" />

### Trace on our example {#lc2008-trace}

The rides sorted by end point are $(2,4,4)$, $(1,5,1)$, $(4,8,2)$, $(5,9,3)$ and $(8,10,1)$. The table starts with $\text{best}[0] = 0$, and the trace goes point by point.

- At $x = 1, 2, 3$ no ride ends, so each entry copies the previous one and all of them are 0.
- At $x = 4$ the ride $(2,4,4)$ ends. Its pay is $4 - 2 + 4 = 6$ and $\text{best}[2] = 0$, so the candidate is 6 and $\text{best}[4] = 6$.
- At $x = 5$ the ride $(1,5,1)$ ends. Its pay is 5 and $\text{best}[1] = 0$, so the candidate is 5. That is less than the 6 copied from point 4, so $\text{best}[5]$ stays 6. The taxi that earned 6 on the way to point 4 and then drove on empty is better off.
- At $x = 6$ and $x = 7$ nothing ends, and both entries are 6.
- At $x = 8$ the ride $(4,8,2)$ ends. Its pay is 6 and $\text{best}[4] = 6$, so the candidate is 12 and $\text{best}[8] = 12$.
- At $x = 9$ the ride $(5,9,3)$ ends with pay 7. With $\text{best}[5] = 6$ the candidate is 13, which beats the 12 copied from point 8, so $\text{best}[9] = 13$.
- At $x = 10$ the ride $(8,10,1)$ ends with pay 3. With $\text{best}[8] = 12$ the candidate is 15, which beats 13, so $\text{best}[10] = 15$.

The answer 15 came from $\text{best}[8]$, which came from $\text{best}[4]$, which came from the ride $(2,4,4)$. Following these origins backwards gives the three rides of the best plan.

<details><summary>Trace of the run</summary>

```text id="lc2008-trace" output-of="taxi_trace.c"
sorted by end: (2,4,4) (1,5,1) (4,8,2) (5,9,3) (8,10,1)
start: best[0]=0 j=0
x=1: empty best[1]=best[0]=0
x=2: empty best[2]=best[1]=0
x=3: empty best[3]=best[2]=0
x=4: empty best[4]=best[3]=0 | ride (2,4,4): cand=best[2]+6=0+6=6 best[4]=6 j=1
x=5: empty best[5]=best[4]=6 | ride (1,5,1): cand=best[1]+5=0+5=5 best[5]=6 j=2
x=6: empty best[6]=best[5]=6
x=7: empty best[7]=best[6]=6
x=8: empty best[8]=best[7]=6 | ride (4,8,2): cand=best[4]+6=6+6=12 best[8]=12 j=3
x=9: empty best[9]=best[8]=12 | ride (5,9,3): cand=best[5]+7=6+7=13 best[9]=13 j=4
x=10: empty best[10]=best[9]=13 | ride (8,10,1): cand=best[8]+3=12+3=15 best[10]=15 j=5
answer: 15
```

</details>

### Cost and edge cases {#lc2008-cost}

Sorting the rides takes $O(m \log m)$ time. The main loop visits $n$ points, and `j` moves over the $m$ rides once in total, since it never goes back, so the loop takes $O(n + m)$ time. The total is $O(n + m \log m)$. The table needs $O(n)$ space. For $n = 100000$ and $m = 50000$ this is a small fraction of a second, compared with $2^m$ subsets for the brute force.

Edge cases:

- No rides: every entry copies the previous one, and the answer is 0.
- One ride $(1, 5, 2)$: the answer is its pay, $5 - 1 + 2 = 6$.
- A long ride against a short ride with a big tip: the ride $(1, 4, 1)$ pays 4, the ride $(2, 3, 5)$ pays 6, and they clash, so the answer is 6.
- Rides that touch: $(1, 3, 0)$ and $(3, 5, 0)$ share the point 3, both can be taken, and the answer is $2 + 2 = 4$.
- The same ride twice: only one copy can be taken, so $(2, 4, 3)$ twice gives 5 and not 10.
- Rides with the same end point: the `while` loop looks at all of them.
- Overflow: the total can pass the largest `int`, so the table and the answer are `long`.

> [!NOTE] Interview corner
> **What to say aloud.** "The taxi moves forward only, so a point on the road is a state: $\text{best}[x]$ is the most money when I stand empty at $x$. Either I drove in from $x - 1$, or a ride ending at $x$ just finished, and then I add its pay to $\text{best}[s]$. I sort the rides by end point so that I meet each ride at its end. The time is $O(n + m \log m)$, the space is $O(n)$, and the answer is $\text{best}[n]$."
>
> **Usual follow-ups.** A state per ride instead of per point: sort by end and binary search the last ride that ends at or before the start of this one, which suits roads that are very long and have few rides. Putting the rides into buckets by end point instead of sorting them, for $O(n + m)$ time. Returning the rides themselves: store where each $\text{best}[x]$ came from and walk back from $n$. Allowing the taxi to wait or drive back, which changes the problem, since the forward-only rule is what makes a point a state.
>
> **Classic mistakes.** Forgetting the empty drive `best[x] = best[x - 1]`, which leaves holes in the table. Indexing a ride by its start, when its money is earned at its end. Using a strict comparison where two rides may share a point. Choosing the best-paying rides greedily. Using an `int` for the total.

<Quiz id="q3" />

<Quiz id="q4" />

## Naming the state {#states}

Both problems were solved by deciding what one entry of the table stands for. In the product problem a single number per position loses information, because the smallest product can become the largest, so the state is the pair of the largest and the smallest product of a block ending at that position. Each entry reads only the entry before it, and three variables replace the table. In the taxi problem the state is a point on the road, an entry reads a far earlier entry through the start of a ride, and the table of $n + 1$ values stays. The question that finds a recurrence is the same in both: where could the value of this state have come from? A block ending here either starts here or extends a block ending one step earlier, and a taxi standing here either drove in empty or has just finished a ride.

As a last exercise, change the product program so that it also reports where the best block starts and ends. Run it on our example list and check that it reports the positions 0 to 3.

<Quiz id="q5" />
