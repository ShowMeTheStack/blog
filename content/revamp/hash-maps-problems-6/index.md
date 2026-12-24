---
title: "Hash Maps, Round 2, 6: Longest Run of Consecutive Values and Most Frequent Elements by Buckets"
slug: "hash-maps-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two hash-table problems on an unsorted array: the longest run of consecutive values, found in linear time by starting a walk only at the beginning of a run, and the k most frequent values, found by sorting the counts into buckets."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 240
teaches: [lc128-longest-consecutive-sequence, lc347-top-k-frequent-elements]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, hash-maps-problems-5]
merged_from: []
---

A hash set answers the question "is `x` in the data?" with about one probe, and a hash map keeps a number, usually a count, next to every key. Both were built in [hashing](/hashing#in-practice), and the tables in this chapter use [open addressing with linear probing](/open-addressing#linear-probing): a key goes to the slot given by its hash and moves to the next slot while that one is taken. A third idea comes from [counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort), where a number is used as a position in an array. When the numbers are small whole numbers, an array indexed by the number replaces a comparison sort.

The first problem asks for the longest run of consecutive values in an unsorted array, a question about neighbours that sorting answers in `n log n` time and a hash set answers in linear time. The second asks for the most frequent values, a ranking question that a [heap](/heaps-priority-queues-and-heapsort#top-k) answers in `n log k` time and buckets answer in linear time. A sorted input needs only one scan, and neighbours by position in the array form a sliding window, so neither situation calls for a hash table.

## The longest consecutive run {#lc128}

Practise it on LeetCode: 128. Longest Consecutive Sequence.

An array `a` holds `n` integers in any order, and a value may appear more than once. A **run** is a set of values `x`, `x + 1`, `x + 2` and so on up to some last value, where every one of them occurs somewhere in `a`. Where the values sit in the array does not matter. The task is to return the length of the longest run, which is 0 for an empty array. Values may be negative and may be as large as a billion in absolute value.

Our example is the array with the eleven values `31, 8, 5, 30, 6, 29, 7, 40, 32, 9, 4`. It holds three runs: the values `4` to `9` form a run of length 6, the values `29` to `32` form a run of length 4, and `40` alone is a run of length 1. The answer is 6. The values `31` and `29` sit far apart in the array, yet they belong to the same run.

### Brute force {#lc128-brute}

The direct method takes every element `x` as a possible start and walks upwards: is `x + 1` in the array, then `x + 2`, and so on until some value is missing. Each question is answered by scanning the whole array, which costs `n` comparisons. A walk of length `L` therefore costs about `L * n`, and there are `n` walks. When all values form one run, the walks have lengths from 1 up to `n`, and the total is about half of `n` cubed, roughly 500 million steps when `n` is 1000. A run that is short everywhere costs about `n` squared.

Sorting a copy of the array and scanning it once, skipping equal neighbours, reduces the cost to `n log n`. That is a good first answer in an interview. The follow-up question is usually whether it can be done in linear time.

<details><summary>Brute force program</summary>

```c title="longest_run_brute.c"
#include <stdio.h>

static int contains(const int a[], int n, int x)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] == x)
            return 1;
    return 0;
}

/* From every element walk upwards x + 1, x + 2 ... and scan
   the whole array for each step. */
int longest_run_brute(const int a[], int n)
{
    int i, best = 0;
    for (i = 0; i < n; i++) {
        int x = a[i], len = 1;
        while (contains(a, n, x + 1)) {
            x++;
            len++;
        }
        if (len > best)
            best = len;
    }
    return best;
}

int main(void)
{
    int a[] = {31, 8, 5, 30, 6, 29, 7, 40, 32, 9, 4};
    printf("longest run %d\n", longest_run_brute(a, 11));
    return 0;
}
```

```text output-of="longest_run_brute.c"
longest run 6
```

</details>

### The key observation {#lc128-idea}

The hash set gives a membership test in about one probe, so a walk costs one step per value instead of a scan. That alone is not enough. If a walk starts at every value, a run of `n` consecutive values is walked from its smallest value, then from the next one, and so on, and the walks add up to about half of `n` squared steps. Most of that work repeats earlier work, because each walk visits everything the previous walk visited, apart from one value.

The remedy is to start a walk only at a value whose predecessor is missing. A value `x` with `x - 1` in the set lies inside a run that begins earlier, and the walk from that earlier beginning will reach it. A value with `x - 1` absent is the beginning of a run, and every run has exactly one beginning. Each run is therefore walked once, from its beginning, and the longest of those walks is the answer.

A second detail concerns duplicates. The walk loop must run over the distinct values. If it ran over the array with its repeats and a beginning value occurred many times, the same long run would be walked once for every copy, and the quadratic cost would return. The code below collects each value once, in an array `u`, while it fills the table.

> [!NOTE]
> The start test is what the interviewer is waiting for. A nested loop looks quadratic at first glance, and the argument that makes it linear is that the inner loop runs only for run beginnings and each value is passed over by only one walk.

<Quiz id="q1" />

### The solution in C {#lc128-code}

The table is the one from the earlier hash-map problems. It has a prime number of slots, `M`, two arrays `key` and `used`, and a function `find` that returns the slot holding `x`, or the empty slot where `x` would go. The function `longest_run` expects at most 100 values of at most a billion in absolute value, so that `x - 1` and `x + 1` fit in an `int`. The complete program, with `find` and `main`, is in the Full program box below the code.

The first part clears the table and loads it. For every element `a[i]`, `find` gives its slot. If the slot is still unused the value is new: the code marks the slot, stores the key and appends the value to `u`, so `u` holds each distinct value once and `d` counts them.

```c id="lc128-core"
/* Length of the longest run x, x+1, x+2 ... of values
   that all occur in a (any order, repeats allowed).
   Needs n <= 100 and |a[i]| <= 10^9. */
int longest_run(const int a[], int n)
{
    int u[100], d = 0, i, h, best = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
            u[d++] = a[i];     /* once each */
        }
    }
```

The second part runs over the distinct values. The condition `!used[find(u[i] - 1)]` asks whether the predecessor is absent from the set, which means `u[i]` begins a run. The `while` loop then asks about `x + 1`, `x + 2` and so on, counting `len` until a value is missing. The longest length seen is kept in `best`, which stays 0 for an empty array because the loop body never runs.

```c id="lc128-core2"
    for (i = 0; i < d; i++) {
        if (!used[find(u[i] - 1)]) { /* a start */
            int x = u[i], len = 1;
            while (used[find(x + 1)]) {
                x++;
                len++;
            }
            if (len > best)
                best = len;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="longest_run.c"
#include <stdio.h>

#define M 211  /* table size, prime */
static int key[M], used[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Length of the longest run x, x+1, x+2 ... of values
   that all occur in a (any order, repeats allowed).
   Needs n <= 100 and |a[i]| <= 10^9. */
int longest_run(const int a[], int n)
{
    int u[100], d = 0, i, h, best = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
            u[d++] = a[i];     /* once each */
        }
    }
    for (i = 0; i < d; i++) {
        if (!used[find(u[i] - 1)]) { /* a start */
            int x = u[i], len = 1;
            while (used[find(x + 1)]) {
                x++;
                len++;
            }
            if (len > best)
                best = len;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {31, 8, 5, 30, 6, 29, 7, 40, 32, 9, 4};
    printf("longest run %d\n", longest_run(a, 11));
    return 0;
}
```

</details>

```text id="lc128-out" output-of="longest_run.c"
longest run 6
```

<SeeLink src="verify/see/longest_run.c" output="lc128-out" label="Step through this in See" />

### Trace on our example {#lc128-trace}

The table build comes first. It stores the 11 values and uses 11 `find` calls, one per array element. The loop over the distinct values then looks at them in order of first appearance in the array.

The first five values are `31, 8, 5, 30, 6`. Each has its predecessor in the set, since `30, 7, 4, 29, 5` are all present, so each is skipped after a single `find` call. At step 6 the value is `29`. Its predecessor `28` is absent, so `29` begins a run. The walk asks for `30`, `31` and `32`, which are all present, and then for `33`, which is missing. The run has length 4 and `best` becomes 4. Step 7 skips `7`, because `6` is present.

Step 8 is the value `40`. Its predecessor `39` is absent, so it begins a run, and the walk asks for `41`, which is missing. The length is 1 and `best` stays 4. Steps 9 and 10 skip `32` and `9`. Step 11 reaches `4`, whose predecessor `3` is absent. The walk finds `5` to `9` and stops at the missing `10`, so the length is 6 and `best` becomes 6.

The counts of `find` calls add up as the cost analysis predicts: 11 for the build, 11 for the start tests, and 4 + 1 + 6 = 11 for the three walks, which gives 33 in all.

<details><summary>Trace of the run</summary>

```text id="lc128-trace" output-of="trace_longest_run.c"
table built: 11 values stored, 11 find calls
step  u[i]  u[i]-1 in set?  action
   1    31     yes          not a start, skip
   2     8     yes          not a start, skip
   3     5     yes          not a start, skip
   4    30     yes          not a start, skip
   5     6     yes          not a start, skip
   6    29      no          start of a run: walk 29 30 31 32, length 4, best 4
   7     7     yes          not a start, skip
   8    40      no          start of a run: walk 40, length 1, best 4
   9    32     yes          not a start, skip
  10     9     yes          not a start, skip
  11     4      no          start of a run: walk 4 5 6 7 8 9, length 6, best 6
answer 6, find calls in all: 33
```

</details>

### Cost and edge cases {#lc128-cost}

The table build makes `n` calls to `find`. The start test makes one call for each of the `d` distinct values. A walk makes one call for every value it passes over and one more for the first missing value. A value is passed over only by the walk of its own run, so all successful steps together number at most `d`, and the failing calls number at most one per walk, which is again at most `d`. The total is at most `n + d + d + d`, about `3n` calls when the values are distinct. Each call takes expected constant time, so the running time is $\Theta(n)$ expected, and the table needs $\Theta(n)$ space.

The start test makes the difference. For the worst case of `n` consecutive values with `n` equal to 100, the method with the start test makes 300 `find` calls. Starting a walk from every value makes 5150. The answer is the same in both, and only the running time differs.

Linear time holds in the expected sense. If all values fell into the same slot, every `find` would scan a long chain of occupied slots and the whole method would cost $O(n^2)$, a point to mention to the interviewer. Primary clustering, described in [open addressing](/open-addressing#primary-clustering), is the reason a good hash function and a table that is not too full matter.

The edge cases are mostly handled by the loop structure.

- An empty array gives 0, since the loops never run.
- An array with one element gives 1.
- An array of equal values, such as `7, 7, 7`, gives 1, because repeats do not extend a run.
- The array `1, 2, 3, 4, 5` gives 5, a single run.
- The array `10, 30, 20, 20, 10, 30` has no neighbouring values and gives 1.
- The array `-3, -2, -1, 0, 1, -1, 2` crosses zero, repeats `-1` and gives 6.
- Values close to plus and minus a billion are fine, because `x - 1` and `x + 1` stay inside a 32-bit `int`. If the data could contain the largest `int`, then `x + 1` would overflow, and the code would need a wider type or a check.

Negative values hash correctly because the code converts `x` to `unsigned` before taking the remainder.

> [!NOTE] Interview corner
> **Say aloud.** "Sorting gives `n log n`. For linear time I put all values into a hash set and start counting only at a value whose predecessor is missing. Every value is passed over by at most one walk, so the work is linear."
>
> **Usual follow-ups.** Why is it not quadratic when a loop sits inside a loop? Because the inner loop runs only for run beginnings and the total length of the walks is at most the number of distinct values. What if the array is already sorted? One scan is enough. How can the run itself be returned instead of its length? Remember the start of the best walk. Could union-find do it? Yes, by joining `x` with `x - 1` and `x + 1` when they are present and tracking the size of each group, which is nearly linear.
>
> **Classic mistakes.** Sorting and calling it linear. Walking from every value, which is quadratic on a run of `n` consecutive values. Counting duplicates twice, so that `7, 7, 7` gives 3. Looking up `x - 1` with a scan of the array instead of the table. Forgetting the empty array.

<Quiz id="q2" />

## The k most frequent values {#lc347}

Practise it on LeetCode: 347. Top K Frequent Elements.

An array `a` holds `n` integers, and `k` is a number. The task is to return the `k` values that occur most often, the most frequent first. If two values occur equally often, either may come first. If `a` has fewer than `k` distinct values, all distinct values are returned and the function reports how many it stored.

Our example is the array with the ten values `4, 1, 1, 7, 4, 4, 9, 1, 7, 4`, with `k` equal to 2. The value `4` occurs 4 times, `1` occurs 3 times, `7` occurs twice and `9` occurs once. The two most frequent values are `4` and `1`, so the answer is `4, 1`.

### Brute force {#lc347-brute}

The first version counts every distinct value by scanning the whole array for it, which takes about `n` squared steps. It then selects the value with the largest count, `k` times in a row, which takes `d * k` steps for `d` distinct values.

Two better methods use a hash map for the counting, which costs `n`. Sorting the `d` distinct values by their counts then takes `d log d`. A min-heap that never holds more than `k` entries takes `d log k`, as in the [heap chapter](/heaps-priority-queues-and-heapsort#top-k). Both are good answers, and the heap wins when `k` is small. The code below goes one step further.

<details><summary>Brute force program</summary>

```c title="top_k_brute.c"
#include <stdio.h>

/* Count every distinct value by scanning, then pick the
   largest count k times (selection). */
int top_k_brute(const int a[], int n, int k,
                int out[])
{
    int val[100], num[100], taken[100];
    int d = 0, i, j, got = 0;
    for (i = 0; i < n; i++) {
        int seen = 0, count = 0;
        for (j = 0; j < i; j++)
            if (a[j] == a[i])
                seen = 1;
        if (seen)
            continue;
        for (j = 0; j < n; j++)
            if (a[j] == a[i])
                count++;
        val[d] = a[i];
        num[d] = count;
        taken[d++] = 0;
    }
    while (got < k && got < d) {
        int best = -1;
        for (i = 0; i < d; i++)
            if (!taken[i] && (best < 0 ||
                num[i] > num[best]))
                best = i;
        taken[best] = 1;
        out[got++] = val[best];
    }
    return got;
}

int main(void)
{
    int a[] = {4, 1, 1, 7, 4, 4, 9, 1, 7, 4};
    int out[10], i, got;
    got = top_k_brute(a, 10, 2, out);
    for (i = 0; i < got; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", got);
    return 0;
}
```

```text output-of="top_k_brute.c"
4 1 
2 values
```

</details>

### The key observation {#lc347-idea}

After counting, every count is a whole number between 1 and `n`. A comparison sort is therefore not needed to rank them. The program makes `n + 1` buckets, where bucket `c` holds the values that occur exactly `c` times, and then reads the buckets from `n` down to 1 until it has `k` values. This is the counting-sort idea applied to the counts instead of the values.

The buckets are linked lists built from two arrays and no `malloc`. The array `head[c]` holds the first slot of bucket `c`, or -1 if the bucket is empty, and `next[h]` holds the slot that follows slot `h` in its bucket.

The reading order is correct for a simple reason. Every value lies in exactly one bucket, the bucket of its count. Reading from the highest bucket downwards produces values in non-increasing order of count, and stopping after `k` values means that every value taken has a count at least as large as every value left behind.

### The solution in C {#lc347-code}

The table has one more array than before, `cnt`, which holds the count next to each key. The precondition is again at most 100 values, so `head` needs 101 cells. The complete program is in the Full program box. The function runs in four loops, and the first block shows the counting pass.

The first loop clears the table. The second loop counts: `find` gives the slot of `a[i]`, which is either its existing slot or the empty slot where it goes, so marking it as used, storing the key and incrementing `cnt[h]` handles both cases.

```c id="lc347-core"
/* Stores in out the k most frequent values of a, most
   frequent first (ties in any order). Returns how many
   it stored: k, or fewer if a has fewer distinct
   values. Needs n <= 100. */
int top_k(const int a[], int n, int k,
          int out[])
{
    int head[MAXN + 1], next[M];
    int i, h, c, got = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        used[h] = 1;
        key[h] = a[i];
        cnt[h]++;
    }
```

The next three loops build and read the buckets. The first sets every `head[c]` to -1. The second walks over the table and pushes each used slot onto the front of the list of its count, which takes two assignments. The last one reads the buckets from `c = n` downwards and appends each key to `out`, and both of its loops stop as soon as `got` reaches `k`, so `k` equal to 0 returns nothing. The function returns `got`, which is `k` unless there were fewer distinct values.

```c id="lc347-core2"
    for (c = 0; c <= n; c++)
        head[c] = -1;
    for (h = 0; h < M; h++)
        if (used[h]) {     /* bucket = count */
            next[h] = head[cnt[h]];
            head[cnt[h]] = h;
        }
    for (c = n; c >= 1 && got < k; c--)
        for (h = head[c]; h != -1 && got < k;
             h = next[h])
            out[got++] = key[h];
    return got;
}
```

<details><summary>Full program</summary>

```c title="top_k.c"
#include <stdio.h>

#define M 211  /* table size, prime */
#define MAXN 100
static int key[M], cnt[M], used[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Stores in out the k most frequent values of a, most
   frequent first (ties in any order). Returns how many
   it stored: k, or fewer if a has fewer distinct
   values. Needs n <= 100. */
int top_k(const int a[], int n, int k,
          int out[])
{
    int head[MAXN + 1], next[M];
    int i, h, c, got = 0;
    for (h = 0; h < M; h++)
        used[h] = cnt[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        used[h] = 1;
        key[h] = a[i];
        cnt[h]++;
    }
    for (c = 0; c <= n; c++)
        head[c] = -1;
    for (h = 0; h < M; h++)
        if (used[h]) {     /* bucket = count */
            next[h] = head[cnt[h]];
            head[cnt[h]] = h;
        }
    for (c = n; c >= 1 && got < k; c--)
        for (h = head[c]; h != -1 && got < k;
             h = next[h])
            out[got++] = key[h];
    return got;
}

int main(void)
{
    int a[] = {4, 1, 1, 7, 4, 4, 9, 1, 7, 4};
    int out[10], i, got;
    got = top_k(a, 10, 2, out);
    for (i = 0; i < got; i++)
        printf("%d ", out[i]);
    printf("\n%d values\n", got);
    return 0;
}
```

</details>

```text id="lc347-out" output-of="top_k.c"
4 1 
2 values
```

<SeeLink src="verify/see/top_k.c" output="lc347-out" label="Step through this in See" />

### Trace on our example {#lc347-trace}

The counting pass has ten steps, one for each array element. Because all values are below the table size 211, each value is its own slot. The value `4` gets count 1 at step 1, 2 at step 5, 3 at step 6 and 4 at step 10. The value `1` reaches 3 at step 8. The value `7` reaches 2 at step 9, and `9` stays at 1.

The bucket pass puts the value `1` (count 3) into bucket 3, `4` (count 4) into bucket 4, `7` (count 2) into bucket 2 and `9` (count 1) into bucket 1. Each of these buckets holds a single value.

The collecting pass starts at bucket 10, because `n` is 10, and goes down. Buckets 10 down to 5 are empty. Bucket 4 gives the value `4`, and bucket 3 gives the value `1`. Then `got` equals `k`, which is 2, so both loops stop and the answer is `4, 1`.

<Quiz id="q3" />

<details><summary>Trace of the run</summary>

```text id="lc347-trace" output-of="trace_top_k.c"
count every value
step  i a[i] slot count
   1  0    4    4     1
   2  1    1    1     1
   3  2    1    1     2
   4  3    7    7     1
   5  4    4    4     2
   6  5    4    4     3
   7  6    9    9     1
   8  7    1    1     3
   9  8    7    7     2
  10  9    4    4     4
buckets: put every value into the bucket of its count
slot 1: value 1 has count 3 -> bucket 3
slot 4: value 4 has count 4 -> bucket 4
slot 7: value 7 has count 2 -> bucket 2
slot 9: value 9 has count 1 -> bucket 1
collect, k = 2, from bucket 10 down
bucket 10: empty
bucket 9: empty
bucket 8: empty
bucket 7: empty
bucket 6: empty
bucket 5: empty
bucket 4: take 4
bucket 3: take 1
answer: 4 1
```

</details>

### Cost and edge cases {#lc347-cost}

Counting makes `n` calls to `find`, each of expected constant time. Clearing and scanning the table costs the table size, a constant here, and in general a number proportional to `n`. Setting the heads takes `n + 1` steps, and filling the buckets takes one step per distinct value. Collecting visits at most `n` buckets and at most `d` values. The total is $\Theta(n)$ expected time and $\Theta(n)$ space. Most buckets are empty, and scanning them is still only `n` steps in all. The method relies on the counts being bounded by `n`, which always holds.

The edge cases follow from the same loops.

- With `k` equal to 0 the answer is empty.
- With `k` larger than the number of distinct values, for example 9 on our example, the function returns the four distinct values `4, 1, 7, 9` and reports 4.
- With `k` equal to 4 on our example, the answer is the same four values, with counts 4, 3, 2 and 1.
- An array of equal values, such as `5, 5, 5, 5` with `k` equal to 3, has one distinct value, so the answer is `5` and the function reports 1. This is also the reason for `n + 1` bucket cells: the count 4 needs index 4.
- Ties are not ordered. On the array `2, 9, 4, 7` with `k` equal to 2 all counts are 1, and the code answers `9, 7`, while the brute force answers `2, 9`. Both answers are correct.
- Negative values work, since the hash converts to `unsigned`. On `-3, -3, 8, 8, 8, -3, 0` with `k` equal to 2 the answer is `-3, 8`, which both occur 3 times.
- An empty array gives an empty answer.

> [!NOTE] Interview corner
> **Say aloud.** "I count with a hash map in `n` steps. Then I need the `k` largest counts. Sorting the distinct values costs `d log d`, and a min-heap of size `k` costs `d log k`. Counts are whole numbers up to `n`, so a bucket per count gives a linear method."
>
> **Usual follow-ups.** Do it with a min-heap of size `k` over pairs of count and value: push each pair and pop the smallest whenever the heap grows beyond `k`. What if the data does not fit in memory? Exact counts need all keys, and approximate methods such as Misra-Gries keep only a few counters. What about ties? Ask whether an order is required, and break ties by value if the output must be unique. What if `k` exceeds the number of distinct values? Return them all.
>
> **Classic mistakes.** Sorting the original array of `n` values instead of the `d` counts. Using a heap of size `n` where size `k` suffices. Returning the counts instead of the values. Allocating `n` bucket cells, so that a count equal to `n` falls outside the array. Reading the buckets from low to high, which returns the least frequent values. Forgetting to stop after `k` values.

<Quiz id="q4" />

## What the two problems share {#shared-idea}

Both problems turn a hard-looking question into a few cheap operations on a table. The run problem needs neighbour lookups, and the table answers each of them in one probe, provided the walk starts only at the beginning of a run. The frequency problem needs a ranking, and since counts are whole numbers no larger than `n`, buckets indexed by count give the ranking without any comparison. In each problem the brute force ignores the structure of the data, and the improvement is the point where the program uses it.

<Quiz id="q5" />
