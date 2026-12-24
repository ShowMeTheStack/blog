---
title: "Prefix Sums 3: Counting Subarrays with Sum K and Subarrays with Sum Divisible by K"
slug: "prefix-sums-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two counting problems on prefix sums: how many stretches of an array add up to exactly k, solved with a hash map of earlier prefix sums, and how many have a sum that is a multiple of k, solved with an array of k remainder counters."
tags: [data-structures, algorithms, interview-problems, prefix-sums, c]
series: "Data Structures and Algorithms"
series_order: 76
teaches: [lc560-subarray-sum-equals-k, lc974-subarray-sums-divisible-by-k]
mentions: [prefix-sums, range-sum-query, prefix-sums-2d, subarray-sum-problems]
prerequisites: [prefix-sums-and-subarray-problems, prefix-sums-problems-2]
merged_from: []
---

A prefix sum turns the sum of any stretch of an array into one subtraction: the sum of `a[i..j]` equals the prefix sum up to `j` minus the prefix sum just before `i`. The chapter on [prefix sums and subarray problems](/prefix-sums-and-subarray-problems) used this for range queries, and its sections on [counting subarrays with sum k](/prefix-sums-and-subarray-problems#subarray-sum-k) and on [divisible sums](/prefix-sums-and-subarray-problems#divisible-sums) showed how to count stretches without examining each one. This chapter solves those two counting problems in full: how many stretches add up to exactly `k`, and how many have a sum that is a multiple of `k`.

The first problem remembers earlier prefix sums in a hash map, such as the chained table built in the [hashing](/hashing) chapter. The second needs only the remainder of each prefix sum, so an array of `k` counters does the same job without any hashing.

## Stretches that add up to k {#lc560}

Practise it on LeetCode: 560. Subarray Sum Equals K.

An array `a` holds $n$ integers, which may be negative or zero, and a number `k` is given. Count the stretches `a[i..j]`, contiguous and at least one element long, whose sum is exactly `k`. Two stretches at different positions count separately even when they hold the same values.

Our example is `a = {2, 3, -1, 2, -4, 3, 1}` with $n = 7$ and `k = 4`. The answer is 4. The four stretches are `a[0..2]`, `a[1..3]`, `a[1..6]` and `a[5..6]`; for instance `a[1..3]` is $3 - 1 + 2 = 4$ and `a[5..6]` is $3 + 1 = 4$.

### Brute force {#lc560-brute}

Try every start `i`, extend the end `j` one element at a time and keep a running sum, so each new stretch costs one addition. There are $n(n+1)/2$ stretches, which is 28 for $n = 7$. For an array of a hundred thousand elements this is about five billion additions, which is too slow for a typical time limit. The program below does exactly this and prints the same answer as the main solution.

<details><summary>Brute force program</summary>

```c title="sum_k_count_brute.c"
#include <stdio.h>

/* Every start i, extend the end j, keep a running sum: n * n / 2 steps. */
long sum_k_brute(const int a[], int n, long k)
{
    long count = 0;
    int i, j;
    for (i = 0; i < n; i++) {
        long s = 0;
        for (j = i; j < n; j++) {
            s += a[j];
            if (s == k)
                count++;
        }
    }
    return count;
}

int main(void)
{
    int a[7] = {2, 3, -1, 2, -4, 3, 1};
    printf("subarrays with sum 4: %ld\n", sum_k_brute(a, 7, 4));
    return 0;
}
```

```text output-of="sum_k_count_brute.c"
subarrays with sum 4: 4
```

</details>

### The key observation {#lc560-idea}

Let `P` be the sum of the elements seen so far, the prefix sum, and let the empty prefix have sum 0. A stretch `a[i..j]` has sum `k` exactly when the prefix sum up to `j` minus the prefix sum before `i` equals `k`, which means that the earlier prefix sum equals `P - k`. So when the walk reaches position `j`, the number of stretches ending at `j` with sum `k` is the number of earlier prefixes whose value is `P - k`. A hash map from a prefix value to the number of times it has occurred answers that question in expected constant time.

A sliding window is the natural first idea, since for positive numbers one grows the window on the right and shrinks it on the left while the sum is too large. Negative numbers break this. In our example the window `a[0..1]` has sum 5, which is above 4, but dropping the 2 loses the stretch `a[0..2]`, because the next element, $-1$, brings the sum back to 4. When values can be negative, a longer window can have a smaller sum, so shrinking is no longer safe.

Two details decide whether the count is right.

- Seed the map with the value 0 once, for the empty prefix. Every stretch that starts at index 0 has the empty prefix as its earlier prefix. Without the seed our example gives 3 instead of 4, because `a[0..2]` is lost.
- Look up first and insert afterwards. If the current `P` is inserted before the lookup, then for `k = 0` the lookup finds the current prefix itself and counts an empty stretch. For `a = {1, -1, 1}` and `k = 0` the right answer is 2, from `a[0..1]` and `a[1..2]`, and a version that inserts first reports 5.

### The solution in C {#lc560-code}

The map is a chained hash map keyed by prefix value, with a count per key. `map_add` raises the count of an existing key or creates the key with count 1, and `map_find` returns the entry or a null pointer. The table has `2 * n + 2` buckets for at most `n + 1` entries, so its load factor stays at or below one half.

In the function, `map_add(&m, 0)` seeds the empty prefix. In the loop, `P += a[j]` extends the prefix to include `a[j]`. Then `map_find(&m, P - k)` looks for earlier prefixes that complete a stretch ending at `j`; when the entry exists, `count` grows by its count. Only after that does `map_add(&m, P)` record the current prefix for the later positions. Both `P` and `count` are `long`, because the sum of many large values can leave the range of `int` and the count can reach $n(n+1)/2$. The full program in the box below holds the map code.

```c id="lc560-core"
/* How many subarrays of a[0..n-1] have sum exactly k? */
long sum_k_count(const int a[], int n, long k)
{
    Map m;
    long P = 0, count = 0;
    int j;
    map_init(&m, 2 * (unsigned long)n + 2);
    map_add(&m, 0);     /* the empty prefix */
    for (j = 0; j < n; j++) {
        Entry *e;
        P += a[j];      /* P up to a[j] */
        e = map_find(&m, P - k); /* first */
        if (e != NULL)
            count += e->count;
        map_add(&m, P);     /* then insert */
    }
    map_free(&m);
    return count;
}
```

<details><summary>Full program</summary>

```c title="sum_k_count.c"
#include <stdio.h>
#include <stdlib.h>

/* Chained hash map: prefix sum -> how many times it occurred. */
typedef struct Entry {
    long key;
    long count;
    struct Entry *next;
} Entry;

typedef struct {
    Entry **bucket;
    unsigned long M;
} Map;

static void map_init(Map *m, unsigned long M)
{
    unsigned long s;
    m->M = M;
    m->bucket = (Entry **)malloc(M * sizeof(Entry *));
    if (m->bucket == NULL) exit(1);
    for (s = 0; s < M; s++)
        m->bucket[s] = NULL;
}

static Entry *map_find(const Map *m, long key)
{
    Entry *e;
    for (e = m->bucket[(unsigned long)key % m->M]; e != NULL; e = e->next)
        if (e->key == key)
            return e;
    return NULL;
}

static void map_add(Map *m, long key)
{
    Entry *e = map_find(m, key);
    unsigned long s;
    if (e != NULL) {
        e->count++;
        return;
    }
    e = (Entry *)malloc(sizeof(Entry));
    if (e == NULL) exit(1);
    s = (unsigned long)key % m->M;
    e->key = key;
    e->count = 1;
    e->next = m->bucket[s];
    m->bucket[s] = e;
}

static void map_free(Map *m)
{
    unsigned long s;
    Entry *e, *nx;
    for (s = 0; s < m->M; s++)
        for (e = m->bucket[s]; e != NULL; e = nx) {
            nx = e->next;
            free(e);
        }
    free(m->bucket);
}

/* How many subarrays of a[0..n-1] have sum exactly k? */
long sum_k_count(const int a[], int n, long k)
{
    Map m;
    long P = 0, count = 0;
    int j;
    map_init(&m, 2 * (unsigned long)n + 2);
    map_add(&m, 0);     /* the empty prefix */
    for (j = 0; j < n; j++) {
        Entry *e;
        P += a[j];      /* P up to a[j] */
        e = map_find(&m, P - k); /* first */
        if (e != NULL)
            count += e->count;
        map_add(&m, P);     /* then insert */
    }
    map_free(&m);
    return count;
}

int main(void)
{
    int a[7] = {2, 3, -1, 2, -4, 3, 1};
    printf("subarrays with sum 4: %ld\n", sum_k_count(a, 7, 4));
    return 0;
}
```

</details>

```text id="lc560-out" output-of="sum_k_count.c"
subarrays with sum 4: 4
```

<SeeLink src="verify/see/sum_k_count.c" output="lc560-out" label="Step through this in See" />

### Trace on our example {#lc560-trace}

The trace prints, for each `j`, the prefix `P`, the value `P-k` that must have occurred earlier, how many times it did, and the map afterwards. Here `k` is 4.

- Start: the map holds only the value 0, once.
- `j = 0`: `P = 2`. An earlier prefix of $-2$ is needed and there is none. The map now also holds 2.
- `j = 1`: `P = 5`. The needed value is 1, which is absent. The map gains 5.
- `j = 2`: `P = 4`. The needed value is 0, and the empty prefix has it, so one stretch ends here, `a[0..2]`. The count is 1.
- `j = 3`: `P = 6`. The needed value is 2, recorded after `a[0]`, so `a[1..3]` ends here. The count is 2.
- `j = 4`: `P = 2`. The needed value is $-2$, absent. The value 2 now has count 2 in the map.
- `j = 5`: `P = 5`. The needed value is 1, absent. The value 5 now has count 2.
- `j = 6`: `P = 6`. The needed value is 2, and the map holds it twice, once after `a[0]` and once after `a[4]`. These give `a[1..6]` and `a[5..6]`, so the count becomes 4.

At `j = 4` the prefix value 2 came back, which is why the map stores counts: two different earlier positions share the value 2, and each one is the start of a different stretch.

<details><summary>Trace of the run</summary>

```text id="lc560-trace" output-of="sum_k_count_trace.c"
start P=0 map {0:1} count=0
j=0 a[j]=2 P=2 P-k=-2 found=0 count=0 map {0:1, 2:1}
j=1 a[j]=3 P=5 P-k=1 found=0 count=0 map {0:1, 2:1, 5:1}
j=2 a[j]=-1 P=4 P-k=0 found=1 count=1 map {0:1, 2:1, 5:1, 4:1}
j=3 a[j]=2 P=6 P-k=2 found=1 count=2 map {0:1, 2:1, 5:1, 4:1, 6:1}
j=4 a[j]=-4 P=2 P-k=-2 found=0 count=2 map {0:1, 2:2, 5:1, 4:1, 6:1}
j=5 a[j]=3 P=5 P-k=1 found=0 count=2 map {0:1, 2:2, 5:2, 4:1, 6:1}
j=6 a[j]=1 P=6 P-k=2 found=2 count=4 map {0:1, 2:2, 5:2, 4:1, 6:2}
```

</details>

### Cost and edge cases {#lc560-cost}

The loop runs $n$ times and does one lookup and one insert per round. With the table at most half full, a chain has constant expected length, so each operation costs expected $O(1)$ and the total is expected $O(n)$, against $O(n^2)$ for the brute force. If every prefix value landed in the same bucket, one lookup would walk a chain of up to $n$ entries and the total would grow to $O(n^2)$; a reasonable hash function makes this unlikely. The map holds at most $n + 1$ different values, so the extra space is $O(n)$, while the brute force needs $O(1)$.

Edge cases:

- Empty array: the loop does not run and the answer is 0.
- One element: `{5}` with `k = 5` gives 1, and with `k = 4` gives 0.
- Zeros and `k = 0`: `{0, 0, 0, 0}` with `k = 0` gives 10, since all $4 \cdot 5 / 2$ stretches have sum 0. The count can be far larger than $n$, which is another reason for `long`.
- Repeated prefix values are the reason the map stores counts instead of a yes or no. In `{2, 2, 2, 2}` with `k = 4` the answer is 3.
- Negative `k` needs no change: `{-5, -5}` with `k = -10` gives 1.
- Large values: `P` is a `long`, so sums beyond the range of `int` are safe.

> [!NOTE] Interview corner
> **What to say aloud.** "A stretch sum is a difference of two prefix sums, so I count earlier prefixes equal to `P - k`. Negatives rule out a sliding window. I keep a hash map from prefix value to count, seed it with the empty prefix 0, and at every position I look up `P - k` first and insert `P` afterwards. That is expected $O(n)$ time and $O(n)$ space."
>
> **Usual follow-ups.** The longest stretch with sum `k`: store the first index of each prefix value instead of a count. All numbers positive: a sliding window then works in $O(1)$ extra space. Sum divisible by `k`: that is the next problem. The stretches themselves instead of their number: the map would hold lists of indices, and the output size sets the cost.
>
> **Classic mistakes.** Forgetting the seed for the empty prefix, inserting before the lookup, using `int` for the prefix sum or the count, and applying a sliding window to data with negative numbers.

<Quiz id="q1" />

<Quiz id="q2" />

## Sums that are multiples of k {#lc974}

Practise it on LeetCode: 974. Subarray Sums Divisible by K.

You are given $n$ integers, possibly negative or zero, and a positive number `k`. Count the stretches `a[i..j]`, at least one element long, whose sum is a multiple of `k`, that is, divisible by `k` with nothing left over. Zero counts as a multiple, and so do negative multiples such as $-4$ for `k = 4`. Stretches at different positions count separately.

Our example is `a = {3, -5, 4, 2, -6, 1}` with $n = 6$ and `k = 4`. The answer is 5. The stretches are `a[0..3]` with sum 4, `a[2..2]` with sum 4, `a[2..4]` with sum 0, `a[3..4]` with sum $-4$ and `a[1..5]` with sum $-4$.

### Brute force {#lc974-brute}

The brute force has the same two loops as before and tests `s % k == 0` for the running sum `s` of each stretch. The test is safe for negative sums, because a negative multiple of `k` leaves remainder 0 in C as well, for example `-4 % 4` is 0. There are $n(n+1)/2$ stretches, which is 21 for $n = 6$, so the cost is $O(n^2)$.

<details><summary>Brute force program</summary>

```c title="div_k_count_brute.c"
#include <stdio.h>

/* Every start i, extend the end j, keep a running sum: n * n / 2 steps. */
long div_k_brute(const int a[], int n, int k)
{
    long count = 0;
    int i, j;
    for (i = 0; i < n; i++) {
        long s = 0;
        for (j = i; j < n; j++) {
            s += a[j];
            if (s % k == 0)
                count++;
        }
    }
    return count;
}

int main(void)
{
    int a[6] = {3, -5, 4, 2, -6, 1};
    printf("multiples of 4: %ld\n", div_k_brute(a, 6, 4));
    return 0;
}
```

```text output-of="div_k_count_brute.c"
multiples of 4: 5
```

</details>

### The key observation {#lc974-idea}

The sum of the stretch that follows an earlier prefix is the difference of two prefix sums. A difference of two numbers is a multiple of `k` exactly when both leave the same remainder on division by `k`, because the remainders then cancel. So, as in the first problem, walking from left to right we need the number of earlier prefixes that have the same remainder as the current one.

A remainder modulo `k` is one of only `k` values, from 0 to `k - 1`. This means that an array of `k` counters can replace the hash map. The array is indexed by the remainder, `cnt[r]` holds how many earlier prefixes left remainder `r`, and there is no hashing at all. The two details from the first problem carry over: seed `cnt[0]` with 1 for the empty prefix, whose remainder is 0, and at every position add `cnt[r]` to the answer before incrementing it.

The prefix sums of our example, starting with the empty prefix, are 0, 3, $-2$, 2, 4, $-2$, $-1$. Their remainders modulo 4 are 0, 3, 2, 2, 0, 2, 3, as the next section explains for the negative ones. The prefixes fall into classes: remainder 0 holds 2 prefixes, remainder 1 holds none, remainder 2 holds 3 and remainder 3 holds 2. Any two prefixes of the same class bound one stretch, and a class of $c$ prefixes has $c(c-1)/2$ pairs. The total is $1 + 0 + 3 + 1 = 5$, the same as the answer.

C has one trap here. The remainder `P % k` of a negative `P` is negative or zero, because it takes the sign of `P`: `-2 % 4` is -2 and `-1 % 4` is -1. A negative value cannot index an array, and treating $-2$ and 2 as different classes would also split the class that has to be counted together, since $-2$ and 2 differ by 4. Adding `k` to a negative remainder gives the mathematical remainder: $-2$ becomes 2 and $-1$ becomes 3.

### The solution in C {#lc974-code}

The function allocates `k` counters with `calloc`, which also sets them to zero, and stops with `exit(1)` if the allocation fails. The line `cnt[0] = 1` seeds the empty prefix. Inside the loop, `P += a[j]` extends the prefix, `P % k` is the raw remainder, and the `if (r < 0)` line repairs a negative remainder by adding `k`. Then `count += cnt[r]` adds one stretch for each earlier prefix of the same class, and `cnt[r]++` records the current prefix. Last come the `free` and the return. `P`, `count` and the counters are `long`, since the prefix sum can leave the range of `int` and a class of equal prefixes can hold many pairs.

```c id="lc974-core"
long div_k_count(const int a[], int n,
                 int k)
{
    long *cnt, P = 0, count = 0;
    int j, r;
    cnt = calloc((size_t)k, sizeof *cnt);
    if (cnt == NULL)
        exit(1);
    cnt[0] = 1;  /* the empty prefix */
    for (j = 0; j < n; j++) {
        P += a[j];
        r = (int)(P % k);
        if (r < 0)   /* sign of P in C */
            r += k;
        count += cnt[r];  /* seen before */
        cnt[r]++;
    }
    free(cnt);
    return count;
}
```

<details><summary>Full program</summary>

```c title="div_k_count.c"
#include <stdio.h>
#include <stdlib.h>

/* How many stretches a[i..j] have a sum that is a multiple of k?
   k >= 1. cnt[r] = how many earlier prefixes left remainder r. */
long div_k_count(const int a[], int n,
                 int k)
{
    long *cnt, P = 0, count = 0;
    int j, r;
    cnt = calloc((size_t)k, sizeof *cnt);
    if (cnt == NULL)
        exit(1);
    cnt[0] = 1;  /* the empty prefix */
    for (j = 0; j < n; j++) {
        P += a[j];
        r = (int)(P % k);
        if (r < 0)   /* sign of P in C */
            r += k;
        count += cnt[r];  /* seen before */
        cnt[r]++;
    }
    free(cnt);
    return count;
}

int main(void)
{
    int a[6] = {3, -5, 4, 2, -6, 1};
    printf("multiples of 4: %ld\n", div_k_count(a, 6, 4));
    return 0;
}
```

</details>

```text id="lc974-out" output-of="div_k_count.c"
multiples of 4: 5
```

<SeeLink src="verify/see/div_k_count.c" output="lc974-out" label="Step through this in See" />

### Trace on our example {#lc974-trace}

Each row of the trace shows the element, the prefix `P`, the raw remainder `P%k`, the repaired remainder `r`, how many earlier prefixes were found in that class, the count, and the counters afterwards. At the start the counters are `{1,0,0,0}`.

- `j = 0`: element 3, `P = 3`, remainder 3. Class 3 is empty, so the count stays 0, and `cnt[3]` becomes 1.
- `j = 1`: element $-5$, `P = -2`. The raw remainder is $-2$ and the repaired one is 2. Class 2 is empty, so the count stays 0 and `cnt[2]` becomes 1.
- `j = 2`: element 4, `P = 2`, remainder 2. One earlier prefix is in class 2, the one after `a[1]`, which gives `a[2..2]`. The count is 1 and `cnt[2]` becomes 2.
- `j = 3`: element 2, `P = 4`, remainder 0. The empty prefix is in class 0, which gives `a[0..3]`. The count is 2 and `cnt[0]` becomes 2.
- `j = 4`: element $-6$, `P = -2`, repaired remainder 2. Class 2 holds two prefixes, the ones after `a[1]` and after `a[2]`, so the stretches are `a[2..4]` and `a[3..4]`. The count rises by 2 to 4 and `cnt[2]` becomes 3.
- `j = 5`: element 1, `P = -1`. The raw remainder is $-1$, the repaired one is 3. Class 3 holds the prefix after `a[0]`, which gives `a[1..5]`. The count is 5 and `cnt[3]` becomes 2.

The last line of the trace repeats the check by classes: the pairs per class are 1, 0, 3 and 1, and they add up to the same answer 5.

<details><summary>Trace of the run</summary>

```text id="lc974-trace" output-of="div_k_count_trace.c"
start P=0 count=0 cnt[0..3]={1,0,0,0}
j=0 a[j]=3 P=3 P%k=3 r=3 found=0 count=0 then cnt[3]=1 cnt={1,0,0,1}
j=1 a[j]=-5 P=-2 P%k=-2 r=2 found=0 count=0 then cnt[2]=1 cnt={1,0,1,1}
j=2 a[j]=4 P=2 P%k=2 r=2 found=1 count=1 then cnt[2]=2 cnt={1,0,2,1}
j=3 a[j]=2 P=4 P%k=0 r=0 found=1 count=2 then cnt[0]=2 cnt={2,0,2,1}
j=4 a[j]=-6 P=-2 P%k=-2 r=2 found=2 count=4 then cnt[2]=3 cnt={2,0,3,1}
j=5 a[j]=1 P=-1 P%k=-1 r=3 found=1 count=5 then cnt[3]=2 cnt={2,0,3,2}
answer 5
check by classes: r=0 has 2 prefixes -> 1 pairs r=1 has 0 prefixes -> 0 pairs r=2 has 3 prefixes -> 3 pairs r=3 has 2 prefixes -> 1 pairs
```

</details>

### Cost and edge cases {#lc974-cost}

Allocating and freeing the counters costs $O(k)$. The loop runs $n$ times, and each round does one addition, one remainder, one comparison and one read and one write of an array cell, all $O(1)$. The total time is $O(n + k)$ and the extra space is $O(k)$. There is no hashing, so there is no expected case or bad case: an array index always costs $O(1)$. The first problem pays $O(n)$ space and expected time for its map because the prefix values are unknown in advance, while here the $k$ classes are known in advance. The brute force takes $O(n^2)$ time.

Edge cases:

- Empty array: the answer is 0.
- A single 0, such as `{0}` with `k = 7`: the answer is 1, because 0 is a multiple of every number.
- All zeros, `{0, 0, 0, 0}` with `k = 2`: every stretch counts, so the answer is 10.
- A negative multiple counts: `{-4}` with `k = 4` gives 1.
- `k = 1`: every sum is a multiple of 1, so `{1, 2, 3, 4}` gives all 10 stretches.
- All elements negative, `{-1, -2, -3, -4}` with `k = 3`: every prefix is negative, so the repair of the remainder runs at every step. The answer is 4.
- `k` larger than every sum, `{1, 2, 3}` with `k = 100`: the answer is 0.
- Large `k`: the array needs $k$ counters, so for `k` near a billion the memory is too large, and the hash map of the first problem, keyed by remainder, takes over.

> [!NOTE] Interview corner
> **What to say aloud.** "The sum of a stretch is a difference of two prefix sums, and it is a multiple of `k` exactly when both prefixes have the same remainder modulo `k`. There are only `k` remainders, so I use an array of `k` counters instead of a hash map. I seed `cnt[0]` with 1, then at each position look up the count and increment it. In C a negative prefix gives a negative remainder, so I add `k` before indexing. The time is $O(n + k)$ and the space is $O(k)$."
>
> **Usual follow-ups.** Counting by classes at the end: a class of $c$ prefixes gives $c(c-1)/2$ stretches, which gives the same total. The longest stretch with a sum divisible by `k`: keep the first index of each remainder instead of a count. A very large `k`: use a hash map keyed by remainder. The number of stretches with an odd sum, which is the case `k = 2`.
>
> **Classic mistakes.** Indexing `cnt[P % k]` with a negative `P`, or giving negative remainders a class of their own. Forgetting `cnt[0] = 1`, or incrementing before the lookup. Recomputing each stretch sum from scratch, which costs $O(n^2)$, and storing the prefix sum in an `int`.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## What the two problems share {#remember}

Both problems write a stretch sum as the difference of two prefix sums and count the earlier prefixes that fit. When the needed prefix is one exact value, a hash map from value to count finds it. When only the remainder modulo `k` matters, there are `k` possible classes and an array of counters is enough. In both, the table starts with the empty prefix and is read before it is updated, and in C a negative remainder has to be moved into the range from 0 to `k - 1`.

Two exercises use the same ideas. For the longest stretch with sum `k`, keep the first index at which each prefix value appeared, and explain why the first occurrence gives the longest stretch. For the number of stretches with an odd sum, take `k = 2`, count the prefixes of each remainder, and decide which pairs of classes give an odd difference. Try both on the two examples of this chapter and compare with a brute force.
