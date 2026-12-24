---
title: "Sliding Window, Round 2, 17: Windows with Close Values by Buckets"
slug: "sliding-window-problems-17"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds two positions that are close in the array and close in value by rounding values into buckets and keeping one small hash table for the window. The chapter derives the bucket width, the neighbour check, the cost and the traps with negative numbers."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 218
teaches: [lc220-contains-duplicate-iii]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, sliding-window-problems-16]
merged_from: []
---

A sliding window keeps a summary of the last few cells and updates it when one cell enters and one cell leaves. The chapter on [variable-size windows](/array-problem-patterns#variable-window) uses sums and counters for the summary, and [Sliding Window 1](/sliding-window-problems-1#lc219) uses a count for each id to ask whether the same id occurs twice within a distance. That question has a quick answer because equal values meet in the same place of a table.

This chapter relaxes "the same" to "close". Two values may differ by a small amount, and a plain set cannot tell whether some stored value lies near a new one without looking at all of them. The fix is to round values into buckets so that close values land in the same bucket or in neighbouring buckets, and then to keep the window in a small [chained hash table](/hashing#chaining) of buckets. The chapter has one problem, a hard one: two positions that are near each other in the array and near each other in value.

## Close values in a short window {#lc220}

Practise it on LeetCode: 220. Contains Duplicate III.

We are given an array of `n` integers, a position distance `w` and a value distance `t`. Is there a pair of different positions `i` and `j` with `|i - j|` at most `w` and `|a[i] - a[j]|` at most `t`? If so, report such a pair. The values lie between -1000000000 and 1000000000, and `t` is between 0 and 1000000000. These bounds matter later, because they keep every intermediate result inside an `int`.

Our example is the array 8, 2, 17, 5, 11, 19, 7 with `w` = 3 and `t` = 2. The values 17 and 19 sit at positions 2 and 5, which are 3 apart, and they differ by 2, so the answer is yes. With `t` = 1 on the same array the answer is no. The closest values within 3 positions are still 17 and 19, and their difference of 2 is now too large.

With `t` = 0 the question asks for equal values within a distance, which is the problem of Sliding Window 1. The new difficulty is that `t` can be larger than 0.

### Brute force {#lc220-brute}

Try every pair of positions that are at most `w` apart, and stop at the first pair whose values differ by at most `t`. Each position `i` is compared with the `w` positions after it, so the work is about `n` times `w` comparisons. When `w` is close to `n` this is about $n^2/2$ comparisons, which is nearly 5 billion for `n` = 100000. On our example with `w` = 3 there are 15 pairs to try, and the search stops after 9 of them, at the pair of positions 2 and 5.

A middle path keeps the window sorted in a balanced search tree and asks for the nearest stored value below and above each new value. That costs about $n \log w$ steps, but the C library has no such tree, so we look for a linear-time method that uses only arrays and a hash table.

<details><summary>Brute force program</summary>

```c title="close_pair_brute.c"
#include <stdio.h>

/* Every pair of positions at most w apart is tried;
   the first with values at most t apart wins. */
int close_pair_brute(const int a[], int n, int w,
                     int t, int *pi, int *pj)
{
    int i, j, d;

    for (i = 0; i < n; i++)
        for (j = i + 1; j < n && j - i <= w; j++) {
            d = a[i] - a[j];
            if (d < 0)
                d = -d;
            if (d <= t) {
                *pi = i;
                *pj = j;
                return 1;
            }
        }
    return 0;
}

static void show(const int a[], int n, int w, int t)
{
    int i, j;

    if (close_pair_brute(a, n, w, t, &i, &j))
        printf("w = %d, t = %d: positions %d and %d "
               "hold %d and %d\n", w, t, i, j, a[i], a[j]);
    else
        printf("w = %d, t = %d: no such pair\n", w, t);
}

int main(void)
{
    int a[] = {8, 2, 17, 5, 11, 19, 7};
    int n = (int)(sizeof a / sizeof a[0]);

    show(a, n, 3, 2);
    show(a, n, 3, 1);
    return 0;
}
```

```text output-of="close_pair_brute.c"
w = 3, t = 2: positions 2 and 5 hold 17 and 19
w = 3, t = 1: no such pair
```

</details>

### The key observation {#lc220-idea}

Round every value down to a bucket of width `t + 1`. The bucket number of `v` is the integer part of `v / (t + 1)`, rounded down. With `t` = 2 the width is 3, and the buckets are 0 to 2, 3 to 5, 6 to 8, 9 to 11, and so on. Two facts make this useful.

1. Two values in the same bucket differ by at most `t`, because a bucket holds `t + 1` consecutive integers. A new value that finds its own bucket occupied has found a partner at once.
2. Two values that differ by at most `t` cannot be more than one bucket apart. So for a new value it is enough to look at its own bucket and the two neighbouring buckets. Values in buckets two or more steps away differ by more than `t`.

In the neighbouring buckets the values are not automatically close, so the actual difference must be checked. In our example 19 falls into the bucket for 18 to 20. Its lower neighbour, the bucket for 15 to 17, holds 17, and $19 - 17 = 2$ is at most 2, so the pair is found. For the value 5, in the bucket for 3 to 5, the lower neighbour holds 2 and the upper neighbour holds 8. Both differences are 3, which is more than 2, so neither is a partner.

The window can hold at most one value per bucket. If it held two, they would be in the same bucket and the answer would already be yes. A window of `w + 1` cells therefore holds at most `w + 1` values, and a table with `w + 1` slots is enough. The value at position `p` goes into slot `p % (w + 1)`. The value that leaves the window when position `p` arrives is the one at position `p - w - 1`, and it lives in exactly the slot that the new value will use, so no list of free slots is needed.

The sentence to say aloud is this: I round values down to buckets of width `t + 1`; a close pair shares a bucket or sits in neighbouring buckets, so each new value needs three lookups, and the window keeps one value per bucket.

Why width `t + 1` and not `t`? With width `t` two values in the same bucket could differ by exactly `t`, which is fine, but two values that differ by `t` could then be two buckets apart, so the neighbour check would miss them. Width `t` also divides by zero when `t` = 0.

Negative values need care. C division truncates toward zero, so $-1 / 3$ is 0, and the values -1 and 1 would land in the same bucket although they are two buckets apart in a true rounding down. The function `bucket` therefore rounds negative values down: for $v < 0$ it returns $-((-(v+1)) / \text{width}) - 1$. For $v = -1$ and width 3 this is $-(0 / 3) - 1 = -1$, and for $v = -4$ it is $-(3 / 3) - 1 = -2$.

<Quiz id="q1" />

### The solution in C {#lc220-code}

The program is built from small functions around a table of slots. The three functions that carry the idea are shown here, and the rest of the program is in the box below them.

The function `bucket` (in the full program) computes the rounded-down quotient described above. The structure `table` holds five arrays that describe the slots: `bkt` is the bucket number of the value in a slot, `val` the value, `pos` its position in the input, and `next` links slots that share a chain; `head` holds the first slot of each chain. The number of chains `m` is a power of 2 that is at least twice the number of slots, so a chain has fewer than one slot on average. The function `find` walks one chain and returns the slot that holds a given bucket, or -1. The function `take_out` unlinks a slot from its chain, and `put_in` links a slot at the front of its chain.

The function `partner` does the three lookups. It first looks in the value's own bucket, which is a sure answer. Only when that bucket is empty does the loop try the bucket below (`d` = -1) and then the bucket above (`d` = 1), and a neighbour counts only when `val[s] - v` and `v - val[s]` are both at most `tol`. Two subtractions replace a call to `abs`. The bounds of the problem keep each difference inside an `int`.

```c id="lc220-core"
/* The slot of a value within tol of v, or -1. Same
   bucket: always close. Neighbour bucket: check. */
static int partner(const struct table *t, int v,
                   int tol)
{
    int b = bucket(v, t->width), d, s;

    s = find(t, b);
    for (d = -1; s < 0 && d <= 1; d += 2) {
        s = find(t, b + d);
        if (s >= 0 && (t->val[s] - v > tol
                       || v - t->val[s] > tol))
            s = -1;
    }
    return s;
}
```

The function `step` handles one position `i`. If `i` is larger than `w`, the value at position `i - w - 1` leaves first, and its slot is `(i - w - 1) % (w + 1)`. Then `partner` runs, and when no partner exists the new value is stored in slot `i % (w + 1)`.

```c id="lc220-core2"
/* Position i enters the window and position
   i - w - 1 leaves it. Returns the slot of a partner
   of a[i], or -1 after storing a[i] in the table. */
static int step(struct table *t, const int a[],
                int i, int w, int tol)
{
    int s;

    if (i > w)
        take_out(t, (i - w - 1) % (w + 1));
    s = partner(t, a[i], tol);
    if (s < 0)
        put_in(t, i % (w + 1), a[i], i);
    return s;
}
```

The function `close_pair` guards the trivial cases, because fewer than 2 values, `w` below 1 or a negative `t` can never give a pair, and it shrinks `w` to `n - 1` so that a huge `w` does not allocate a huge table. It then calls `step` for one position after another until some position finds a partner. That position is the later element `j` of the pair, and the table remembers the earlier position.

```c id="lc220-core3"
/* 1 when two positions at most w apart hold values
   at most t apart; they come back in *pi < *pj. */
int close_pair(const int a[], int n, int w, int t,
               int *pi, int *pj)
{
    struct table tb;
    int i = 0, s = -1;

    if (n < 2 || w < 1 || t < 0)
        return 0;
    if (w > n - 1)
        w = n - 1;
    setup(&tb, w + 1, t + 1);
    while (i < n && (s = step(&tb, a, i, w, t)) < 0)
        i++;
    if (s >= 0) {
        *pi = tb.pos[s];
        *pj = i;
    }
    finish(&tb);
    return s >= 0;
}
```

<details><summary>Full program</summary>

```c title="close_pair.c"
#include <stdio.h>
#include <stdlib.h>

/* Values lie between -1000000000 and 1000000000 and
   0 <= t <= 1000000000, so t + 1, a bucket number
   plus or minus 1, and the difference of two values
   from neighbouring buckets all fit in an int. */

/* Bucket number of value v: floor(v / width), also
   for negative v (C division rounds toward 0). */
static int bucket(int v, int width)
{
    if (v >= 0)
        return v / width;
    return -((-(v + 1)) / width) - 1;
}

/* The window holds at most w + 1 values, one in each
   bucket. The value at position p lives in slot
   p % (w + 1); slots whose bucket numbers hash alike
   are chained. */
struct table {
    int *head;    /* head[c]: start of chain c */
    int *next;    /* next[s]: the slot after s */
    int *bkt;     /* bkt[s]: bucket number of s */
    int *val;     /* val[s]: the value in slot s */
    int *pos;     /* pos[s]: position in the array */
    int m;        /* chains: a power of 2 */
    int width;    /* t + 1 */
};

static int chain(const struct table *t, int b)
{
    return (int)((unsigned)b & (unsigned)(t->m - 1));
}

/* the slot that holds bucket b, or -1 */
static int find(const struct table *t, int b)
{
    int s = t->head[chain(t, b)];

    while (s >= 0 && t->bkt[s] != b)
        s = t->next[s];
    return s;
}

static void put_in(struct table *t, int s, int v,
                   int p)
{
    int c = chain(t, bucket(v, t->width));

    t->bkt[s] = bucket(v, t->width);
    t->val[s] = v;
    t->pos[s] = p;
    t->next[s] = t->head[c];
    t->head[c] = s;
}

static void take_out(struct table *t, int s)
{
    int *q = &t->head[chain(t, t->bkt[s])];

    while (*q != s)
        q = &t->next[*q];
    *q = t->next[s];
}

/* The slot of a value within tol of v, or -1. Same
   bucket: always close. Neighbour bucket: check. */
static int partner(const struct table *t, int v,
                   int tol)
{
    int b = bucket(v, t->width), d, s;

    s = find(t, b);
    for (d = -1; s < 0 && d <= 1; d += 2) {
        s = find(t, b + d);
        if (s >= 0 && (t->val[s] - v > tol
                       || v - t->val[s] > tol))
            s = -1;
    }
    return s;
}

static void setup(struct table *t, int slots,
                  int width)
{
    int c;

    t->m = 1;
    while (t->m < 2 * slots)
        t->m *= 2;
    t->head = malloc((size_t)t->m * sizeof(int));
    t->next = malloc((size_t)slots * sizeof(int));
    t->bkt = malloc((size_t)slots * sizeof(int));
    t->val = malloc((size_t)slots * sizeof(int));
    t->pos = malloc((size_t)slots * sizeof(int));
    t->width = width;
    for (c = 0; c < t->m; c++)
        t->head[c] = -1;
}

static void finish(struct table *t)
{
    free(t->head);
    free(t->next);
    free(t->bkt);
    free(t->val);
    free(t->pos);
}

/* Position i enters the window and position
   i - w - 1 leaves it. Returns the slot of a partner
   of a[i], or -1 after storing a[i] in the table. */
static int step(struct table *t, const int a[],
                int i, int w, int tol)
{
    int s;

    if (i > w)
        take_out(t, (i - w - 1) % (w + 1));
    s = partner(t, a[i], tol);
    if (s < 0)
        put_in(t, i % (w + 1), a[i], i);
    return s;
}

/* 1 when two positions at most w apart hold values
   at most t apart; they come back in *pi < *pj. */
int close_pair(const int a[], int n, int w, int t,
               int *pi, int *pj)
{
    struct table tb;
    int i = 0, s = -1;

    if (n < 2 || w < 1 || t < 0)
        return 0;
    if (w > n - 1)
        w = n - 1;
    setup(&tb, w + 1, t + 1);
    while (i < n && (s = step(&tb, a, i, w, t)) < 0)
        i++;
    if (s >= 0) {
        *pi = tb.pos[s];
        *pj = i;
    }
    finish(&tb);
    return s >= 0;
}

static void show(const int a[], int n, int w, int t)
{
    int i, j;

    if (close_pair(a, n, w, t, &i, &j))
        printf("w = %d, t = %d: positions %d and %d "
               "hold %d and %d\n", w, t, i, j, a[i], a[j]);
    else
        printf("w = %d, t = %d: no such pair\n", w, t);
}

int main(void)
{
    int a[] = {8, 2, 17, 5, 11, 19, 7};
    int n = (int)(sizeof a / sizeof a[0]);

    show(a, n, 3, 2);
    show(a, n, 3, 1);
    return 0;
}
```

</details>

```text id="lc220-out" output-of="close_pair.c"
w = 3, t = 2: positions 2 and 5 hold 17 and 19
w = 3, t = 1: no such pair
```

<SeeLink src="verify/see/close_pair.c" output="lc220-out" label="Step through this in See" />

### Trace on our example {#lc220-trace}

The trace prints the bucket width 3, the 4 slots and the 8 chains first. Then it follows each position.

- Positions 0, 1 and 2 hold 8, 2 and 17. They fall into buckets 2, 0 and 5, and every lookup finds an empty bucket, so each value is stored: 8 in slot 0, 2 in slot 1 and 17 in slot 2.
- Position 3 holds 5, in bucket 1. Its own bucket is empty. Bucket 0 holds 2 and bucket 2 holds 8, but $|5 - 2| = 3$ and $|5 - 8| = 3$ are both larger than 2, so neither is a partner. The value 5 is stored in slot 3, and the window now holds four values, which is its full size.
- At position 4 the value 8, which sits at position 0, leaves the window and frees slot 0. The value 11 is in bucket 3, its three buckets are empty, and it is stored in slot 0, the slot that was just freed.
- At position 5 the value 2 leaves and frees slot 1. The value 19 is in bucket 6, its own bucket is empty, and bucket 5 holds 17 from position 2. Since $|19 - 17| = 2$ is at most 2, the pair is found. Position 6, holding 7, is never looked at.

The result is positions 2 and 5, the same pair that the brute force reports. The step at position 3 shows why the neighbour check needs the real difference: both neighbours exist and both fail by exactly 1.

<details><summary>Trace of the run</summary>

```text id="lc220-trace" output-of="trace_close_pair.c"
a = [8 2 17 5 11 19 7], w = 3, t = 2
bucket width t + 1 = 3, slots w + 1 = 4, chains m = 8
== i = 0: a[0] = 8, bucket 2
   same bucket 2: empty
   bucket 1: empty
   bucket 3: empty
   put 8@0 into slot 0 (bucket 2, chain 2)
   window: 8@0:b2
== i = 1: a[1] = 2, bucket 0
   same bucket 0: empty
   bucket -1: empty
   bucket 1: empty
   put 2@1 into slot 1 (bucket 0, chain 0)
   window: 8@0:b2 2@1:b0
== i = 2: a[2] = 17, bucket 5
   same bucket 5: empty
   bucket 4: empty
   bucket 6: empty
   put 17@2 into slot 2 (bucket 5, chain 5)
   window: 8@0:b2 2@1:b0 17@2:b5
== i = 3: a[3] = 5, bucket 1
   same bucket 1: empty
   bucket 0 holds 2@1: |5 - 2| = 3 > 2, no
   bucket 2 holds 8@0: |5 - 8| = 3 > 2, no
   put 5@3 into slot 3 (bucket 1, chain 1)
   window: 8@0:b2 2@1:b0 17@2:b5 5@3:b1
== i = 4: a[4] = 11, bucket 3
   out: 8@0 leaves the window, slot 0 (bucket 2) is freed
   same bucket 3: empty
   bucket 2: empty
   bucket 4: empty
   put 11@4 into slot 0 (bucket 3, chain 3)
   window: 2@1:b0 17@2:b5 5@3:b1 11@4:b3
== i = 5: a[5] = 19, bucket 6
   out: 2@1 leaves the window, slot 1 (bucket 0) is freed
   same bucket 6: empty
   bucket 5 holds 17@2: |19 - 17| = 2 <= 2, found
result: positions 2 and 5 hold 17 and 19
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc220-cost}

Each position causes at most one `take_out`, at most three `find` calls and at most one `put_in`. The table has at least twice as many chains as slots and at most `w + 1` slots are in use, so a chain holds at most one half of an entry on average, and every operation takes expected constant time. The loop runs at most `n` times, so the expected time is $\Theta(n)$. The memory is `m` chain heads and `w + 1` entries of four arrays, with `m` at most 4 times `w + 1`, so the space is $\Theta(w)$. Compare this with $\Theta(nw)$ for the brute force and $\Theta(n \log w)$ for the sorted window.

The word "expected" has the same meaning as in the chapter on [hashing](/hashing#load-factor): it assumes that bucket numbers spread over the chains. If many windows hold buckets that collide in one chain, the walk grows, and the worst case is the cost of the brute force.

The edge cases that apply are these.

- An empty array and an array with one value have no pair. For example, the array 5 with `w` = 1 and `t` = 0 gives no pair.
- `w` = 0 allows no two positions, so the answer is no. For the array 1, 2 with `w` = 0 and `t` = 5 the answer is no, and the guard `w < 1` returns at once.
- `t` = 0 asks for equal values. The array 1, 2 with `w` = 1 gives no pair, and the array 3, 3 gives positions 0 and 1.
- Neighbouring buckets matter. For the array 1, 2 with `w` = 1 and `t` = 1 the width is 2, the values fall into buckets 0 and 1, and the answer is positions 0 and 1.
- Negative values rely on the rounding-down `bucket`. For the array -1, -4, 2 with `w` = 2 and `t` = 3 the width is 4, both -1 and -4 fall into bucket -1, and the answer is positions 0 and 1. With `t` = 2 the answer is no.
- Extreme values fit. For -1000000000 and 1000000000 with `t` = 1000000000 the difference of 2000000000 is larger than `t`, and it still fits in an `int`, which tops out at 2147483647. The bucket numbers stay far from the limit.
- Several pairs can be valid. For the array -3, -1, -2, -6 with `w` = 3 and `t` = 1 the program reports positions 1 and 2, the pair with the smallest later position, although positions 0 and 2 also qualify.

> [!NOTE] Interview corner
> **Say aloud.** "Equal values within `w` positions is a hash set of the window. Close values become equal if I round them down to buckets of width `t + 1`. A pair within `t` is in the same bucket or in neighbouring buckets, so each new value needs three lookups. The window keeps one value per bucket, and the value `w + 1` positions back leaves the table before the lookups. That is expected linear time and `O(w)` memory."
>
> **Usual follow-ups.**
> - `t` = 0. The buckets have width 1, and the problem is the duplicate check of Sliding Window 1.
> - Negative values. Divide with rounding down, since truncation merges the buckets around 0.
> - Values or `t` outside the stated bounds. The subtraction and `b + 1` can overflow, so use a wider type or guard the difference.
> - A sorted window. A balanced search tree gives the nearest neighbours in $O(n \log w)$ time.
> - Why the width is `t + 1`. The same bucket must guarantee closeness, and close values must be at most one bucket apart.
> - Counting all close pairs. Buckets cannot count pairs directly, because each bucket can hold many values once the answer is not stopped at the first pair.
>
> **Classic mistakes.**
> - Using `v / (t + 1)` for negative `v`.
> - Checking only the same bucket and forgetting both neighbours.
> - Forgetting to remove the value that leaves the window, which gives false answers from stale values.
> - Computing `abs(a - b)` on values that may be near the limits of `int`.
> - An off-by-one in the window. Two positions at most `w` apart lie in `i - w` to `i`, so the value at `i - w - 1` must leave.

<Quiz id="q3" />

<Quiz id="q4" />

## Rounding values to find near neighbours {#bucket-idea}

The problem of this chapter adds a second dimension to the sliding window. The positions must be close, which the window of `w + 1` cells guarantees, and the values must be close, which the buckets of width `t + 1` turn into a lookup. The same bucket is a sure answer, the two neighbouring buckets need a real comparison, and every other bucket is too far. The window stores one value per bucket, the leaving value frees the slot that the entering value reuses, and the whole scan costs expected $\Theta(n)$ time.

As a last exercise, run the program by hand for the array 4, 1, 7, 3, 2 with `w` = 2 and `t` = 0. The buckets have width 1, so only equal values match, and no two equal values are within 2 positions. Then raise `t` to 1 and find the first position that has a partner.
