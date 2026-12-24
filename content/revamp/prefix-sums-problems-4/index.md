---
title: "Prefix Sums, Round 2, 4: Subarray Sum That Is a Multiple of K and Balanced Zero-One Subarray"
slug: "prefix-sums-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two prefix-sum problems that look back for the first earlier index with the same value: a stretch of at least two numbers whose sum is a multiple of k, found with a hash table of remainders, and the longest stretch of 0s and 1s with equal counts, found with an array of balances."
tags: [data-structures, algorithms, interview-problems, prefix-sums, c]
series: "Data Structures and Algorithms"
series_order: 258
teaches: [lc523-continuous-subarray-sum, lc525-contiguous-array]
mentions: [range-sum-query, subarray-sum-problems, subarray-sum-equals-k-with-hashmap, kadane-maximum-subarray]
prerequisites: [prefix-sums-and-subarray-problems, prefix-sums-problems-3]
merged_from: []
---

A plain prefix-sum question asks for the sum of a stretch, and the answer is one subtraction between two prefix values. The chapter on [prefix sums and subarray problems](/prefix-sums-and-subarray-problems) went further and turned conditions on a stretch sum into questions about earlier prefix values: [counting stretches with a given sum](/prefix-sums-and-subarray-problems#subarray-sum-k), [the longest one](/prefix-sums-and-subarray-problems#longest-sum-k) and [sums that are divisible by k](/prefix-sums-and-subarray-problems#divisible-sums). The [previous chapter](/prefix-sums-problems-3) counted such stretches. This chapter keeps the same walk from left to right and changes what is stored: the first index at which a value appeared, because the questions now are about the length or the position of one stretch.

The first problem asks whether some stretch of at least two numbers has a sum that is a multiple of `k`. The second asks for the longest stretch of 0s and 1s that holds equally many of each.

## Recognising a prefix-sum problem {#recognise}

Several signals point to this pattern.

- The question is about a contiguous stretch, called a subarray or a substring in the usual statements.
- The condition concerns the sum of the stretch: it equals a number, it is a multiple of a number, it is zero, or two kinds of element occur equally often.
- Negative numbers or zeros are allowed, so a sliding window cannot be trusted.
- The array is long enough that trying every stretch is too slow.

The method has three steps. First, write the condition on the stretch `a[i+1..j]` as an equality between a value computed at `j` and the same value computed at `i`. The value can be the prefix sum itself, its remainder modulo `k`, or a running balance. Second, walk `j` from left to right and ask whether the value at `j` has been seen before, using a hash table or an array. Third, start the table with the empty prefix, which sits at index $-1$. What the table keeps depends on the question: a count when stretches are counted, the first index when the longest stretch or a minimum gap is wanted, and the latest index when the shortest stretch is wanted.

The pattern does not fit a choice of non-adjacent elements, which is a dynamic programming problem. It does not fit a shortest window with a sum of at least some target when all numbers are positive either, where two pointers are enough, and it does not fit a maximum sum, which [Kadane's algorithm](/prefix-sums-and-subarray-problems#kadane) handles.

## A stretch of 2 or more whose sum is a multiple of k {#lc523}

Practise it on LeetCode: 523. Continuous Subarray Sum.

An array holds $n$ integers, which may be negative or zero and as large as a billion, and a positive integer `k` as large as a billion is given. The task is to decide whether some stretch of at least 2 neighbouring numbers has a sum that is a multiple of `k`, and to report one such stretch. Zero is a multiple of `k`, and so are negative multiples.

Our example is `a = {4, 6, 2, 1, 5}` with `k = 6`. The answer is yes, because `a[0..2]` sums to $4 + 6 + 2 = 12 = 2 \times 6$. The number 6 at index 1 is a multiple of 6 on its own, but a stretch needs at least two numbers, so it is not an answer.

### Brute force {#lc523-brute}

Try every start `i` and extend the end `j` from `i + 1`, keeping a running sum, so each new stretch costs one addition. The first sum with `s % k == 0` ends the search. The running sum is a `long`, so a long array of large values cannot overflow it. The number of pairs `(i, j)` is $n(n-1)/2$, which is 10 for our example. For an array of a hundred thousand numbers it is about five billion additions, too slow for a typical time limit.

<details><summary>Brute force program</summary>

```c title="multiple_k_brute.c"
#include <stdio.h>

/* Brute force: every start i, extend the
   end j and keep a running sum; a stretch
   needs at least 2 numbers. The sum is a
   long so big values do not overflow. */
int has_multiple_brute(const int a[],
                       int n, int k,
                       int *lo, int *hi)
{
    int i, j;
    for (i = 0; i < n; i++) {
        long s = a[i];
        for (j = i + 1; j < n; j++) {
            s += a[j];
            if (s % k == 0) {
                *lo = i;
                *hi = j;
                return 1;
            }
        }
    }
    return 0;
}

int main(void)
{
    int a[] = {4, 6, 2, 1, 5};
    int lo = 0, hi = 0;
    if (has_multiple_brute(a, 5, 6, &lo, &hi))
        printf("yes: a[%d..%d]\n", lo, hi);
    else
        printf("no\n");
    return 0;
}
```

```text output-of="multiple_k_brute.c"
yes: a[0..2]
```

</details>

### The key observation {#lc523-idea}

Let `S(j)` be the sum of `a[0..j]` and let `S(-1) = 0` stand for the empty prefix. The stretch `a[i+1..j]` has the sum $S(j) - S(i)$. This difference is a multiple of `k` exactly when `S(j)` and `S(i)` leave the same remainder on division by `k`. So the walk keeps the remainder `r` of the sum so far and asks at every `j` whether `r` has appeared before.

The stretch must contain at least two numbers, which means `j - i >= 2`. If some earlier index with the same remainder is at least 2 back, then the earliest index with that remainder is also at least 2 back, and it gives the longest stretch. So the table stores the first index of each remainder and never overwrites it. A repeat that is only 1 back is skipped, and the walk continues.

Three details decide whether the code is right.

- The gap test must be `>= 2`. With `>= 1` the single 6 in `{1, 6, 3}` with `k = 6` would be accepted, and the answer should be no.
- In C the remainder of a negative number is negative or zero, so the update is `((r + a[j]) % k + k) % k`, which always lands in the range 0 to `k - 1`. The remainder can then be used as a table key. The sum `r + a[j]` is below two billion when both values are at most a billion, so it fits in an `int`. The code adds `a[j]` to the remainder, not to the full prefix sum, so no `long` is needed.
- The empty prefix is seeded with remainder 0 at index $-1$. Seeding it at index 0 would miss a stretch that starts at `a[0]`, such as `a[0..1]` for `{3, 3}` with `k = 6`.

A table with one counter per remainder, as the [previous chapter](/prefix-sums-problems-3#lc974) used, needs `k` cells, which is impossible when `k` is a billion. The code therefore keeps a hash table from remainder to first index. It uses [open addressing with linear probing](/open-addressing#linear-probing): the slot of `r` is `r % m`, a collision moves one slot to the right, and the value -1 in the key array marks an empty slot. Remainders are never negative, so -1 cannot be a real key. The table has $m = 2n + 3$ slots for at most $n + 1$ keys, so it is less than half full.

### The solution in C {#lc523-code}

The code is split in two parts. The first part below is the setup: it builds the table and seeds the empty prefix. The helpers `tab_init`, `tab_slot` and `tab_free`, and the `Table` type, are in the Full program box. `tab_slot(&t, r)` returns the slot that holds `r`, or the empty slot where `r` would be stored, so one call serves both the lookup and the insertion.

```c id="lc523-core"
/* 1 if some stretch a[*lo..*hi] of 2 or
   more numbers has a sum that is a multiple
   of k (0 counts), else 0 */
int has_multiple(const int a[], int n,
                 int k, int *lo, int *hi)
{
    Table t;
    int j, r = 0, found = 0;
    tab_init(&t, 2 * n + 3);
    t.key[tab_slot(&t, 0)] = 0;
    t.pos[tab_slot(&t, 0)] = -1;
    /* empty prefix: remainder 0 at -1 */
```

The second part is the loop. Each round updates the remainder, finds its slot and takes one of three actions. An empty slot means the remainder is new, so it is stored with the current index. A filled slot with a gap below 2 changes nothing, which keeps the first index. A filled slot with a gap of at least 2 gives the answer `a[pos+1..j]`, where `pos` is the stored index, and the loop stops.

```c id="lc523-core2"
    for (j = 0; j < n && !found; j++) {
        int s;
        r = ((r + a[j]) % k + k) % k;
        s = tab_slot(&t, r);
        if (t.key[s] == -1) {
            t.key[s] = r;   /* first time */
            t.pos[s] = j;
        } else if (j - t.pos[s] >= 2) {
            *lo = t.pos[s] + 1;
            *hi = j;
            found = 1;
        }
    }
    tab_free(&t);
    return found;
}
```

<details><summary>Full program</summary>

```c title="multiple_k.c"
#include <stdio.h>
#include <stdlib.h>

/* remainder -> first prefix index, kept in
   an open addressing table with linear
   probing (keys are 0..k-1, -1 = empty) */
typedef struct {
    int *key, *pos;
    int m;
} Table;

static void tab_init(Table *t, int m)
{
    int i;
    t->m = m;
    t->key = (int *)malloc((size_t)m
                           * sizeof(int));
    t->pos = (int *)malloc((size_t)m
                           * sizeof(int));
    if (t->key == NULL || t->pos == NULL)
        exit(1);
    for (i = 0; i < m; i++)
        t->key[i] = -1;
}

/* the slot of r, or the empty slot where
   r would go */
static int tab_slot(const Table *t, int r)
{
    int i = r % t->m;
    while (t->key[i] != -1
           && t->key[i] != r)
        i = (i + 1) % t->m;
    return i;
}

static void tab_free(Table *t)
{
    free(t->key);
    free(t->pos);
}

/* 1 if some stretch a[*lo..*hi] of 2 or
   more numbers has a sum that is a multiple
   of k (0 counts), else 0 */
int has_multiple(const int a[], int n,
                 int k, int *lo, int *hi)
{
    Table t;
    int j, r = 0, found = 0;
    tab_init(&t, 2 * n + 3);
    t.key[tab_slot(&t, 0)] = 0;
    t.pos[tab_slot(&t, 0)] = -1;
    /* empty prefix: remainder 0 at -1 */
    for (j = 0; j < n && !found; j++) {
        int s;
        r = ((r + a[j]) % k + k) % k;
        s = tab_slot(&t, r);
        if (t.key[s] == -1) {
            t.key[s] = r;   /* first time */
            t.pos[s] = j;
        } else if (j - t.pos[s] >= 2) {
            *lo = t.pos[s] + 1;
            *hi = j;
            found = 1;
        }
    }
    tab_free(&t);
    return found;
}

int main(void)
{
    int a[] = {4, 6, 2, 1, 5};
    int lo = 0, hi = 0;
    if (has_multiple(a, 5, 6, &lo, &hi))
        printf("yes: a[%d..%d]\n", lo, hi);
    else
        printf("no\n");
    return 0;
}
```

</details>

```text id="lc523-out" output-of="multiple_k.c"
yes: a[0..2]
```

<SeeLink src="verify/see/multiple_k.c" output="lc523-out" label="Step through this in See" />

### Trace on our example {#lc523-trace}

For `a = {4, 6, 2, 1, 5}` and `k = 6` the table has $2 \cdot 5 + 3 = 13$ slots, and the table below is written as remainder and first index.

- Start: remainder 0 is stored at index $-1$ for the empty prefix.
- `j = 0`: the sum is 4 and the remainder is 4. It is new, so remainder 4 is stored with index 0.
- `j = 1`: the sum is 10 and the remainder is again 4. It was first seen at index 0, and the gap is $1 - 0 = 1$, which is below 2. The stretch `a[1..1]` is only the single number 6, so it is skipped and the stored index stays 0.
- `j = 2`: the sum is 12 and the remainder is 0. It was seen at index $-1$, and the gap is $2 - (-1) = 3$, which is at least 2. The stretch is `a[0..2]`, with sum 12 = $2 \times 6$, and the function returns.

The loop never looks at `a[3]` and `a[4]`. At `j = 1` the stored index was kept although the remainder repeated. That is what lets the later match at `j = 2` reach back to the seed at index $-1$ and give a stretch of 3 numbers.

<details><summary>Trace of the run</summary>

```text id="lc523-trace" output-of="multiple_k_trace.c"
a = 4 6 2 1 5, k = 6, table has 13 slots
start: P=0 r=0 seed remainder 0 at index -1 (the empty prefix) table {0:-1}
j=0 a[j]=4 P=4 r=4 new remainder, store first[4]=0 table {0:-1, 4:0}
j=1 a[j]=6 P=10 r=4 seen at 0, gap 1 - 0 = 1 < 2: too short, keep first table {0:-1, 4:0}
j=2 a[j]=2 P=12 r=0 seen at -1, gap 2 - -1 = 3 >= 2: FOUND a[0..2] table {0:-1, 4:0}
result 1: a[0..2] sums to 12 = 2 x 6, a multiple of 6
has_multiple -> 1 a[0..2]
```

</details>

### Cost and edge cases {#lc523-cost}

The loop runs at most $n$ times. Each round does one addition, two remainder operations and one table probe. With at most $n + 1$ keys in $2n + 3$ slots, the table is less than half full, so a probe takes expected constant time, as the [analysis of open addressing](/open-addressing#expected-probes) shows. The expected time is therefore $O(n)$, and the table takes $O(n)$ extra space. The brute force needs $\Theta(n^2)$ time and $O(1)$ space. The probe cost is an expectation: many remainders that collide in the same cluster would slow the loop, but a table this empty keeps clusters short.

Edge cases:

- Empty array: the loop does not run and the answer is no.
- One number: `{6}` with `k = 6` gives no, because a single number is never a stretch of 2.
- A multiple in the middle: `{1, 6, 3}` with `k = 6` gives no, since the only multiple is a single number.
- `k = 1`: every sum is a multiple of 1, so any array with two numbers gives yes, and `{0, 0}` with `k = 1` gives `a[0..1]`.
- Zeros: `{5, 0, 0}` with `k = 3` gives `a[1..2]`, since two zeros sum to 0.
- Negative numbers: `{-6, 6}` with `k = 6` gives `a[0..1]`, with sum 0, and `{-3, 1, 2}` with `k = 5` gives `a[0..2]`.
- Large values: `{1000000000, 1000000000}` with `k = 1000000000` gives yes, and the remainders stay below a billion, so nothing overflows.
- Several answers: for `{17, 2, 6, 4, 7}` with `k = 6` the code returns `a[1..3]` with sum 12, while the brute force returns the whole array with sum 36. Both are correct, and any valid stretch is accepted.

> [!NOTE] Interview corner
> **What to say aloud.** "The sum of a stretch is a difference of two prefix sums, so it is a multiple of `k` exactly when the two prefixes have the same remainder modulo `k`. I walk through the array keeping the remainder, and I store the first index of each remainder in a hash table seeded with remainder 0 at index $-1$. A repeat counts only if it is at least 2 indices back. That is one pass, expected $O(n)$ time and $O(n)$ space."
>
> **Usual follow-ups.** Why the first index and not the last: the first index gives the widest gap, so a valid gap is never missed. What changes for a stretch with sum exactly `k`: the table looks up the value `S(j) - k` instead of the remainder. What changes when `k` is 0: a multiple of 0 means a sum of 0, and the table is keyed by the prefix sum itself. Why not sort or binary search: nothing here is ordered.
>
> **Classic mistakes.** Writing `>= 1` for the gap, using the negative remainder of C as a key, seeding the empty prefix at index 0 or not at all, overwriting the first index on a repeat, and keeping the full prefix sum in an `int`.

<Quiz id="q1" />

<Quiz id="q2" />

## The longest balanced stretch of 0s and 1s {#lc525}

Practise it on LeetCode: 525. Contiguous Array.

An array holds $n$ numbers, each 0 or 1. The task is to find the longest stretch of neighbouring numbers with exactly as many 0s as 1s, and to report its length, 0 if there is none, and its position.

Our example is `a = {1, 1, 0, 1, 0, 0, 0}`. The answer is 6, from `a[0..5]`, which holds three 1s and three 0s. The stretch `a[1..4]` is balanced too, with length 4, but it is shorter.

### Brute force {#lc525-brute}

Try every start `i`, extend `j` one element at a time, count the 1s and the 0s, and remember the longest stretch where the counts are equal. There are $n(n+1)/2$ stretches, which is 28 for $n = 7$, and about five billion for an array of a hundred thousand elements.

<details><summary>Brute force program</summary>

```c title="balanced_01_brute.c"
#include <stdio.h>

/* Brute force: every start i, extend the
   end j and count 1s and 0s as we go; keep
   the longest stretch where they are equal.
   n(n+1)/2 stretches: Theta(n^2). */
int balanced_brute(const int a[], int n,
                   int *lo, int *hi)
{
    int i, j, best = 0;
    for (i = 0; i < n; i++) {
        int ones = 0, zeros = 0;
        for (j = i; j < n; j++) {
            if (a[j]) ones++; else zeros++;
            if (ones == zeros
                && j - i + 1 > best) {
                best = j - i + 1;
                *lo = i;
                *hi = j;
            }
        }
    }
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 0, 0, 0};
    int lo = 0, hi = 0, len;
    len = balanced_brute(a, 7, &lo, &hi);
    if (len > 0)
        printf("longest %d: a[%d..%d]\n",
               len, lo, hi);
    else
        printf("longest 0\n");
    return 0;
}
```

```text output-of="balanced_01_brute.c"
longest 6: a[0..5]
```

</details>

### The key observation {#lc525-idea}

Read every 0 as $-1$ and every 1 as $+1$, and let `bal` be the running total after each element, starting from 0 before the first element. The stretch `a[i+1..j]` has equally many 0s and 1s exactly when its total is 0, which happens when `bal` after `j` equals `bal` after `i`. This is the idea of the first problem again, with the balance in place of the remainder.

To get the longest stretch, store the first index at which each balance appeared. When a balance repeats at `j`, the length is `j` minus that first index, and the longest length seen is kept. The empty prefix, with balance 0, sits at index $-1$, so that a balanced stretch starting at `a[0]` is found.

The balance changes by 1 at each step, so it stays between $-n$ and $n$. That is only $2n + 1$ different values, so a plain array indexed by `bal + n` replaces the hash table. The marker for an unseen balance is -2, because -1 is a real index, the one of the empty prefix.

### The solution in C {#lc525-code}

The function allocates the array, marks every slot unseen, seeds the empty prefix and walks the elements. A new balance records its first index. A repeated balance gives a candidate length, and a candidate longer than `best` replaces it together with the bounds `lo` and `hi`. The first index in the slot is never overwritten.

```c id="lc525-core"
int balanced(const int a[], int n,
             int *lo, int *hi)
{
    int *first, bal = 0, best = 0, j, s;
    first = (int *)malloc(
        (size_t)(2 * n + 1) * sizeof(int));
    if (first == NULL) exit(1);
    for (j = 0; j <= 2 * n; j++)
        first[j] = -2;         /* unseen */
    /* balance 0 before a[0], at index -1 */
    first[n] = -1;
    for (j = 0; j < n; j++) {
        bal += a[j] ? 1 : -1;
        s = bal + n;          /* its slot */
        if (first[s] == -2)
            first[s] = j;
        else if (j - first[s] > best) {
            best = j - first[s];
            *lo = first[s] + 1;
            *hi = j;
        }
    }
    free(first);
    return best;
}
```

<details><summary>Full program</summary>

```c title="balanced_01.c"
#include <stdio.h>
#include <stdlib.h>

/* Longest stretch with as many 0s as 1s.
   Read a 0 as -1 and a 1 as +1; bal is the
   running total. a[i+1..j] is balanced
   exactly when bal after j equals bal after
   i. bal stays in -n..n, so an array of
   2n + 1 slots holds, for every balance,
   the FIRST index where it appeared.
   Returns the length (0 if none) and the
   bounds in *lo, *hi. */
int balanced(const int a[], int n,
             int *lo, int *hi)
{
    int *first, bal = 0, best = 0, j, s;
    first = (int *)malloc(
        (size_t)(2 * n + 1) * sizeof(int));
    if (first == NULL) exit(1);
    for (j = 0; j <= 2 * n; j++)
        first[j] = -2;         /* unseen */
    /* balance 0 before a[0], at index -1 */
    first[n] = -1;
    for (j = 0; j < n; j++) {
        bal += a[j] ? 1 : -1;
        s = bal + n;          /* its slot */
        if (first[s] == -2)
            first[s] = j;
        else if (j - first[s] > best) {
            best = j - first[s];
            *lo = first[s] + 1;
            *hi = j;
        }
    }
    free(first);
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 0, 0, 0};
    int lo = 0, hi = 0, len;
    len = balanced(a, 7, &lo, &hi);
    if (len > 0)
        printf("longest %d: a[%d..%d]\n",
               len, lo, hi);
    else
        printf("longest 0\n");
    return 0;
}
```

</details>

```text id="lc525-out" output-of="balanced_01.c"
longest 6: a[0..5]
```

<SeeLink src="verify/see/balanced_01.c" output="lc525-out" label="Step through this in See" />

### Trace on our example {#lc525-trace}

For `a = {1, 1, 0, 1, 0, 0, 0}` with $n = 7$ the array `first` has $2 \cdot 7 + 1 = 15$ slots, for the balances $-7$ to 7, and the table below is written as balance and first index.

- Start: balance 0 is stored at index $-1$, and `best` is 0.
- `j = 0`: the element is 1, so the balance is 1. It is new and is stored with index 0.
- `j = 1`: the element is 1 and the balance is 2. It is new and is stored with index 1.
- `j = 2`: the element is 0 and the balance drops to 1, which was first seen at index 0. The length is $2 - 0 = 2$, which beats 0, so `best` becomes 2 with `a[1..2]`.
- `j = 3`: the balance is 2, first seen at index 1. The length is $3 - 1 = 2$, which does not beat 2, so nothing changes.
- `j = 4`: the balance is 1, first seen at index 0. The length is $4 - 0 = 4$, so `best` becomes 4 with `a[1..4]`.
- `j = 5`: the balance is 0, first seen at the empty prefix, index $-1$. The length is $5 - (-1) = 6$, so `best` becomes 6 with `a[0..5]`.
- `j = 6`: the balance is $-1$ and it is new, so it is stored with index 6. Nothing is longer, and the result is 6.

The length 6 at `j = 5` is only found because of the seed: without the entry for balance 0, the longest stretch would be lost.

<details><summary>Trace of the run</summary>

```text id="lc525-trace" output-of="balanced_01_trace.c"
a = 1 1 0 1 0 0 0, n = 7: first[] has 2n + 1 = 15 slots for balances -7..7 (slot = bal + 7)
start: bal=0, first[0 + 7] = -1 (balance 0 before the first number), best=0 first {0:-1}
j=0 a[j]=1 step +1 bal=1 new balance, first[1 + 7] = 0 first {0:-1, 1:0}
j=1 a[j]=1 step +1 bal=2 new balance, first[2 + 7] = 1 first {0:-1, 1:0, 2:1}
j=2 a[j]=0 step -1 bal=1 seen at 0, length 2 - 0 = 2 > best: best=2 a[1..2] first {0:-1, 1:0, 2:1}
j=3 a[j]=1 step +1 bal=2 seen at 1, length 3 - 1 = 2 <= best 2, keep first {0:-1, 1:0, 2:1}
j=4 a[j]=0 step -1 bal=1 seen at 0, length 4 - 0 = 4 > best: best=4 a[1..4] first {0:-1, 1:0, 2:1}
j=5 a[j]=0 step -1 bal=0 seen at -1, length 5 - -1 = 6 > best: best=6 a[0..5] first {0:-1, 1:0, 2:1}
j=6 a[j]=0 step -1 bal=-1 new balance, first[-1 + 7] = 6 first {-1:6, 0:-1, 1:0, 2:1}
result 6: a[0..5]
balanced -> 6 a[0..5]
```

</details>

### Cost and edge cases {#lc525-cost}

The loop runs $n$ times, and each round does one addition, one array read and at most one write, so the time is $\Theta(n)$ with no hashing at all and no expected-case argument. The array has $2n + 1$ integers, so the extra space is $\Theta(n)$. The brute force needs $\Theta(n^2)$ time and $O(1)$ space. The first problem needs a hash table because a remainder can be any of a billion values; here the balance is bounded by $n$, so an array is enough and faster.

Edge cases:

- Empty array: `best` stays 0.
- One element: `{0}` gives 0, since one element is never balanced.
- Two different elements: `{0, 1}` gives 2.
- All equal: `{1, 1}` and `{0, 0, 0, 0, 0}` give 0, because the balance only moves in one direction and never returns to an earlier value.
- The whole array balanced: `{1, 0, 1, 0, 1, 0}` and `{0, 1, 1, 0, 0, 1, 1, 0}` give their full lengths, 6 and 8, through the seed at index $-1$.
- The best stretch in the middle: `{0, 0, 0, 1}` gives 2 with `a[2..3]`, and `{1, 0, 0, 1, 1, 1, 0}` gives 6 with `a[1..6]`, which does not start at index 0.

> [!NOTE] Interview corner
> **What to say aloud.** "I read 0 as minus 1 and 1 as plus 1. A stretch is balanced exactly when the running balance is the same before and after it. I keep the first index of every balance in an array of $2n + 1$ slots, seeded with balance 0 at index $-1$, and take the largest gap. That is $O(n)$ time and $O(n)$ space, and the array is enough because the balance is bounded."
>
> **Usual follow-ups.** Count all balanced stretches: keep a count for each balance, and a balance seen $c$ times gives $c(c-1)/2$ stretches. Three kinds of symbol with equal counts: the key becomes a pair of differences, which needs a hash map again. Constant extra space: no linear-time method is known for this, and saying so is the honest answer. Why the first index and not the last: the first index gives the longest stretch.
>
> **Classic mistakes.** Forgetting the seed at index $-1$, overwriting the first index on every visit so that lengths shrink to 2, using -1 as the unseen marker, indexing the array with the balance without adding $n$, and reporting `first[s]` instead of `first[s] + 1` as the start.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## Two ways to look back {#look-back}

Both problems turn a property of a stretch into the equality of two values computed along the walk, and both look up the first index at which the current value appeared. The first problem uses the remainder of the prefix sum, which can take up to `k` values, so it needs a hash table, and it accepts a repeat only when it is at least 2 indices back. The second uses the balance, which stays within $-n$ to $n$, so an array does the work, and it takes the largest gap. Both start with the empty prefix at index $-1$.

Two exercises use the same machinery. To count all balanced stretches of 0s and 1s, store how many times each balance has appeared instead of its first index, and add that count before each increment. To find the longest stretch whose sum is exactly `k` on arbitrary numbers, key the table by the prefix sum, look up `S(j) - k`, and keep the first index. Test both on the examples of this chapter against a brute force.
