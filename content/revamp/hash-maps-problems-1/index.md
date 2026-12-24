---
title: "Hash Maps 1: Pair with Target Sum Using a Map, Spotting a Duplicate and More"
slug: "hash-maps-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four classic problems solved with a hash map or a small array of counters: two values that add up to a target, a repeated value, two words with the same letters, and the first letter that occurs once. Each one goes from a nested loop to a single pass."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 63
teaches: [lc1-two-sum, lc217-contains-duplicate, lc242-valid-anagram, lc387-first-unique-character-in-a-string]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing]
merged_from: []
---

A hash table answers the question "is this key present, and what goes with it?" in expected constant time. [Hashing](/hashing) built one with separate chaining, in which each bucket keeps a chain of entries and the cost of a search grows with the [load factor](/hashing#load-factor). [Open addressing](/open-addressing) stored the keys in the array itself. This chapter puts the table to work on four small problems: finding two values that add up to a target, deciding whether any value repeats, deciding whether two words use the same letters, and finding the first letter of a word that occurs only once.

All four start from a nested loop that compares every element with every other, and all four collapse it into a single pass. For the first two problems the code uses a small chained hash map written for the occasion, because C has no built-in one. For the last two the keys are letters, so a plain array of 26 counters plays the part of the map.

## How to recognise this pattern {#recognise}

Reach for a hash map when the statement contains one of these questions: have I seen this value before, does a value with some property exist, how many times does a value occur, which earlier element is the partner of this one, which element comes first or occurs only once. A second signal is the code you write first. If it compares every element with every other element, it is asking the same question $n$ times: is there an element with property $P$ among the ones I already saw? When a hash map can answer that in constant time, the $n^2$ pairs shrink to $n$ lookups.

Two details decide which kind of map to use. When the keys are arbitrary integers or strings, a hash table maps them to buckets. When the keys come from a tiny fixed set, such as the 26 lowercase letters, [direct addressing](/hashing#direct-addressing) is simpler and faster: the letter itself, minus `'a'`, is the index, and no collisions can happen.

The pattern does not fit every problem that mentions pairs or counts. If the array is already sorted, [two pointers](/two-pointers-problems-5#lc167) find a pair with no extra memory. If the question needs the order of the values or the nearest value, sorting or a search tree is the usual tool. If memory is too small for a table with one entry per element, a table is not an option either.

The problems below go in this order: a partner for each value (two-sum), a repeated value, two words with the same letters, and the first letter that stands alone.

## A pair that sums to the target {#lc1}

Practise it on LeetCode: 1. Two Sum.

Given an array of whole numbers, whose absolute values and whose target are at most $10^9$, find two different positions $i < j$ with $a[i] + a[j]$ equal to the target. Positions are counted from 0. If no such pair exists, report that.

Take $a = [7, 3, 5, 3, 8]$. For target 6 the values at positions 1 and 3 are both 3, and $3 + 3 = 6$, so the answer is positions 1 and 3. For target 13 the answer is positions 2 and 4, because $5 + 8 = 13$. For target 14 there is no pair: the single 7 would have to be used twice, and a position may be used only once.

### Brute force {#lc1-brute}

Try every pair. The program fixes the later position $j$ and looks for an earlier position $i$ with the right sum. There are $n(n-1)/2$ pairs. For the five values above that is 10 sums, which is nothing. For $n = 100000$ it is about $5 \times 10^9$ sums, which takes several seconds even when each sum is a single instruction, and the cost grows with the square of the input.

<details><summary>Brute force program</summary>

```c title="two_sum_brute.c"
#include <stdio.h>

/* The same answer the slow way: try every pair. */
int two_sum_brute(const int a[], int n, int target,
                  int *pi, int *pj)
{
    int i, j;
    for (j = 1; j < n; j++)
        for (i = 0; i < j; i++)
            if (a[i] + a[j] == target) {
                *pi = i;
                *pj = j;
                return 1;
            }
    return 0;
}

int main(void)
{
    int a[5] = {7, 3, 5, 3, 8};
    int i, j;
    if (two_sum_brute(a, 5, 6, &i, &j))
        printf("positions %d and %d\n", i, j);
    else
        printf("no pair\n");
    return 0;
}
```

```text output-of="two_sum_brute.c"
positions 1 and 3
```

</details>

### The key observation {#lc1-idea}

Fix a position $j$. The value that would complete it is already determined: it is $\text{target} - a[j]$. The brute force searches the earlier positions for that value, which costs $O(n)$ per position. A hash map answers the same question in expected constant time, provided it holds the values seen so far.

So the plan is one pass from left to right. For each $a[j]$, ask the map whether $\text{target} - a[j]$ is present. If it is, the map also remembers the position where it was stored, and the pair is complete. If it is not, store $a[j]$ with its position $j$ and move on. The map therefore has the value as its key and the position as the stored data.

The order of the two steps matters. The lookup comes first and the store second. If $a[j]$ went into the map before the lookup, the lookup could find $a[j]$ itself, and a single 3 would pair with itself for target 6.

### The solution in C {#lc1-code}

The solution below calls a small chained hash map that is defined in the full program under it. Four functions of that map are worth reading once before the loop.

The map keeps its entries in three arrays, `key`, `val` and `next`, so that one `malloc` is enough. Entry $e$ holds a key `key[e]`, the stored data `val[e]`, and the index `next[e]` of the next entry in the same chain, or $-1$ at the end. The array `head` has one slot per bucket and holds the index of the first entry of that bucket's chain, or $-1$ for an empty bucket. A new entry goes to the front of its chain, which is a constant-time insertion. `map_put` does not check whether the key is already present, so the caller looks first whenever a repeated key is possible.

`map_init` allocates $m = 2n + 1$ buckets for at most $n$ entries, so the load factor never exceeds $1/2$ and an average chain is short. The function `bucket` computes the key modulo $m$ and then adds $m$ and takes the remainder again. C's `%` can return a negative number for a negative key, and the extra step moves the result into the range 0 to $m - 1$. The first step of the trace shows it: the complement of 7 is $6 - 7 = -1$, and it lands in bucket 10.

In `two_sum`, the guard `n < 2` returns early for arrays that cannot contain a pair. The loop stops as soon as `found` is set. Inside it, `map_find` returns the entry holding the complement, or $-1$. On success the earlier position is `t.val[e]` and the later one is `j`. On failure the value goes into the map. At the end the table is freed.

```c id="lc1-core"
/* Positions i < j with a[i] + a[j] == target
   (values and target at most 10^9, so that
   target - a[j] fits in int). Returns 1 and
   stores them in *pi and *pj, or returns 0. */
int two_sum(const int a[], int n, int target,
            int *pi, int *pj)
{
    struct map t;
    int j, e, found = 0;
    if (n < 2 || !map_init(&t, n))
        return 0;
    for (j = 0; j < n && !found; j++) {
        /* seen before? */
        e = map_find(&t, target - a[j]);
        if (e >= 0) {
            *pi = t.val[e];
            *pj = j;
            found = 1;
        } else
            /* remember after */
            map_put(&t, a[j], j);
    }
    map_free(&t);
    return found;
}
```

<details><summary>Full program</summary>

```c title="two_sum.c"
#include <stdio.h>
#include <stdlib.h>

/* A small hash map from int to int, as in the
   hashing episode: chaining, with the entries
   kept in arrays (one malloc). */
struct map {
    int m;                   /* number of buckets */
    /* entries stored so far */
    int count;
    /* head[b]: first entry of bucket b, or -1 */
    int *head;
    /* entry e: key[e], val[e], next[e] */
    int *next, *key, *val;
};

/* room for n entries */
static int map_init(struct map *t, int n)
{
    int b;
    t->m = 2 * n + 1;
    t->count = 0;
    t->head = malloc(sizeof(int) *
                     (size_t)(t->m + 3 * n));
    if (t->head == NULL)
        return 0;
    t->next = t->head + t->m;
    t->key = t->next + n;
    t->val = t->key + n;
    for (b = 0; b < t->m; b++)
        t->head[b] = -1;
    return 1;
}

static void map_free(struct map *t)
{
    free(t->head);
}

static int bucket(const struct map *t, int key)
{
    /* never negative */
    return ((key % t->m) + t->m) % t->m;
}

/* the entry holding key, or -1 */
static int map_find(const struct map *t, int key)
{
    int e;
    for (e = t->head[bucket(t, key)]; e >= 0;
         e = t->next[e])
        if (t->key[e] == key)
            return e;
    return -1;
}

/* a new entry at the front of its chain (look
   first if the key may be there already) */
static void map_put(struct map *t, int key, int val)
{
    int e = t->count++, b = bucket(t, key);
    t->key[e] = key;
    t->val[e] = val;
    t->next[e] = t->head[b];
    t->head[b] = e;
}

/* Positions i < j with a[i] + a[j] == target
   (values and target at most 10^9, so that
   target - a[j] fits in int). Returns 1 and
   stores them in *pi and *pj, or returns 0. */
int two_sum(const int a[], int n, int target,
            int *pi, int *pj)
{
    struct map t;
    int j, e, found = 0;
    if (n < 2 || !map_init(&t, n))
        return 0;
    for (j = 0; j < n && !found; j++) {
        /* seen before? */
        e = map_find(&t, target - a[j]);
        if (e >= 0) {
            *pi = t.val[e];
            *pj = j;
            found = 1;
        } else
            /* remember after */
            map_put(&t, a[j], j);
    }
    map_free(&t);
    return found;
}

int main(void)
{
    int a[5] = {7, 3, 5, 3, 8};
    int i, j;
    if (two_sum(a, 5, 6, &i, &j))
        printf("positions %d and %d\n", i, j);
    else
        printf("no pair\n");
    return 0;
}
```

</details>

```text id="lc1-out" output-of="two_sum.c"
positions 1 and 3
```

<SeeLink src="verify/see/two_sum.c" output="lc1-out" label="Step through this in See" />

### Trace on our example {#lc1-trace}

The trace shows, for each $j$, the complement that is looked up and its bucket, then the store, then the whole map written as key at position with its bucket. For target 6 the run goes like this.

At $j = 0$ the value is 7. The map is empty, so the lookup of $-1$ fails, and 7 is stored at position 0 in bucket 7. At $j = 1$ the value is 3. The complement is 3 itself, and the lookup comes before the store, so it fails. Then 3 is stored at position 1 in bucket 3. At $j = 2$ the value is 5, the complement 1 is absent (its bucket is empty), and 5 is stored in bucket 5. At $j = 3$ the value is 3 again. The complement is 3, bucket 3 holds the entry stored at position 1, and the lookup succeeds. The answer is positions 1 and 3, found after only four values were read.

The same trace file also runs the other two targets. For target 13 the lookups fail for the first four values and the 8 at position 4 looks for 5, finds it at position 2 and reports positions 2 and 4. For target 14 nothing is ever found. At $j = 3$ the second 3 is stored in bucket 3, where the first 3 already sits, so that bucket's chain now holds two entries and the newer one is at the front. That is a collision, and the lookups still work because a lookup walks the chain and compares keys. After the last value the map holds five entries and the function reports no pair. Notice what happened at $j = 0$ for this target: the 7 looked for 7 before it was stored, found nothing, and so it was not paired with itself.

<details><summary>Trace of the run</summary>

```text id="lc1-trace" output-of="two_sum_trace.c"
buckets: 11 (2n + 1)
j = 0, a[j] = 7: look for 6 - 7 = -1 (bucket 10): not there
   store 7 at position 0 (bucket 7)
   map (key at position, bucket): 7@0(b7)
j = 1, a[j] = 3: look for 6 - 3 = 3 (bucket 3): not there
   store 3 at position 1 (bucket 3)
   map (key at position, bucket): 7@0(b7) 3@1(b3)
j = 2, a[j] = 5: look for 6 - 5 = 1 (bucket 1): not there
   store 5 at position 2 (bucket 5)
   map (key at position, bucket): 7@0(b7) 3@1(b3) 5@2(b5)
j = 3, a[j] = 3: look for 6 - 3 = 3 (bucket 3): found
   answer: positions 1 and 3
--- target 13, no pair at the start
buckets: 11 (2n + 1)
j = 0, a[j] = 7: look for 13 - 7 = 6 (bucket 6): not there
   store 7 at position 0 (bucket 7)
   map (key at position, bucket): 7@0(b7)
j = 1, a[j] = 3: look for 13 - 3 = 10 (bucket 10): not there
   store 3 at position 1 (bucket 3)
   map (key at position, bucket): 7@0(b7) 3@1(b3)
j = 2, a[j] = 5: look for 13 - 5 = 8 (bucket 8): not there
   store 5 at position 2 (bucket 5)
   map (key at position, bucket): 7@0(b7) 3@1(b3) 5@2(b5)
j = 3, a[j] = 3: look for 13 - 3 = 10 (bucket 10): not there
   store 3 at position 3 (bucket 3)
   map (key at position, bucket): 7@0(b7) 3@1(b3) 5@2(b5) 3@3(b3)
j = 4, a[j] = 8: look for 13 - 8 = 5 (bucket 5): found
   answer: positions 2 and 4
check: 13
--- target 14, the value that would pair with itself
buckets: 11 (2n + 1)
j = 0, a[j] = 7: look for 14 - 7 = 7 (bucket 7): not there
   store 7 at position 0 (bucket 7)
   map (key at position, bucket): 7@0(b7)
j = 1, a[j] = 3: look for 14 - 3 = 11 (bucket 0): not there
   store 3 at position 1 (bucket 3)
   map (key at position, bucket): 7@0(b7) 3@1(b3)
j = 2, a[j] = 5: look for 14 - 5 = 9 (bucket 9): not there
   store 5 at position 2 (bucket 5)
   map (key at position, bucket): 7@0(b7) 3@1(b3) 5@2(b5)
j = 3, a[j] = 3: look for 14 - 3 = 11 (bucket 0): not there
   store 3 at position 3 (bucket 3)
   map (key at position, bucket): 7@0(b7) 3@1(b3) 5@2(b5) 3@3(b3)
j = 4, a[j] = 8: look for 14 - 8 = 6 (bucket 6): not there
   store 8 at position 4 (bucket 8)
   map (key at position, bucket): 7@0(b7) 3@1(b3) 5@2(b5) 3@3(b3) 8@4(b8)
no pair
```

</details>

### Cost and edge cases {#lc1-cost}

The loop runs at most $n$ times. Each round does one lookup and at most one insertion. With $m = 2n + 1$ buckets and at most $n$ entries, the load factor is below $1/2$, so a chain has fewer than one entry on average and each operation takes expected $O(1)$ time. The pass therefore takes expected $O(n)$ time. The table uses one array of $2n + 1$ bucket heads and three arrays of $n$ entries, which is $5n + 1$ integers, so the extra space is $O(n)$. The $O(1)$ per operation is an average over reasonable hash behaviour. If every key landed in one bucket, each lookup would walk a chain of up to $n$ entries and the pass would cost $O(n^2)$, the same as the brute force.

The edge cases that apply here are these.

- An empty array or an array with one element has no pair, and the guard `n < 2` returns 0. For $[3]$ with target 6 the answer is no pair.
- Two equal values form a valid pair when they sit at different positions. For $[3, 3]$ with target 6 the answer is positions 0 and 1, and for $[0, 0]$ with target 0 it is also positions 0 and 1.
- Negative values work because of the non-negative `bucket`. For $[-4, 4, 0, -4]$ the target 0 gives positions 0 and 1, and the target $-8$ gives positions 0 and 3.
- Large values are fine as long as the arithmetic fits. The values $10^9$ and $10^9$ add up to $2 \times 10^9$, which is below the 32-bit limit of 2147483647. The subtraction $\text{target} - a[j]$ stays inside that range only because the problem bounds the inputs; with larger inputs the program would use a wider type.
- Several valid answers can exist. The program returns the pair whose later position $j$ is smallest.

> [!NOTE] Interview corner
> **Say aloud.** "The brute force tries every pair, which is quadratic. For each value the partner I need is the target minus that value. I keep a hash map of the values I have already seen, with their positions, and look the partner up before storing the current value, so a value cannot pair with itself. That is one pass, expected linear time and linear extra space."
>
> **Usual follow-ups.**
> - The array is sorted. Two pointers from both ends need no extra memory; see [Two Pointers 5](/two-pointers-problems-5#lc167).
> - Return the count of pairs, or all pairs. Keep a count for each value instead of a position.
> - Three values that add up to the target. Fix one value and solve the sorted two-sum on the rest.
> - Very little memory is available. Sort the positions by value and use two pointers, which costs $O(n \log n)$ time.
> - Values close to the limit of `int`. Compute the complement in a wider type.
>
> **Classic mistakes.**
> - Storing before looking, which pairs a lone value with itself.
> - Keeping the position as the key and the value as the data. The key is the value, because the lookup is by value.
> - Using `%` on a negative key without correcting the result, which gives a negative bucket index.
> - Assuming that there is exactly one answer without asking.

<Quiz id="q1" />

<Quiz id="q2" />

## Does any value repeat? {#lc217}

Practise it on LeetCode: 217. Contains Duplicate.

Given an array of whole numbers, say whether some value occurs at least twice. For $a = [4, 9, 2, 7, 9, 5]$ the answer is yes, because 9 sits at positions 1 and 4. For $a = [4, 9, 2, 7]$ the answer is no.

### Brute force {#lc217-brute}

Compare every pair of positions. That is $n(n-1)/2$ comparisons, so $O(n^2)$ time, and no extra memory. A cheaper alternative needs no table either: [sort](/merge-sort) the array in $O(n \log n)$ time and look at neighbouring values, because equal values end up next to each other. The hash map gives the best time, and sorting gives the best space.

<details><summary>Brute force program</summary>

```c title="has_repeat_brute.c"
#include <stdio.h>

/* The same answer the slow way: compare every
   pair. */
int has_repeat_brute(const int a[], int n)
{
    int i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (a[i] == a[j])
                return 1;
    return 0;
}

int main(void)
{
    int a[6] = {4, 9, 2, 7, 9, 5};
    printf("repeat: %d\n", has_repeat_brute(a, 6));
    return 0;
}
```

```text output-of="has_repeat_brute.c"
repeat: 1
```

</details>

### The key observation {#lc217-idea}

A value is a repeat exactly when it is already known at the moment it arrives. So the program only needs a set of the values seen so far. For each value it asks whether the value is in the set. If yes, the answer is found and the pass stops. If no, the value is added. Since the pass stops at the first repeat, the set never holds more than the values before that point.

A set is a map whose stored data is unused. The code keeps the hash map from the previous problem and stores the position anyway, which costs nothing and avoids writing a second structure.

### The solution in C {#lc217-code}

The loop is the two-sum loop without the arithmetic. The guard `n < 2` returns 0 for arrays that are too short to repeat. For each position, `map_find` asks whether the value is present. If so, the flag `dup` is set and the loop ends. Otherwise `map_put` stores the value. The lookup precedes the store, for the same reason as before: a value stored first would always be found, and every array would report a repeat.

```c id="lc217-core"
/* 1 if some value occurs twice in a[0 .. n-1],
   else 0. */
int has_repeat(const int a[], int n)
{
    struct map t;
    int i, dup = 0;
    if (n < 2 || !map_init(&t, n))
        return 0;
    for (i = 0; i < n && !dup; i++) {
        /* seen before? */
        if (map_find(&t, a[i]) >= 0)
            dup = 1;
        else
            /* a set: the value is not used */
            map_put(&t, a[i], i);
    }
    map_free(&t);
    return dup;
}
```

<details><summary>Full program</summary>

```c title="has_repeat.c"
#include <stdio.h>
#include <stdlib.h>

/* A small hash map from int to int, as in the
   hashing episode: chaining, with the entries
   kept in arrays (one malloc). */
struct map {
    int m;                   /* number of buckets */
    /* entries stored so far */
    int count;
    /* head[b]: first entry of bucket b, or -1 */
    int *head;
    /* entry e: key[e], val[e], next[e] */
    int *next, *key, *val;
};

/* room for n entries */
static int map_init(struct map *t, int n)
{
    int b;
    t->m = 2 * n + 1;
    t->count = 0;
    t->head = malloc(sizeof(int) *
                     (size_t)(t->m + 3 * n));
    if (t->head == NULL)
        return 0;
    t->next = t->head + t->m;
    t->key = t->next + n;
    t->val = t->key + n;
    for (b = 0; b < t->m; b++)
        t->head[b] = -1;
    return 1;
}

static void map_free(struct map *t)
{
    free(t->head);
}

static int bucket(const struct map *t, int key)
{
    /* never negative */
    return ((key % t->m) + t->m) % t->m;
}

/* the entry holding key, or -1 */
static int map_find(const struct map *t, int key)
{
    int e;
    for (e = t->head[bucket(t, key)]; e >= 0;
         e = t->next[e])
        if (t->key[e] == key)
            return e;
    return -1;
}

/* a new entry at the front of its chain (look
   first if the key may be there already) */
static void map_put(struct map *t, int key, int val)
{
    int e = t->count++, b = bucket(t, key);
    t->key[e] = key;
    t->val[e] = val;
    t->next[e] = t->head[b];
    t->head[b] = e;
}

/* 1 if some value occurs twice in a[0 .. n-1],
   else 0. */
int has_repeat(const int a[], int n)
{
    struct map t;
    int i, dup = 0;
    if (n < 2 || !map_init(&t, n))
        return 0;
    for (i = 0; i < n && !dup; i++) {
        /* seen before? */
        if (map_find(&t, a[i]) >= 0)
            dup = 1;
        else
            /* a set: the value is not used */
            map_put(&t, a[i], i);
    }
    map_free(&t);
    return dup;
}

int main(void)
{
    int a[6] = {4, 9, 2, 7, 9, 5};
    printf("repeat: %d\n", has_repeat(a, 6));
    return 0;
}
```

</details>

```text id="lc217-out" output-of="has_repeat.c"
repeat: 1
```

<SeeLink src="verify/see/has_repeat.c" output="lc217-out" label="Step through this in See" />

### Trace on our example {#lc217-trace}

For $a = [4, 9, 2, 7, 9, 5]$ the map has $2 \cdot 6 + 1 = 13$ buckets. The values 4, 9, 2 and 7 each lie in a bucket of their own (buckets 4, 9, 2 and 7), so each is new and each is stored, and after $i = 3$ the map holds four entries. At $i = 4$ the value 9 hashes to bucket 9, where the entry stored at position 1 sits, and the key matches. The function reports a repeat and stops. The final 5 is never read, and only four values were ever stored.

The second run uses $[4, 9, 2, 7]$, where $n = 4$ and so there are 9 buckets. Now 9 falls in bucket 0, because 9 modulo 9 is 0. Every value is new, all four are stored, and the function returns 0.

<details><summary>Trace of the run</summary>

```text id="lc217-trace" output-of="has_repeat_trace.c"
buckets: 13 (2n + 1)
i = 0, a[i] = 4 (bucket 4): new, store it
   map (key at position, bucket): 4@0(b4)
i = 1, a[i] = 9 (bucket 9): new, store it
   map (key at position, bucket): 4@0(b4) 9@1(b9)
i = 2, a[i] = 2 (bucket 2): new, store it
   map (key at position, bucket): 4@0(b4) 9@1(b9) 2@2(b2)
i = 3, a[i] = 7 (bucket 7): new, store it
   map (key at position, bucket): 4@0(b4) 9@1(b9) 2@2(b2) 7@3(b7)
i = 4, a[i] = 9 (bucket 9): seen before, repeat found
repeat: 1
--- no repeat
buckets: 9 (2n + 1)
i = 0, a[i] = 4 (bucket 4): new, store it
   map (key at position, bucket): 4@0(b4)
i = 1, a[i] = 9 (bucket 0): new, store it
   map (key at position, bucket): 4@0(b4) 9@1(b0)
i = 2, a[i] = 2 (bucket 2): new, store it
   map (key at position, bucket): 4@0(b4) 9@1(b0) 2@2(b2)
i = 3, a[i] = 7 (bucket 7): new, store it
   map (key at position, bucket): 4@0(b4) 9@1(b0) 2@2(b2) 7@3(b7)
repeat: 0
```

</details>

### Cost and edge cases {#lc217-cost}

Each of the at most $n$ rounds does one lookup and at most one insertion, both of expected $O(1)$ time, so the expected time is $O(n)$. The space is $O(d)$ where $d$ is the number of distinct values read before the first repeat, which is at most $n$. Sorting uses $O(n \log n)$ time and $O(1)$ extra space, and when the values are known to lie in the range 0 to $n - 1$ an array of flags replaces the hash table entirely.

Edge cases:

- An empty array and a one-element array have no repeat, and the guard returns 0.
- Two equal values, as in $[4, 4]$, give a repeat.
- Extreme values behave like any others. The arrays $[-2147483648, 0, -2147483648]$ and $[2147483647, -2147483648, 2147483647]$ both contain a repeat. The bucket function takes a remainder by a positive $m$, so no arithmetic overflows.

> [!NOTE] Interview corner
> **Say aloud.** "Comparing every pair is quadratic. I keep a hash set of the values seen so far. A value that is already in the set is a repeat, so I stop there. The cost is expected linear time and linear memory. If memory matters, I sort and compare neighbours in $O(n \log n)$ time with constant extra space."
>
> **Usual follow-ups.**
> - Constant extra space. Sort first. If the values lie in 0 to $n - 1$, they can be marked inside the array itself.
> - Two equal values at most $k$ positions apart. Keep a set of the last $k$ values; see [Sliding Window 1](/sliding-window-problems-1).
> - Report which value repeats, or the position of its second copy.
> - Count how many values repeat. Keep a count for each value.
>
> **Classic mistakes.**
> - Inserting before checking, which makes every array look like it has a repeat.
> - Comparing $a[i]$ with $a[i+1]$ on an array that is not sorted.
> - Building the whole set first and checking afterwards. The result is right, but the early exit is lost.

<Quiz id="q3" />

## Same letters, new order? {#lc242}

Practise it on LeetCode: 242. Valid Anagram.

Given two words made of the letters a to z, say whether the second can be made by rearranging the letters of the first, which means the same letters with the same number of copies of each. The words "rescue" and "secure" qualify. The words "tablet" and "bottle" do not, because tablet has an a and bottle has an o. The words "rat" and "rats" do not either, because their lengths differ. Two empty words qualify.

### Brute force {#lc242-brute}

For each letter of the first word, look in the second word for an equal letter that has not been used yet and cross it out. If some letter has no partner, the answer is no. With words of length $L$ this takes $O(L^2)$ time. Sorting both words and comparing them takes $O(L \log L)$ time.

Adding up the letter codes looks like a shortcut and gives wrong answers, since many different words have the same sum of codes. The two words must agree letter by letter in their counts.

<details><summary>Brute force program</summary>

```c title="anagram_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXL 64

/* The same answer the slow way: for each letter
   of s, look for an unused equal letter in t.
   Strings of at most MAXL letters. */
int is_anagram_brute(const char *s, const char *t)
{
    char used[MAXL] = {0};
    size_t ls = strlen(s), lt = strlen(t), i, j;
    int found;
    if (ls != lt || ls > MAXL)
        return 0;
    for (i = 0; i < ls; i++) {
        found = 0;
        for (j = 0; j < lt && !found; j++)
            if (!used[j] && t[j] == s[i]) {
                used[j] = 1;
                found = 1;
            }
        if (!found)
            return 0;
    }
    return 1;
}

int main(void)
{
    printf("rescue secure: %d\n", is_anagram_brute("rescue", "secure"));
    printf("tablet bottle: %d\n", is_anagram_brute("tablet", "bottle"));
    return 0;
}
```

```text output-of="anagram_brute.c"
rescue secure: 1
tablet bottle: 0
```

</details>

### The key observation {#lc242-idea}

Two words are anagrams exactly when every letter occurs the same number of times in both. The letters come from a set of only 26 keys, so the map from letter to count is an array of 26 integers, indexed by the letter minus `'a'`. This is a hash table whose hash function is the identity on a small range, so no two keys can collide.

One counter array is enough. Walk both words together. The first word adds one to the counter of its letter, the second word subtracts one from the counter of its letter. If the words have the same letters with the same counts, every counter ends at 0. The lengths must also match, and the code checks that separately.

### The solution in C {#lc242-code}

The loop runs while both words still have letters. At each position `s` adds one to its letter's counter and `t` removes one from its letter's counter. When the loop stops, the two strings have been read to the end of the shorter one. If either word still has letters, the lengths differ and the answer is 0. Otherwise the second loop checks the 26 counters and returns 0 as soon as one of them is not zero.

```c id="lc242-core"
int is_anagram(const char *s, const char *t)
{
    /* a hash map with 26 keys: cnt[c - 'a'] */
    int cnt[26] = {0};
    int i;
    for (i = 0; s[i] != '\0' && t[i] != '\0'; i++) {
        /* s adds a letter */
        cnt[s[i] - 'a']++;
        /* t takes it back */
        cnt[t[i] - 'a']--;
    }
    if (s[i] != '\0' || t[i] != '\0')
        /* different lengths */
        return 0;
    for (i = 0; i < 26; i++)
        if (cnt[i] != 0)
            return 0;
    return 1;
}
```

<details><summary>Full program</summary>

```c title="anagram.c"
#include <stdio.h>

/* 1 if t is s with its letters rearranged
   (both strings hold only the letters a to z),
   else 0. */
int is_anagram(const char *s, const char *t)
{
    /* a hash map with 26 keys: cnt[c - 'a'] */
    int cnt[26] = {0};
    int i;
    for (i = 0; s[i] != '\0' && t[i] != '\0'; i++) {
        /* s adds a letter */
        cnt[s[i] - 'a']++;
        /* t takes it back */
        cnt[t[i] - 'a']--;
    }
    if (s[i] != '\0' || t[i] != '\0')
        /* different lengths */
        return 0;
    for (i = 0; i < 26; i++)
        if (cnt[i] != 0)
            return 0;
    return 1;
}

int main(void)
{
    printf("rescue secure: %d\n", is_anagram("rescue", "secure"));
    printf("tablet bottle: %d\n", is_anagram("tablet", "bottle"));
    return 0;
}
```

</details>

```text id="lc242-out" output-of="anagram.c"
rescue secure: 1
tablet bottle: 0
```

<SeeLink src="verify/see/anagram.c" output="lc242-out" label="Step through this in See" />

### Trace on our example {#lc242-trace}

Take "rescue" and "secure". At $i = 0$ the first word adds an r (the counter becomes 1) and the second takes an s (the counter becomes $-1$). At $i = 1$ both words have an e, so that counter goes up and down again and stays at 0. At $i = 2$ the first word adds an s, which cancels the $-1$ left by the first step, and the second word takes a c, so the c counter becomes $-1$. At $i = 3$ the first word adds a c, and the counter of c returns to 0, while the u counter becomes $-1$. At $i = 4$ the first word adds a u, which cancels that, and the second word takes an r, which cancels the first r. At $i = 5$ both have an e. All 26 counters are 0, so the answer is yes.

For "tablet" and "bottle" the counters do not return to zero. The letter a is added but never taken back, and the letter o is taken but never added. The final scan finds a with the value 1 and the function answers no. For "rat" and "rats" the first three steps leave every counter at 0. The loop stops after three steps, the second word still has an s, and only the length test returns the answer, which is no.

<details><summary>Trace of the run</summary>

```text id="lc242-trace" output-of="anagram_trace.c"
i = 0: s adds 'r' (now 1), t takes 's' (now -1)
i = 1: s adds 'e' (now 0), t takes 'e' (now 0)
i = 2: s adds 's' (now 0), t takes 'c' (now -1)
i = 3: s adds 'c' (now 0), t takes 'u' (now -1)
i = 4: s adds 'u' (now 0), t takes 'r' (now 0)
i = 5: s adds 'e' (now 0), t takes 'e' (now 0)
all 26 counts are 0
rescue secure: 1
--- not an anagram
i = 0: s adds 't' (now 1), t takes 'b' (now -1)
i = 1: s adds 'a' (now 1), t takes 'o' (now -1)
i = 2: s adds 'b' (now 0), t takes 't' (now 0)
i = 3: s adds 'l' (now 1), t takes 't' (now -1)
i = 4: s adds 'e' (now 1), t takes 'l' (now 0)
i = 5: s adds 't' (now 0), t takes 'e' (now 0)
letter 'a' is left with 1
tablet bottle: 0
--- different lengths
i = 0: s adds 'r' (now 0), t takes 'r' (now 0)
i = 1: s adds 'a' (now 0), t takes 'a' (now 0)
i = 2: s adds 't' (now 0), t takes 't' (now 0)
different lengths
rat rats: 0
```

</details>

### Cost and edge cases {#lc242-cost}

The pass over the words takes $O(L)$ time and the final scan of the counters takes 26 steps, so the total is $O(L + 26) = O(L)$. The memory is 26 integers, a constant that does not depend on $L$, so the space is $O(1)$.

Edge cases:

- Two empty words are anagrams, and the code returns 1 because all counters are 0.
- Single letters work as in any other case: "a" and "a" qualify.
- Counts matter, not only the set of letters: "aab" and "abb" use the same letters, but a occurs twice in the first word and once in the second, so the answer is no.
- Letters outside a to z, such as capitals or spaces, give an index below 0 or above 25 and write outside the array. Convert to lower case first, or use a larger table.

> [!NOTE] Interview corner
> **Say aloud.** "Two words are anagrams when every letter has the same count in both. The alphabet has 26 letters, so I count with an array instead of a hash map, adding for one word and subtracting for the other. The words match when all counters end at 0. That is linear time and constant space."
>
> **Usual follow-ups.**
> - Arbitrary Unicode text. Use a hash map from character to count. For raw bytes, an array of 256 counters indexed through `unsigned char` works.
> - Is one word an anagram of a window inside a longer text. Slide a window and keep the same counters; see [Sliding Window 6](/sliding-window-problems-6).
> - Upper and lower case together. Lower-case every letter first.
>
> **Classic mistakes.**
> - Leaving out the length test, which makes "rat" and "rats" look equal.
> - Comparing sums of letter codes.
> - Indexing the array with a character that is not a lower-case letter.
> - Sorting when the interviewer asked for a linear solution.

<Quiz id="q4" />

## The first letter that stands alone {#lc387}

Practise it on LeetCode: 387. First Unique Character in a String.

Given a word of lower-case letters, report the position, counted from 0, of the first letter that occurs exactly once in the whole word, or $-1$ if every letter repeats. In "teeter" the letter t occurs twice, e three times and r once, so the answer is position 5. In "abab" every letter occurs twice, so the answer is $-1$.

### Brute force {#lc387-brute}

For each position, scan the whole word for another copy of its letter. The first position with no other copy is the answer. Each of the $L$ positions needs a scan of $L$ letters, so the cost is $O(L^2)$.

<details><summary>Brute force program</summary>

```c title="first_unique_brute.c"
#include <stdio.h>

/* The same answer the slow way: for each letter,
   scan the whole string for another copy. */
int first_unique_brute(const char *s)
{
    int i, j, alone;
    for (i = 0; s[i] != '\0'; i++) {
        alone = 1;
        for (j = 0; s[j] != '\0'; j++)
            if (j != i && s[j] == s[i])
                alone = 0;
        if (alone)
            return i;
    }
    return -1;
}

int main(void)
{
    printf("teeter: %d\n", first_unique_brute("teeter"));
    printf("abab: %d\n", first_unique_brute("abab"));
    return 0;
}
```

```text output-of="first_unique_brute.c"
teeter: 5
abab: -1
```

</details>

### The key observation {#lc387-idea}

A letter stands alone when its total count in the word is 1. The count of a letter is known only after the whole word has been read, so the decision for the first position cannot be made in a single pass. The solution uses two passes. The first pass counts every letter. The second pass walks the word in its original order and returns the first position whose letter has count 1. The first pass answers "alone", which concerns the whole word, and the second answers "first", which concerns the order. The counters are the same array of 26 integers as before.

### The solution in C {#lc387-code}

The program is the shortest of the chapter. The first loop adds one to `cnt[s[i] - 'a']` for every position. The second loop walks the positions again and returns the first index whose counter is 1. If the loop ends without returning, no letter stands alone and the function returns $-1$. The value 0 would be a valid position, which is why $-1$ marks the missing case.

```c title="first_unique.c"
#include <stdio.h>

/* Index of the first letter of s (only a to z)
   that occurs exactly once in s, or -1. */
int first_unique(const char *s)
{
    /* a hash map with 26 keys */
    int cnt[26] = {0};
    int i;
    for (i = 0; s[i] != '\0'; i++)
        /* pass 1: count */
        cnt[s[i] - 'a']++;
    for (i = 0; s[i] != '\0'; i++)
        /* pass 2: first with count 1 */
        if (cnt[s[i] - 'a'] == 1)
            return i;
    return -1;
}

int main(void)
{
    printf("teeter: %d\n", first_unique("teeter"));
    printf("abab: %d\n", first_unique("abab"));
    return 0;
}
```

```text id="lc387-out" output-of="first_unique.c"
teeter: 5
abab: -1
```

<SeeLink src="verify/see/first_unique.c" output="lc387-out" label="Step through this in See" />

### Trace on our example {#lc387-trace}

For "teeter" the first pass counts as it goes: t reaches 1, e reaches 1, then 2, t reaches 2, e reaches 3, and r reaches 1. The final counts are 2 for t, 3 for e and 1 for r. The second pass reads the counts in word order: t has count 2, so it is skipped, then e with 3 twice, then t with 2, then e with 3, and finally r with count 1 at position 5, so the function returns 5. For "abab" both letters finish with count 2, the second pass skips all four positions, and the function returns $-1$.

<details><summary>Trace of the run</summary>

```text id="lc387-trace" output-of="first_unique_trace.c"
pass 1, i = 0: 't' now counted 1
pass 1, i = 1: 'e' now counted 1
pass 1, i = 2: 'e' now counted 2
pass 1, i = 3: 't' now counted 2
pass 1, i = 4: 'e' now counted 3
pass 1, i = 5: 'r' now counted 1
pass 2, i = 0: 't' has count 2
pass 2, i = 1: 'e' has count 3
pass 2, i = 2: 'e' has count 3
pass 2, i = 3: 't' has count 2
pass 2, i = 4: 'e' has count 3
pass 2, i = 5: 'r' has count 1
teeter: 5
--- nothing unique
pass 1, i = 0: 'a' now counted 1
pass 1, i = 1: 'b' now counted 1
pass 1, i = 2: 'a' now counted 2
pass 1, i = 3: 'b' now counted 2
pass 2, i = 0: 'a' has count 2
pass 2, i = 1: 'b' has count 2
pass 2, i = 2: 'a' has count 2
pass 2, i = 3: 'b' has count 2
abab: -1
```

</details>

### Cost and edge cases {#lc387-cost}

Both passes visit each of the $L$ letters once, so the time is $O(L)$ and the extra space is the 26 counters, $O(1)$.

Edge cases:

- An empty word has no letters, so the answer is $-1$.
- A single letter, such as "z", is unique at position 0.
- A word where every letter repeats, such as "aaaa", gives $-1$.
- The unique letter may be the first or the last one: "caabb" gives 0 and "aabbc" gives 4.

> [!NOTE] Interview corner
> **Say aloud.** "A letter is alone when its total count is 1, so I need the totals before I can decide anything. The first pass counts. The second pass walks the word in its original order and returns the first letter with count 1. Two linear passes and 26 counters."
>
> **Usual follow-ups.**
> - Return the letter instead of its position.
> - A stream of letters. Keep the counts and a queue of candidates, and drop the front of the queue while its count exceeds 1.
> - A huge word with a small alphabet. One pass can store the first position of each letter, mark it as repeated when a second copy appears, and take the smallest stored position at the end.
> - Arbitrary characters. Use a hash map instead of the array.
>
> **Classic mistakes.**
> - Looping over the 26 letters in alphabet order in the second pass. That returns the alphabetically first unique letter, which can differ from the first unique letter of the word.
> - Returning the count, or returning 0 when nothing is unique.
> - Forgetting that the empty word has no answer.

<Quiz id="q5" />

## What the four problems share {#shared}

Each solution answers a question about the past of the scan: have I seen this value, which earlier position held the partner, how many copies of this letter exist. The data structure that holds the past depends on the keys. Two-sum stores a value together with its position, so it needs a map with data. Duplicate detection needs only a set. The two letter problems use an array of 26 counters, the cheapest form of direct addressing.

The order of operations is part of the solution. Two-sum and duplicate detection look first and store second. The first-unique problem counts everything first and decides second, because its question is about the whole word.

All four pass over the input once and replace an $O(n^2)$ or $O(L^2)$ loop. The hash versions pay with memory: $O(n)$ for the two that use a table and a constant for the two that use 26 counters. Their time is an expected bound for the table and a worst-case bound for the counter array.

As a last exercise, change the two-sum program to count every pair of positions whose values add up to the target when values may repeat. The map then stores, for each value, how many times it has appeared so far, and each lookup adds that count to a running total. Check the idea on $[3, 3, 3]$ with target 6, which has three pairs.

<Quiz id="q6" />
