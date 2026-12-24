---
title: "Backtracking 2: Subsets with Duplicates and Choosing K from N"
slug: "backtracking-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two backtracking problems on one shared search: every different selection from a list whose values repeat, by sorting and skipping an equal value at the same place, and every set of k numbers out of 1 to n, with a loop bound that avoids dead ends."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 153
teaches: [lc90-subsets-ii, lc77-combinations]
mentions: [subsets-permutations-generation, combinations, n-queens]
prerequisites: [backtracking, backtracking-problems-1]
merged_from: []
---

[Backtracking](/backtracking#choose-explore-unchoose) builds an answer one choice at a time in a single shared array, records it when it is complete and then takes the last choice back. The [previous chapter](/backtracking-problems-1) used that idea to list every selection of a list, giving each call a start index so that values are chosen in increasing position. Both problems here change that search a little. In the first, some values of the list repeat and every different selection must appear once. In the second, only the selections of exactly k numbers out of 1 to n are wanted, and the search must avoid branches that cannot reach k numbers.

## Every different selection from a list with repeats {#lc90}

Practise it on LeetCode: 90. Subsets II.

You get a list `a` of `n` numbers in which a value may occur more than once. List every different selection of its values, from the empty selection to the selection of all of them. Two selections that contain the same values are one selection, whichever copies they were taken from. Each selection is written in increasing order, and the selections are listed in dictionary order, which means that a selection comes before every longer selection that starts with it.

Our example is `a` = `2, 1, 2, 5`, written out of order on purpose, with the value 2 twice. There are 12 different selections: the empty one, `[1]`, `[1 2]`, `[1 2 2]`, `[1 2 2 5]`, `[1 2 5]`, `[1 5]`, `[2]`, `[2 2]`, `[2 2 5]`, `[2 5]` and `[5]`. If the two 2s were different values there would be 16 selections. The selection `[2]` can be made from the first 2 or from the second, and the answer must contain it once.

### Brute force {#lc90-brute}

Sort the list first, so that a selection written in index order is also written in increasing order. Then let every bit mask of `n` bits stand for one selection: bit `i` is set when `a[i]` is taken. A list of 4 values has 16 masks. Build the selection of each mask and compare it with every selection kept so far. If one is equal, throw the new one away. On our example 16 masks give 12 different selections, so 4 repeats are thrown away. Those are `[2]`, `[1 2]`, `[2 5]` and `[1 2 5]`, each of which can be built from either copy of the 2.

The cost has two parts. Building the selections takes $2^n$ masks and up to `n` steps for each. The comparisons are worse, because each new selection is compared with every kept one, up to $2^n$ of them with up to `n` numbers each, which is $O(n \cdot 4^n)$. For `n` = 10 values that are all different, that is 1024 masks and about half a million comparisons. For `n` = 20 there are 1048576 masks and about $5 \times 10^{11}$ comparisons. Even a variant that sorts all the selections and drops equal neighbours still builds every one of the $2^n$ selections first. The program is useful as a reference to test against.

<details><summary>Brute force program</summary>

```c title="subsets_dups_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 12

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static int same(const int x[], int nx,
                const int y[], int ny)
{
    int j;
    if (nx != ny)
        return 0;
    for (j = 0; j < nx; j++)
        if (x[j] != y[j])
            return 0;
    return 1;
}

/* Sorts a, then builds all 2^n selections from bit masks
   (bit i set means a[i] is taken) and keeps a selection
   only when no earlier kept selection is the same one. */
int subsets_dups_brute(int a[], int n,
                       int out[][MAXN], int outlen[])
{
    int cur[MAXN], cnt = 0, mask, i, j, r, len;
    qsort(a, n, sizeof a[0], cmp_int);
    for (mask = 0; mask < (1 << n); mask++) {
        len = 0;
        for (i = 0; i < n; i++)
            if ((mask >> i) & 1)
                cur[len++] = a[i];
        for (r = 0; r < cnt; r++)
            if (same(cur, len, out[r], outlen[r]))
                break;
        if (r < cnt)
            continue;
        for (j = 0; j < len; j++)
            out[cnt][j] = cur[j];
        outlen[cnt++] = len;
    }
    return cnt;
}

int main(void)
{
    int a[] = {2, 1, 2, 5};
    static int out[1 << 4][MAXN], outlen[1 << 4];
    int cnt = subsets_dups_brute(a, 4, out, outlen);
    printf("%d masks, %d repeats thrown away, %d different selections\n",
           1 << 4, (1 << 4) - cnt, cnt);
    return 0;
}
```

```text output-of="subsets_dups_brute.c"
16 masks, 4 repeats thrown away, 12 different selections
```

</details>

### The key observation {#lc90-idea}

Sort first, so that equal values are neighbours. Then build the selections exactly as the plain all-subsets search does: every call records the selection held in the shared array `cur`, and then extends it with each value from index `start` onward, calling itself with `i + 1` as the next start. The only new element is one test in the loop. At one place of the selection, an equal value is tried only once.

The test reads `i > start && a[i] == a[i - 1]`. When `a[i]` equals `a[i - 1]` and `i` is larger than `start`, the index `i - 1` was also allowed at this place, so its value was tried here just before, and everything that can follow it has been built. Using `a[i]` now would rebuild selections that exist already, so the loop skips it.

The condition `i > start` is needed because `i == start` means that `a[i - 1]` is the value chosen at the previous place, which is a different place. The second copy of a value may follow the first copy in the next place, and that is how `[2 2]` is made. The skip applies only to a later copy that competes for the same place as an earlier copy.

Every call records exactly one selection, so no call is wasted, and sorting together with the start index delivers dictionary order without further work. A counting rule follows. A value that occurs `c` times can be taken 0, 1, ..., `c` times, which is `c + 1` choices, and the number of different selections is the product of those numbers over the different values. Our list has one 1, two 2s and one 5, so the product is $2 \times 3 \times 2 = 12$.

<Quiz id="q1" />

### The solution in C {#lc90-code}

The function that a caller uses sorts the array and then starts the search with `start` 0 and no value chosen yet. The recursion sits in the helper `grow`, which is part of the full program below.

Read `grow` in four steps. The first lines copy the `len` values of `cur` into the next free row of `out`, store the length and add 1 to the count, because every call is an answer. The loop then runs `i` from `start` to the end of the list. The two-line skip test comes next. For an index that passes it, `cur[len] = a[i]` writes the chosen value into the next place and `grow(a, n, i + 1, len + 1, ...)` explores everything that can follow. There is no line that removes the value afterwards, since the next pass of the loop overwrites `cur[len]`, and the values beyond `len` are never read.

`subsets_dups` calls `qsort` first. That call reorders the caller's array, which is acceptable here and should be mentioned in an interview. The output has 12 selections for our example, printed below one per line.

```c id="lc90-core"
/* Sorts a[0..n-1] (values may repeat), then stores every
   different selection exactly once: row r of out holds
   outlen[r] values in increasing order, and the rows are
   in dictionary order. Returns how many selections. */
int subsets_dups(int a[], int n, int out[][MAXN],
                 int outlen[])
{
    int cur[MAXN], cnt = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    grow(a, n, 0, 0, cur, out, outlen, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="subsets_dups.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 12

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Records the selection in cur (len values so far), then
   extends it with every value from index start on. An
   equal value is tried only once at the same place. */
static void grow(const int a[], int n, int start,
                 int len, int cur[], int out[][MAXN],
                 int outlen[], int *cnt)
{
    int i, j;
    for (j = 0; j < len; j++)
        out[*cnt][j] = cur[j];
    outlen[*cnt] = len;
    (*cnt)++;
    for (i = start; i < n; i++) {
        if (i > start && a[i] == a[i - 1])
            continue;
        cur[len] = a[i];
        grow(a, n, i + 1, len + 1, cur, out,
             outlen, cnt);
    }
}

/* Sorts a[0..n-1] (values may repeat), then stores every
   different selection exactly once: row r of out holds
   outlen[r] values in increasing order, and the rows are
   in dictionary order. Returns how many selections. */
int subsets_dups(int a[], int n, int out[][MAXN],
                 int outlen[])
{
    int cur[MAXN], cnt = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    grow(a, n, 0, 0, cur, out, outlen, &cnt);
    return cnt;
}

int main(void)
{
    int a[] = {2, 1, 2, 5};
    static int out[1 << 4][MAXN], outlen[1 << 4];
    int cnt = subsets_dups(a, 4, out, outlen), r, j;
    for (r = 0; r < cnt; r++) {
        printf("[");
        for (j = 0; j < outlen[r]; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("]\n");
    }
    printf("%d selections\n", cnt);
    return 0;
}
```

</details>

```text id="lc90-out" output-of="subsets_dups.c"
[]
[1]
[1 2]
[1 2 2]
[1 2 2 5]
[1 2 5]
[1 5]
[2]
[2 2]
[2 2 5]
[2 5]
[5]
12 selections
```

<SeeLink src="verify/see/subsets_dups.c" output="lc90-out" label="Step through this in See" />

### Trace on our example {#lc90-trace}

The trace lists the 12 calls of the run on `a` sorted as `1, 2, 2, 5`. Call 1 saves the empty selection as selection number 1 and starts with `i` = 0, so 1 goes into `cur[0]` and call 2 begins with `start` 1. Call 2 saves `[1]` and takes 2 from index 1. Call 3 saves `[1 2]` and takes the second 2 from index 2, which is allowed because `i` equals `start` there. Call 4 saves `[1 2 2]`, takes 5 and call 5 saves `[1 2 2 5]` as selection number 5. Calls 5 and 4 then run out of values and return into call 3.

Call 3 resumes with `i` = 3 and puts 5 into `cur[2]`, overwriting the second 2, so call 6 saves `[1 2 5]`. Back in call 2, the loop reaches `i` = 2. The value `a[2]` equals `a[1]` and `i` is larger than `start`, which is 1, so the trace prints a skip. The reason is visible in what has been saved already: every selection that starts with 1 and then a 2 came from `i` = 1. Call 2 then takes 5 from index 3, and call 7 saves `[1 5]` as selection number 7.

Call 1 continues with `i` = 1 and writes 2 into `cur[0]`. Call 8 saves `[2]`, call 9 saves `[2 2]` and call 10 saves `[2 2 5]`. After the return into call 8, the value 5 gives call 11, which saves `[2 5]`. Back in call 1, `i` = 2 holds the second 2, which equals `a[1]` while `i` exceeds `start`, which is 0. This is the second skip, and it removes all the selections that begin with the second 2. Index 3 gives call 12 and selection number 12, which is `[5]`. The run ends with 12 selections and 12 calls. The 2 skips cut the 4 repeats that the brute force had to detect.

<details><summary>Trace of the run</summary>

```text id="lc90-trace" output-of="subsets_dups_trace.c"
sorted a: [1 2 2 5]
call 1: start=0 len=0 cur=[] -> saved as selection number 1
  call 1: i=0 a[i]=1, cur[0]=1, recurse with start 1
call 2: start=1 len=1 cur=[1] -> saved as selection number 2
  call 2: i=1 a[i]=2, cur[1]=2, recurse with start 2
call 3: start=2 len=2 cur=[1 2] -> saved as selection number 3
  call 3: i=2 a[i]=2, cur[2]=2, recurse with start 3
call 4: start=3 len=3 cur=[1 2 2] -> saved as selection number 4
  call 4: i=3 a[i]=5, cur[3]=5, recurse with start 4
call 5: start=4 len=4 cur=[1 2 2 5] -> saved as selection number 5
  call 5: loop ends (i=4 = n), return
  call 4: back from i=3 (cur[3] is overwritten next)
  call 4: loop ends (i=4 = n), return
  call 3: back from i=2 (cur[2] is overwritten next)
  call 3: i=3 a[i]=5, cur[2]=5, recurse with start 4
call 6: start=4 len=3 cur=[1 2 5] -> saved as selection number 6
  call 6: loop ends (i=4 = n), return
  call 3: back from i=3 (cur[2] is overwritten next)
  call 3: loop ends (i=4 = n), return
  call 2: back from i=1 (cur[1] is overwritten next)
  call 2: i=2 a[i]=2 equals a[1], already tried at place 1, skip
  call 2: i=3 a[i]=5, cur[1]=5, recurse with start 4
call 7: start=4 len=2 cur=[1 5] -> saved as selection number 7
  call 7: loop ends (i=4 = n), return
  call 2: back from i=3 (cur[1] is overwritten next)
  call 2: loop ends (i=4 = n), return
  call 1: back from i=0 (cur[0] is overwritten next)
  call 1: i=1 a[i]=2, cur[0]=2, recurse with start 2
call 8: start=2 len=1 cur=[2] -> saved as selection number 8
  call 8: i=2 a[i]=2, cur[1]=2, recurse with start 3
call 9: start=3 len=2 cur=[2 2] -> saved as selection number 9
  call 9: i=3 a[i]=5, cur[2]=5, recurse with start 4
call 10: start=4 len=3 cur=[2 2 5] -> saved as selection number 10
  call 10: loop ends (i=4 = n), return
  call 9: back from i=3 (cur[2] is overwritten next)
  call 9: loop ends (i=4 = n), return
  call 8: back from i=2 (cur[1] is overwritten next)
  call 8: i=3 a[i]=5, cur[1]=5, recurse with start 4
call 11: start=4 len=2 cur=[2 5] -> saved as selection number 11
  call 11: loop ends (i=4 = n), return
  call 8: back from i=3 (cur[1] is overwritten next)
  call 8: loop ends (i=4 = n), return
  call 1: back from i=1 (cur[0] is overwritten next)
  call 1: i=2 a[i]=2 equals a[1], already tried at place 0, skip
  call 1: i=3 a[i]=5, cur[0]=5, recurse with start 4
call 12: start=4 len=1 cur=[5] -> saved as selection number 12
  call 12: loop ends (i=4 = n), return
  call 1: back from i=3 (cur[0] is overwritten next)
  call 1: loop ends (i=4 = n), return
12 selections, 12 calls
```

</details>

### Cost and edge cases {#lc90-cost}

Every call records one selection and the loop never leads into a dead end, so the number of calls equals the number of different selections. Our run makes 12 calls for 12 selections, and the brute force examined 16 masks. In general the count is the product of (copies + 1) over the different values, and it reaches $2^n$ when all the values differ. A list of 5 different values, each occurring twice (so `n` = 10), has $3^5 = 243$ selections, while the brute force looks at 1024 masks.

Each call copies at most `n` values and its loop runs at most `n` times, so the time is $O(n \cdot m)$ where `m` is the number of selections, and at most $O(n \cdot 2^n)$. The sort adds $O(n \log n)$, which is small by comparison. The extra space is $O(n)$ for `cur` and for the recursion, which is at most `n` + 1 frames deep, apart from the output itself. The brute force needs up to $O(n \cdot 4^n)$ time.

Edge cases follow from the same rules. The empty list has one selection, the empty one, since the answer always contains `[]`. A list with one value has 2 selections. The list `[3 3]` has 3 selections, `[]`, `[3]` and `[3 3]`, and `[5 5 5]` has 4 instead of 8, because the number of copies decides the count. Negative values sort first and need no special treatment: `[-2 0 -2]` gives 6, which is $3 \times 2$. Large values such as 1000000 are only compared and never added, so overflow cannot occur. The programs fix `MAXN` at 12, so `n` is at most 12 here, and the output array needs up to $2^n$ rows.

> [!NOTE] Interview corner
> **What to say aloud.** I sort first so that equal values are neighbours. The search is the plain subset search with a start index, and the one addition is a skip: at one place I try an equal value only once, which is `i > start` together with `a[i] == a[i - 1]`. Every call is an answer, so the time is proportional to the output size times `n`.
>
> **Follow-ups.** To count the selections only, multiply the number of copies plus 1 over the different values, which gives 12 for our example. For selections of exactly k values, record only when `len` equals k and stop the loop early when too few values remain, as in the next problem. Without sorting, count the copies of each value and choose 0 to `c` of them per value, or filter the repeats with a hash set.
>
> **Classic mistakes.** Writing `i > 0` instead of `i > start` skips the second copy at every place, so `[2 2]` is never built. Forgetting to sort leaves equal values apart, so the repeats stay. Dropping the skip and removing repeats at the end gives correct answers but returns to $2^n$ work.

<Quiz id="q2" />

## Every set of k numbers out of 1 to n {#lc77}

Practise it on LeetCode: 77. Combinations.

Given `n` and `k`, list every way to pick k different numbers from 1, 2, ..., n. A set is written in increasing order and the sets are listed in dictionary order. Two sets with the same numbers are one set, so `1 3` and `3 1` are the same set.

Our example is `n` = 5 and `k` = 3. The answer has 10 sets, from `1 2 3` at the start to `3 4 5` at the end. The count is the number of ways to choose 3 of 5 numbers, $\binom{5}{3} = 10$.

### Brute force {#lc77-brute}

Every subset of 1 to `n` is a bit mask of `n` bits, with bit `n - v` set when the number `v` is inside, and counting the mask down from $2^n - 1$ lists the subsets in dictionary order. The brute force counts the 1 bits of every mask and keeps the masks with exactly `k` of them. It costs $2^n$ masks times `n` steps per mask, $O(n \cdot 2^n)$, and most of that work is wasted when `k` is small. For `n` = 20 there are 1048576 masks, and for `k` = 2 only $\binom{20}{2} = 190$ of them are answers. The mask also has to fit in a `long`, which restricts `n` further.

<details><summary>Brute force program</summary>

```c title="combinations_brute.c"
#include <stdio.h>

#define MAXK 16

/* Looks at all 2^n subsets of 1..n (a bit mask: bit n-v is 1
   when number v is inside) and keeps those with exactly k members.
   Counting the mask down from 2^n-1 gives dictionary order. */
int combinations_brute(int n, int k,
                       int out[][MAXK])
{
    long mask;
    int cnt = 0, v, size, j;
    for (mask = (1L << n) - 1; mask >= 0; mask--) {
        size = 0;
        for (v = 1; v <= n; v++)
            size += (int)((mask >> (n - v)) & 1);
        if (size != k)
            continue;
        j = 0;
        for (v = 1; v <= n; v++)
            if ((mask >> (n - v)) & 1)
                out[cnt][j++] = v;
        cnt++;
    }
    return cnt;
}

int main(void)
{
    int out[16][MAXK];
    int cnt = combinations_brute(5, 3, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d sets\n", cnt);
    return 0;
}
```

```text output-of="combinations_brute.c"
1 2 3
1 2 4
1 2 5
1 3 4
1 3 5
1 4 5
2 3 4
2 3 5
2 4 5
3 4 5
10 sets
```

</details>

### The key observation {#lc77-idea}

Choose the numbers place by place. For place `depth` the number must be larger than the one before it, so each call tries the numbers from `start` upward, and after choosing `v` the next place starts at `v + 1`. That alone makes every set exactly once and already in increasing order, since a set can be built in only one order.

The second observation is a bound. If `k - depth` more numbers are still to be placed, counting this place, and the largest number available is `n`, then the number put into this place can be at most `n - (k - depth) + 1`. A larger number leaves too few bigger numbers for the places after it. The loop stops there. For `n` = 5 and `k` = 3 the bound is 3 at place 0, 4 at place 1 and 5 at place 2, because place 0 needs two larger numbers to follow it.

<Quiz id="q3" />

### The solution in C {#lc77-code}

The recursive function is `pick`. It receives `start`, the smallest number allowed in this place, and `depth`, the number of places already filled, and it uses the shared array `cur`. The caller `combinations` starts it with `start` 1 and `depth` 0.

When `depth == k`, the set is complete, and `pick` copies `cur` into the next row of `out`, adds 1 to the count and returns. Otherwise the loop over `v` from `start` up to `n - (k - depth) + 1` tries each allowed number. It writes `cur[depth] = v` and calls `pick` with `v + 1` as the new start and `depth + 1` as the new depth. As in the first problem, the next `v` overwrites `cur[depth]`, so no line takes the choice back.

```c id="lc77-core"
/* Stores every set of k different numbers from 1..n,
   each set increasing, the sets in dictionary order.
   Returns how many sets there are. */
int combinations(int n, int k, int out[][MAXK])
{
    int cur[MAXK], cnt = 0;
    pick(n, k, 1, 0, cur, out, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="combinations.c"
#include <stdio.h>

#define MAXK 16

/* Chooses the number for place depth of the set being built.
   Numbers only go up, so every set is made once, in order. */
static void pick(int n, int k, int start,
                 int depth, int cur[],
                 int out[][MAXK], int *cnt)
{
    int v, j;
    if (depth == k) {
        for (j = 0; j < k; j++)
            out[*cnt][j] = cur[j];
        (*cnt)++;
        return;
    }
    for (v = start; v <= n - (k - depth) + 1; v++) {
        cur[depth] = v;
        pick(n, k, v + 1, depth + 1, cur, out, cnt);
    }
}

/* Stores every set of k different numbers from 1..n,
   each set increasing, the sets in dictionary order.
   Returns how many sets there are. */
int combinations(int n, int k, int out[][MAXK])
{
    int cur[MAXK], cnt = 0;
    pick(n, k, 1, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int out[16][MAXK];
    int cnt = combinations(5, 3, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d sets\n", cnt);
    return 0;
}
```

</details>

```text id="lc77-out" output-of="combinations.c"
1 2 3
1 2 4
1 2 5
1 3 4
1 3 5
1 4 5
2 3 4
2 3 5
2 4 5
3 4 5
10 sets
```

<SeeLink src="verify/see/combinations.c" output="lc77-out" label="Step through this in See" />

### Trace on our example {#lc77-trace}

The run for `n` = 5 and `k` = 3 makes 20 calls and finds 10 sets. Call 1 has `depth` 0, `start` 1 and limit 3. It puts 1 into `cur[0]`. Call 2 puts 2 into `cur[1]` with limit 4, and call 3 reaches `depth` 2 with limit 5. Its three values give calls 4, 5 and 6, which save `1 2 3`, `1 2 4` and `1 2 5` as sets number 1, 2 and 3. Each of those calls has `depth` equal to `k`, so it saves and returns without a loop.

After call 3 ends at `v` = 6, which is above its limit, call 2 moves to `v` = 3. Call 7 then fills the last place with 4 and 5 and saves `1 3 4` and `1 3 5` as sets 4 and 5. Call 2 then takes `v` = 4, and call 10 can only use 5, so call 11 saves `1 4 5` as set number 6. Call 2 stops at `v` = 5, because its limit is 4: a 5 in place 1 would leave no number for place 2.

Call 1 continues with `v` = 2 and the same pattern gives `2 3 4`, `2 3 5` and `2 4 5` as sets 7, 8 and 9. With `v` = 3 it gives `3 4 5`, set number 10, and the loop of call 1 stops at 4, because its limit is 3. The run ends with 10 sets and 20 calls.

<details><summary>Trace of the run</summary>

```text id="lc77-trace" output-of="trace_combinations.c"
call 1: depth=0 start=1 cur=[] limit=n-(k-depth)+1=3
  call 1: v=1, cur[0]=1
call 2: depth=1 start=2 cur=[1] limit=n-(k-depth)+1=4
  call 2: v=2, cur[1]=2
call 3: depth=2 start=3 cur=[1 2] limit=n-(k-depth)+1=5
  call 3: v=3, cur[2]=3
call 4: depth=3 start=4 cur=[1 2 3] -> depth==k, save set number 1, return
  call 3: back from v=3 (cur[2] is overwritten next)
  call 3: v=4, cur[2]=4
call 5: depth=3 start=5 cur=[1 2 4] -> depth==k, save set number 2, return
  call 3: back from v=4 (cur[2] is overwritten next)
  call 3: v=5, cur[2]=5
call 6: depth=3 start=6 cur=[1 2 5] -> depth==k, save set number 3, return
  call 3: back from v=5 (cur[2] is overwritten next)
  call 3: loop ends (v=6 > limit), return
  call 2: back from v=2 (cur[1] is overwritten next)
  call 2: v=3, cur[1]=3
call 7: depth=2 start=4 cur=[1 3] limit=n-(k-depth)+1=5
  call 7: v=4, cur[2]=4
call 8: depth=3 start=5 cur=[1 3 4] -> depth==k, save set number 4, return
  call 7: back from v=4 (cur[2] is overwritten next)
  call 7: v=5, cur[2]=5
call 9: depth=3 start=6 cur=[1 3 5] -> depth==k, save set number 5, return
  call 7: back from v=5 (cur[2] is overwritten next)
  call 7: loop ends (v=6 > limit), return
  call 2: back from v=3 (cur[1] is overwritten next)
  call 2: v=4, cur[1]=4
call 10: depth=2 start=5 cur=[1 4] limit=n-(k-depth)+1=5
  call 10: v=5, cur[2]=5
call 11: depth=3 start=6 cur=[1 4 5] -> depth==k, save set number 6, return
  call 10: back from v=5 (cur[2] is overwritten next)
  call 10: loop ends (v=6 > limit), return
  call 2: back from v=4 (cur[1] is overwritten next)
  call 2: loop ends (v=5 > limit), return
  call 1: back from v=1 (cur[0] is overwritten next)
  call 1: v=2, cur[0]=2
call 12: depth=1 start=3 cur=[2] limit=n-(k-depth)+1=4
  call 12: v=3, cur[1]=3
call 13: depth=2 start=4 cur=[2 3] limit=n-(k-depth)+1=5
  call 13: v=4, cur[2]=4
call 14: depth=3 start=5 cur=[2 3 4] -> depth==k, save set number 7, return
  call 13: back from v=4 (cur[2] is overwritten next)
  call 13: v=5, cur[2]=5
call 15: depth=3 start=6 cur=[2 3 5] -> depth==k, save set number 8, return
  call 13: back from v=5 (cur[2] is overwritten next)
  call 13: loop ends (v=6 > limit), return
  call 12: back from v=3 (cur[1] is overwritten next)
  call 12: v=4, cur[1]=4
call 16: depth=2 start=5 cur=[2 4] limit=n-(k-depth)+1=5
  call 16: v=5, cur[2]=5
call 17: depth=3 start=6 cur=[2 4 5] -> depth==k, save set number 9, return
  call 16: back from v=5 (cur[2] is overwritten next)
  call 16: loop ends (v=6 > limit), return
  call 12: back from v=4 (cur[1] is overwritten next)
  call 12: loop ends (v=5 > limit), return
  call 1: back from v=2 (cur[0] is overwritten next)
  call 1: v=3, cur[0]=3
call 18: depth=1 start=4 cur=[3] limit=n-(k-depth)+1=4
  call 18: v=4, cur[1]=4
call 19: depth=2 start=5 cur=[3 4] limit=n-(k-depth)+1=5
  call 19: v=5, cur[2]=5
call 20: depth=3 start=6 cur=[3 4 5] -> depth==k, save set number 10, return
  call 19: back from v=5 (cur[2] is overwritten next)
  call 19: loop ends (v=6 > limit), return
  call 18: back from v=4 (cur[1] is overwritten next)
  call 18: loop ends (v=5 > limit), return
  call 1: back from v=3 (cur[0] is overwritten next)
  call 1: loop ends (v=4 > limit), return
10 sets, 20 calls
```

</details>

### Cost and edge cases {#lc77-cost}

Every call in the loop leads to at least one set, because the bound guarantees enough larger numbers for the places that remain. The number of calls is therefore the number of nodes of the tree whose leaves are the sets. For our example that is $1 + 3 + 6 + 10 = 20$ calls: 1 at depth 0, 3 at depth 1, 6 at depth 2 and the 10 sets at depth 3. Without the bound the loop would run to `n`, and the same example would need 26 calls, since 6 of them would be dead ends such as the partial sets 4 and 5, which have no room to grow to 3 numbers. For `n` = 14 and `k` = 7 the bound saves a lot: 6435 calls instead of 9908, for 3432 sets.

Each set costs `k` steps to copy, and the calls on the way to it are shared with other sets, so the time is $O(k \cdot \binom{n}{k})$. Extra space apart from the output is $O(k)$, for `cur` and at most `k` + 1 frames of recursion. Compare this with the brute force, which always does $O(n \cdot 2^n)$ work. For `n` = 20 and `k` = 2 the search makes only 190 sets and about 210 calls, against more than a million masks.

The edge cases fall out of the loop bound. With `k` = 0 the first call already has `depth == k`, so there is one set, the empty one. With `k` = `n` there is one set, `1 2 ... n`. For `n` = 3 and `k` = 4 the limit at place 0 is 3 - 4 + 1 = 0, the loop does not run and the answer has 0 sets. The case `n` = 0 with `k` = 0 gives one empty set. The programs fix `MAXK` at 16, so `k` is at most 16 here.

> [!NOTE] Interview corner
> **What to say aloud.** I choose the numbers place by place in increasing order. After choosing `v`, the next place starts at `v + 1`, so each set is made once and in dictionary order. I also stop the loop at `n - (k - depth) + 1`, since a larger number leaves too few numbers for the remaining places. The time is $O(k \cdot \binom{n}{k})$.
>
> **Follow-ups.** For a list with repeated values, sort and skip an equal value at the same place, as in the first problem. For sets whose sum is a given target, record a set only when its sum matches and stop a branch whose sum is already too large. For the count only, use $\binom{n}{k}$, which is 10 for our example.
>
> **Classic mistakes.** Starting the next place at `v` instead of `v + 1` reuses a number. Starting it at 1 builds both `1 3` and `3 1`. Leaving out the bound still gives correct sets and only costs extra calls, but forgetting the base case `depth == k` lets the recursion run past the end of `cur`.

<Quiz id="q4" />

<Quiz id="q5" />

## What the two searches share {#common}

Both programs walk a tree of partial answers with one shared array and no undo line. The start index turns the choice of any number of values into a choice in increasing position, which prevents the same set from being built in two orders. Repeated values need one extra rule on top of that, namely sort and try an equal value once per place. Sets of exactly k numbers need a different extra rule, a bound on the loop that removes branches without enough numbers left.

For `2, 1, 2, 5` the answer has 12 different selections, produced by 12 calls with 2 skips. For 5 numbers taken 3 at a time the answer has 10 sets, produced by 20 calls. In both searches the work is close to the size of the output, which no method can beat.

The next chapter lists every ordering of distinct numbers and then of numbers with repeats, where the same skip idea appears in a new shape.
