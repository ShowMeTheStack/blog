---
title: "Design 3: Time-Stamped Key Value Store and Counting Hits in the Last Five Minutes"
slug: "design-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two designs that use time: a key value store that answers what a key held at any moment, and a counter of hits in the last five minutes."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 69
teaches: [lc981-time-based-key-value-store, lc362-design-hit-counter]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-2]
merged_from: []
---

A design problem asks for a small data structure with a few operations, and the work is to choose, for each operation, the structure that makes it cheap. [Design 2](/design-problems-2) kept two structures in step with one rule. This chapter adds time to the design. The first problem stores many values for one key, each with a timestamp, and answers "what was the value at time $t$?". The second problem counts events in a sliding window of recent seconds. Both lean on ideas from earlier chapters. The first uses a hash table with [chaining](/hashing#chaining) to find the key and the [lower-bound loop of binary search](/binary-search#lower-upper) to find the time. The second indexes a table by `t % 300`, the same "key mod table size" step that [open addressing](/open-addressing) uses to pick a slot.

## A store of every version {#lc981}

Practise it on LeetCode: 981. Time Based Key-Value Store.

A store keeps values for integer keys, and every value is saved together with the time at which it was set. It has two operations. `set(key, value, t)` saves `value` for `key` at time `t`. The times of the `set` calls only increase: every call has a larger `t` than all earlier calls. `get(key, t)` returns the value saved for `key` at the largest time that is at most `t`, or $-1$ when the key has no saved time that early. Values are 0 or more, so $-1$ cannot be mistaken for a value.

Our example uses a table of 7 buckets. The calls are `set(7, 100, 1)`, `set(7, 101, 4)`, `set(7, 102, 9)` and `set(3, 500, 12)`. Key 7 now has three versions, at times 1, 4 and 9, and key 3 has one version, at time 12. Then `get(7, 4)` is 101, because a version exists exactly at time 4. `get(7, 8)` is also 101, because the latest version not after time 8 is the one from time 4. `get(7, 9)` is 102. `get(7, 0)` is $-1$, because nothing was set that early. `get(3, 20)` is 500, and `get(9, 5)` is $-1$, because key 9 was never set.

### Brute force {#lc981-brute}

The direct method keeps every `set` call as a triple of key, value and time, in arrival order. A `get` scans all triples, ignores those of other keys or with a time above `t`, and remembers the value with the largest time seen. Each `get` costs one step per stored call. With $10^5$ calls to `set` followed by $10^5$ calls to `get`, that is $10^{10}$ steps, far too many. The scan also ignores two facts: it looks at triples of other keys, and it does not use the fact that the times of one key are already in order.

<details><summary>Brute force program</summary>

```c title="time_map_brute.c"
#include <stdio.h>

#define BMAXN 8192

/* The brute force keeps every set call as a
   triple in arrival order and scans them all
   on each get: cost O(n) per get. */
typedef struct {
    int key[BMAXN], val[BMAXN], t[BMAXN];
    int n;
} BTimeMap;

void btmap_init(BTimeMap *b)
{
    b->n = 0;
}

void btmap_set(BTimeMap *b, int key, int val,
               int t)
{
    b->key[b->n] = key;
    b->val[b->n] = val;
    b->t[b->n] = t;
    b->n++;
}

int btmap_get(const BTimeMap *b, int key, int t)
{
    int i, best = -1, best_t = -1;
    for (i = 0; i < b->n; i++)
        if (b->key[i] == key && b->t[i] <= t &&
            b->t[i] > best_t) {
            best_t = b->t[i];
            best = b->val[i];
        }
    return best;
}

int main(void)
{
    static BTimeMap m;
    btmap_init(&m);
    btmap_set(&m, 7, 100, 1);
    btmap_set(&m, 7, 101, 4);
    btmap_set(&m, 7, 102, 9);
    btmap_set(&m, 3, 500, 12);
    printf("get(7, 4) -> %d\n", btmap_get(&m, 7, 4));
    printf("get(7, 8) -> %d\n", btmap_get(&m, 7, 8));
    printf("get(7, 9) -> %d\n", btmap_get(&m, 7, 9));
    printf("get(7, 0) -> %d\n", btmap_get(&m, 7, 0));
    printf("get(3, 20) -> %d\n", btmap_get(&m, 3, 20));
    printf("get(9, 5) -> %d\n", btmap_get(&m, 9, 5));
    return 0;
}
```

```text output-of="time_map_brute.c"
get(7, 4) -> 101
get(7, 8) -> 101
get(7, 9) -> 102
get(7, 0) -> -1
get(3, 20) -> 500
get(9, 5) -> -1
```

</details>

### The key observation {#lc981-idea}

There are two lookups hidden in `get`. The first is by key, and a hash table answers it. The second is by time inside one key. Because the times of the `set` calls only increase, the times of one key are sorted if each new version is appended to the end of that key's own list. So each key owns a series: two growing arrays `t[]` and `v[]`, with the version `v[i]` saved at time `t[i]`.

A `get` is then a binary search in the series. The index we want is the last one with `t[i] <= t`. Equivalently, let `lo` be the first index whose time is greater than `t`; the answer is `v[lo - 1]`, and when `lo` is 0 no version is early enough and the answer is $-1$. Finding the first index where a test turns true is the half-open loop from the chapter on [binary search](/binary-search#lower-upper), here with the test `t[mid] <= t` deciding whether to move `lo` past `mid`.

### The solution in C {#lc981-code}

The structure has two levels. `TimeMap` holds `M` buckets, and each bucket is a linked chain of `Series` records, one per key that hashes there. A `Series` stores its key, the number of versions `n`, the capacity `cap` of its two arrays, and the arrays themselves. The function `tm_find` computes the bucket `key % M` and walks the chain until it finds the key. `tmap_set` finds the series, creates it with capacity 4 when the key is new, doubles the capacity with `realloc` when the arrays are full, and then writes the new time and value at index `n`. No comparison with older times is needed, since the new time is larger than all of them. `tmap_get` finds the series, returns $-1$ when there is none, and otherwise runs the binary search described above. The listing below shows `tmap_get`, the function that carries the key idea; the other functions are in the box after it.

```c id="lc981-core"
/* the value with the largest time <= t,
   or -1 when key has none that early */
int tmap_get(const TimeMap *m, int key, int t)
{
    Series *s = tm_find(m, key);
    int lo = 0, hi, mid;
    if (s == NULL)
        return -1;
    hi = s->n;    /* first index with time > t */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (s->t[mid] <= t)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo == 0 ? -1 : s->v[lo - 1];
}
```

The search starts with `lo = 0` and `hi = s->n`, so the range `[lo, hi)` holds every index that might be the first one with a time greater than `t`. When `s->t[mid] <= t`, version `mid` is early enough but a later one might be too, so `lo` moves to `mid + 1`. Otherwise `mid` is already too late and `hi` becomes `mid`. When the loop ends, `lo` is the first late index, and the answer sits one place before it. If there is no place before it, no version is early enough and the function reports that.

<details><summary>Full program</summary>

```c title="time_map.c"
#include <stdio.h>
#include <stdlib.h>

/* Every key owns a series: its times (always
   increasing) and the value set at each time.
   The series of one bucket form a chain. */
typedef struct Series {
    int key, n, cap;
    int *t, *v;
    struct Series *next;
} Series;

typedef struct {
    unsigned M;
    Series **bucket;
} TimeMap;

void tmap_init(TimeMap *m, unsigned M)
{
    unsigned b;
    m->M = M;
    m->bucket = (Series **)malloc(
        M * sizeof(Series *));
    if (m->bucket == NULL) exit(1);
    for (b = 0; b < M; b++)
        m->bucket[b] = NULL;
}

static Series *tm_find(const TimeMap *m, int key)
{
    Series *s = m->bucket[(unsigned)key % m->M];
    while (s != NULL && s->key != key)
        s = s->next;
    return s;
}

/* t is larger than every earlier time of key */
void tmap_set(TimeMap *m, int key, int val,
              int t)
{
    Series *s = tm_find(m, key);
    if (s == NULL) {            /* a new key */
        unsigned b = (unsigned)key % m->M;
        s = (Series *)malloc(sizeof(Series));
        if (s == NULL) exit(1);
        s->key = key;
        s->n = 0;
        s->cap = 4;
        s->t = (int *)malloc(4 * sizeof(int));
        s->v = (int *)malloc(4 * sizeof(int));
        if (s->t == NULL || s->v == NULL)
            exit(1);
        s->next = m->bucket[b];
        m->bucket[b] = s;
    }
    if (s->n == s->cap) {       /* grow x2 */
        s->cap *= 2;
        s->t = (int *)realloc(s->t,
                   s->cap * sizeof(int));
        s->v = (int *)realloc(s->v,
                   s->cap * sizeof(int));
        if (s->t == NULL || s->v == NULL)
            exit(1);
    }
    s->t[s->n] = t;             /* at the end */
    s->v[s->n] = val;
    s->n++;
}

/* the value with the largest time <= t,
   or -1 when key has none that early */
int tmap_get(const TimeMap *m, int key, int t)
{
    Series *s = tm_find(m, key);
    int lo = 0, hi, mid;
    if (s == NULL)
        return -1;
    hi = s->n;    /* first index with time > t */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (s->t[mid] <= t)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo == 0 ? -1 : s->v[lo - 1];
}

void tmap_free(TimeMap *m)
{
    unsigned b;
    Series *s, *nx;
    for (b = 0; b < m->M; b++)
        for (s = m->bucket[b]; s != NULL; s = nx) {
            nx = s->next;
            free(s->t);
            free(s->v);
            free(s);
        }
    free(m->bucket);
}

int main(void)
{
    TimeMap m;
    tmap_init(&m, 7);
    tmap_set(&m, 7, 100, 1);
    tmap_set(&m, 7, 101, 4);
    tmap_set(&m, 7, 102, 9);
    tmap_set(&m, 3, 500, 12);
    printf("get(7, 4) -> %d\n", tmap_get(&m, 7, 4));
    printf("get(7, 8) -> %d\n", tmap_get(&m, 7, 8));
    printf("get(7, 9) -> %d\n", tmap_get(&m, 7, 9));
    printf("get(7, 0) -> %d\n", tmap_get(&m, 7, 0));
    printf("get(3, 20) -> %d\n", tmap_get(&m, 3, 20));
    printf("get(9, 5) -> %d\n", tmap_get(&m, 9, 5));
    tmap_free(&m);
    return 0;
}
```

</details>

```text id="lc981-out" output-of="time_map.c"
get(7, 4) -> 101
get(7, 8) -> 101
get(7, 9) -> 102
get(7, 0) -> -1
get(3, 20) -> 500
get(9, 5) -> -1
```

<SeeLink src="verify/see/time_map.c" output="lc981-out" label="Step through this in See" />

### Trace on our example {#lc981-trace}

The trace shows the map after every `set`, and every round of the binary search for each `get`. The first `set` sends key 7 to bucket $7 \bmod 7 = 0$ and creates a series with capacity 4. The next two calls find that series and append, so it holds the times 1, 4 and 9. The call `set(3, 500, 12)` sends key 3 to bucket 3.

For `get(7, 8)` the series has 3 times, so `lo` is 0 and `hi` is 3. In round 1, `mid` is 1 and the time there is 4, which is at most 8, so `lo` becomes 2. In round 2, `mid` is 2 and the time there is 9, which is above 8, so `hi` becomes 2. The loop ends with `lo` equal to 2, and the answer is `v[1]`, which is 101. For `get(7, 0)` the first round has `mid` equal to 1 and time 4, which is above 0, so `hi` becomes 1. The second round has `mid` equal to 0 and time 1, which is also above 0, so `hi` becomes 0. Here `lo` stays 0, so the answer is $-1$. The call `get(3, 20)` needs one round, since key 3 has a single version. The call `get(9, 5)` looks in bucket 2, finds no series for key 9 and returns $-1$ at once.

<details><summary>Trace of the run</summary>

```text id="lc981-trace" output-of="time_map_trace.c"
init M=7
  map (M=7):
set(7, 100, 1): 7 % 7 = 0, new series, t[0]=1 v[0]=100
  map (M=7): [0] key 7: (t=1,v=100) n=1 cap=4
set(7, 101, 4): series found, t[1]=4 v[1]=101
  map (M=7): [0] key 7: (t=1,v=100) (t=4,v=101) n=2 cap=4
set(7, 102, 9): series found, t[2]=9 v[2]=102
  map (M=7): [0] key 7: (t=1,v=100) (t=4,v=101) (t=9,v=102) n=3 cap=4
set(3, 500, 12): 3 % 7 = 3, new series, t[0]=12 v[0]=500
  map (M=7): [0] key 7: (t=1,v=100) (t=4,v=101) (t=9,v=102) n=3 cap=4 [3] key 3: (t=12,v=500) n=1 cap=4
get(7, 4): bucket 0, series of key 7 has 3 times, lo=0 hi=3
  round: lo=0 hi=3 mid=1 t[mid]=4 <= 4 -> lo = mid + 1
  round: lo=2 hi=3 mid=2 t[mid]=9 > 4 -> hi = mid
  end: lo=2, answer v[1] = 101 (time 4)
get(7, 4) -> 101
get(7, 8): bucket 0, series of key 7 has 3 times, lo=0 hi=3
  round: lo=0 hi=3 mid=1 t[mid]=4 <= 8 -> lo = mid + 1
  round: lo=2 hi=3 mid=2 t[mid]=9 > 8 -> hi = mid
  end: lo=2, answer v[1] = 101 (time 4)
get(7, 8) -> 101
get(7, 9): bucket 0, series of key 7 has 3 times, lo=0 hi=3
  round: lo=0 hi=3 mid=1 t[mid]=4 <= 9 -> lo = mid + 1
  round: lo=2 hi=3 mid=2 t[mid]=9 <= 9 -> lo = mid + 1
  end: lo=3, answer v[2] = 102 (time 9)
get(7, 9) -> 102
get(7, 0): bucket 0, series of key 7 has 3 times, lo=0 hi=3
  round: lo=0 hi=3 mid=1 t[mid]=4 > 0 -> hi = mid
  round: lo=0 hi=1 mid=0 t[mid]=1 > 0 -> hi = mid
  end: lo=0, no time <= 0 -> -1
get(7, 0) -> -1
get(3, 20): bucket 3, series of key 3 has 1 times, lo=0 hi=1
  round: lo=0 hi=1 mid=0 t[mid]=12 <= 20 -> lo = mid + 1
  end: lo=1, answer v[0] = 500 (time 12)
get(3, 20) -> 500
get(9, 5): bucket 2, no series for key 9 -> -1
```

</details>

### Cost and edge cases {#lc981-cost}

For `set`, the work is one chain walk plus one append. If the table has enough buckets for the number of distinct keys, a chain holds a constant number of series on average, so the walk is $O(1)$ expected. The append is amortised $O(1)$. Each growth of the arrays doubles the capacity and copies as many entries as the series holds at that moment, so for a series with $k$ versions the copies add up to less than $2k$ entries, which is a constant per `set`.

For `get`, the chain walk is again $O(1)$ expected, and the binary search works on the $k$ versions of that one key. Each round keeps at most half of the candidates, so there are at most $\lfloor \log_2 k \rfloor + 1$ rounds. In our example $k = 3$ gives at most 2 rounds, which the trace shows. A key with $k = 10^6$ versions needs at most 20 rounds, where the scan needs a million steps. A `get` therefore costs $O(\log k)$, and a store with $n$ calls to `set` uses $O(n)$ space plus the buckets.

Edge cases:

- A `get` on an empty store, or for a key that was never set, returns $-1$ straight from `tm_find`.
- A `get` earlier than the first version of a key returns $-1$, because `lo` stays 0.
- A `get` exactly at the time of a version returns that version. This is why the test is `t[mid] <= t`.
- A `get` far in the future returns the latest version, since `lo` ends at `n`.
- Several keys can share a bucket. With $M = 7$, the keys 7, 14 and 21 all go to bucket 0, and the chain walk tells them apart by key.
- The value 0 is a real value, and only $-1$ means "nothing found".

> [!NOTE] Interview corner
> **What to say aloud.** "A hash map takes me from the key to that key's history. The times of `set` only increase, so appending keeps each history sorted without extra work. For `get` I binary search the history for the last time that is at most `t`, which is $O(\log k)$. If no time is that small, I return the empty answer."
>
> **Usual follow-ups.** Keys and values may be strings: hash the key and store copies of the values, and the algorithm stays the same. If the times may arrive in any order, a new version has to be inserted at its sorted place, which costs $O(k)$ per `set` with arrays, or $O(\log k)$ with a balanced tree per key. Why binary search and not a scan from the end: a `get` far in the past would walk the whole history. Memory grows with every version, which is the purpose of the store; dropping old versions would be a different feature.
>
> **Classic mistakes.** Returning the first time at least `t` instead of the last time at most `t`; reading `v[lo]` when `lo` equals `n`; using `<` instead of `<=`, which misses a version stored exactly at time `t`; writing a new key into another key's arrays; growing the arrays by one slot at a time, which makes the copying quadratic; and scanning from the front because "the array is sorted".

<Quiz id="q1" />

<Quiz id="q2" />

## Hits in the last 5 minutes {#lc362}

Practise it on LeetCode: 362. Design Hit Counter.

A counter records hits on a web page. It has two operations. `hit(t)` records one hit at second `t`, and several hits may share a second. `count(t)` returns how many hits happened in the last 300 seconds, that is, at the seconds $t - 299, \ldots, t$. The calls arrive with non-decreasing `t`, so a call never has a smaller `t` than an earlier call.

Our example is `hit(1)`, `hit(1)`, `hit(2)`, and then `count(4)`, which is 3. After `hit(300)`, `count(300)` is 4, since 299 seconds have passed since second 1 and that is still inside the window. At second 301 the two hits at second 1 are exactly 300 seconds old and fall out, so `count(301)` is 2. After `hit(301)`, `count(302)` is 2: the hit at second 2 is now 300 seconds old and has fallen out, which leaves the hits at 300 and 301. At second 600 only the hit at 301 is inside the window, so `count(600)` is 1. At second 601 nothing is left and `count(601)` is 0.

### Brute force {#lc362-brute}

The direct method stores the time of every hit in an array. A `count(t)` scans the whole array and counts the hits with $t - \text{time} < 300$. The cost of one `count` is the number of hits so far, and the memory grows with every hit and never shrinks. A busy server with $10^6$ hits in an hour makes every question cost about a million steps, although only the last 300 seconds can matter.

<details><summary>Brute force program</summary>

```c title="hit_count_brute.c"
#include <stdio.h>

#define WINDOW 300
#define BMAXH 8192

/* The brute force remembers the time of
   every hit and scans them all on each
   question: cost O(hits so far). */
typedef struct {
    int t[BMAXH];
    int n;
} BHits;

void bhits_init(BHits *b)
{
    b->n = 0;
}

void bhits_hit(BHits *b, int t)
{
    b->t[b->n++] = t;
}

int bhits_count(const BHits *b, int t)
{
    int i, total = 0;
    for (i = 0; i < b->n; i++)
        if (t - b->t[i] < WINDOW)
            total++;
    return total;
}

int main(void)
{
    static BHits h;
    bhits_init(&h);
    bhits_hit(&h, 1);
    bhits_hit(&h, 1);
    bhits_hit(&h, 2);
    printf("count(4) -> %d\n", bhits_count(&h, 4));
    bhits_hit(&h, 300);
    printf("count(300) -> %d\n", bhits_count(&h, 300));
    printf("count(301) -> %d\n", bhits_count(&h, 301));
    bhits_hit(&h, 301);
    printf("count(302) -> %d\n", bhits_count(&h, 302));
    printf("count(600) -> %d\n", bhits_count(&h, 600));
    printf("count(601) -> %d\n", bhits_count(&h, 601));
    return 0;
}
```

```text output-of="hit_count_brute.c"
count(4) -> 3
count(300) -> 4
count(301) -> 2
count(302) -> 2
count(600) -> 1
count(601) -> 0
```

</details>

### The key observation {#lc362-idea}

Only the last 300 seconds matter, and everything that happened in one second can be summed up in one number, the count of that second. So 300 slots are enough, one per second of the window. Second `t` uses slot `t % 300`, which is the same slot choice that a hash table makes. Each slot remembers which second it holds and how many hits that second received.

Two seconds share a slot only when they differ by a multiple of 300. When a hit for a newer second reaches a slot that holds an older second, the old second is at least 300 seconds older. It lies outside every future window, because times never go backwards, so the slot can be overwritten. `count(t)` adds up the counts of the slots whose second lies within the window. That is 300 slot tests, whatever the number of hits.

### The solution in C {#lc362-code}

`Hits` holds two arrays of 300 entries, `time[]` for the second a slot represents and `count[]` for its hits. The constant `WINDOW` is 300, the number of seconds in 5 minutes. In `hits_hit`, the slot is `i = t % WINDOW`. If `time[i]` differs from `t`, the slot still holds an old second, so we store the new second and reset the count to 0. In every case we add 1 to the count. In `hits_count`, a slot is counted when `t - time[i] < WINDOW`, which is the window $t - 299, \ldots, t$. The function sums the counts of all slots that pass the test. The initial state has every time and count equal to 0. A slot with count 0 adds nothing, so its starting time does not matter. The listing below shows `hits_count`; the full program is in the box after it.

```c id="lc362-core"
/* hits in the last WINDOW seconds:
   times t - WINDOW + 1 .. t */
int hits_count(const Hits *h, int t)
{
    int i, total = 0;
    for (i = 0; i < WINDOW; i++)
        if (t - h->time[i] < WINDOW)
            total += h->count[i];
    return total;
}
```

<details><summary>Full program</summary>

```c title="hit_count.c"
#include <stdio.h>

#define WINDOW 300        /* seconds: 5 minutes */

/* A ring of WINDOW slots. Second t uses slot
   t mod WINDOW; the slot remembers which
   second it holds and how many hits it got.
   Times never go backwards. */
typedef struct {
    int time[WINDOW];
    int count[WINDOW];
} Hits;

void hits_init(Hits *h)
{
    int i;
    for (i = 0; i < WINDOW; i++) {
        h->time[i] = 0;
        h->count[i] = 0;
    }
}

/* one hit at second t */
void hits_hit(Hits *h, int t)
{
    int i = t % WINDOW;
    if (h->time[i] != t) {  /* an old second */
        h->time[i] = t;
        h->count[i] = 0;
    }
    h->count[i]++;
}

/* hits in the last WINDOW seconds:
   times t - WINDOW + 1 .. t */
int hits_count(const Hits *h, int t)
{
    int i, total = 0;
    for (i = 0; i < WINDOW; i++)
        if (t - h->time[i] < WINDOW)
            total += h->count[i];
    return total;
}

int main(void)
{
    static Hits h;
    hits_init(&h);
    hits_hit(&h, 1);
    hits_hit(&h, 1);
    hits_hit(&h, 2);
    printf("count(4) -> %d\n", hits_count(&h, 4));
    hits_hit(&h, 300);
    printf("count(300) -> %d\n", hits_count(&h, 300));
    printf("count(301) -> %d\n", hits_count(&h, 301));
    hits_hit(&h, 301);
    printf("count(302) -> %d\n", hits_count(&h, 302));
    printf("count(600) -> %d\n", hits_count(&h, 600));
    printf("count(601) -> %d\n", hits_count(&h, 601));
    return 0;
}
```

</details>

```text id="lc362-out" output-of="hit_count.c"
count(4) -> 3
count(300) -> 4
count(301) -> 2
count(302) -> 2
count(600) -> 1
count(601) -> 0
```

<SeeLink src="verify/see/hit_count.c" output="lc362-out" label="Step through this in See" />

### Trace on our example {#lc362-trace}

The trace lists each hit with its slot and each `count` with the test on every slot in use. The first `hit(1)` goes to slot 1 and sets its count to 1. The second `hit(1)` finds the same second there and raises the count to 2. The call `hit(2)` takes slot 2. For `count(4)` the tests are $4 - 1 = 3$ and $4 - 2 = 2$, both below 300, so the answer is $2 + 1 = 3$. The call `hit(300)` goes to slot $300 \bmod 300 = 0$.

For `count(301)`, slot 0 gives $301 - 300 = 1$, which is inside the window. Slot 1 gives $301 - 1 = 300$, which is not below 300, so the two hits at second 1 are dropped. Slot 2 gives 299, so it counts. The answer is $1 + 1 = 2$. The key step is `hit(301)`. It lands in slot $301 \bmod 300 = 1$, which still holds second 1. Since 1 differs from 301, the slot is overwritten with second 301 and count 1. Then `count(302)` finds slot 2 at distance $302 - 2 = 300$, drops it, and adds the slots of seconds 300 and 301, giving 2. At second 600 only slot 1, holding second 301, passes the test with $600 - 301 = 299$, so the answer is 1. At second 601 every slot is at distance 300 or more, and the answer is 0.

<details><summary>Trace of the run</summary>

```text id="lc362-trace" output-of="hit_count_trace.c"
hit(1): slot 1 % 300 = 1, fresh slot, count 1
  slots in use: [1] time=1 count=1
hit(1): slot 1 % 300 = 1, same second, count + 1
  slots in use: [1] time=1 count=2
hit(2): slot 2 % 300 = 2, fresh slot, count 1
  slots in use: [1] time=1 count=2 [2] time=2 count=1
count(4): [1] 4 - 1 = 3 < 300 -> count [2] 4 - 2 = 2 < 300 -> count
count(4) -> 3
hit(300): slot 300 % 300 = 0, fresh slot, count 1
  slots in use: [0] time=300 count=1 [1] time=1 count=2 [2] time=2 count=1
count(300): [0] 300 - 300 = 0 < 300 -> count [1] 300 - 1 = 299 < 300 -> count [2] 300 - 2 = 298 < 300 -> count
count(300) -> 4
count(301): [0] 301 - 300 = 1 < 300 -> count [1] 301 - 1 = 300 >= 300 -> drop [2] 301 - 2 = 299 < 300 -> count
count(301) -> 2
hit(301): slot 301 % 300 = 1, holds an older second, reset to this second, count 1
  slots in use: [0] time=300 count=1 [1] time=301 count=1 [2] time=2 count=1
count(302): [0] 302 - 300 = 2 < 300 -> count [1] 302 - 301 = 1 < 300 -> count [2] 302 - 2 = 300 >= 300 -> drop
count(302) -> 2
count(600): [0] 600 - 300 = 300 >= 300 -> drop [1] 600 - 301 = 299 < 300 -> count [2] 600 - 2 = 598 >= 300 -> drop
count(600) -> 1
count(601): [0] 601 - 300 = 301 >= 300 -> drop [1] 601 - 301 = 300 >= 300 -> drop [2] 601 - 2 = 599 >= 300 -> drop
count(601) -> 0
```

</details>

### Cost and edge cases {#lc362-cost}

A `hit` does one remainder, one comparison and at most three writes, so it is $O(1)$. A `count` tests all 300 slots whatever the number of hits, so it takes $O(300)$ steps. Since 300 is a constant of the problem, that is $O(1)$ too; for a window of $W$ seconds the cost would be $O(W)$. The memory is two arrays of 300 integers, which is 600 integers, however many hits arrive. The scan needs memory for every hit.

The overwrite is safe because the slots of seconds $s$ and $s + 300j$ coincide, with $j \ge 1$. The newer second makes the older one at least 300 seconds old, which is outside the window.

Edge cases:

- No hits: every slot has count 0, so the answer is 0.
- The window edge: a hit at second 5 is counted at second 304, where it is 299 seconds old, and gone at second 305, where it is 300 seconds old.
- Many hits in one second are stored as a single count, and no list of them is kept.
- The same slot is reused by seconds 1, 601 and 1201. Each overwrite only discards a second that has already expired.
- Large times: with times near $2 \times 10^9$ the difference `t - time[i]` stays inside `int`, since `time[i]` is at most `t`.

> [!NOTE] Interview corner
> **What to say aloud.** "Times never decrease and only a 300 second window matters, so I use a ring of 300 slots indexed by `t % 300`. Each slot stores the second it holds and its count. On a hit, if the slot holds an older second I reset it, then I add 1. On a count, I add the slots whose second is within 300 of `t`. A hit is $O(1)$, a count is $O(300)$, and the memory is constant."
>
> **Usual follow-ups.** A queue of timestamps is the common alternative: push on each hit and pop from the front while the front is too old. It is exact and amortised $O(1)$, but it stores one entry per hit in the window, so a million hits in one second need a million entries, where the ring stores one count. To make `count` $O(1)$, keep a running total and subtract the slot that expires when a new second starts. A window of $W$ seconds needs $W$ slots. With several machines, each machine counts locally and a central service adds the results. With several threads, use a lock or atomic additions per slot.
>
> **Classic mistakes.** Writing `<=` instead of `<`, which counts a hit that is exactly 300 seconds old; not resetting the count when a slot changes its second, so old hits leak into the new second; indexing by `t % 300` without storing the second, so slot 1 cannot tell second 1 from second 601; counting slots with a nonzero count instead of adding the counts; and storing every hit, so the memory grows forever. The window $(t - 300, t]$ and the window $[t - 299, t]$ are the same, and it helps to say that once, clearly.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## Two ways to use the clock {#summary}

Both problems exploit the order in which calls arrive. In the first, increasing times mean that appending to a per-key array keeps it sorted, so a binary search answers "the latest version not after $t$" in $O(\log k)$. In the second, a window of fixed length means that old seconds can be forgotten, so a ring of 300 slots indexed by `t % 300` gives $O(1)$ hits and a fixed amount of memory. In each case a plain scan over everything stored is correct and slow, and the cost of the better design comes from one structural fact about the data.

As an exercise, change the counter so that the window length is chosen when the counter is created, and run the example with a window of 5 seconds. For the store, think about what changes when the times of `set` may arrive in any order.
